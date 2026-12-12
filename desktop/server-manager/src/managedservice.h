#pragma once
#include <QJsonObject>
#include <QObject>
#include <QStringList>

class QNetworkAccessManager;

// One service on the server that the manager can watch and control.
//
// kinds:
//   windows-service  Windows service via sc.exe (start/stop ask for admin rights)
//   systemd          Linux systemd unit via systemctl (start/stop through pkexec)
//   docker-compose   a docker compose project folder
//   process          a program started detached, watched and stopped by process name
//   command          explicit argv lists for status/start/stop/logs (exit 0 = running)
class ManagedService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString serviceId READ serviceId CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString kind READ kind CONSTANT)
    Q_PROPERTY(QString target READ target CONSTANT)
    Q_PROPERTY(QString openUrl READ openUrl CONSTANT)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString health READ health NOTIFY changed)
    Q_PROPERTY(QString detail READ detail NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canControl READ canControl CONSTANT)
public:
    // state: "running", "stopped", "starting", "stopping", "missing", "unknown"
    // health: "healthy", "down" or "" when no health URL is set
    explicit ManagedService(const QJsonObject &config, QNetworkAccessManager *nam,
                            QObject *parent = nullptr);

    QString serviceId() const { return m_id; }
    QString name() const { return m_name; }
    QString kind() const { return m_kind; }
    QString target() const;
    QString openUrl() const { return m_openUrl; }
    QString state() const { return m_state; }
    QString health() const { return m_health; }
    QString detail() const { return m_detail; }
    bool busy() const { return m_busy; }
    bool canControl() const;
    QJsonObject config() const { return m_config; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void restart();
    Q_INVOKABLE void fetchLogs(int lines = 200);
    Q_INVOKABLE bool hasLogs() const;

    // Parsers, public for tests.
    static QString parseScState(const QString &scQueryOutput, int exitCode);
    // Returns {running, total} containers from `docker compose ps --format json`
    // (JSON array from older Compose, one object per line from newer).
    static QPair<int, int> parseComposePs(const QString &output);

signals:
    void changed();
    void logsReady(const QString &text);
    void actionFailed(const QString &message);

private:
    void setStatus(const QString &state, const QString &detail);
    void checkHealth();
    void runAction(const QString &action);
    void runElevatedSc(const QString &verb);
    void afterAction(bool ok, const QString &action, const QString &output);
    QStringList composeArgs(const QStringList &tail) const;

    QJsonObject m_config;
    QNetworkAccessManager *m_nam;
    QString m_id, m_name, m_kind, m_openUrl, m_healthUrl;
    QString m_state = QStringLiteral("unknown");
    QString m_health;
    QString m_detail;
    bool m_busy = false;
    bool m_refreshing = false;
};
