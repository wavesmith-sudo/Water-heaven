#pragma once
#include <QJsonArray>
#include <QObject>
#include <QTimer>

class QNetworkAccessManager;
class ManagedService;

// The services listed in services.json, polled every few seconds.
class ServiceList : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QList<QObject *> services READ services NOTIFY servicesChanged)
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QString loadError READ loadError NOTIFY servicesChanged)
public:
    explicit ServiceList(QNetworkAccessManager *nam, const QString &configPath = {},
                         QObject *parent = nullptr);

    QList<QObject *> services() const;
    QString configPath() const { return m_path; }
    QString loadError() const { return m_error; }
    ManagedService *find(const QString &id) const;

    Q_INVOKABLE void reload();
    Q_INVOKABLE void refreshAll();
    // Changes one field of one entry in services.json, then reloads. Accepts file:// URLs
    // for paths (from folder pickers).
    Q_INVOKABLE bool setServiceField(const QString &id, const QString &key, const QString &value);
    void setPollInterval(int ms);

    static QString defaultConfigPath();
    static QJsonArray defaultServices();

signals:
    void servicesChanged();
    void actionFailed(const QString &message);

private:
    QNetworkAccessManager *m_nam;
    QString m_path;
    QString m_error;
    QList<ManagedService *> m_services;
    QTimer m_poll;
};
