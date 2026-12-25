#include "shortcuts.h"
#include "backend.h"
#include "theme.h"
#include "tray.h"

#include <QApplication>
#include <QIcon>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QThread>
#include <QUrl>

#include <cstdio>

#include <unistd.h>

namespace {
QString serverName() {
    return QCoreApplication::applicationName() + "-" + QString::number(getuid());
}

bool sendCommand(const QString &command, QJsonObject *reply = nullptr) {
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(300))
        return false;

    socket.write(command.toUtf8() + "\n");
    socket.flush();

    QByteArray data;
    while (!data.contains('\n') && socket.waitForReadyRead(5000))
        data += socket.readAll();

    if (reply)
        *reply = QJsonDocument::fromJson(data).object();
    socket.disconnectFromServer();
    return true;
}

bool ensureServer() {
    if (sendCommand("status"))
        return true;

    QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--background"});
    for (int attempt = 0; attempt < 20; ++attempt) {
        QThread::msleep(150);
        if (sendCommand("status"))
            return true;
    }
    return false;
}

void printUsage() {
    std::printf("Диктуй — локальная диктовка\n"
                "Использование: diktui [start|stop|toggle|show|hide|status|copy|clear-error|reset|refresh|quit]\n"
                "Без аргументов открывает настройки.\n");
}
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    const bool testing = QFileInfo(app.applicationFilePath()).fileName() == "diktui-testing";
    app.setApplicationName(testing ? "diktui-testing" : "diktui");
    app.setApplicationVersion("0.2.9");
    app.setApplicationDisplayName(testing ? "Диктуй · Бета" : "Диктуй");
    app.setDesktopFileName(app.applicationName());
    app.setWindowIcon(QIcon(":/icons/diktui.svg"));
    app.setQuitOnLastWindowClosed(false);

    const QStringList arguments = app.arguments();
    const QString action = arguments.size() > 1 ? arguments.at(1) : QString();
    QString command = action;
    if (action == "transcribe" && arguments.size() > 2)
        command += " " + arguments.mid(2).join(' ');

    if (action == "--help" || action == "-h") {
        printUsage();
        return 0;
    }

    if (action == "--diktui-session" && arguments.size() == 3)
        return sendCommand(arguments.last()) ? 0 : 1;

    if (!action.isEmpty() && action != "--background") {
        if (action != "start" && action != "stop" && action != "toggle" && action != "show"
            && action != "hide" && action != "status" && action != "copy"
            && action != "clear-error" && action != "reset" && action != "refresh"
            && action != "quit" && action != "transcribe") {
            printUsage();
            return 1;
        }
        const bool passive = action == "status" || action == "quit";
        if (!passive && !ensureServer()) {
            qCritical("Диктуй не запущен и не удалось его запустить.");
            return 1;
        }
        QJsonObject reply;
        if (!sendCommand(command, &reply)) {
            if (action == "quit")
                return 0;
            if (action == "status") {
                reply = QJsonObject{{"state", "stopped"},
                                    {"status", "Не запущен"},
                                    {"text", ""},
                                    {"error", ""},
                                    {"backend", ""},
                                    {"computeMode", ""},
                                    {"device", -1},
                                    {"compute", ""},
                                    {"engine", ""},
                                    {"engineLabel", ""},
                                    {"engineVersion", ""},
                                    {"devices", ""}};
                const QByteArray json = QJsonDocument(reply).toJson(QJsonDocument::Compact);
                std::printf("%s\n", json.constData());
                return 0;
            }
            qCritical("Не удалось связаться с Диктуем.");
            return 1;
        }
        if (action == "status") {
            const QByteArray json = QJsonDocument(reply).toJson(QJsonDocument::Compact);
            std::printf("%s\n", json.constData());
        }
        return 0;
    }

    if (sendCommand(action == "--background" ? "status" : "show"))
        return 0;

    QLocalServer server;
    QLocalServer::removeServer(serverName());
    if (!server.listen(serverName())) {
        qWarning("Не удалось открыть локальный сокет: %s", qPrintable(server.errorString()));
        return 1;
    }

    QQuickStyle::setStyle("Material");

    Theme theme;
    Backend backend(theme);
    Shortcuts shortcuts;
    QObject::connect(&shortcuts, &Shortcuts::reloaded, &backend, &Backend::stop);

    QObject::connect(&server, &QLocalServer::newConnection, &backend, [&] {
        while (QLocalSocket *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
            auto handle = [&backend, socket] {
                const QString text = QString::fromUtf8(socket->readAll()).trimmed();
                if (text.isEmpty())
                    return;
                const QJsonObject reply = backend.handleCommand(text);
                socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
                socket->flush();
                socket->disconnectFromServer();
            };
            QObject::connect(socket, &QLocalSocket::readyRead, socket, handle);
            // The command can already be buffered before readyRead is wired up.
            if (socket->bytesAvailable() > 0)
                handle();
        }
    });

    Tray tray(&backend, &theme);
    tray.show();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("shortcuts", &shortcuts);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (!arguments.contains("--background"))
        backend.showSettings();
    return app.exec();
}
