#include "servicelist.h"
#include "managedservice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

ServiceList::ServiceList(QNetworkAccessManager *nam, const QString &configPath, QObject *parent)
    : QObject(parent), m_nam(nam), m_path(configPath.isEmpty() ? defaultConfigPath() : configPath)
{
    connect(&m_poll, &QTimer::timeout, this, &ServiceList::refreshAll);
    m_poll.start(5000);
    reload();
}

QString ServiceList::defaultConfigPath()
{
    const QString env = qEnvironmentVariable("SERVER_MANAGER_CONFIG");
    if (!env.isEmpty())
        return env;
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/services.json");
}

QJsonArray ServiceList::defaultServices()
{
    QJsonArray list;
    QJsonObject jf{{"id", "jellyfin"},
                   {"name", "Jellyfin"},
                   {"healthUrl", "http://localhost:8096/health"},
                   {"openUrl", "http://localhost:8096"}};
#if defined(Q_OS_WIN)
    // The Jellyfin installer offers either a Windows service or a tray app.
    QProcess sc;
    sc.start(QStringLiteral("sc.exe"), {QStringLiteral("query"), QStringLiteral("JellyfinServer")});
    const bool hasService = sc.waitForFinished(5000) && sc.exitCode() != 1060;
    const QString tray = QStringLiteral("C:/Program Files/Jellyfin/Server/jellyfin-windows-tray/Jellyfin.Windows.Tray.exe");
    if (!hasService && QFileInfo::exists(tray)) {
        jf.insert("kind", "process");
        jf.insert("program", tray);
        jf.insert("processName", "jellyfin.exe");
    } else {
        jf.insert("kind", "windows-service");
        jf.insert("service", "JellyfinServer");
    }
#elif defined(Q_OS_LINUX)
    jf.insert("kind", "systemd");
    jf.insert("service", "jellyfin");
#else
    jf.insert("kind", "process");
    jf.insert("program", "/Applications/Jellyfin.app/Contents/MacOS/Jellyfin");
    jf.insert("processName", "jellyfin");
#endif
    list.append(jf);

    const QString clipper = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                            + QStringLiteral("/GitHub/clipper");
    if (QFileInfo::exists(clipper + QStringLiteral("/docker-compose.yml"))
        || QFileInfo::exists(clipper + QStringLiteral("/compose.yaml"))) {
        list.append(QJsonObject{{"id", "clipper"},
                                {"name", "Clipper"},
                                {"kind", "docker-compose"},
                                {"directory", clipper},
                                {"healthUrl", "http://localhost:5173"},
                                {"openUrl", "http://localhost:5173"}});
    }
    return list;
}

QList<QObject *> ServiceList::services() const
{
    QList<QObject *> out;
    for (ManagedService *s : m_services)
        out << s;
    return out;
}

ManagedService *ServiceList::find(const QString &id) const
{
    for (ManagedService *s : m_services)
        if (s->serviceId() == id)
            return s;
    return nullptr;
}

void ServiceList::reload()
{
    m_error.clear();
    QJsonArray entries;
    QFile f(m_path);
    if (!f.exists()) {
        entries = defaultServices();
        QDir().mkpath(QFileInfo(m_path).absolutePath());
        QSaveFile out(m_path);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(QJsonDocument(QJsonObject{{"services", entries}}).toJson());
            out.commit();
        }
    } else if (f.open(QIODevice::ReadOnly)) {
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
        if (err.error != QJsonParseError::NoError)
            m_error = tr("services.json has an error at character %1: %2")
                          .arg(err.offset).arg(err.errorString());
        entries = doc.object().value(QStringLiteral("services")).toArray();
    } else {
        m_error = tr("Couldn't read %1").arg(QDir::toNativeSeparators(m_path));
    }

    qDeleteAll(m_services);
    m_services.clear();
    for (const QJsonValue &v : entries) {
        auto *s = new ManagedService(v.toObject(), m_nam, this);
        connect(s, &ManagedService::actionFailed, this, &ServiceList::actionFailed);
        m_services << s;
    }
    emit servicesChanged();
    refreshAll();
}

void ServiceList::refreshAll()
{
    for (ManagedService *s : m_services)
        s->refresh();
}

void ServiceList::setPollInterval(int ms)
{
    m_poll.start(ms);
}
