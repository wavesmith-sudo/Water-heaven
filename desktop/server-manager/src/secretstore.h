#pragma once
#include <QString>

// Keeps the Jellyfin API key out of plain text where the OS allows it.
// Windows: encrypted with DPAPI for the current Windows user.
// Elsewhere: stored in the app's settings file, which is made readable by the owner only.
class SecretStore
{
public:
    static bool save(const QString &name, const QString &value);
    static QString load(const QString &name);
    static void remove(const QString &name);
    static bool isEncrypted();
};
