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
    app.setApplicationVersion("0.2.9");
    app.setApplicationDisplayName("Диктуй · Бета");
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
        assert(!backend.cpuSpeeds().isEmpty());
        for (const auto &speed : backend.cpuSpeeds()) assert(speed.endsWith("×"));
        shot("preview");
    } else {
        shot("welcome");
    }

    auto click = [&](const QString &label) {
        QList<QQuickItem *> pending{window->contentItem()};
        while (!pending.isEmpty()) {
            auto *item = pending.takeFirst();
            pending.append(item->childItems());
            if (item->isVisible() && item->property("text") == label && item->inherits("QQuickButton")) {
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                    item->mapToScene(item->boundingRect().center()).toPoint());
                QTest::qWait(300);
                return;
            }
        }
        qFatal("Button missing: %s", qPrintable(label));
    };
    auto hasText = [&](const QString &value) {
        QList<QQuickItem *> pending{window->contentItem()};
        while (!pending.isEmpty()) {
            auto *item = pending.takeFirst();
            pending.append(item->childItems());
            if (item->property("text") == value)
                return true;
        }
        return false;
    };
    auto hasVisibleText = [&](const QString &value) {
        QList<QQuickItem *> pending{window->contentItem()};
        while (!pending.isEmpty()) {
            auto *item = pending.takeFirst();
            pending.append(item->childItems());
            if (item->isVisible() && item->property("text") == value)
                return true;
        }
        return false;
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
    assert(!backend.microphonesRefreshing());
    for (int i = 0; i < 100 && backend.microphones().size() < 3; ++i) QTest::qWait(50);
    assert(backend.microphones().size() == 3);
    assert(!backend.microphonesRefreshing());
    auto *refreshButton = window->findChild<QQuickItem *>("refreshButton");
    auto *refreshGlyph = window->findChild<QQuickItem *>("refreshGlyph");
    assert(refreshButton && refreshGlyph);
    assert(refreshButton->width() == 38 && refreshButton->height() == 38);
    assert(refreshGlyph->width() == 18 && refreshGlyph->height() == 18);
    assert(refreshGlyph->transformOrigin() == QQuickItem::Center);
    const auto glyphCenter = refreshGlyph->mapToScene(refreshGlyph->boundingRect().center());
    const auto buttonCenter = refreshButton->mapToScene(refreshButton->boundingRect().center());
    assert((glyphCenter - buttonCenter).manhattanLength() < 0.5);
    assert(backend.microphoneError().isEmpty());
    assert(backend.inputDevice().isEmpty());
    assert(hasVisibleText("Версия 0.2.9") && hasVisibleText("БЕТА"));
    assert(hasVisibleText("Выход"));
    assert(backend.engineLabel() == "GigaAM v4" && backend.engineVersion() == "0.6.0");
    assert(backend.modelLabel() == "GigaAM v4 E2E-RNN-T");
    assert(!hasText("Движок 0.6.0"));
    assert(backend.computeMode() == "gpu");
    shot("microphone");
    click("Встроенный микрофон");
    assert(backend.inputDevice() == "alsa_input.internal");
    click("Bluetooth-микрофон");
    assert(backend.inputDevice() == "bluez_input.headset");
    shot("microphone-selected");
    window->setProperty("page", "about");
    QTest::qWait(200);
    assert(hasVisibleText("Речь распознаётся локально. После загрузки модели интернет для диктовки не нужен."));
    assert(hasVisibleText("Модель: GigaAM v4 E2E-RNN-T"));
    assert(hasVisibleText("Рантайм: transcribe.cpp 0.6.0"));
    assert(hasVisibleText("Bluetooth-микрофон · 16 кГц · моно"));
    shot("about");
    window->setProperty("page", "setup");
    QTest::qWait(200);
    assert(hasVisibleText("Автозапуск"));
    assert(!hasVisibleText("Клавиши диктовки"));
    assert(!hasVisibleText("GigaAM v4"));
    window->setProperty("page", "model");
    QTest::qWait(200);
    for (int i = 0; i < 100 && backend.computeSummary() == "Проверяю…"; ++i) QTest::qWait(50);
    click("Видеокарта (GPU)");
    for (int i = 0; i < 100 && backend.computeSummary() == "Проверяю…"; ++i) QTest::qWait(50);
    assert(backend.computeMode() == "gpu");
    if (!qEnvironmentVariableIsSet("TEST_MODEL"))
        assert(backend.computeSummary().startsWith("Vulkan"));
    else
        assert(backend.computeSummary().startsWith("CPU"));
    click("Процессор (CPU)");
    for (int i = 0; i < 100 && !backend.computeSummary().startsWith("CPU"); ++i) QTest::qWait(50);
    assert(backend.computeMode() == "cpu" && backend.computeSummary().startsWith("CPU"));
    shot("compute");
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
    assert(next.inputDevice() == "bluez_input.headset");
    assert(next.computeMode() == "cpu");
    if (qEnvironmentVariableIsSet("TEST_MODEL")) assert(!next.cpuSpeeds().isEmpty());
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
