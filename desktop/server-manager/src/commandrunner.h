#pragma once
#include <QObject>
#include <QStringList>
#include <functional>

// Runs a program without a shell and hands back its exit code and merged output.
// exitCode is -1 when the program could not be started or timed out.
struct CommandResult {
    int exitCode = -1;
    QString output;
    bool started = false;
    bool timedOut = false;
    bool ok() const { return started && !timedOut && exitCode == 0; }
};

class CommandRunner
{
public:
    using Callback = std::function<void(const CommandResult &)>;
    static void run(QObject *context, const QString &program, const QStringList &args,
                    Callback done, int timeoutMs = 30000, const QString &workDir = {});
    // Launches a program that keeps running after this app exits.
    static bool startDetached(const QString &program, const QStringList &args,
                              const QString &workDir = {});
};
