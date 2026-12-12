#include "managedservice.h"
#include "commandrunner.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>

namespace {

QStringList toStringList(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &item : v.toArray())
        out << item.toString();
    return out;
}

// Service, unit and process names are passed to sc/systemctl/PowerShell, so only
// allow plain names.
bool safeName(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9_.@-]{1,128}$"));
    return re.match(s).hasMatch();
}

QString firstLine(const QString &text)
{
    const QString t = text.trimmed();
    const int nl = t.indexOf(QLatin1Char('\n'));
    return (nl < 0 ? t : t.left(nl)).trimmed().left(300);
}

} // namespace

ManagedService::ManagedService(const QJsonObject &config, QNetworkAccessManager *nam,
                               QObject *parent)
    : QObject(parent), m_config(config), m_nam(nam)
{
    m_id = config.value(QStringLiteral("id")).toString();
    m_name = config.value(QStringLiteral("name")).toString(m_id);
    m_kind = config.value(QStringLiteral("kind")).toString();
    m_openUrl = config.value(QStringLiteral("openUrl")).toString();
    m_healthUrl = config.value(QStringLiteral("healthUrl")).toString();
}

QString ManagedService::target() const
{
    if (m_kind == QLatin1String("windows-service") || m_kind == QLatin1String("systemd"))
        return m_config.value(QStringLiteral("service")).toString();
    if (m_kind == QLatin1String("docker-compose"))
        return QDir::toNativeSeparators(m_config.value(QStringLiteral("directory")).toString());
    if (m_kind == QLatin1String("process"))
        return QDir::toNativeSeparators(m_config.value(QStringLiteral("program")).toString());
    return toStringList(m_config.value(QStringLiteral("statusCommand"))).join(QLatin1Char(' '));
}

bool ManagedService::canControl() const
{
    if (m_kind == QLatin1String("windows-service") || m_kind == QLatin1String("systemd"))
        return safeName(m_config.value(QStringLiteral("service")).toString());
    if (m_kind == QLatin1String("process"))
        return safeName(m_config.value(QStringLiteral("processName")).toString());
    if (m_kind == QLatin1String("docker-compose"))
        return !m_config.value(QStringLiteral("directory")).toString().isEmpty();
    if (m_kind == QLatin1String("command"))
        return !toStringList(m_config.value(QStringLiteral("startCommand"))).isEmpty();
    return false;
}

bool ManagedService::hasLogs() const
{
    return m_kind == QLatin1String("docker-compose") || m_kind == QLatin1String("systemd")
        || (m_kind == QLatin1String("command")
            && !toStringList(m_config.value(QStringLiteral("logsCommand"))).isEmpty());
}

void ManagedService::setStatus(const QString &state, const QString &detail)
{
    if (state == m_state && detail == m_detail)
        return;
    m_state = state;
    m_detail = detail;
    emit changed();
}

QString ManagedService::parseScState(const QString &out, int exitCode)
{
    // sc.exe exits 1060 when the service does not exist.
    if (exitCode == 1060 || out.contains(QLatin1String("1060")))
        return QStringLiteral("missing");
    static const QRegularExpression re(QStringLiteral("STATE\\s*:\\s*\\d+\\s+(\\w+)"));
    const auto m = re.match(out);
    if (!m.hasMatch())
        return QStringLiteral("unknown");
    const QString s = m.captured(1).toUpper();
    if (s == QLatin1String("RUNNING")) return QStringLiteral("running");
    if (s == QLatin1String("STOPPED")) return QStringLiteral("stopped");
    if (s.startsWith(QLatin1String("START"))) return QStringLiteral("starting");
    if (s.startsWith(QLatin1String("STOP"))) return QStringLiteral("stopping");
    return QStringLiteral("unknown");
}

QPair<int, int> ManagedService::parseComposePs(const QString &output)
{
    QList<QJsonObject> rows;
    const QByteArray raw = output.trimmed().toUtf8();
    QJsonParseError err;
    const QJsonDocument whole = QJsonDocument::fromJson(raw, &err);
    if (err.error == QJsonParseError::NoError && whole.isArray()) {
        for (const QJsonValue &v : whole.array())
            rows << v.toObject();
    } else {
        for (const QByteArray &line : raw.split('\n')) {
            const QJsonDocument d = QJsonDocument::fromJson(line.trimmed());
            if (d.isObject())
                rows << d.object();
        }
    }
    int running = 0;
    for (const QJsonObject &r : rows) {
        if (r.value(QStringLiteral("State")).toString().compare(QLatin1String("running"),
                                                                 Qt::CaseInsensitive) == 0)
            ++running;
    }
    return {running, int(rows.size())};
}

QStringList ManagedService::composeArgs(const QStringList &tail) const
{
    QStringList args{QStringLiteral("compose"), QStringLiteral("--project-directory"),
                     m_config.value(QStringLiteral("directory")).toString()};
    const QString file = m_config.value(QStringLiteral("composeFile")).toString();
    if (!file.isEmpty())
        args << QStringLiteral("-f") << file;
    return args + tail;
}

void ManagedService::refresh()
{
    checkHealth();
    if (m_refreshing || m_busy)
        return;
    m_refreshing = true;
    auto done = [this](const QString &state, const QString &detail) {
        m_refreshing = false;
        setStatus(state, detail);
    };

    if (m_kind == QLatin1String("windows-service")) {
        const QString svc = m_config.value(QStringLiteral("service")).toString();
        if (!safeName(svc))
            return done(QStringLiteral("unknown"), tr("Service name isn't valid"));
        CommandRunner::run(this, QStringLiteral("sc.exe"), {QStringLiteral("query"), svc},
                           [done, svc](const CommandResult &r) {
            if (!r.started)
                return done(QStringLiteral("unknown"), tr("Couldn't run sc.exe"));
            const QString st = parseScState(r.output, r.exitCode);
            done(st, st == QLatin1String("missing")
                         ? tr("No Windows service named %1").arg(svc) : QString());
        }, 10000);
    } else if (m_kind == QLatin1String("systemd")) {
        const QString unit = m_config.value(QStringLiteral("service")).toString();
        if (!safeName(unit))
            return done(QStringLiteral("unknown"), tr("Unit name isn't valid"));
        CommandRunner::run(this, QStringLiteral("systemctl"),
                           {QStringLiteral("show"), unit,
                            QStringLiteral("--property=LoadState,ActiveState")},
                           [done, unit](const CommandResult &r) {
            if (!r.ok())
                return done(QStringLiteral("unknown"), firstLine(r.output));
            if (r.output.contains(QLatin1String("LoadState=not-found")))
                return done(QStringLiteral("missing"), tr("No systemd unit named %1").arg(unit));
            static const QRegularExpression re(QStringLiteral("ActiveState=(\\S+)"));
            const QString a = re.match(r.output).captured(1);
            if (a == QLatin1String("active")) return done(QStringLiteral("running"), {});
            if (a == QLatin1String("activating") || a == QLatin1String("reloading"))
                return done(QStringLiteral("starting"), {});
            if (a == QLatin1String("deactivating")) return done(QStringLiteral("stopping"), {});
            if (a == QLatin1String("failed")) return done(QStringLiteral("stopped"), tr("Unit failed"));
            done(QStringLiteral("stopped"), {});
        }, 10000);
    } else if (m_kind == QLatin1String("docker-compose")) {
        const QString dir = m_config.value(QStringLiteral("directory")).toString();
        if (dir.isEmpty() || !QDir(dir).exists())
            return done(QStringLiteral("missing"), tr("Folder not found: %1")
                                                      .arg(QDir::toNativeSeparators(dir)));
        CommandRunner::run(this, QStringLiteral("docker"),
                           composeArgs({QStringLiteral("ps"), QStringLiteral("--all"),
                                        QStringLiteral("--format"), QStringLiteral("json")}),
                           [done](const CommandResult &r) {
            if (!r.ok())
                return done(QStringLiteral("unknown"),
                            r.started ? tr("Docker didn't answer. Is Docker running?")
                                      : tr("Docker isn't installed or not on PATH"));
            const auto [running, total] = parseComposePs(r.output);
            if (total == 0)
                return done(QStringLiteral("stopped"), tr("No containers yet"));
            if (running == 0)
                return done(QStringLiteral("stopped"), {});
            done(QStringLiteral("running"),
                 running == total ? QString()
                                  : tr("%1 of %2 containers running").arg(running).arg(total));
        }, 20000);
    } else if (m_kind == QLatin1String("process")) {
        const QString pname = m_config.value(QStringLiteral("processName")).toString();
        if (!safeName(pname))
            return done(QStringLiteral("unknown"), tr("Process name isn't valid"));
#ifdef Q_OS_WIN
        CommandRunner::run(this, QStringLiteral("tasklist"),
                           {QStringLiteral("/FI"), QStringLiteral("IMAGENAME eq %1").arg(pname),
                            QStringLiteral("/NH"), QStringLiteral("/FO"), QStringLiteral("CSV")},
                           [done, pname](const CommandResult &r) {
            const bool up = r.output.contains(QLatin1Char('"') + pname + QLatin1Char('"'),
                                              Qt::CaseInsensitive);
            done(up ? QStringLiteral("running") : QStringLiteral("stopped"), {});
        }, 10000);
#else
        CommandRunner::run(this, QStringLiteral("pgrep"), {QStringLiteral("-x"), pname},
                           [done](const CommandResult &r) {
            done(r.ok() ? QStringLiteral("running") : QStringLiteral("stopped"), {});
        }, 10000);
#endif
    } else if (m_kind == QLatin1String("command")) {
        const QStringList argv = toStringList(m_config.value(QStringLiteral("statusCommand")));
        if (argv.isEmpty())
            return done(QStringLiteral("unknown"), tr("No status command set"));
        CommandRunner::run(this, argv.first(), argv.mid(1), [done](const CommandResult &r) {
            if (!r.started)
                return done(QStringLiteral("unknown"), firstLine(r.output));
            done(r.exitCode == 0 ? QStringLiteral("running") : QStringLiteral("stopped"), {});
        }, 10000);
    } else {
        done(QStringLiteral("unknown"), tr("Unknown kind \"%1\"").arg(m_kind));
    }
}

void ManagedService::checkHealth()
{
    if (m_healthUrl.isEmpty() || !m_nam)
        return;
    QNetworkRequest req{QUrl(m_healthUrl)};
    req.setTransferTimeout(4000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString h = (reply->error() == QNetworkReply::NoError && code >= 200 && code < 400)
                              ? QStringLiteral("healthy") : QStringLiteral("down");
        if (h != m_health) {
            m_health = h;
            emit changed();
        }
    });
}

void ManagedService::start() { runAction(QStringLiteral("start")); }
void ManagedService::stop() { runAction(QStringLiteral("stop")); }
void ManagedService::restart() { runAction(QStringLiteral("restart")); }

void ManagedService::runAction(const QString &action)
{
    if (m_busy || !canControl())
        return;
    m_busy = true;
    m_state = action == QLatin1String("stop") ? QStringLiteral("stopping")
                                              : QStringLiteral("starting");
    m_detail.clear();
    emit changed();

    auto finish = [this, action](const CommandResult &r) {
        afterAction(r.ok(), action, r.timedOut ? tr("Timed out") : r.output);
    };

    if (m_kind == QLatin1String("windows-service")) {
        runElevatedSc(action);
    } else if (m_kind == QLatin1String("systemd")) {
        CommandRunner::run(this, QStringLiteral("pkexec"),
                           {QStringLiteral("systemctl"), action,
                            m_config.value(QStringLiteral("service")).toString()},
                           finish, 120000);
    } else if (m_kind == QLatin1String("docker-compose")) {
        QStringList tail;
        if (action == QLatin1String("start"))
            tail = {QStringLiteral("up"), QStringLiteral("-d")};
        else
            tail = {action};
        CommandRunner::run(this, QStringLiteral("docker"), composeArgs(tail), finish, 600000);
    } else if (m_kind == QLatin1String("process")) {
        const QString program = m_config.value(QStringLiteral("program")).toString();
        const QStringList args = toStringList(m_config.value(QStringLiteral("args")));
        const QString pname = m_config.value(QStringLiteral("processName")).toString();
        auto launch = [this, program, args, action]() {
            const bool ok = !program.isEmpty() && CommandRunner::startDetached(program, args);
            afterAction(ok, action, ok ? QString() : tr("Couldn't start %1").arg(program));
        };
        if (action == QLatin1String("start"))
            return launch();
#ifdef Q_OS_WIN
        const QString killer = QStringLiteral("taskkill");
        const QStringList killArgs{QStringLiteral("/IM"), pname, QStringLiteral("/T"),
                                   QStringLiteral("/F")};
#else
        const QString killer = QStringLiteral("pkill");
        const QStringList killArgs{QStringLiteral("-x"), pname};
#endif
        CommandRunner::run(this, killer, killArgs, [this, action, launch](const CommandResult &r) {
            if (action == QLatin1String("stop"))
                return afterAction(r.ok(), action, r.output);
            QTimer::singleShot(2000, this, launch);
        }, 30000);
    } else if (m_kind == QLatin1String("command")) {
        QStringList argv = toStringList(m_config.value(action + QStringLiteral("Command")));
        if (argv.isEmpty() && action == QLatin1String("restart")) {
            const QStringList stopArgv = toStringList(m_config.value(QStringLiteral("stopCommand")));
            const QStringList startArgv = toStringList(m_config.value(QStringLiteral("startCommand")));
            if (stopArgv.isEmpty())
                return afterAction(false, action, tr("No stop command set"));
            CommandRunner::run(this, stopArgv.first(), stopArgv.mid(1),
                               [this, startArgv, finish](const CommandResult &) {
                CommandRunner::run(this, startArgv.first(), startArgv.mid(1), finish, 120000);
            }, 120000);
            return;
        }
        if (argv.isEmpty())
            return afterAction(false, action, tr("No %1 command set").arg(action));
        CommandRunner::run(this, argv.first(), argv.mid(1), finish, 120000);
    }
}

void ManagedService::runElevatedSc(const QString &action)
{
    // Starting or stopping a Windows service needs admin rights, so this goes through one
    // UAC prompt. The service name was checked by safeName(), so it is safe to quote.
    const QString svc = m_config.value(QStringLiteral("service")).toString();
    const QString cmdlet = action == QLatin1String("start")  ? QStringLiteral("Start-Service")
                         : action == QLatin1String("stop")   ? QStringLiteral("Stop-Service")
                                                             : QStringLiteral("Restart-Service");
    const QString inner = QStringLiteral("%1 -Name ''%2'' -ErrorAction Stop").arg(cmdlet, svc);
    const QString script = QStringLiteral(
        "$ErrorActionPreference='Stop'; "
        "$p = Start-Process -FilePath powershell.exe -Verb RunAs -WindowStyle Hidden -Wait "
        "-PassThru -ArgumentList '-NoProfile','-NonInteractive','-Command','%1'; "
        "exit $p.ExitCode").arg(inner);
    CommandRunner::run(this, QStringLiteral("powershell.exe"),
                       {QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
                        QStringLiteral("-Command"), script},
                       [this, action](const CommandResult &r) {
        QString msg = r.output;
        if (!r.ok() && (msg.contains(QLatin1String("canceled"), Qt::CaseInsensitive)
                        || msg.contains(QLatin1String("cancelled"), Qt::CaseInsensitive)))
            msg = tr("The admin prompt was cancelled");
        afterAction(r.ok(), action, msg);
    }, 180000);
}

void ManagedService::afterAction(bool ok, const QString &action, const QString &output)
{
    m_busy = false;
    if (!ok) {
        const QString line = firstLine(output);
        emit actionFailed(line.isEmpty() ? tr("%1 failed for %2").arg(action, m_name)
                                         : tr("%1 %2: %3").arg(action, m_name, line));
    }
    emit changed();
    refresh();
    // Services take a few seconds to settle.
    QTimer::singleShot(2000, this, &ManagedService::refresh);
    QTimer::singleShot(6000, this, &ManagedService::refresh);
}

void ManagedService::fetchLogs(int lines)
{
    const QString n = QString::number(qBound(10, lines, 5000));
    auto deliver = [this](const CommandResult &r) {
        emit logsReady(r.started ? r.output : tr("Couldn't read logs: %1").arg(r.output));
    };
    if (m_kind == QLatin1String("docker-compose")) {
        CommandRunner::run(this, QStringLiteral("docker"),
                           composeArgs({QStringLiteral("logs"), QStringLiteral("--tail"), n,
                                        QStringLiteral("--no-color")}), deliver, 30000);
    } else if (m_kind == QLatin1String("systemd")) {
        CommandRunner::run(this, QStringLiteral("journalctl"),
                           {QStringLiteral("-u"), m_config.value(QStringLiteral("service")).toString(),
                            QStringLiteral("-n"), n, QStringLiteral("--no-pager")}, deliver, 30000);
    } else if (m_kind == QLatin1String("command")) {
        const QStringList argv = toStringList(m_config.value(QStringLiteral("logsCommand")));
        if (!argv.isEmpty())
            CommandRunner::run(this, argv.first(), argv.mid(1), deliver, 30000);
    }
}
