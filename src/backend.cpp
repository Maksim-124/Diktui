#include "backend.h"

#include "theme.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QJsonArray>
#include <QDataStream>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>

#include <cmath>
#include <memory>
#include <cstdio>

#include <unistd.h>

namespace {
constexpr int kSampleRate = 16000;
constexpr int kChannels = 1;
constexpr int kBytesPerSample = 2;
constexpr qint64 kMinimumBytes = kSampleRate * kBytesPerSample / 5; // 0.2 s
}

Backend::Backend(Theme &theme, QObject *parent)
    : QObject(parent), m_theme(theme) {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_configPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/config.json";
    m_modelPath = dataDir + "/models/" + m_engine.modelFileName;

    m_firstRun = !QFileInfo::exists(QFileInfo(m_configPath).dir().filePath("setup-complete"));
    QFile config(m_configPath);
    if (config.open(QIODevice::ReadOnly)) {
        const auto object = QJsonDocument::fromJson(config.readAll()).object();
        m_engine = EngineCatalog::byId(object.value("engine").toString(m_engine.id));
        const QString defaultModelPath = dataDir + "/models/" + m_engine.modelFileName;
        const auto pos = object.value("indicatorPosition").toObject();
        m_indicatorPosition = QPoint(qBound(0, pos.value("x").toInt(500), 1000),
                                     qBound(0, pos.value("y").toInt(1000), 1000));
        m_modelPath = object.value("modelPath").toString(defaultModelPath);
        m_language = object.value("language").toString(m_language);
        const QString mode = object.value("computeMode").toString();
        if (mode == "cpu" || mode == "gpu")
            m_computeMode = mode;
        else if (object.value("asrBackend").toString() == "cpu")
            m_computeMode = "cpu";
        m_asrDevice = object.value("asrDevice").toInt(m_asrDevice);
        m_inputDevice = object.value("inputDevice").toString();
        m_pasteMode = object.value("pasteMode").toString(m_pasteMode);
        m_autoPaste = object.value("autoPaste").toBool(m_autoPaste);
        m_widgetPaused = object.value("widgetPaused").toBool(false);
        const auto readSpeeds = [](const QJsonValue &value) {
            QList<double> speeds;
            const auto array = value.toArray();
            for (const QJsonValue &entry : array) {
                const double speed = entry.toDouble();
                if (!entry.isDouble() || !std::isfinite(speed) || speed <= 0)
                    continue;
                speeds.append(speed);
                if (speeds.size() >= 3)
                    break;
            }
            return speeds;
        };
        const auto history = object.value("speedHistory").toObject();
        m_gpuSpeeds = readSpeeds(history.value("gpu"));
        m_cpuSpeeds = readSpeeds(history.value("cpu"));
    }
    m_asrBackend = m_computeMode == "cpu" ? "cpu" : "vulkan";

    m_modelReady = QFileInfo(m_modelPath).size() > 50 * 1024 * 1024;
    m_limit.setSingleShot(true);
    connect(&m_limit, &QTimer::timeout, this, &Backend::stop);

    // Проверяем, что выбранное устройство всё ещё существует и является
    // Vulkan-устройством. После обновления драйвера NVIDIA может пропасть,
    // и тогда индекс 1 указывает уже на CPU.
    QTimer::singleShot(0, this, &Backend::refreshDevices);
    QTimer::singleShot(0, this, &Backend::refreshMicrophones);
    if (m_widgetPaused) {
        m_widgetRestoreAttempts = 1;
        QTimer::singleShot(1500, this, [this] {
            if (!m_quitting && m_widgetPaused)
                restoreWidgetOnce();
        });
    }
}

Backend::~Backend() {
    if (m_widgetRestore) {
        m_widgetRestore->disconnect(this);
        if (m_widgetRestore->state() != QProcess::NotRunning) {
            m_widgetRestore->kill();
            m_widgetRestore->waitForFinished(500);
        }
    }
    stopGlow();
    if (m_recorder) {
        m_recorder->disconnect(this);
        m_recorder->terminate();
        if (!m_recorder->waitForFinished(1000))
            m_recorder->kill();
    }
    if (m_transcriber) {
        m_transcriber->disconnect(this);
        m_transcriber->terminate();
        if (!m_transcriber->waitForFinished(1000))
            m_transcriber->kill();
    }
}

QString Backend::state() const {
    switch (m_state) {
    case State::Idle: return "idle";
    case State::Recording: return "recording";
    case State::Transcribing: return "transcribing";
    case State::Error: return "error";
    }
    return "idle";
}

QString Backend::statusText() const {
    if (!m_detail.isEmpty())
        return m_detail;
    switch (m_state) {
    case State::Idle: return "Готов";
    case State::Recording: return "Запись…";
    case State::Transcribing: return "Распознавание…";
    case State::Error: return m_errorText;
    }
    return {};
}

bool Backend::modelReady() const {
    return m_modelReady;
}

void Backend::downloadModel() {
    if (m_progress >= 0 || m_modelReady)
        return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/models";
    if (m_modelPath != dir + "/" + m_engine.modelFileName || !QDir().mkpath(dir)) {
        m_downloadError = "Проверьте папку модели и путь в config.json.";
        emit downloadChanged();
        return;
    }

    auto *file = new QSaveFile(m_modelPath, this);
    if (!file->open(QIODevice::WriteOnly)) {
        m_downloadError = file->errorString();
        file->deleteLater();
        emit downloadChanged();
        return;
    }
    m_downloadError.clear();
    m_progress = 0;
    emit downloadChanged();
    auto *network = new QNetworkAccessManager(this);
    network->setTransferTimeout(60000);
    QNetworkRequest request(QUrl(m_engine.modelUrl));
    auto *reply = network->get(request);
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    connect(reply, &QNetworkReply::readyRead, this, [this, file, reply, hash] {
        const auto data = reply->readAll();
        if (file->pos() + data.size() > m_engine.modelBytes || file->write(data) != data.size()) {
            m_downloadError = "Не удалось записать модель. Проверьте свободное место и повторите загрузку.";
            reply->abort();
            return;
        }
        hash->addData(data);
        int percent = int(file->pos() * 100 / m_engine.modelBytes);
        if (percent != m_progress) {
            m_progress = percent;
            emit downloadChanged();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, network, reply, hash, file] {
        if (m_downloadError.isEmpty()) {
            if (reply->error() != QNetworkReply::NoError)
                m_downloadError = "Ошибка загрузки. " + reply->errorString();
            else if (hash->result().toHex() != m_engine.modelSha256)
                m_downloadError = "Файл не прошёл проверку. Повторите загрузку.";
            else if (!file->commit())
                m_downloadError = file->errorString();
            else {
                m_modelReady = true;
                clearError();
                emit modelReadyChanged();
            }
        }
        file->deleteLater();
        network->deleteLater();
        m_progress = -1;
        emit downloadChanged();
    });
}

void Backend::preview() {
    if (m_state == State::Recording) {
        stop();
    } else if (m_modelReady && m_state != State::Transcribing) {
        clearError();
        m_lastErrorDetails.clear();
        m_preview = true;
        beginRecording();
    }
}

void Backend::setState(State state, const QString &detail) {
    if (state == State::Idle) stopGlow();
    m_state = state;
    m_detail = detail;
    emit stateChanged();
}

void Backend::setError(const QString &message) {
    stopGlow();
    m_errorText = message;
    if (m_lastErrorDetails.isEmpty())
        m_lastErrorDetails = message;
    m_detail = message;
    m_state = State::Error;
    emit errorTextChanged();
    emit stateChanged();
}

void Backend::clearError() {
    if (m_state != State::Error)
        return;
    m_errorText.clear();
    m_lastErrorDetails.clear();
    emit errorTextChanged();
    setState(State::Idle, "Готов");
}

void Backend::resetEngine() {
    if (m_state == State::Recording)
        return;

    if (m_transcriber) {
        auto *process = m_transcriber;
        m_transcriber = nullptr;
        process->disconnect(this);
        process->terminate();
        if (!process->waitForFinished(1000))
            process->kill();
        process->deleteLater();
    }

    cleanupFiles();
    m_asrDevice = -1;
    if (m_computeMode == "cpu") {
        m_asrBackend = "cpu";
        m_computeSummary = "CPU · Процессор";
    } else {
        m_asrBackend = "vulkan";
        m_computeSummary = "Проверяю…";
    }
    m_errorText.clear();
    m_lastErrorDetails.clear();
    emit errorTextChanged();
    setState(State::Idle, "Движок сброшен");
    emit computeSummaryChanged();
    refreshDevices();
}

void Backend::refreshDevices() {
    if (m_devicesRefreshing)
        return;

    const QString binary = transcribeBinary();
    if (binary.isEmpty()) {
        m_computeSummary = "движок не найден";
        emit computeSummaryChanged();
        return;
    }

    m_devicesRefreshing = true;
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, process](int, QProcess::ExitStatus) {
                m_devicesRefreshing = false;
                const QString output = QString::fromUtf8(process->readAll());
                process->deleteLater();
                applyDevices(output);
            });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_devicesRefreshing = false;
        m_computeSummary = "движок не найден";
        emit computeSummaryChanged();
        process->deleteLater();
    });

    process->start(binary, m_engine.listDevicesArguments());
    QTimer::singleShot(5000, process, [process] {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
}

void Backend::applyDevices(const QString &output) {
    struct Device {
        int index = -1;
        QString name;
        QString kind;
        QString type;
    };

    const QRegularExpression deviceRe(R"(^\s*\[(\d+)\]\s+(.+?)\s*$)");
    const QRegularExpression kindRe(R"(kind=([A-Za-z0-9_]+))");
    const QRegularExpression typeRe(R"(type=([A-Za-z0-9_]+))");

    QList<Device> devices;
    Device current;
    bool haveCurrent = false;
    for (const QString &line : output.split('\n')) {
        const auto deviceMatch = deviceRe.match(line);
        if (deviceMatch.hasMatch()) {
            if (haveCurrent)
                devices.append(current);
            current = Device{deviceMatch.captured(1).toInt(), deviceMatch.captured(2).trimmed(), {}, {}};
            haveCurrent = true;
            continue;
        }
        if (!haveCurrent)
            continue;
        const auto kindMatch = kindRe.match(line);
        if (kindMatch.hasMatch())
            current.kind = kindMatch.captured(1);
        const auto typeMatch = typeRe.match(line);
        if (typeMatch.hasMatch())
            current.type = typeMatch.captured(1);
    }
    if (haveCurrent)
        devices.append(current);

    QStringList infoLines;
    for (const Device &device : devices) {
        QString line = QStringLiteral("[%1] %2").arg(device.index).arg(device.name);
        QStringList attrs;
        if (!device.kind.isEmpty())
            attrs << device.kind;
        if (!device.type.isEmpty())
            attrs << device.type;
        if (!attrs.isEmpty())
            line += " — " + attrs.join(", ");
        infoLines << line;
    }
    m_deviceInfo = infoLines.join('\n');

    QString selectedName;
    QString preferredVulkanName;
    QString preferredNvidiaName;
    int preferredVulkanIndex = -1;
    int preferredNvidiaIndex = -1;
    bool hasVulkan = false;
    bool selectedIsVulkan = false;
    for (const Device &device : devices) {
        if (device.kind == "vulkan") {
            hasVulkan = true;
            if (preferredVulkanIndex < 0) {
                preferredVulkanName = device.name;
                preferredVulkanIndex = device.index;
            }
            const QString name = device.name.toLower();
            if (preferredNvidiaIndex < 0
                && (name.contains("nvidia") || name.contains("geforce") || name.contains("rtx")
                    || name.contains("gtx"))) {
                preferredNvidiaName = device.name;
                preferredNvidiaIndex = device.index;
            }
        }
        if (device.index == m_asrDevice && device.kind == "vulkan") {
            selectedName = device.name;
            selectedIsVulkan = true;
        }
    }

    if (m_computeMode == "cpu") {
        m_asrBackend = "cpu";
        m_asrDevice = -1;
        m_computeSummary = "CPU · Процессор";
    } else if (!hasVulkan) {
        // Пользователь выбрал GPU, но Vulkan сейчас недоступен: работаем на CPU,
        // сохраняя выбор, чтобы после появления устройства вернуться на GPU.
        m_asrBackend = "cpu";
        m_asrDevice = -1;
        m_computeSummary = "CPU · GPU недоступен";
    } else {
        m_asrBackend = "vulkan";
        if (!selectedIsVulkan) {
            // После обновления драйвера старый индекс может указывать на CPU
            // или отсутствовать. Предпочитаем дискретную карту, иначе первый Vulkan.
            if (preferredNvidiaIndex >= 0) {
                m_asrDevice = preferredNvidiaIndex;
                selectedName = preferredNvidiaName;
            } else {
                m_asrDevice = preferredVulkanIndex;
                selectedName = preferredVulkanName;
            }
        }
        m_computeSummary = "Vulkan · " + selectedName;
    }

    emit computeSummaryChanged();
}

bool Backend::setComputeMode(const QString &mode) {
    if (m_state == State::Recording || m_state == State::Transcribing)
        return false;
    QString value = mode.trimmed().toLower();
    if (value == "gpu" || value == "vulkan")
        value = "gpu";
    else if (value == "cpu")
        value = "cpu";
    else
        return false;

    if (value == m_computeMode) {
        refreshDevices();
        return true;
    }
    if (!writeConfigValue("computeMode", value))
        return false;
    m_computeMode = value;
    if (m_computeMode == "cpu") {
        m_asrBackend = "cpu";
        m_asrDevice = -1;
        m_computeSummary = "CPU · Процессор";
    } else {
        m_asrBackend = "vulkan";
        m_asrDevice = -1;
        m_computeSummary = "Проверяю…";
    }
    emit computeModeChanged();
    emit computeSummaryChanged();
    refreshDevices();
    return true;
}

void Backend::refreshMicrophones() {
    if (m_microphonesRefreshing)
        return;

    const QString pactl = QStandardPaths::findExecutable("pactl");
    if (pactl.isEmpty()) {
        m_microphoneError = "Не найден pactl. Проверьте libpulse.";
        m_microphones = QVariantList{QVariantMap{{"name", ""}, {"description", "Системный микрофон"}}};
        emit microphonesChanged();
        return;
    }

    m_microphonesRefreshing = true;
    emit microphonesRefreshingChanged();
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LC_ALL", "C");
    process->setProcessEnvironment(environment);

    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, process](int code, QProcess::ExitStatus status) {
                m_microphonesRefreshing = false;
                emit microphonesRefreshingChanged();
                const QString output = QString::fromUtf8(process->readAll());
                process->deleteLater();
                if (code != 0 || status != QProcess::NormalExit) {
                    m_microphoneError = "Не удалось получить список микрофонов.";
                    m_microphones = QVariantList{QVariantMap{{"name", ""}, {"description", "Системный микрофон"}}};
                    emit microphonesChanged();
                    return;
                }
                applyMicrophones(output);
            });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_microphonesRefreshing = false;
        emit microphonesRefreshingChanged();
        m_microphoneError = "Не удалось запустить pactl.";
        m_microphones = QVariantList{QVariantMap{{"name", ""}, {"description", "Системный микрофон"}}};
        process->deleteLater();
        emit microphonesChanged();
    });

    process->start(pactl, {"list", "sources"});
    QTimer::singleShot(5000, process, [process] {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
}

void Backend::applyMicrophones(const QString &output) {
    struct Source {
        QString name;
        QString description;
        bool monitor = false;
    };

    QList<Source> sources;
    Source current;
    bool inSource = false;
    for (const QString &line : output.split('\n')) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith("Source #")) {
            if (inSource && !current.name.isEmpty())
                sources.append(current);
            current = Source{};
            inSource = true;
            continue;
        }
        if (!inSource)
            continue;
        if (trimmed.startsWith("Name:")) {
            current.name = trimmed.mid(5).trimmed();
        } else if (trimmed.startsWith("Description:")) {
            current.description = trimmed.mid(12).trimmed();
        } else if (trimmed.startsWith("Monitor of Sink:")) {
            const QString sink = trimmed.mid(16).trimmed();
            if (!sink.isEmpty() && sink != "n/a")
                current.monitor = true;
        }
    }
    if (inSource && !current.name.isEmpty())
        sources.append(current);

    QVariantList list;
    list.append(QVariantMap{{"name", ""}, {"description", "Системный микрофон"}});
    QStringList seen;
    for (const Source &source : sources) {
        if (source.monitor || source.name.endsWith(".monitor") || seen.contains(source.name))
            continue;
        seen.append(source.name);
        list.append(QVariantMap{{"name", source.name},
                                {"description", source.description.isEmpty() ? source.name : source.description}});
    }

    m_microphones = list;
    m_microphoneError.clear();
    emit microphonesChanged();
}

QStringList Backend::gpuSpeeds() const {
    return formatSpeeds(m_gpuSpeeds);
}

QStringList Backend::cpuSpeeds() const {
    return formatSpeeds(m_cpuSpeeds);
}

QStringList Backend::formatSpeeds(const QList<double> &speeds) const {
    QStringList result;
    result.reserve(speeds.size());
    for (double speed : speeds)
        result.append(QString::number(speed, 'f', 1) + "×");
    return result;
}

void Backend::recordSpeed(const QString &mode, double speed) {
    if (!std::isfinite(speed) || speed <= 0)
        return;
    QList<double> *speeds = nullptr;
    if (mode == "cpu")
        speeds = &m_cpuSpeeds;
    else if (mode == "gpu")
        speeds = &m_gpuSpeeds;
    else
        return;

    speeds->prepend(speed);
    if (speeds->size() > 3)
        *speeds = speeds->mid(0, 3);

    QJsonArray gpu;
    for (double value : m_gpuSpeeds)
        gpu.append(value);
    QJsonArray cpu;
    for (double value : m_cpuSpeeds)
        cpu.append(value);
    writeConfigValue("speedHistory", QJsonObject{{"gpu", gpu}, {"cpu", cpu}});
    emit speedHistoryChanged();
}

bool Backend::writeConfigValue(const QString &key, const QJsonValue &value) {
    QFile config(m_configPath);
    QJsonObject settings;
    if (config.exists()) {
        if (!config.open(QIODevice::ReadOnly))
            return false;
        const auto doc = QJsonDocument::fromJson(config.readAll());
        if (!doc.isObject())
            return false;
        settings = doc.object();
        config.close();
    }
    settings.insert(key, value);
    const auto bytes = QJsonDocument(settings).toJson();
    QSaveFile file(m_configPath);
    if (!QDir().mkpath(QFileInfo(m_configPath).absolutePath()) || !file.open(QIODevice::WriteOnly)
        || file.write(bytes) != bytes.size() || !file.commit())
        return false;
    return true;
}

bool Backend::setInputDevice(const QString &name) {
    if (m_state == State::Recording || m_state == State::Transcribing)
        return false;
    const QString device = name.trimmed();
    if (device == m_inputDevice)
        return true;
    if (!writeConfigValue("inputDevice", device))
        return false;
    m_inputDevice = device;
    emit inputDeviceChanged();
    return true;
}

void Backend::start() {
    m_lastErrorDetails.clear();
    if (m_state == State::Recording || m_state == State::Transcribing)
        return;
    if (!m_modelReady) {
        showSettings();
        setError("Скачайте модель для распознавания речи.");
        return;
    }
    clearError();
    m_preview = false;
    hideSettings();
    beginRecording();
}

void Backend::stop() {
    if (m_state != State::Recording)
        return;
    m_limit.stop();
    if (m_recorder) {
        auto *process = m_recorder;
        m_recorder = nullptr;
        process->disconnect(this);
        process->terminate();
        if (!process->waitForFinished(1500)) {
            process->kill();
            process->waitForFinished(1000);
        }
        process->deleteLater();
    }
    finishRecording();
}

void Backend::toggle() {
    if (m_state == State::Recording)
        stop();
    else
        start();
}

void Backend::beginRecording() {
    m_audioDurationMs = 0;
    const QString parec = QStandardPaths::findExecutable("parec");
    if (parec.isEmpty()) {
        setError("Не найден parec. Нужен pipewire-pulse.");
        return;
    }

    m_runtime = runtimeDirectory();
    m_pcmPath = m_runtime + "/recording.pcm";
    m_wavPath = m_runtime + "/recording.wav";
    m_outPath = m_runtime + "/result.txt";
    cleanupFiles();
    QFile::remove(m_runtime + "/parec.log");

    m_recorder = new QProcess(this);
    m_recorder->setStandardOutputFile(m_pcmPath);
    m_recorder->setStandardErrorFile(m_runtime + "/parec.log");

    QStringList arguments{"--format=s16le",
                          "--rate=" + QString::number(kSampleRate),
                          "--channels=" + QString::number(kChannels),
                          "--latency-msec=20"};
    if (!m_inputDevice.isEmpty())
        arguments << "--device=" + m_inputDevice;

    connect(m_recorder, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_state == State::Recording)
            setError("Не удалось запустить запись: " + m_recorder->errorString());
    });
    connect(m_recorder, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus) {
                if (m_state != State::Recording)
                    return;
                m_limit.stop();
                auto *process = m_recorder;
                m_recorder = nullptr;
                if (process)
                    process->deleteLater();
                finishRecording();
            });

    m_recorder->start(parec, arguments);
    if (!m_recorder->waitForStarted(2000)) {
        const QString error = m_recorder->errorString();
        m_recorder->deleteLater();
        m_recorder = nullptr;
        setError("Не удалось запустить запись: " + error);
        return;
    }

    setState(State::Recording, "Запись…");
    startGlow();
    m_limit.start(5 * 60 * 1000);
}

void Backend::finishRecording() {
    const qint64 bytes = QFileInfo(m_pcmPath).size();
    if (bytes < kMinimumBytes) {
        cleanupFiles();
        setError("Слишком короткая запись — попробуйте ещё раз.");
        return;
    }

    // GigaAM happily invents a word for silence ("Okay." is a favourite), so
    // drop recordings that never rise above the microphone's noise floor.
    QFile pcm(m_pcmPath);
    if (!pcm.open(QIODevice::ReadOnly)) {
        cleanupFiles();
        setError("Не удалось прочитать запись.");
        return;
    }
    const QByteArray samples = pcm.readAll();
    pcm.close();
    const qsizetype sampleCount = samples.size() / 2;
    auto sampleAt = [&samples](qsizetype index) {
        const auto low = static_cast<quint8>(samples.at(index * 2));
        const auto high = static_cast<quint8>(samples.at(index * 2 + 1));
        return static_cast<int>(static_cast<qint16>(low | (high << 8)));
    };

    // Gate on short, loud frames rather than the whole clip: room noise can
    // average as high as a quiet word, and a DC offset from a bad capture
    // otherwise looks like the loudest possible recording.
    constexpr int frameSamples = kSampleRate / 50; // 20 ms
    int frames = 0;
    int loudFrames = 0;
    for (qsizetype start = 0; start + frameSamples <= sampleCount; start += frameSamples) {
        double sum = 0;
        for (int offset = 0; offset < frameSamples; ++offset)
            sum += sampleAt(start + offset);
        const double mean = sum / frameSamples;

        double energy = 0;
        for (int offset = 0; offset < frameSamples; ++offset) {
            const double value = sampleAt(start + offset) - mean;
            energy += value * value;
        }
        if (std::sqrt(energy / frameSamples) > 700)
            ++loudFrames;
        ++frames;
    }
    if (frames < 3 || loudFrames < 8) {
        cleanupFiles();
        setError("Ничего не услышал — попробуйте ещё раз.");
        return;
    }

    if (!writeWav(m_pcmPath, m_wavPath, bytes)) {
        cleanupFiles();
        setError("Не удалось сохранить запись.");
        return;
    }
    QFile::remove(m_pcmPath);
    if (qEnvironmentVariableIsSet("DIKTUI_KEEP_AUDIO")) {
        const QString keepPath = QDir::tempPath() + "/" + QCoreApplication::applicationName() + "-last.wav";
        QFile::remove(keepPath);
        QFile::copy(m_wavPath, keepPath);
    }

    setState(State::Transcribing, "Распознавание…");
    m_audioDurationMs = qRound64(1000.0 * bytes / (kSampleRate * kBytesPerSample));
    transcribe(m_wavPath);
}

void Backend::transcribe(const QString &wavPath, bool allowCpuFallback) {
    const QString binary = transcribeBinary();
    if (binary.isEmpty()) {
        setError("Не найден движок распознавания (" + m_engine.binaryName + ").");
        return;
    }

    QFile::remove(m_outPath);
    const QStringList arguments = m_engine.transcribeArguments(wavPath, m_modelPath, m_language, m_outPath,
                                                               m_asrBackend, m_asrDevice);

    m_transcriber = new QProcess(this);
    m_transcriber->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_transcriber, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, wavPath, allowCpuFallback](int exitCode, QProcess::ExitStatus status) {
                auto *process = m_transcriber;
                m_transcriber = nullptr;
                const QByteArray errors = process ? process->readAllStandardError() : QByteArray();
                if (process)
                    process->deleteLater();

                QString text;
                QFile result(m_outPath);
                if (result.open(QIODevice::ReadOnly))
                    text = QString::fromUtf8(result.readAll()).trimmed();

                const QString details = QString::fromUtf8(errors).trimmed();
                m_lastErrorDetails = details;

                if (status != QProcess::NormalExit || exitCode != 0 || text.isEmpty()) {
                    QString detail = details;
                    const int lastLine = detail.lastIndexOf('\n');
                    if (lastLine >= 0)
                        detail = detail.mid(lastLine + 1).trimmed();
                    if (detail.isEmpty())
                        detail = text.isEmpty() ? "Ничего не распознано." : "Ошибка распознавания.";

                    if (allowCpuFallback && m_asrBackend != "cpu"
                        && shouldFallbackToCpu(details)) {
                        m_asrBackend = "cpu";
                        m_asrDevice = -1;
                        m_computeSummary = "CPU · запасной (GPU недоступен)";
                        emit computeSummaryChanged();
                        setState(State::Transcribing, "GPU недоступен — распознаю на CPU…");
                        // WAV ещё не удалён: повторяем тот же файл на CPU.
                        transcribe(wavPath, false);
                        return;
                    }

                    cleanupFiles();
                    setError(detail);
                    return;
                }

                m_lastErrorDetails.clear();
                if (m_audioDurationMs > 0) {
                    const qint64 elapsedMs = qMax<qint64>(1, m_transcribeClock.elapsed());
                    const double speed = double(m_audioDurationMs) / double(elapsedMs);
                    recordSpeed(m_asrBackend == "cpu" ? "cpu" : "gpu", speed);
                    m_audioDurationMs = 0;
                }
                cleanupFiles();
                m_lastText = text;
                emit lastTextChanged();
                if (m_preview)
                    setState(State::Idle, "Готов");
                else
                    pasteText(text);
            });

    connect(m_transcriber, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            setError("Не удалось запустить распознавание: " + m_transcriber->errorString());
    });

    m_transcribeClock.start();
    m_transcriber->start(binary, arguments);
    if (!m_transcriber->waitForStarted(2000)) {
        const QString error = m_transcriber->errorString();
        m_transcriber->deleteLater();
        m_transcriber = nullptr;
        setError("Не удалось запустить распознавание: " + error);
    }
}

bool Backend::shouldFallbackToCpu(const QString &details) const {
    const QString lower = details.toLower();
    return lower.contains("vulkan backend requested but not available")
        || lower.contains("does not match requested vulkan backend")
        || lower.contains("no vulkan devices")
        || (lower.contains("vulkan") && lower.contains("failed to initialize"))
        || (lower.contains("vulkan") && lower.contains("invalid argument"));
}

bool Backend::writeWav(const QString &pcmPath, const QString &wavPath, qint64 dataBytes) const {
    QFile pcm(pcmPath);
    if (!pcm.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = pcm.readAll();
    if (data.isEmpty())
        return false;

    QFile wav(wavPath);
    if (!wav.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    const quint32 size = static_cast<quint32>(data.size());
    QDataStream out(&wav);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + size);
    out.writeRawData("WAVE", 4);
    out.writeRawData("fmt ", 4);
    out << quint32(16) << quint16(1) << quint16(kChannels) << quint32(kSampleRate)
        << quint32(kSampleRate * kChannels * kBytesPerSample) << quint16(kChannels * kBytesPerSample)
        << quint16(16);
    out.writeRawData("data", 4);
    out << size;
    out.writeRawData(data.constData(), data.size());
    wav.close();
    Q_UNUSED(dataBytes)
    return true;
}

void Backend::pasteText(const QString &text) {
    if (!copyToClipboard(text)) {
        setError("Не удалось скопировать текст в буфер.");
        return;
    }
    if (!m_autoPaste) {
        setState(State::Idle, "Текст в буфере");
        return;
    }

    const QString wtype = QStandardPaths::findExecutable("wtype");
    if (wtype.isEmpty()) {
        setError("wtype не найден. Текст уже в буфере — вставьте вручную.");
        return;
    }

    // wl-copy forks a child that owns the selection; give it a moment before
    // the paste chord asks for the clipboard.
    QThread::msleep(200);

    const QString chord = pasteChord();
    QStringList arguments;
    if (chord == "ctrl+shift+v")
        arguments = {"-M", "ctrl", "-M", "shift", "-k", "v", "-m", "shift", "-m", "ctrl"};
    else
        arguments = {"-M", "ctrl", "-k", "v", "-m", "ctrl"};

    QProcess paste;
    paste.start(wtype, arguments);
    paste.waitForFinished(2000);
    if (paste.exitStatus() != QProcess::NormalExit || paste.exitCode() != 0) {
        setError("Не удалось вставить автоматически. Текст в буфере — нажмите Ctrl+V.");
        return;
    }
    setState(State::Idle, "Готов");
}

bool Backend::copyToClipboard(const QString &text) {
    const QString wlCopy = QStandardPaths::findExecutable("wl-copy");
    if (wlCopy.isEmpty())
        return false;
    QProcess copy;
    copy.start(wlCopy, {});
    if (!copy.waitForStarted(1000))
        return false;
    copy.write(text.toUtf8());
    copy.closeWriteChannel();
    const bool ok = copy.waitForFinished(2000) && copy.exitStatus() == QProcess::NormalExit
                 && copy.exitCode() == 0;
    return ok;
}

QString Backend::pasteChord() const {
    if (m_pasteMode == "ctrl+v" || m_pasteMode == "ctrl+shift+v")
        return m_pasteMode;

    QProcess active;
    active.start("hyprctl", {"activewindow", "-j"});
    active.waitForFinished(700);
    const QString windowClass = QJsonDocument::fromJson(active.readAllStandardOutput())
                                    .object()
                                    .value("class")
                                    .toString();
    static const QStringList terminals{"foot",
                                       "org.codeberg.dnkl.foot",
                                       "kitty",
                                       "alacritty",
                                       "wezterm",
                                       "org.wezfurlong.wezterm",
                                       "com.mitchellh.ghostty",
                                       "xterm",
                                       "konsole",
                                       "gnome-terminal",
                                       "org.gnome.Terminal"};
    return terminals.contains(windowClass) ? "ctrl+shift+v" : "ctrl+v";
}

QString Backend::transcribeBinary() const {
    const QByteArray override = qgetenv("DIKTUI_TRANSCRIBE");
    if (!override.isEmpty())
        return QString::fromLocal8Bit(override);

    const QString sibling = QCoreApplication::applicationDirPath() + "/" + m_engine.binaryName;
    if (QFileInfo(sibling).isExecutable())
        return sibling;
    const QString development = QDir(QCoreApplication::applicationDirPath()).filePath(m_engine.developmentBinary);
    if (QFileInfo::exists(development))
        return development;

    const QString installed = QStandardPaths::findExecutable(m_engine.binaryName);
    return installed.isEmpty() ? QStandardPaths::findExecutable(QFileInfo(m_engine.developmentBinary).fileName())
                               : installed;
}

QString Backend::glowBinary() const {
    const QByteArray override = qgetenv("DIKTUI_GLOW");
    if (!override.isEmpty())
        return QString::fromLocal8Bit(override);

    const QString development = QDir(QCoreApplication::applicationDirPath()).filePath("diktui-glow");
    if (QFileInfo::exists(development))
        return development;

    const QString installed = QStandardPaths::findExecutable("diktui-glow");
    if (!installed.isEmpty())
        return installed;

    const QString libexec = "/usr/lib/diktui/diktui-glow";
    return QFileInfo::exists(libexec) ? libexec : QString();
}

bool Backend::moveIndicator(int x, int y) {
    const QPoint pos(qBound(0, x, 1000), qBound(0, y, 1000));
    if (pos == m_indicatorPosition) return true;
    if (!writeConfigValue("indicatorPosition", QJsonObject{{"x", pos.x()}, {"y", pos.y()}})) return false;
    m_indicatorPosition = pos;
    emit indicatorPositionChanged();
    if (m_state == State::Recording || (m_state == State::Transcribing && m_glow))
        startGlow();
    else if (m_glow)
        stopGlow();
    return true;
}

void Backend::previewIndicator() {
    if (m_state == State::Idle || m_state == State::Error) startGlow(true);
}

void Backend::startGlow(bool demo) {
    stopGlow();
    const QString binary = glowBinary();
    if (binary.isEmpty())
        return;

    QProcess active;
    active.start("hyprctl", {"activewindow", "-j"});
    if (!active.waitForFinished(700)) active.kill();
    const auto window = QJsonDocument::fromJson(active.readAllStandardOutput()).object();
    const auto at = window.value("at").toArray();
    const auto size = window.value("size").toArray();
    const bool frame = !demo && !m_preview && window.value("class").toString() != QCoreApplication::applicationName()
        && at.size() >= 2 && size.size() >= 2;

    m_glow = new QProcess(this);
    m_glow->setProgram(binary);
    m_glow->setArguments({"--x", QString::number(at[0].toInt()),
                          "--y", QString::number(at[1].toInt()),
                          "--w", QString::number(frame ? size[0].toInt() : 0),
                          "--h", QString::number(frame ? size[1].toInt() : 0),
                          "--indicator-x", QString::number(m_indicatorPosition.x()),
                          "--indicator-y", QString::number(m_indicatorPosition.y()),
                          demo ? "--demo" : "--pcm", demo ? QStringLiteral("1") : m_pcmPath,
                          "--color", m_theme.accent().name(),
                          "--radius", QString::number(m_theme.radius()),
                          "--parent", QString::number(QCoreApplication::applicationPid())});
    if (demo) {
        auto *preview = m_glow;
        QTimer::singleShot(3000, preview, [this, preview] {
            if (m_glow == preview) stopGlow();
        });
    }
    m_glow->start();
}

void Backend::stopGlow() {
    if (!m_glow)
        return;
    auto *process = m_glow;
    m_glow = nullptr;
    process->terminate();
    if (!process->waitForFinished(400)) {
        process->kill();
        process->waitForFinished(200);
    }
    process->deleteLater();
}

QString Backend::runtimeDirectory() const {
    QString directory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (directory.isEmpty())
        directory = QDir::tempPath() + "/" + QCoreApplication::applicationName() + "-" + QString::number(getuid());
    else
        directory += "/" + QCoreApplication::applicationName();
    QDir().mkpath(directory);
    return directory;
}

void Backend::cleanupFiles() {
    if (!m_pcmPath.isEmpty())
        QFile::remove(m_pcmPath);
    if (!m_wavPath.isEmpty())
        QFile::remove(m_wavPath);
    if (!m_outPath.isEmpty())
        QFile::remove(m_outPath);
}

QStringList Backend::preferencesArguments(const QString &action, bool enabled) const {
    auto resource = [](const QString &name) {
        QFile file(":/" + name);
        if (!file.open(QIODevice::ReadOnly)) return QString();
        return QString::fromUtf8(file.readAll());
    };
    const auto app = QCoreApplication::applicationName();
    QStringList args{"-c", resource("preferences.sh"), "diktui-preferences", app,
                     QCoreApplication::applicationFilePath(), action, enabled ? "on" : "off"};
    if (action == "widget" && enabled) {
        auto panel = resource("Panel.qml");
        auto manifest = resource("manifest.json");
        if (app == "diktui-testing") {
            panel.replace("diktui.panel", "diktui.testing").replace("\"diktui\"", "\"diktui-testing\"");
            manifest.replace("diktui.panel", "diktui.testing").replace("Диктуй", "Диктуй · Бета");
        }
        args << panel << manifest;
    }
    return args;
}

bool Backend::runPreferencesSync(const QString &action, bool enabled, QString *output) const {
    QProcess job;
    job.start("/usr/bin/bash", preferencesArguments(action, enabled));
    if (!job.waitForStarted(1500))
        return false;
    if (!job.waitForFinished(3500)) {
        job.kill();
        job.waitForFinished(500);
        return false;
    }
    if (output)
        *output = QString::fromUtf8(job.readAllStandardOutput());
    return job.exitStatus() == QProcess::NormalExit && job.exitCode() == 0;
}

void Backend::restoreWidgetOnce() {
    if (m_quitting || !m_widgetPaused || m_widgetRestore)
        return;
    auto *job = new QProcess(this);
    m_widgetRestore = job;
    const auto done = std::make_shared<bool>(false);
    auto complete = [this, job, done](bool ok) {
        if (*done)
            return;
        *done = true;
        if (m_widgetRestore == job)
            m_widgetRestore = nullptr;
        job->deleteLater();
        if (m_quitting)
            return;
        if (ok) {
            m_widgetPaused = false;
            if (!writeConfigValue("widgetPaused", false))
                qWarning("Не удалось сбросить widgetPaused в config.json");
            if (!m_quitting && m_pending.isEmpty() && m_state != State::Recording) {
                configure("read", false);
            } else if (!m_quitting) {
                if (!m_preferences.contains("widget") && !m_preferences.contains("unavailable")) {
                    m_preferences.append("widget");
                    emit preferencesChanged();
                }
            }
            return;
        }
        if (m_widgetRestoreAttempts >= 5)
            return;
        ++m_widgetRestoreAttempts;
        QTimer::singleShot(2000, this, &Backend::restoreWidgetOnce);
    };
    QTimer::singleShot(10000, job, [job] {
        if (job->state() != QProcess::NotRunning)
            job->kill();
    });
    connect(job, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    connect(job, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    job->start("/usr/bin/bash", preferencesArguments("widget", true));
}

void Backend::configure(const QString &action, bool enabled) {
    if (m_quitting || !m_pending.isEmpty() || m_state == State::Recording) return;
    QStringList args = preferencesArguments(action, enabled);
    m_pending = action;
    m_setupError.clear();
    emit preferencesChanged();
    auto *job = new QProcess(this);
    m_configureJob = job;
    const auto done = std::make_shared<bool>(false);
    auto complete = [this, job, action, done](bool ok) {
        if (*done)
            return;
        *done = true;
        if (m_configureJob == job)
            m_configureJob = nullptr;
        m_pending.clear();
        const QString errorText = QString::fromUtf8(job->readAllStandardError()).trimmed().left(220);
        const QString output = QString::fromUtf8(job->readAllStandardOutput());
        job->deleteLater();
        if (m_quitting)
            return;
        if (!ok) {
            m_setupError = "Не удалось изменить настройку. " + errorText;
        } else {
            m_preferences = output.split('\n', Qt::SkipEmptyParts);
            if (action == "widget") {
                m_widgetPaused = false;
                if (!writeConfigValue("widgetPaused", false))
                    qWarning("Не удалось сбросить widgetPaused в config.json");
            }
        }
        emit preferencesChanged();
        if (!ok && action != "read") {
            const auto error = m_setupError;
            configure("read", false);
            m_setupError = error;
            emit preferencesChanged();
        }
    };
    connect(job, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    connect(job, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    job->start("/usr/bin/bash", args);
    QTimer::singleShot(15000, job, [job] {
        if (job->state() != QProcess::NotRunning) job->kill();
    });
}

void Backend::showSettings() {
    if (m_settingsVisible)
        return;
    configure("read", false);
    refreshMicrophones();
    m_settingsVisible = true;
    emit settingsVisibleChanged();
}

void Backend::hideSettings() {
    if (!m_settingsVisible)
        return;
    m_settingsVisible = false;
    emit settingsVisibleChanged();
}

void Backend::quit() {
    if (m_quitting)
        return;
    m_quitting = true;
    m_quitDone = false;
    if (m_widgetRestore) {
        auto *job = m_widgetRestore;
        m_widgetRestore = nullptr;
        job->disconnect(this);
        if (job->state() != QProcess::NotRunning)
            job->kill();
        job->deleteLater();
    }
    QTimer::singleShot(6000, this, [this] {
        if (!m_quitDone)
            finishQuit();
    });
    if (m_configureJob && m_configureJob->state() != QProcess::NotRunning) {
        auto *job = m_configureJob;
        const auto proceeded = std::make_shared<bool>(false);
        auto proceed = [this, proceeded] {
            if (*proceeded)
                return;
            *proceeded = true;
            startQuitRead();
        };
        connect(job, &QProcess::finished, this, [proceed](int, QProcess::ExitStatus) { proceed(); });
        connect(job, &QProcess::errorOccurred, this, [proceed](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                proceed();
        });
        QTimer::singleShot(1500, job, [job] {
            if (job->state() != QProcess::NotRunning)
                job->kill();
        });
        return;
    }
    startQuitRead();
}

void Backend::startQuitRead() {
    if (m_quitDone || m_quitting == false || m_quitJob)
        return;
    auto *job = new QProcess(this);
    m_quitJob = job;
    const auto done = std::make_shared<bool>(false);
    auto complete = [this, job, done](bool ok) {
        if (*done)
            return;
        *done = true;
        const QString output = ok ? QString::fromUtf8(job->readAllStandardOutput()) : QString();
        if (m_quitJob == job)
            m_quitJob = nullptr;
        job->deleteLater();
        if (m_quitDone)
            return;
        if (ok && output.split('\n', Qt::SkipEmptyParts).contains("widget")
            && writeConfigValue("widgetPaused", true)) {
            startQuitWidgetOff();
            return;
        }
        finishQuit();
    };
    connect(job, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    connect(job, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    QTimer::singleShot(1500, job, [this, job] {
        if (!m_quitDone && job->state() != QProcess::NotRunning)
            job->kill();
    });
    job->start("/usr/bin/bash", preferencesArguments("read", false));
}

void Backend::startQuitWidgetOff() {
    if (m_quitDone || m_quitJob)
        return;
    auto *job = new QProcess(this);
    m_quitJob = job;
    const auto done = std::make_shared<bool>(false);
    auto complete = [this, job, done](bool) {
        if (*done)
            return;
        *done = true;
        if (m_quitJob == job)
            m_quitJob = nullptr;
        job->deleteLater();
        finishQuit();
    };
    connect(job, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(status == QProcess::NormalExit && code == 0);
    });
    connect(job, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    QTimer::singleShot(1500, job, [this, job] {
        if (!m_quitDone && job->state() != QProcess::NotRunning)
            job->kill();
    });
    job->start("/usr/bin/bash", preferencesArguments("widget", false));
}

void Backend::finishQuit() {
    if (m_quitDone)
        return;
    m_quitDone = true;
    if (m_quitJob) {
        auto *job = m_quitJob;
        m_quitJob = nullptr;
        job->disconnect(this);
        if (job->state() != QProcess::NotRunning)
            job->kill();
        job->deleteLater();
    }
    QCoreApplication::quit();
}

void Backend::copyLast() {
    if (!m_lastText.isEmpty())
        copyToClipboard(m_lastText);
}

void Backend::transcribeFile(const QString &path) {
    m_lastErrorDetails.clear();
    m_audioDurationMs = 0;
    if (m_state == State::Recording || m_state == State::Transcribing)
        return;
    if (!QFileInfo::exists(path)) {
        setError("Файл не найден: " + path);
        return;
    }
    if (!m_modelReady) {
        setError("Модель " + m_engine.label() + " не найдена:\n" + m_modelPath);
        return;
    }

    clearError();
    m_preview = false;
    m_runtime = runtimeDirectory();
    m_wavPath = m_runtime + "/test.wav";
    m_outPath = m_runtime + "/result.txt";
    QFile::remove(m_wavPath);
    if (!QFile::copy(path, m_wavPath)) {
        setError("Не удалось прочитать WAV: " + path);
        return;
    }
    setState(State::Transcribing, "Распознавание…");
    transcribe(m_wavPath);
}

QJsonObject Backend::handleCommand(const QString &command) {
    const QString name = command.trimmed();
    if (name.startsWith("transcribe "))
        transcribeFile(name.mid(11).trimmed());
    else if (name == "start")
        start();
    else if (name == "stop")
        stop();
    else if (name == "toggle")
        toggle();
    else if (name == "show")
        showSettings();
    else if (name == "hide")
        hideSettings();
    else if (name == "copy")
        copyLast();
    else if (name == "clear-error")
        clearError();
    else if (name == "reset")
        resetEngine();
    else if (name == "refresh")
        refreshDevices();
    else if (name == "quit")
        quit();

    return QJsonObject{{"state", state()},
                       {"status", statusText()},
                       {"text", lastText()},
                       {"error", errorText()},
                       {"backend", m_asrBackend},
                       {"computeMode", m_computeMode},
                       {"device", m_asrDevice},
                       {"compute", m_computeSummary},
                       {"engine", m_engine.id},
                       {"engineLabel", m_engine.label()},
                       {"engineVersion", m_engine.runtimeVersion},
                       {"devices", m_deviceInfo}};
}
