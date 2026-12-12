#include "secretstore.h"

#include <QFile>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dpapi.h>
#endif

namespace {
QString settingsKey(const QString &name) { return QStringLiteral("secrets/") + name; }

#ifdef Q_OS_WIN
QByteArray protect(const QByteArray &plain)
{
    DATA_BLOB in{DWORD(plain.size()), reinterpret_cast<BYTE *>(const_cast<char *>(plain.data()))};
    DATA_BLOB out{0, nullptr};
    if (!CryptProtectData(&in, L"Wave Server Manager", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};
    QByteArray result(reinterpret_cast<const char *>(out.pbData), int(out.cbData));
    LocalFree(out.pbData);
    return result;
}

QByteArray unprotect(const QByteArray &cipher)
{
    DATA_BLOB in{DWORD(cipher.size()), reinterpret_cast<BYTE *>(const_cast<char *>(cipher.data()))};
    DATA_BLOB out{0, nullptr};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return {};
    QByteArray result(reinterpret_cast<const char *>(out.pbData), int(out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return result;
}
#endif
} // namespace

bool SecretStore::isEncrypted()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

bool SecretStore::save(const QString &name, const QString &value)
{
    QSettings s;
#ifdef Q_OS_WIN
    const QByteArray blob = protect(value.toUtf8());
    if (blob.isEmpty())
        return false;
    s.setValue(settingsKey(name), QString::fromLatin1(blob.toBase64()));
#else
    s.setValue(settingsKey(name), value);
    s.sync();
    QFile::setPermissions(s.fileName(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
    s.sync();
    return s.status() == QSettings::NoError;
}

QString SecretStore::load(const QString &name)
{
    QSettings s;
    const QString stored = s.value(settingsKey(name)).toString();
    if (stored.isEmpty())
        return {};
#ifdef Q_OS_WIN
    return QString::fromUtf8(unprotect(QByteArray::fromBase64(stored.toLatin1())));
#else
    return stored;
#endif
}

void SecretStore::remove(const QString &name)
{
    QSettings s;
    s.remove(settingsKey(name));
}
