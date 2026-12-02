#include "backend.h"

#include "theme.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>

#include <cmath>
#include <cstdio>

#include <unistd.h>

namespace {
constexpr int kSampleRate = 16000;
constexpr int kChannels = 1;
constexpr int kBytesPerSample = 2;
constexpr qint64 kMinimumBytes = kSampleRate * kBytesPerSample / 5; // 0.2 s
}

Backend::Backend(QObject *parent)
    : QObject(parent) {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_modelPath = dataDir + "/models/gigaam-v4-e2e-rnnt-Q8_0.gguf";
    m_configPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/config.json";

    QFile config(m_configPath);
    if (config.open(QIODevice::ReadOnly)) {
        const auto object = QJsonDocument::fromJson(config.readAll()).object();
        m_modelPath = object.value("modelPath").toString(m_modelPath);
        m_language = object.value("language").toString(m_language);
        m_asrBackend = object.value("asrBackend").toString(m_asrBackend);
        m_asrDevice = object.value("asrDevice").toInt(m_asrDevice);
        m_inputDevice = object.value("inputDevice").toString();
        m_pasteMode = object.value("pasteMode").toString(m_pasteMode);
        m_autoPaste = object.value("autoPaste").toBool(m_autoPaste);
    }

    m_modelReady = QFileInfo(m_modelPath).size() > 50 * 1024 * 1024;
    m_limit.setSingleShot(true);
    connect(&m_limit, &QTimer::timeout, this, &Backend::stop);
}

Backend::~Backend() {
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

QString Backend::shortcutText() const {
    return "Mouse 5 (кнопка 9) · удержание";
}

void Backend::setState(State state, const QString &detail) {
    m_state = state;
    m_detail = detail;
    emit stateChanged();
}

void Backend::setError(const QString &message) {
    stopGlow();
    m_errorText = message;
    m_detail = message;
    m_state = State::Error;
    emit errorTextChanged();
    emit stateChanged();
}

void Backend::clearError() {
    if (m_state != State::Error)
        return;
    m_errorText.clear();
    emit errorTextChanged();
    setState(State::Idle, "Готов");
}

void Backend::start() {
    if (m_state == State::Recording) {
        stop();
        return;
    }
    if (m_state == State::Transcribing)
        return;
    if (!m_modelReady) {
        setError("Модель GigaAM v4 не найдена:\n" + m_modelPath);
        return;
    }
    clearError();
    hideSettings();
    beginRecording();
}

void Backend::stop() {
    if (m_state != State::Recording)
        return;
    stopGlow();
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
    stopGlow();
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
        QFile::remove("/tmp/opencode/diktui-last.wav");
        QFile::copy(m_wavPath, "/tmp/opencode/diktui-last.wav");
    }

    setState(State::Transcribing, "Распознавание…");
    transcribe(m_wavPath);
}

void Backend::transcribe(const QString &wavPath) {
    const QString binary = transcribeBinary();
    if (binary.isEmpty()) {
        setError("Не найден движок распознавания (diktui-transcribe).");
        return;
    }

    QFile::remove(m_outPath);
    QStringList arguments{"-m", m_modelPath, "-l", m_language, "-q", "--timestamps", "none",
                          "-o", m_outPath};
    if (!m_asrBackend.isEmpty() && m_asrBackend != "auto")
        arguments << "--backend" << m_asrBackend;
    if (m_asrDevice >= 0)
        arguments << "--device" << QString::number(m_asrDevice);
    arguments << wavPath;

    m_transcriber = new QProcess(this);
    m_transcriber->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_transcriber, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus status) {
                auto *process = m_transcriber;
                m_transcriber = nullptr;
                const QByteArray errors = process ? process->readAllStandardError() : QByteArray();
                if (process)
                    process->deleteLater();

                QString text;
                QFile result(m_outPath);
                if (result.open(QIODevice::ReadOnly))
                    text = QString::fromUtf8(result.readAll()).trimmed();

                cleanupFiles();

                if (status != QProcess::NormalExit || exitCode != 0 || text.isEmpty()) {
                    QString detail = QString::fromUtf8(errors).trimmed();
                    const int lastLine = detail.lastIndexOf('\n');
                    if (lastLine >= 0)
                        detail = detail.mid(lastLine + 1).trimmed();
                    if (detail.isEmpty())
                        detail = text.isEmpty() ? "Ничего не распознано." : "Ошибка распознавания.";
                    setError(detail);
                    return;
                }

                m_lastText = text;
                emit lastTextChanged();
                if (m_autoPaste)
                    pasteText(text);
                else
                    setState(State::Idle, "Текст в буфере");
            });

    connect(m_transcriber, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            setError("Не удалось запустить распознавание: " + m_transcriber->errorString());
    });

    m_transcriber->start(binary, arguments);
    if (!m_transcriber->waitForStarted(2000)) {
        const QString error = m_transcriber->errorString();
        m_transcriber->deleteLater();
        m_transcriber = nullptr;
        setError("Не удалось запустить распознавание: " + error);
    }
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

    const QString installed = QStandardPaths::findExecutable("diktui-transcribe");
    if (!installed.isEmpty())
        return installed;

    const QString development = QDir(QCoreApplication::applicationDirPath()).filePath("asr/bin/transcribe-cli");
    if (QFileInfo::exists(development))
        return development;

    return QStandardPaths::findExecutable("transcribe-cli");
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

void Backend::startGlow() {
    stopGlow();
    const QString binary = glowBinary();
    if (binary.isEmpty())
        return;

    QProcess active;
    active.start("hyprctl", {"activewindow", "-j"});
    if (!active.waitForFinished(700))
        return;
    const QJsonObject window = QJsonDocument::fromJson(active.readAllStandardOutput()).object();
    if (window.value("class").toString() == "diktui")
        return;

    const QJsonArray at = window.value("at").toArray();
    const QJsonArray size = window.value("size").toArray();
    if (at.size() < 2 || size.size() < 2)
        return;
    const int width = size.at(0).toInt();
    const int height = size.at(1).toInt();
    if (width <= 0 || height <= 0)
        return;

    const QString color = Theme::readAccent(
        QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml");

    m_glow = new QProcess(this);
    m_glow->setProgram(binary);
    m_glow->setArguments({"--x", QString::number(at.at(0).toInt()),
                          "--y", QString::number(at.at(1).toInt()),
                          "--w", QString::number(width),
                          "--h", QString::number(height),
                          "--color", color,
                          "--radius", "12",
                          "--parent", QString::number(QCoreApplication::applicationPid())});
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
        directory = QDir::tempPath() + "/diktui-" + QString::number(getuid());
    else
        directory += "/diktui";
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

void Backend::showSettings() {
    if (m_settingsVisible)
        return;
    m_settingsVisible = true;
    emit settingsVisibleChanged();
}

void Backend::hideSettings() {
    if (!m_settingsVisible)
        return;
    m_settingsVisible = false;
    emit settingsVisibleChanged();
}

void Backend::copyLast() {
    if (!m_lastText.isEmpty())
        copyToClipboard(m_lastText);
}

void Backend::transcribeFile(const QString &path) {
    if (m_state == State::Recording || m_state == State::Transcribing)
        return;
    if (!QFileInfo::exists(path)) {
        setError("Файл не найден: " + path);
        return;
    }
    if (!m_modelReady) {
        setError("Модель GigaAM v4 не найдена:\n" + m_modelPath);
        return;
    }

    clearError();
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
    else if (name == "quit")
        QCoreApplication::quit();

    return QJsonObject{{"state", state()},
                       {"status", statusText()},
                       {"text", lastText()},
                       {"error", errorText()}};
}
