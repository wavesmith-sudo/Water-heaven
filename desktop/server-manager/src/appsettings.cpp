#include "appsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace {
const char *kRunKey = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char *kRunName = "WaveCultureServerManager";

QString linuxAutostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
           + QStringLiteral("/autostart/wave-server-manager.desktop");
}
} // namespace

bool AppSettings::autostartSupported() const
{
#if defined(Q_OS_WIN) || defined(Q_OS_LINUX)
    return true;
#else
    return false;
#endif
}

QString AppSettings::platform() const
{
#if defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("linux");
#else
    return QStringLiteral("other");
#endif
}

QString AppSettings::version() const { return QCoreApplication::applicationVersion(); }

bool AppSettings::startWithSystem() const
{
#if defined(Q_OS_WIN)
    return QSettings(QString::fromLatin1(kRunKey), QSettings::NativeFormat).contains(kRunName);
#elif defined(Q_OS_LINUX)
    return QFile::exists(linuxAutostartFile());
#else
    return false;
#endif
}

void AppSettings::setStartWithSystem(bool on)
{
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
#if defined(Q_OS_WIN)
    QSettings run(QString::fromLatin1(kRunKey), QSettings::NativeFormat);
    if (on)
        run.setValue(kRunName, QStringLiteral("\"%1\" --minimized").arg(exe));
    else
        run.remove(kRunName);
#elif defined(Q_OS_LINUX)
    if (on) {
        QDir().mkpath(QFileInfo(linuxAutostartFile()).absolutePath());
        QFile f(linuxAutostartFile());
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Wave Culture Server Manager\n"
                                   "Exec=\"%1\" --minimized\nX-GNOME-Autostart-enabled=true\n")
                        .arg(exe).toUtf8());
    } else {
        QFile::remove(linuxAutostartFile());
    }
#else
    Q_UNUSED(on)
    Q_UNUSED(exe)
#endif
    emit changed();
}

bool AppSettings::closeToTray() const
{
    return QSettings().value(QStringLiteral("closeToTray"), true).toBool();
}

void AppSettings::setCloseToTray(bool on)
{
    QSettings().setValue(QStringLiteral("closeToTray"), on);
    emit changed();
}
