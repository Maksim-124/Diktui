#pragma once

#include <QObject>

class Backend;
class QAction;
class QMenu;
class QSystemTrayIcon;

class Tray : public QObject {
    Q_OBJECT

public:
    explicit Tray(Backend *backend, QObject *parent = nullptr);
    ~Tray() override;

    void show();

private:
    void update();

    Backend *m_backend;
    QSystemTrayIcon *m_icon;
    QMenu *m_menu;
    QAction *m_toggle;
    QAction *m_settings;
};
