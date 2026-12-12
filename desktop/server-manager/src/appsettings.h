#pragma once
#include <QObject>

// Small app preferences shown on the Settings page.
class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool startWithSystem READ startWithSystem WRITE setStartWithSystem NOTIFY changed)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY changed)
    Q_PROPERTY(bool autostartSupported READ autostartSupported CONSTANT)
    Q_PROPERTY(QString platform READ platform CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
public:
    using QObject::QObject;
    bool startWithSystem() const;
    void setStartWithSystem(bool on);
    bool closeToTray() const;
    void setCloseToTray(bool on);
    bool autostartSupported() const;
    QString platform() const;
    QString version() const;

signals:
    void changed();
};
