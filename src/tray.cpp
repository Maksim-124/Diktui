#include "tray.h"

#include "backend.h"
#include "theme.h"

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

Tray::Tray(Backend *backend, Theme *theme, QObject *parent)
    : QObject(parent),
      m_backend(backend),
      m_theme(theme),
      m_icon(new QSystemTrayIcon(QIcon(":/icons/diktui.svg"), this)),
      m_menu(new QMenu),
      m_status(new QAction(m_menu)),
      m_toggle(new QAction(m_menu)),
      m_settings(new QAction("Настройки", m_menu)) {
    m_status->setEnabled(false);
    m_icon->setContextMenu(m_menu);
    m_menu->addAction(m_status);
    m_menu->addSeparator();
    m_menu->addAction(m_toggle);
    m_menu->addSeparator();
    m_menu->addAction(m_settings);
    m_menu->addSeparator();
    QAction *quit = m_menu->addAction("Выход");

    connect(m_toggle, &QAction::triggered, m_backend, &Backend::toggle);
    connect(m_settings, &QAction::triggered, m_backend, &Backend::showSettings);
    connect(quit, &QAction::triggered, qApp, &QApplication::quit);
    connect(m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            m_backend->showSettings();
    });
    connect(m_backend, &Backend::stateChanged, this, &Tray::update);
    connect(m_backend, &Backend::errorTextChanged, this, &Tray::update);
    connect(m_theme, &Theme::changed, this, &Tray::applyStyle);
    applyStyle();
    update();
}

Tray::~Tray() {
    m_icon->hide();
    delete m_menu;
}

void Tray::show() {
    m_icon->show();
}

void Tray::applyStyle() {
    m_menu->setStyleSheet(QString(R"(
        QMenu {
            background-color: #17171a;
            color: #e5e7eb;
            border: 1px solid #2a2a30;
            padding: 6px;
        }
        QMenu::item {
            padding: 8px 30px 8px 14px;
            border-radius: 6px;
        }
        QMenu::item:selected {
            background-color: %1;
            color: %2;
        }
        QMenu::item:disabled {
            color: #9ca3af;
        }
        QMenu::separator {
            height: 1px;
            background: #2a2a30;
            margin: 5px 10px;
        }
    )").arg(m_theme->accent(), m_theme->accentForeground()));
}

void Tray::update() {
    const QString state = m_backend->state();
    const bool recording = state == "recording";
    m_icon->setIcon(QIcon(recording ? ":/icons/diktui-recording.svg" : ":/icons/diktui.svg"));
    m_icon->setToolTip("Диктуй — " + m_backend->statusText());
    m_status->setText("Диктуй — " + m_backend->statusText());
    m_toggle->setText(recording ? "Остановить запись" : "Начать запись");
}
