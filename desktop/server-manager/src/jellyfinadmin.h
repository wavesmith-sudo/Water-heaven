#pragma once
#include <QJsonDocument>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

// Admin calls to the Jellyfin server, authenticated with an API key made in
// Jellyfin's Dashboard > API Keys.
class JellyfinAdmin : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(bool hasApiKey READ hasApiKey NOTIFY stateChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(bool keyEncrypted READ keyEncrypted CONSTANT)
    Q_PROPERTY(QVariantMap info READ info NOTIFY infoChanged)
    Q_PROPERTY(QVariantList sessions READ sessions NOTIFY sessionsChanged)
    Q_PROPERTY(int clientCount READ clientCount NOTIFY sessionsChanged)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY librariesChanged)
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY librariesChanged)
    Q_PROPERTY(double scanProgress READ scanProgress NOTIFY scanChanged)
    Q_PROPERTY(QVariantList logFiles READ logFiles NOTIFY logFilesChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logTextChanged)
public:
    explicit JellyfinAdmin(QNetworkAccessManager *nam, QObject *parent = nullptr);

    QString url() const { return m_url.toString(); }
    void setUrl(const QString &url);
    bool hasApiKey() const { return !m_key.isEmpty(); }
    bool connected() const { return m_connected; }
    QString error() const { return m_error; }
    bool keyEncrypted() const;
    QVariantMap info() const { return m_info; }
    QVariantList sessions() const { return m_sessions; }
    int clientCount() const { return m_clientCount; }
    QVariantList libraries() const { return m_libraries; }
    QVariantMap counts() const { return m_counts; }
    double scanProgress() const { return m_scanProgress; }
    QVariantList logFiles() const { return m_logFiles; }
    QString logText() const { return m_logText; }

    // Checks the key against the server and stores it only if the server accepts it.
    Q_INVOKABLE void saveApiKey(const QString &key);
    Q_INVOKABLE void forgetApiKey();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshLibraries();
    Q_INVOKABLE void scanLibraries();
    Q_INVOKABLE void restartServer();
    Q_INVOKABLE void shutdownServer();
    Q_INVOKABLE void loadLogFiles();
    Q_INVOKABLE void loadLog(const QString &name);
    Q_INVOKABLE static QString formatBytes(double bytes);

    void setPollInterval(int ms);

signals:
    void urlChanged();
    void stateChanged();
    void infoChanged();
    void sessionsChanged();
    void librariesChanged();
    void scanChanged();
    void logFilesChanged();
    void logTextChanged();
    void notice(const QString &message);
    void keySaved();

private:
    using Handler = std::function<void(int status, const QByteArray &body)>;
    void call(const QByteArray &verb, const QString &path, Handler done,
              const QString &key = {});
    void setError(const QString &e);
    void setConnected(bool c);
    void loadSessions();
    void loadTasks();
    bool serverIsLocal() const;

    QNetworkAccessManager *m_nam;
    QUrl m_url;
    QString m_key;
    bool m_connected = false;
    QString m_error;
    QVariantMap m_info;
    QVariantList m_sessions;
    int m_clientCount = 0;
    QVariantList m_libraries;
    QVariantMap m_counts;
    double m_scanProgress = -1;
    QVariantList m_logFiles;
    QString m_logText;
    QTimer m_poll;
    int m_tick = 0;
};
