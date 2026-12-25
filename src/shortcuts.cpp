#include "shortcuts.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

namespace {
bool testing() {
    return QCoreApplication::applicationName() == "diktui-testing";
}

QString path() {
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/shortcuts.json";
}

QByteArray hyprctl(const QStringList &args) {
    QProcess process;
    process.start("hyprctl", args);
    if (!process.waitForFinished(1500) || process.exitStatus() != QProcess::NormalExit || process.exitCode())
        return {};
    return process.readAllStandardOutput().trimmed();
}

bool valid(const QString &chord) {
    static const QRegularExpression allowed(
        R"(\A(CTRL \+ )?(ALT \+ )?(SHIFT \+ )?(SUPER \+ )?(F([1-9]|1[0-9]|2[0-4])|mouse:27[4-6]|[A-Z0-9]|SPACE)\z)");
    const auto key = chord.section(" + ", -1);
    return chord.isEmpty() || chord == "Alt_R" || (allowed.match(chord).hasMatch()
        && (key.startsWith("mouse:") || (key.startsWith('F') && key.size() > 1)
            || chord.contains("CTRL + ") || chord.contains("ALT + ") || chord.contains("SUPER + ")));
}

QString check(const QString &hold, const QString &toggle, const QString &alternate) {
    if (!valid(hold) || !valid(toggle) || !valid(alternate) || toggle == "Alt_R")
        return "Выберите F1–F24, кнопку мыши или сочетание с Ctrl, Alt или Super.";
    if ((!hold.isEmpty() && hold == toggle) || (!alternate.isEmpty() && (alternate == hold || alternate == toggle)))
        return "Назначьте разные клавиши для каждого поля.";
    const auto binds = QJsonDocument::fromJson(hyprctl({"-j", "binds"}));
    if (!binds.isArray())
        return "Нет связи с Hyprland. Проверьте сеанс Omarchy и повторите попытку.";
    for (const QString &chord : {hold, toggle, alternate}) {
        if (chord.isEmpty()) continue;
        const QString key = chord.section(" + ", -1);
        const int mask = (chord.contains("SHIFT + ") ? 1 : 0) | (chord.contains("CTRL + ") ? 4 : 0)
            | (chord.contains("ALT + ") ? 8 : 0) | (chord.contains("SUPER + ") ? 64 : 0);
        for (const auto &entry : binds.array()) {
            const auto bind = entry.toObject();
            if (bind["description"].toString().startsWith(testing() ? "Diktui testing: " : "Diktui session: ")) continue;
            if (key == "Alt_R" && (bind["key"] == "Alt_R" || bind["key"] == "ISO_Level3_Shift"))
                return "Правый Alt занят в Hyprland. Для штатной клавиши включите системную диктовку в разделе Система.";
            if (bind["modmask"].toInt() == mask && !key.compare(bind["key"].toString(), Qt::CaseInsensitive))
                return chord + " уже используется в Hyprland. Выберите другое сочетание.";
        }
    }
    return {};
}

bool bindSession(const QString &hold, const QString &toggle, const QString &alternate) {
    QFile script(":/session.lua");
    if (!script.open(QIODevice::ReadOnly)) return false;
    QString exe = QCoreApplication::applicationFilePath();
    exe.replace("'", "'\\''");
    // A JSON-quoted string is also a valid Lua string for ordinary Unix paths.
    const auto quoted = QJsonDocument(QJsonArray{"'" + exe + "' --diktui-session"}).toJson(QJsonDocument::Compact);
    QString code = "local alternate = '" + alternate + "'\nlocal hold, toggle, command = '" + hold + "', '" + toggle + "', "
        + QString::fromUtf8(quoted.mid(1, quoted.size()-2)) + "\n" + QString::fromUtf8(script.readAll());
    if (testing())
        code.replace("diktui_session", "diktui_testing_session").replace("Diktui session: ", "Diktui testing: ");
    return hyprctl({"eval", code}) == "ok";
}
}

Shortcuts::Shortcuts(QObject *parent) : QObject(parent) {
    QFile file(path());
    if (file.open(QIODevice::ReadOnly)) {
        const auto values = QJsonDocument::fromJson(file.readAll()).object();
        m_hold = values["hold"].toString();
        m_alternate = values["alternate"].toString();
        m_toggle = values["toggle"].toString();
    }
    const auto signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (!signature.isEmpty()) {
        auto *socket = new QLocalSocket(this);
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            while (socket->canReadLine()) {
                if (socket->readLine().startsWith("configreloaded>>")) {
                    if (m_connected && (!m_hold.isEmpty() || !m_alternate.isEmpty())) emit reloaded();
                    QTimer::singleShot(150, this, &Shortcuts::restore);
                }
            }
        });
        socket->connectToServer(qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" + signature + "/.socket2.sock");
    }
    restore();
}

void Shortcuts::setCapturing(bool active) {
    if (m_capturing == active) return;
    m_capturing = active;
    if (active && m_connected)
        bindSession({}, {}, {});
    else if (!active)
        restore();
}

void Shortcuts::restore() {
    if (m_capturing || (m_hold.isEmpty() && m_toggle.isEmpty() && m_alternate.isEmpty())) return;
    m_error = check(m_hold, m_toggle, m_alternate);
    if (m_error.isEmpty() && !bindSession(m_hold, m_toggle, m_alternate))
        m_error = "Не удалось подключить сочетания. Проверьте версию Hyprland.";
    m_connected = m_error.isEmpty();
    emit changed();
}

Shortcuts::~Shortcuts() {
    if (m_connected) bindSession({}, {}, {});
}

QString Shortcuts::capture(int key, int modifiers, int button) const {
    QStringList parts;
    if (modifiers & Qt::ControlModifier) parts << "CTRL";
    if (modifiers & Qt::AltModifier) parts << "ALT";
    if (modifiers & Qt::ShiftModifier) parts << "SHIFT";
    if (modifiers & Qt::MetaModifier) parts << "SUPER";
    if (button == Qt::MiddleButton) parts << "mouse:274";
    else if (button == Qt::BackButton) parts << "mouse:275";
    else if (button == Qt::ForwardButton) parts << "mouse:276";
    else if (key >= Qt::Key_F1 && key <= Qt::Key_F24) parts << "F" + QString::number(key - Qt::Key_F1 + 1);
    else if (key == Qt::Key_Space) parts << "SPACE";
    else if ((key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9))
        parts << QString(QChar(key));
    else return {};
    const auto result = parts.join(" + ");
    return valid(result) ? result : QString();
}

QString Shortcuts::apply(const QString &hold, const QString &toggle, const QString &alternate) {
    const auto error = check(hold, toggle, alternate);
    if (!error.isEmpty()) return error;
    QSaveFile file(path());
    const auto data = QJsonDocument(QJsonObject{{"hold", hold}, {"alternate", alternate}, {"toggle", toggle}}).toJson();
    if (!QDir().mkpath(QFileInfo(path()).absolutePath()) || !file.open(QIODevice::WriteOnly)
        || file.write(data) != data.size())
        return "Не удалось записать настройки.";
    if (!bindSession(hold, toggle, alternate) || !file.commit()) {
        if (m_connected) bindSession(m_hold, m_toggle, m_alternate);
        else bindSession({}, {}, {});
        return "Не удалось применить сочетания. Проверьте версию Hyprland и права записи.";
    }
    m_hold = hold;
    m_alternate = alternate;
    m_toggle = toggle;
    m_connected = !hold.isEmpty() || !toggle.isEmpty() || !alternate.isEmpty();
    m_error.clear();
    emit changed();
    return {};
}
