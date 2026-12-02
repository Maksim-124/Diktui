#pragma once

#include <QObject>

class Backend;
class Theme;
class QAction;
class QMenu;
class QSystemTrayIcon;

class Tray : public QObject {
    Q_OBJECT

public:
    explicit Tray(Backend *backend, Theme *theme, QObject *parent = nullptr);
    ~Tray() override;

    void show();

private:
    void update();
    void applyStyle();

    Backend *m_backend;
    Theme *m_theme;
    QSystemTrayIcon *m_icon;
    QMenu *m_menu;
    QAction *m_status;
    QAction *m_toggle;
    QAction *m_settings;
};
