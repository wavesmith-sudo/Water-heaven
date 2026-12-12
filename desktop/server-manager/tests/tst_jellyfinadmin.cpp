#include "fakeserver.h"
#include "jellyfinadmin.h"

#include <QNetworkAccessManager>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TstJellyfinAdmin : public QObject
{
    Q_OBJECT
    FakeServer server;
    QNetworkAccessManager nam;

private slots:
    void initTestCase()
    {
        QVERIFY(server.start());
    }

    void init()
    {
        QSettings().clear();
    }

    void rejectsBadKeyAndStoresNothing()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(server.url());
        jf.saveApiKey(QStringLiteral("wrong"));
        QTRY_VERIFY(!jf.error().isEmpty());
        QVERIFY(jf.error().contains(QLatin1String("rejected")));
        QVERIFY(!jf.hasApiKey());
        QVERIFY(!QSettings().contains(QStringLiteral("secrets/jellyfinApiKey")));
    }

    void reportsUnreachableServer()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(QStringLiteral("http://127.0.0.1:1"));
        jf.saveApiKey(QStringLiteral("test-key"));
        QTRY_VERIFY(jf.error().contains(QLatin1String("Couldn't reach")));
        QVERIFY(!jf.hasApiKey());
    }

    void connectsAndLoadsEverything()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(server.url() + QStringLiteral("/")); // trailing slash is trimmed
        QCOMPARE(jf.url(), server.url());
        QSignalSpy saved(&jf, &JellyfinAdmin::keySaved);
        jf.saveApiKey(QStringLiteral("  test-key  "));
        QTRY_COMPARE(saved.count(), 1);
        QTRY_VERIFY(jf.connected());
        QVERIFY(jf.error().isEmpty());

        QCOMPARE(jf.info().value("serverName").toString(), QStringLiteral("WaveServer"));
        QCOMPARE(jf.info().value("version").toString(), QStringLiteral("10.11.5"));
        QVERIFY(jf.info().value("updateAvailable").toBool());

        QTRY_COMPARE(jf.sessions().size(), 2); // the idle phone session is not "playing"
        QCOMPARE(jf.clientCount(), 3);
        const QVariantMap ep = jf.sessions().at(0).toMap();
        QCOMPARE(ep.value("title").toString(), QStringLiteral("Wave Culture TV · S3E06 Pilot"));
        QCOMPARE(ep.value("method").toString(), QStringLiteral("Direct play"));
        QVERIFY(qAbs(ep.value("progress").toDouble() - 1.0 / 3) < 0.001);
        const QVariantMap movie = jf.sessions().at(1).toMap();
        QCOMPARE(movie.value("title").toString(), QStringLiteral("True Colors (2025)"));
        QCOMPARE(movie.value("method").toString(), QStringLiteral("Transcoding"));
        QCOMPARE(movie.value("reasons").toString(), QStringLiteral("VideoCodecNotSupported"));
        QVERIFY(movie.value("paused").toBool());

        QTRY_COMPARE(jf.libraries().size(), 2);
        QCOMPARE(jf.libraries().at(1).toMap().value("paths").toStringList().size(), 2);
        QTRY_COMPARE(jf.counts().value("MovieCount").toInt(), 212);

        // A second instance picks the stored key up again.
        JellyfinAdmin again(&nam);
        QVERIFY(again.hasApiKey());
        QCOMPARE(again.url(), server.url());
    }

    void scansAndReportsProgress()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(server.url());
        jf.saveApiKey(QStringLiteral("test-key"));
        QTRY_VERIFY(jf.connected());
        QSignalSpy notices(&jf, &JellyfinAdmin::notice);
        jf.scanLibraries();
        QTRY_VERIFY(jf.scanProgress() >= 0);
        // The fake reports 40% for a few polls, then idle.
        for (int i = 0; i < 5 && jf.scanProgress() >= 0; ++i) {
            jf.refresh();
            QTest::qWait(150);
        }
        QTRY_COMPARE(jf.scanProgress(), -1.0);
        QStringList texts;
        for (const auto &n : notices)
            texts << n.first().toString();
        QVERIFY2(texts.contains(QStringLiteral("Library scan started.")), qPrintable(texts.join('|')));
        QVERIFY2(texts.contains(QStringLiteral("Library scan finished.")), qPrintable(texts.join('|')));
    }

    void readsLogs()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(server.url());
        jf.saveApiKey(QStringLiteral("test-key"));
        QTRY_VERIFY(jf.connected());
        jf.loadLogFiles();
        QTRY_COMPARE(jf.logFiles().size(), 2);
        // Newest first.
        QCOMPARE(jf.logFiles().first().toMap().value("name").toString(), QStringLiteral("log_20261212.log"));
        jf.loadLog(QStringLiteral("log_20261212.log"));
        QTRY_VERIFY(!jf.logText().isEmpty());
        const QStringList lines = jf.logText().split('\n');
        QCOMPARE(lines.size(), 500); // trimmed to the newest 500
        QCOMPARE(lines.last(), QStringLiteral("[log_20261212.log] line 800"));
    }

    void restartAndForget()
    {
        JellyfinAdmin jf(&nam);
        jf.setUrl(server.url());
        jf.saveApiKey(QStringLiteral("test-key"));
        QTRY_VERIFY(jf.connected());
        QSignalSpy notices(&jf, &JellyfinAdmin::notice);
        jf.restartServer();
        QTRY_COMPARE(notices.count(), 1);
        QCOMPARE(notices.first().first().toString(), QStringLiteral("Jellyfin is restarting."));
        jf.forgetApiKey();
        QVERIFY(!jf.hasApiKey());
        QVERIFY(!jf.connected());
        QVERIFY(jf.sessions().isEmpty());
        QVERIFY(!JellyfinAdmin(&nam).hasApiKey());
    }

    void formatsBytes()
    {
        QCOMPARE(JellyfinAdmin::formatBytes(512), QStringLiteral("512 B"));
        QCOMPARE(JellyfinAdmin::formatBytes(3.5 * 1024 * 1024 * 1024), QStringLiteral("3.5 GB"));
        QCOMPARE(JellyfinAdmin::formatBytes(-1), QStringLiteral("?"));
    }
};

int main(int argc, char **argv)
{
    // Keep settings (and the stored key) out of the real user profile.
    QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("WaveServerManagerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("tst_jellyfinadmin"));
    TstJellyfinAdmin t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_jellyfinadmin.moc"
