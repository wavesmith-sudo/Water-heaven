#include "commandrunner.h"
#include <QPointer>
#include <QProcess>
#include <QTimer>

void CommandRunner::run(QObject *context, const QString &program, const QStringList &args,
                        Callback done, int timeoutMs, const QString &workDir)
{
    auto *proc = new QProcess(context);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    if (!workDir.isEmpty())
        proc->setWorkingDirectory(workDir);
#ifdef Q_OS_WIN
    // Keep console programs (sc, docker, taskkill) from flashing a window.
    proc->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= 0x08000000; // CREATE_NO_WINDOW
    });
#endif
    auto finished = std::make_shared<bool>(false);
    auto finish = [proc, done, finished](CommandResult r) {
        if (*finished)
            return;
        *finished = true;
        r.output = QString::fromLocal8Bit(proc->readAll());
        proc->deleteLater();
        if (done)
            done(r);
    };

    QObject::connect(proc, &QProcess::finished, proc,
                     [finish, proc](int code, QProcess::ExitStatus status) {
        CommandResult r;
        r.started = true;
        r.exitCode = status == QProcess::NormalExit ? code : -1;
        finish(r);
    });
    QObject::connect(proc, &QProcess::errorOccurred, proc, [finish, proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            CommandResult r;
            r.output = proc->errorString();
            finish(r);
        }
    });
    QTimer::singleShot(timeoutMs, proc, [proc, finish]() {
        if (proc->state() == QProcess::NotRunning)
            return;
        proc->kill();
        CommandResult r;
        r.started = true;
        r.timedOut = true;
        finish(r);
    });
    proc->start(program, args);
}

bool CommandRunner::startDetached(const QString &program, const QStringList &args,
                                  const QString &workDir)
{
    return QProcess::startDetached(program, args, workDir);
}
