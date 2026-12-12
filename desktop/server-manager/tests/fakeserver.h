#pragma once
#include <QProcess>
#include <QTest>

// Starts tests/fake_jellyfin_admin.py on a free port.
struct FakeServer {
    QProcess proc;
    int port = 0;
    bool start()
    {
        proc.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        proc.start(QStringLiteral(PYTHON_EXE), {QStringLiteral(FAKE_JELLYFIN), QStringLiteral("0")});
        if (!proc.waitForStarted(5000))
            return false;
        for (int i = 0; i < 50 && port == 0; ++i) {
            proc.waitForReadyRead(200);
            const QByteArray line = proc.readLine().trimmed();
            if (line.startsWith("PORT "))
                port = line.mid(5).toInt();
        }
        return port > 0;
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(port); }
    ~FakeServer()
    {
        proc.kill();
        proc.waitForFinished(2000);
    }
};
