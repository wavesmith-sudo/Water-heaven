#include "jellyfinadmin.h"
#include "secretstore.h"

#include <QDir>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStorageInfo>
#include <QUrlQuery>
#include <algorithm>

namespace {
const char *kKeyName = "jellyfinApiKey";

QString sessionTitle(const QJsonObject &item)
{
    const QString name = item.value(QStringLiteral("Name")).toString();
    if (item.value(QStringLiteral("Type")).toString() == QLatin1String("Episode")) {
        const QString series = item.value(QStringLiteral("SeriesName")).toString();
        const int s = item.value(QStringLiteral("ParentIndexNumber")).toInt(-1);
        const int e = item.value(QStringLiteral("IndexNumber")).toInt(-1);
        QString code;
        if (s >= 0 && e >= 0)
            code = QStringLiteral("S%1E%2 ").arg(s).arg(e, 2, 10, QLatin1Char('0'));
        return QStringLiteral("%1 · %2%3").arg(series, code, name);
    }
    const int year = item.value(QStringLiteral("ProductionYear")).toInt();
    return year > 0 ? QStringLiteral("%1 (%2)").arg(name).arg(year) : name;
}

QString playMethodLabel(const QString &m)
{
    if (m == QLatin1String("DirectPlay")) return QObject::tr("Direct play");
    if (m == QLatin1String("DirectStream")) return QObject::tr("Direct stream");
    if (m == QLatin1String("Transcode")) return QObject::tr("Transcoding");
    return m;
}
} // namespace

JellyfinAdmin::JellyfinAdmin(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), m_nam(nam)
{
    QSettings s;
    m_url = QUrl(s.value(QStringLiteral("jellyfin/url"), QStringLiteral("http://localhost:8096")).toString());
    m_key = SecretStore::load(QString::fromLatin1(kKeyName));
    connect(&m_poll, &QTimer::timeout, this, [this]() {
        if (!hasApiKey())
            return;
        ++m_tick;
        refresh();
        if (m_tick % 6 == 0)
            refreshLibraries();
    });
    m_poll.start(10000);
}

bool JellyfinAdmin::keyEncrypted() const { return SecretStore::isEncrypted(); }

void JellyfinAdmin::setPollInterval(int ms) { m_poll.start(ms); }

void JellyfinAdmin::setUrl(const QString &url)
{
    QString u = url.trimmed();
    while (u.endsWith(QLatin1Char('/')))
        u.chop(1);
    if (!u.isEmpty() && !u.contains(QLatin1String("://")))
        u.prepend(QStringLiteral("http://"));
    const QUrl parsed(u);
    if (parsed == m_url)
        return;
    m_url = parsed;
    QSettings().setValue(QStringLiteral("jellyfin/url"), m_url.toString());
    emit urlChanged();
    setConnected(false);
    if (hasApiKey()) {
        refresh();
        refreshLibraries();
    }
}

bool JellyfinAdmin::serverIsLocal() const
{
    const QString host = m_url.host();
    if (host.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0)
        return true;
    const QHostAddress addr(host);
    return !addr.isNull() && addr.isLoopback();
}

void JellyfinAdmin::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    emit stateChanged();
}

void JellyfinAdmin::setConnected(bool c)
{
    if (c == m_connected)
        return;
    m_connected = c;
    emit stateChanged();
}

void JellyfinAdmin::call(const QByteArray &verb, const QString &path, Handler done,
                         const QString &key)
{
    const QString token = key.isEmpty() ? m_key : key;
    QUrl u(m_url.toString() + path);
    QNetworkRequest req(u);
    req.setTransferTimeout(10000);
    req.setRawHeader("Authorization",
                     QStringLiteral("MediaBrowser Client=\"Wave Server Manager\", Token=\"%1\"")
                         .arg(token).toUtf8());
    req.setRawHeader("Accept", "application/json");
    QNetworkReply *reply = verb == "GET" ? m_nam->get(req)
                                         : m_nam->sendCustomRequest(req, verb, QByteArray());
    connect(reply, &QNetworkReply::finished, this, [reply, done]() {
        reply->deleteLater();
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0 && reply->error() != QNetworkReply::NoError)
            status = -1; // could not reach the server
        done(status, reply->readAll());
    });
}

void JellyfinAdmin::saveApiKey(const QString &rawKey)
{
    const QString key = rawKey.trimmed();
    if (key.isEmpty()) {
        setError(tr("Paste an API key first."));
        return;
    }
    call("GET", QStringLiteral("/System/Info"), [this, key](int status, const QByteArray &body) {
        if (status == 401 || status == 403)
            return setError(tr("Jellyfin rejected that API key."));
        if (status != 200)
            return setError(status < 0 ? tr("Couldn't reach Jellyfin at %1.").arg(url())
                                       : tr("Jellyfin answered with HTTP %1.").arg(status));
        if (!SecretStore::save(QString::fromLatin1(kKeyName), key))
            return setError(tr("Couldn't save the API key on this computer."));
        m_key = key;
        setError({});
        emit stateChanged();
        emit keySaved();
        Q_UNUSED(body)
        refresh();
        refreshLibraries();
    }, key);
}

void JellyfinAdmin::forgetApiKey()
{
    SecretStore::remove(QString::fromLatin1(kKeyName));
    m_key.clear();
    m_info.clear();
    m_sessions.clear();
    m_libraries.clear();
    m_counts.clear();
    m_clientCount = 0;
    setConnected(false);
    setError({});
    emit stateChanged();
    emit infoChanged();
    emit sessionsChanged();
    emit librariesChanged();
}

void JellyfinAdmin::refresh()
{
    if (!hasApiKey())
        return;
    call("GET", QStringLiteral("/System/Info"), [this](int status, const QByteArray &body) {
        if (status != 200) {
            setConnected(false);
            if (status == 401 || status == 403)
                setError(tr("Jellyfin no longer accepts the saved API key. Add a new one in Settings."));
            else
                setError(status < 0 ? tr("Couldn't reach Jellyfin at %1.").arg(url())
                                    : tr("Jellyfin answered with HTTP %1.").arg(status));
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(body).object();
        QVariantMap info;
        info[QStringLiteral("serverName")] = o.value(QStringLiteral("ServerName")).toString();
        info[QStringLiteral("version")] = o.value(QStringLiteral("Version")).toString();
        info[QStringLiteral("os")] = o.value(QStringLiteral("OperatingSystemDisplayName")).toString(
            o.value(QStringLiteral("OperatingSystem")).toString());
        info[QStringLiteral("pendingRestart")] = o.value(QStringLiteral("HasPendingRestart")).toBool();
        info[QStringLiteral("updateAvailable")] = o.value(QStringLiteral("HasUpdateAvailable")).toBool();
        info[QStringLiteral("canSelfRestart")] = o.value(QStringLiteral("CanSelfRestart")).toBool();
        info[QStringLiteral("localAddress")] = o.value(QStringLiteral("LocalAddress")).toString();
        if (info != m_info) {
            m_info = info;
            emit infoChanged();
        }
        setError({});
        setConnected(true);
        loadSessions();
        loadTasks();
    });
}

void JellyfinAdmin::loadSessions()
{
    call("GET", QStringLiteral("/Sessions?activeWithinSeconds=960"),
         [this](int status, const QByteArray &body) {
        if (status != 200)
            return;
        QVariantList playing;
        const QJsonArray arr = QJsonDocument::fromJson(body).array();
        for (const QJsonValue &v : arr) {
            const QJsonObject s = v.toObject();
            const QJsonObject item = s.value(QStringLiteral("NowPlayingItem")).toObject();
            if (item.isEmpty())
                continue;
            const QJsonObject ps = s.value(QStringLiteral("PlayState")).toObject();
            const double pos = ps.value(QStringLiteral("PositionTicks")).toDouble();
            const double len = item.value(QStringLiteral("RunTimeTicks")).toDouble();
            QStringList reasons;
            for (const QJsonValue &r : s.value(QStringLiteral("TranscodingInfo")).toObject()
                                           .value(QStringLiteral("TranscodeReasons")).toArray())
                reasons << r.toString();
            QVariantMap m;
            m[QStringLiteral("id")] = s.value(QStringLiteral("Id")).toString();
            m[QStringLiteral("user")] = s.value(QStringLiteral("UserName")).toString();
            m[QStringLiteral("client")] = s.value(QStringLiteral("Client")).toString();
            m[QStringLiteral("device")] = s.value(QStringLiteral("DeviceName")).toString();
            m[QStringLiteral("title")] = sessionTitle(item);
            m[QStringLiteral("paused")] = ps.value(QStringLiteral("IsPaused")).toBool();
            m[QStringLiteral("progress")] = len > 0 ? pos / len : 0.0;
            m[QStringLiteral("method")] = playMethodLabel(ps.value(QStringLiteral("PlayMethod")).toString());
            m[QStringLiteral("reasons")] = reasons.join(QStringLiteral(", "));
            playing << m;
        }
        m_sessions = playing;
        m_clientCount = int(arr.size());
        emit sessionsChanged();
    });
}

void JellyfinAdmin::loadTasks()
{
    call("GET", QStringLiteral("/ScheduledTasks?isHidden=false"),
         [this](int status, const QByteArray &body) {
        if (status != 200)
            return;
        double progress = -1;
        for (const QJsonValue &v : QJsonDocument::fromJson(body).array()) {
            const QJsonObject t = v.toObject();
            if (t.value(QStringLiteral("Key")).toString() == QLatin1String("RefreshLibrary")
                && t.value(QStringLiteral("State")).toString() != QLatin1String("Idle"))
                progress = t.value(QStringLiteral("CurrentProgressPercentage")).toDouble(0);
        }
        if (progress != m_scanProgress) {
            const bool finished = m_scanProgress >= 0 && progress < 0;
            m_scanProgress = progress;
            emit scanChanged();
            if (finished) {
                emit notice(tr("Library scan finished."));
                refreshLibraries();
            }
        }
    });
}

void JellyfinAdmin::refreshLibraries()
{
    if (!hasApiKey())
        return;
    call("GET", QStringLiteral("/Library/VirtualFolders"), [this](int status, const QByteArray &body) {
        if (status != 200)
            return;
        const bool local = serverIsLocal();
        QVariantList libs;
        for (const QJsonValue &v : QJsonDocument::fromJson(body).array()) {
            const QJsonObject f = v.toObject();
            QStringList paths;
            for (const QJsonValue &p : f.value(QStringLiteral("Locations")).toArray())
                paths << QDir::toNativeSeparators(p.toString());
            QVariantMap m;
            m[QStringLiteral("name")] = f.value(QStringLiteral("Name")).toString();
            m[QStringLiteral("type")] = f.value(QStringLiteral("CollectionType")).toString(QStringLiteral("mixed"));
            m[QStringLiteral("paths")] = paths;
            m[QStringLiteral("freeBytes")] = -1.0;
            m[QStringLiteral("totalBytes")] = -1.0;
            // Disk space only means something when the server runs on this computer.
            if (local && !paths.isEmpty()) {
                QStorageInfo disk(QDir::fromNativeSeparators(paths.first()));
                if (disk.isValid() && disk.isReady()) {
                    m[QStringLiteral("freeBytes")] = double(disk.bytesAvailable());
                    m[QStringLiteral("totalBytes")] = double(disk.bytesTotal());
                    m[QStringLiteral("drive")] = QDir::toNativeSeparators(disk.rootPath());
                }
            }
            libs << m;
        }
        m_libraries = libs;
        emit librariesChanged();
    });
    call("GET", QStringLiteral("/Items/Counts"), [this](int status, const QByteArray &body) {
        if (status != 200)
            return;
        m_counts = QJsonDocument::fromJson(body).object().toVariantMap();
        emit librariesChanged();
    });
}

void JellyfinAdmin::scanLibraries()
{
    call("POST", QStringLiteral("/Library/Refresh"), [this](int status, const QByteArray &) {
        if (status >= 200 && status < 300) {
            m_scanProgress = 0;
            emit scanChanged();
            emit notice(tr("Library scan started."));
            loadTasks();
        } else {
            emit notice(tr("Couldn't start a library scan (HTTP %1).").arg(status));
        }
    });
}

void JellyfinAdmin::restartServer()
{
    call("POST", QStringLiteral("/System/Restart"), [this](int status, const QByteArray &) {
        emit notice(status >= 200 && status < 300 ? tr("Jellyfin is restarting.")
                                                  : tr("Jellyfin refused the restart (HTTP %1).").arg(status));
    });
}

void JellyfinAdmin::shutdownServer()
{
    call("POST", QStringLiteral("/System/Shutdown"), [this](int status, const QByteArray &) {
        emit notice(status >= 200 && status < 300 ? tr("Jellyfin is shutting down.")
                                                  : tr("Jellyfin refused to shut down (HTTP %1).").arg(status));
    });
}

void JellyfinAdmin::loadLogFiles()
{
    call("GET", QStringLiteral("/System/Logs"), [this](int status, const QByteArray &body) {
        if (status != 200)
            return;
        QVariantList files;
        for (const QJsonValue &v : QJsonDocument::fromJson(body).array()) {
            const QJsonObject f = v.toObject();
            files << QVariantMap{{QStringLiteral("name"), f.value(QStringLiteral("Name")).toString()},
                                 {QStringLiteral("size"), f.value(QStringLiteral("Size")).toDouble()},
                                 {QStringLiteral("modified"), f.value(QStringLiteral("DateModified")).toString()}};
        }
        std::sort(files.begin(), files.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value(QStringLiteral("modified")).toString()
                   > b.toMap().value(QStringLiteral("modified")).toString();
        });
        m_logFiles = files;
        emit logFilesChanged();
    });
}

void JellyfinAdmin::loadLog(const QString &name)
{
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("name"), name);
    call("GET", QStringLiteral("/System/Logs/Log?") + q.toString(QUrl::FullyEncoded),
         [this](int status, const QByteArray &body) {
        if (status != 200) {
            m_logText = tr("Couldn't load the log (HTTP %1).").arg(status);
        } else {
            // Show the newest 500 lines; full logs can be many megabytes.
            QStringList lines = QString::fromUtf8(body).split(QLatin1Char('\n'));
            if (lines.size() > 500)
                lines = lines.mid(lines.size() - 500);
            m_logText = lines.join(QLatin1Char('\n'));
        }
        emit logTextChanged();
    });
}

QString JellyfinAdmin::formatBytes(double bytes)
{
    if (bytes < 0)
        return QStringLiteral("?");
    const char *units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    int i = 0;
    while (bytes >= 1024 && i < 5) {
        bytes /= 1024;
        ++i;
    }
    return QStringLiteral("%1 %2").arg(bytes, 0, 'f', i >= 3 ? 1 : 0).arg(QLatin1String(units[i]));
}
