#pragma once

#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>

// Everything the app needs to know about one speech recognition engine.
// Backend keeps all GigaAM-specific details in this profile so another engine
// can be plugged in by adding a profile and its command-line adapter.
struct AsrEngineProfile {
    QString id;
    QString name;
    QString modelVersion;
    QString modelDisplayName;
    QString runtimeName;
    QString runtimeVersion;
    QString modelFileName;
    QString modelUrl;
    QString modelSha256;
    qint64 modelBytes = 0;
    QString modelSizeLabel;
    QString languageLabel;
    QString binaryName;
    QString developmentBinary;

    QString label() const { return name + " " + modelVersion; }
    QString modelLabel() const { return modelDisplayName.isEmpty() ? label() : modelDisplayName; }

    QStringList listDevicesArguments() const { return {"--list-devices"}; }

    QStringList transcribeArguments(const QString &wavPath, const QString &modelPath,
                                    const QString &language, const QString &outputPath,
                                    const QString &backend, int device) const {
        QStringList arguments{"-m", modelPath, "-l", language, "-q", "--timestamps", "none",
                              "-o", outputPath};
        if (!backend.isEmpty() && backend != "auto")
            arguments << "--backend" << backend;
        if (device >= 0)
            arguments << "--device" << QString::number(device);
        arguments << wavPath;
        return arguments;
    }
};

namespace EngineCatalog {

inline AsrEngineProfile gigaamV4() {
    AsrEngineProfile profile;
    profile.id = "gigaam-v4";
    profile.name = "GigaAM";
    profile.modelVersion = "v4";
    profile.modelDisplayName = "GigaAM v4 E2E-RNN-T";
    profile.runtimeName = "transcribe.cpp";
    profile.runtimeVersion = "0.6.0";
    profile.modelFileName = "gigaam-v4-e2e-rnnt-Q8_0.gguf";
    profile.modelUrl = "https://huggingface.co/handy-computer/gigaam-v4-e2e-rnnt-gguf/resolve/main/gigaam-v4-e2e-rnnt-Q8_0.gguf";
    profile.modelSha256 = "debd6179b9948beba5c60c0944285e577f732610dd50dee1233884e4b46e3e29";
    profile.modelBytes = 255076352;
    profile.modelSizeLabel = "243 МиБ";
    profile.languageLabel = "Русский язык";
    profile.binaryName = "diktui-transcribe";
    profile.developmentBinary = "asr/bin/transcribe-cli";
    return profile;
}

inline QList<AsrEngineProfile> all() {
    return {gigaamV4()};
}

inline AsrEngineProfile byId(const QString &id) {
    for (const auto &engine : all())
        if (engine.id == id)
            return engine;
    return gigaamV4();
}

} // namespace EngineCatalog
