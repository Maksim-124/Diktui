#pragma once

#include <QObject>

class Shortcuts : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString hold READ hold NOTIFY changed)
    Q_PROPERTY(QString alternate READ alternate NOTIFY changed)
    Q_PROPERTY(QString toggle READ toggle NOTIFY changed)
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Shortcuts(QObject *parent = nullptr);
    ~Shortcuts() override;
    QString error() const { return m_error; }
    QString hold() const { return m_hold; }
    QString alternate() const { return m_alternate; }
    QString toggle() const { return m_toggle; }
    bool connected() const { return m_connected; }
    Q_INVOKABLE void setCapturing(bool active);
    Q_INVOKABLE QString capture(int key, int modifiers, int button) const;
    Q_INVOKABLE QString apply(const QString &hold, const QString &toggle, const QString &alternate = {});

signals:
    void changed();
    void reloaded();

private:
    void restore();
    QString m_error;
    QString m_hold, m_alternate, m_toggle;
    bool m_capturing = false;
    bool m_connected = false;
};
