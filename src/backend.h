#pragma once

#include "engine.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QPoint>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

class Theme;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QPoint indicatorPosition READ indicatorPosition NOTIFY indicatorPositionChanged)
    Q_PROPERTY(QVariantList microphones READ microphones NOTIFY microphonesChanged)
    Q_PROPERTY(bool microphonesRefreshing READ microphonesRefreshing NOTIFY microphonesRefreshingChanged)
    Q_PROPERTY(QString microphoneError READ microphoneError NOTIFY microphonesChanged)
    Q_PROPERTY(QString inputDevice READ inputDevice NOTIFY inputDeviceChanged)
    Q_PROPERTY(QStringList preferences READ preferences NOTIFY preferencesChanged)
    Q_PROPERTY(QString pending READ pending NOTIFY preferencesChanged)
    Q_PROPERTY(QString setupError READ setupError NOTIFY preferencesChanged)
    Q_PROPERTY(bool firstRun READ firstRun CONSTANT)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString lastText READ lastText NOTIFY lastTextChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(bool modelReady READ modelReady NOTIFY modelReadyChanged)
    Q_PROPERTY(QString modelPath READ modelPath NOTIFY engineChanged)
    Q_PROPERTY(QString engineId READ engineId NOTIFY engineChanged)
    Q_PROPERTY(QString engineLabel READ engineLabel NOTIFY engineChanged)
    Q_PROPERTY(QString modelLabel READ modelLabel NOTIFY engineChanged)
    Q_PROPERTY(QString engineVersion READ engineVersion NOTIFY engineChanged)
    Q_PROPERTY(QString engineRuntime READ engineRuntime NOTIFY engineChanged)
    Q_PROPERTY(QString modelSizeLabel READ modelSizeLabel NOTIFY engineChanged)
    Q_PROPERTY(QString engineLanguageLabel READ engineLanguageLabel NOTIFY engineChanged)
    Q_PROPERTY(bool settingsVisible READ settingsVisible NOTIFY settingsVisibleChanged)
    Q_PROPERTY(int downloadProgress READ downloadProgress NOTIFY downloadChanged)
    Q_PROPERTY(QString downloadError READ downloadError NOTIFY downloadChanged)
    Q_PROPERTY(QString computeMode READ computeMode NOTIFY computeModeChanged)
    Q_PROPERTY(QString computeSummary READ computeSummary NOTIFY computeSummaryChanged)
    Q_PROPERTY(QString deviceInfo READ deviceInfo NOTIFY computeSummaryChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorTextChanged)
    Q_PROPERTY(QStringList gpuSpeeds READ gpuSpeeds NOTIFY speedHistoryChanged)
    Q_PROPERTY(QStringList cpuSpeeds READ cpuSpeeds NOTIFY speedHistoryChanged)

public:
    explicit Backend(Theme &theme, QObject *parent = nullptr);
    ~Backend() override;

    QPoint indicatorPosition() const { return m_indicatorPosition; }
    Q_INVOKABLE bool moveIndicator(int x, int y);
    Q_INVOKABLE void previewIndicator();
    Q_INVOKABLE bool setInputDevice(const QString &name);
    Q_INVOKABLE void refreshMicrophones();
    QStringList preferences() const { return m_preferences; }
    QString pending() const { return m_pending; }
    QString setupError() const { return m_setupError; }
    bool firstRun() const { return m_firstRun; }
    Q_INVOKABLE void configure(const QString &action, bool enabled);
    QString state() const;
    QString statusText() const;
    QString lastText() const { return m_lastText; }
    QString errorText() const { return m_errorText; }
    bool modelReady() const;
    QString modelPath() const { return m_modelPath; }
    QString engineId() const { return m_engine.id; }
    QString engineLabel() const { return m_engine.label(); }
    QString modelLabel() const { return m_engine.modelLabel(); }
    QString engineVersion() const { return m_engine.runtimeVersion; }
    QString engineRuntime() const { return m_engine.runtimeName; }
    QString modelSizeLabel() const { return m_engine.modelSizeLabel; }
    QString engineLanguageLabel() const { return m_engine.languageLabel; }
    bool settingsVisible() const { return m_settingsVisible; }
    int downloadProgress() const { return m_progress; }
    QString downloadError() const { return m_downloadError; }
    Q_INVOKABLE void downloadModel();
    Q_INVOKABLE void preview();
    QString computeMode() const { return m_computeMode; }
    QString computeSummary() const { return m_computeSummary; }
    QString deviceInfo() const { return m_deviceInfo; }
    QString errorDetails() const { return m_lastErrorDetails; }
    QStringList gpuSpeeds() const;
    QStringList cpuSpeeds() const;
    QVariantList microphones() const { return m_microphones; }
    bool microphonesRefreshing() const { return m_microphonesRefreshing; }
    QString microphoneError() const { return m_microphoneError; }
    QString inputDevice() const { return m_inputDevice; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void showSettings();
    Q_INVOKABLE void hideSettings();
    Q_INVOKABLE void quit();
    Q_INVOKABLE void copyLast();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void resetEngine();
    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE bool setComputeMode(const QString &mode);
    Q_INVOKABLE void transcribeFile(const QString &path);

    QJsonObject handleCommand(const QString &command);

signals:
    void indicatorPositionChanged();
    void microphonesChanged();
    void microphonesRefreshingChanged();
    void inputDeviceChanged();
    void preferencesChanged();
    void stateChanged();
    void lastTextChanged();
    void errorTextChanged();
    void modelReadyChanged();
    void engineChanged();
    void computeModeChanged();
    void downloadChanged();
    void settingsVisibleChanged();
    void computeSummaryChanged();
    void speedHistoryChanged();

private:
    enum class State { Idle, Recording, Transcribing, Error };

    void setState(State state, const QString &detail = {});
    void setError(const QString &message);
    void beginRecording();
    void finishRecording();
    void transcribe(const QString &wavPath, bool allowCpuFallback = true);
    bool shouldFallbackToCpu(const QString &details) const;
    void applyDevices(const QString &output);
    void applyMicrophones(const QString &output);
    void pasteText(const QString &text);
    bool copyToClipboard(const QString &text);
    void startGlow(bool demo = false);
    void stopGlow();
    QString glowBinary() const;
    QString transcribeBinary() const;
    QString runtimeDirectory() const;
    QString pasteChord() const;
    void cleanupFiles();
    bool writeWav(const QString &pcmPath, const QString &wavPath, qint64 dataBytes) const;
    bool writeConfigValue(const QString &key, const QJsonValue &value);
    QStringList preferencesArguments(const QString &action, bool enabled) const;
    bool runPreferencesSync(const QString &action, bool enabled, QString *output = nullptr) const;
    void restoreWidgetOnce();
    void startQuitRead();
    void startQuitWidgetOff();
    void finishQuit();
    void recordSpeed(const QString &mode, double speed);
    QStringList formatSpeeds(const QList<double> &speeds) const;

    bool m_firstRun = true;
    QStringList m_preferences;
    QString m_pending, m_setupError;
    Theme &m_theme;
    State m_state = State::Idle;
    QString m_detail;
    QString m_lastText;
    QString m_errorText;
    QString m_lastErrorDetails;
    QString m_computeSummary = "Проверяю…";
    QString m_computeMode = "gpu";
    QString m_deviceInfo;
    QString m_modelPath;
    QString m_configPath;
    QList<double> m_gpuSpeeds;
    QList<double> m_cpuSpeeds;
    QElapsedTimer m_transcribeClock;
    qint64 m_audioDurationMs = 0;
    AsrEngineProfile m_engine = EngineCatalog::gigaamV4();
    QPoint m_indicatorPosition{500, 1000};
    QVariantList m_microphones;
    QString m_microphoneError;
    QString m_runtime;
    QString m_language = "ru";
    QString m_asrBackend = "vulkan";
    int m_asrDevice = 1;
    QString m_inputDevice;
    QString m_pasteMode = "auto";
    bool m_preview = false;
    int m_progress = -1;
    QString m_downloadError;
    bool m_autoPaste = true;
    bool m_modelReady = false;
    bool m_settingsVisible = false;
    bool m_devicesRefreshing = false;
    bool m_microphonesRefreshing = false;
    bool m_widgetPaused = false;
    bool m_quitting = false;
    int m_widgetRestoreAttempts = 0;
    QProcess *m_widgetRestore = nullptr;
    QProcess *m_configureJob = nullptr;
    QProcess *m_quitJob = nullptr;
    bool m_quitDone = false;

    QProcess *m_recorder = nullptr;
    QProcess *m_transcriber = nullptr;
    QProcess *m_glow = nullptr;
    QTimer m_limit;
    QString m_pcmPath;
    QString m_wavPath;
    QString m_outPath;
};
