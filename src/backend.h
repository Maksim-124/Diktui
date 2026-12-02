#pragma once

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QTimer>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString lastText READ lastText NOTIFY lastTextChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(bool modelReady READ modelReady NOTIFY modelReadyChanged)
    Q_PROPERTY(QString modelPath READ modelPath CONSTANT)
    Q_PROPERTY(bool settingsVisible READ settingsVisible NOTIFY settingsVisibleChanged)
    Q_PROPERTY(QString shortcutText READ shortcutText CONSTANT)

public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;

    QString state() const;
    QString statusText() const;
    QString lastText() const { return m_lastText; }
    QString errorText() const { return m_errorText; }
    bool modelReady() const;
    QString modelPath() const { return m_modelPath; }
    bool settingsVisible() const { return m_settingsVisible; }
    QString shortcutText() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void showSettings();
    Q_INVOKABLE void hideSettings();
    Q_INVOKABLE void copyLast();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void transcribeFile(const QString &path);

    QJsonObject handleCommand(const QString &command);

signals:
    void stateChanged();
    void lastTextChanged();
    void errorTextChanged();
    void modelReadyChanged();
    void settingsVisibleChanged();

private:
    enum class State { Idle, Recording, Transcribing, Error };

    void setState(State state, const QString &detail = {});
    void setError(const QString &message);
    void beginRecording();
    void finishRecording();
    void transcribe(const QString &wavPath);
    void pasteText(const QString &text);
    bool copyToClipboard(const QString &text);
    void startGlow();
    void stopGlow();
    QString glowBinary() const;
    QString transcribeBinary() const;
    QString runtimeDirectory() const;
    QString pasteChord() const;
    void cleanupFiles();
    bool writeWav(const QString &pcmPath, const QString &wavPath, qint64 dataBytes) const;

    State m_state = State::Idle;
    QString m_detail;
    QString m_lastText;
    QString m_errorText;
    QString m_modelPath;
    QString m_configPath;
    QString m_runtime;
    QString m_language = "ru";
    QString m_asrBackend = "vulkan";
    int m_asrDevice = 1;
    QString m_inputDevice;
    QString m_pasteMode = "auto";
    bool m_autoPaste = true;
    bool m_modelReady = false;
    bool m_settingsVisible = false;

    QProcess *m_recorder = nullptr;
    QProcess *m_transcriber = nullptr;
    QProcess *m_glow = nullptr;
    QTimer m_limit;
    QString m_pcmPath;
    QString m_wavPath;
    QString m_outPath;
};
