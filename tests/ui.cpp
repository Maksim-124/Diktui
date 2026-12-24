#include "backend.h"
#include "shortcuts.h"
#include "theme.h"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QQuickItem>
#include <QTest>
#include <QTemporaryDir>
#include <cassert>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (!qEnvironmentVariableIsSet("DIKTUI_ISOLATED_TEST")) return 1;
    app.setApplicationName("diktui-testing");
    QQuickStyle::setStyle("Material");
    app.setApplicationDisplayName("Диктуй");
    QTemporaryDir directory;
    assert(directory.isValid());
    const auto palette = directory.filePath("theme/colors.toml");
    assert(QDir().mkpath(directory.filePath("theme")));
    assert(QFile::copy("/usr/share/omarchy/themes/hackerman/colors.toml", palette));
    Theme theme(directory.path(), nullptr, "hyprctl");
    Backend backend(theme);
    Shortcuts shortcuts;
    assert(shortcuts.capture(Qt::Key_F8, 0, 0) == "F8");
    assert(shortcuts.capture(Qt::Key_A, 0, 0).isEmpty());
    assert(shortcuts.capture(Qt::Key_F7, Qt::ShiftModifier, 0) == "SHIFT + F7");
    assert(shortcuts.capture(Qt::Key_A, Qt::ControlModifier, 0) == "CTRL + A");
    assert(shortcuts.capture(0, 0, Qt::ForwardButton) == "mouse:276");
    assert(!shortcuts.apply("F8", "F8").isEmpty());
    assert(!shortcuts.apply("F8'", "").isEmpty());
    assert(!shortcuts.apply("CTRL + F3", "").isEmpty());
    assert(!shortcuts.connected());
    assert(!shortcuts.apply("F8", "F9", "F8").isEmpty());
    assert(!shortcuts.apply("F8", "F9", "F9").isEmpty());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("shortcuts", &shortcuts);
    bool warnings = false;
    QObject::connect(&engine, &QQmlEngine::warnings, [&] { warnings = true; });
    engine.load(QUrl("qrc:/Main.qml"));
    assert(!engine.rootObjects().isEmpty());
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    backend.showSettings();
    auto shot = [&](const QString &name) {
        QTest::qWait(300);
        if (!qEnvironmentVariableIsEmpty("SCREENSHOTS"))
            assert(window->grabWindow().save(qEnvironmentVariable("SCREENSHOTS") + "/" + name + ".png"));
    };
    if (qEnvironmentVariableIsSet("TEST_MODEL")) {
        assert(backend.modelReady());
        backend.preview();
        QTest::qWait(400);
        assert(backend.settingsVisible() && backend.state() == "recording");
        backend.preview();
        for (int i = 0; i < 200 && backend.state() == "transcribing"; ++i) QTest::qWait(100);
        assert(backend.state() == "idle" && backend.lastText().contains("глаголы"));
        shot("preview");
    } else {
        shot("welcome");
    }

    auto click = [&](const QString &label) {
        for (auto item : window->findChildren<QQuickItem *>()) {
            if (item->isVisible() && item->property("text") == label && item->inherits("QQuickButton")) {
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                    item->mapToScene(item->boundingRect().center()).toPoint());
                QTest::qWait(300);
                return;
            }
        }
        qFatal("Button missing: %s", qPrintable(label));
    };
    auto waitSettings = [&] {
        for (int i = 0; i < 100 && !backend.pending().isEmpty(); ++i) QTest::qWait(50);
        if (!backend.setupError().isEmpty()) qFatal("%s", qPrintable(backend.setupError()));
        assert(backend.pending().isEmpty());
    };
    waitSettings();
    assert(window->property("page") == "setup");
    click("Автозапуск");
    waitSettings();
    click("Виджет на панели");
    waitSettings();
    click("Системная диктовка");
    waitSettings();
    for (auto option : {"startup", "widget", "system"}) assert(backend.preferences().contains(option));
    shot("setup");
    click("Выбрать");
    shot("system-keys");
    shot("keys");
    click("Назначить");
    shot("capture");
    QTest::keyClick(window, Qt::Key_F8);
    QTest::qWait(300);
    click("Назначить");
    QTest::keyClick(window, Qt::Key_F9, Qt::ControlModifier);
    QTest::qWait(300);
    click("Применить");
    assert(shortcuts.connected());
    assert(shortcuts.hold() == "F8" && shortcuts.toggle() == "CTRL + F9");
    assert(window->property("page") == "setup");
    click("Системная диктовка");
    waitSettings();
    click("Виджет на панели");
    waitSettings();
    click("Автозапуск");
    waitSettings();
    assert(backend.preferences().isEmpty());
    click("Готово");
    waitSettings();
    assert(window->property("page") == "general");
    window->setProperty("page", "indicator");
    QTest::qWait(300);
    assert(backend.indicatorPosition() == QPoint(500, 1000));
    auto map = window->findChild<QQuickItem *>("screenMap");
    assert(map && map->isVisible());
    auto corner = map->mapToScene(QPointF(5, 5)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, corner);
    assert(backend.indicatorPosition() == QPoint(0, 0));
    click("Показать на экране");
    assert(backend.state() == "idle");
    click("Вернуть вниз");
    assert(backend.indicatorPosition() == QPoint(500, 1000));
    auto target = map->mapToScene(QPointF(map->width() * .75, map->height() * .3)).toPoint();
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, corner);
    QTest::mouseMove(window, target);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target);
    assert(backend.indicatorPosition().x() > 700 && backend.indicatorPosition().y() < 350);
    shot("indicator");
    Backend next(theme);
    assert(next.indicatorPosition() == backend.indicatorPosition());
    assert(!next.firstRun());
    window->setProperty("page", "keys");
    shot("configured");
    assert(!theme.light());
    assert(QFile::remove(palette));
    assert(QFile::copy("/usr/share/omarchy/themes/catppuccin-latte/colors.toml", palette));
    shot("light");
    assert(theme.light() && theme.radius() == 6);
    click("F8");
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::qWait(100);
    assert(backend.settingsVisible());
    click("F8");
    QTest::mouseClick(window, Qt::ForwardButton, Qt::NoModifier, QPoint(320, 130));
    QTest::qWait(100);
    click("Применить");
    assert(shortcuts.hold() == "mouse:276");
    window->resize(720,500);
    shot("small");
    window->resize(940,620);
    QTest::qWait(200);
    click("Добавить");
    QTest::keyClick(window, Qt::Key_F7);
    QTest::qWait(100);
    click("Применить");
    assert(shortcuts.alternate() == "F7" && shortcuts.hold() == "mouse:276");
    shot("dual");
    assert(shortcuts.apply("mouse:276", "F6", "Alt_R").isEmpty());
    assert(shortcuts.apply("mouse:276", "").isEmpty());
    assert(shortcuts.apply("", "").isEmpty());
    assert(!shortcuts.connected());
    QFile style(directory.filePath("theme/shell.toml"));
    assert(style.open(QIODevice::WriteOnly));
    style.write("[font]\nbase-size = 14\n");
    style.close();
    QTest::qWait(300);
    assert(theme.textSize() == 14);
    assert(!warnings);
}
