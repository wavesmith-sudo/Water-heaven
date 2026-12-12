#include "fakeserver.h"
#include "managedservice.h"
#include "servicelist.h"

#include <QDir>
#include <QFile>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class TstManagedService : public QObject
{
    Q_OBJECT
private slots:
    void parsesScQuery_data()
    {
        QTest::addColumn<QString>("output");
        QTest::addColumn<int>("exitCode");
        QTest::addColumn<QString>("state");
        QTest::newRow("running") << "SERVICE_NAME: JellyfinServer\n        TYPE               : 10  WIN32_OWN_PROCESS\n        STATE              : 4  RUNNING\n" << 0 << "running";
        QTest::newRow("stopped") << "        STATE              : 1  STOPPED\n" << 0 << "stopped";
        QTest::newRow("starting") << "        STATE              : 2  START_PENDING\n" << 0 << "starting";
        QTest::newRow("stopping") << "        STATE              : 3  STOP_PENDING\n" << 0 << "stopping";
        QTest::newRow("missing") << "[SC] EnumQueryServicesStatus:OpenService FAILED 1060:\n\nThe specified service does not exist as an installed service.\n" << 1060 << "missing";
        QTest::newRow("garbage") << "something else" << 1 << "unknown";
    }
    void parsesScQuery()
    {
        QFETCH(QString, output);
        QFETCH(int, exitCode);
        QFETCH(QString, state);
        QCOMPARE(ManagedService::parseScState(output, exitCode), state);
    }

    void parsesComposePs()
    {
        // Compose v2.21+ prints one JSON object per line.
        const QString ndjson = QStringLiteral(
            "{\"Name\":\"clipper-web-1\",\"State\":\"running\"}\n"
            "{\"Name\":\"clipper-api-1\",\"State\":\"exited\"}\n");
        QCOMPARE(ManagedService::parseComposePs(ndjson), qMakePair(1, 2));
        // Older Compose prints one JSON array.
        const QString array = QStringLiteral(
            "[{\"Name\":\"a\",\"State\":\"running\"},{\"Name\":\"b\",\"State\":\"running\"}]");
        QCOMPARE(ManagedService::parseComposePs(array), qMakePair(2, 2));
        QCOMPARE(ManagedService::parseComposePs(QString()), qMakePair(0, 0));
    }

    void commandServiceLifecycle()
    {
#ifdef Q_OS_WIN
        QSKIP("Uses sh scripts");
#endif
        QTemporaryDir dir;
        const QString flag = dir.filePath(QStringLiteral("up"));
        const QJsonObject cfg{
            {"id", "fake"}, {"name", "Fake"}, {"kind", "command"},
            {"statusCommand", QJsonArray{"test", "-f", flag}},
            {"startCommand", QJsonArray{"touch", flag}},
            {"stopCommand", QJsonArray{"rm", "-f", flag}},
            {"logsCommand", QJsonArray{"echo", "hello from logs"}}};
        ManagedService svc(cfg, nullptr);
        QVERIFY(svc.canControl());
        QVERIFY(svc.hasLogs());

        svc.refresh();
        QTRY_COMPARE(svc.state(), QStringLiteral("stopped"));

        svc.start();
        QVERIFY(svc.busy());
        QTRY_VERIFY(!svc.busy());
        QTRY_COMPARE(svc.state(), QStringLiteral("running"));
        QVERIFY(QFile::exists(flag));

        // No restartCommand, so restart runs stop then start.
        svc.restart();
        QTRY_VERIFY(!svc.busy());
        QTRY_COMPARE(svc.state(), QStringLiteral("running"));

        QSignalSpy logs(&svc, &ManagedService::logsReady);
        svc.fetchLogs(50);
        QTRY_COMPARE(logs.count(), 1);
        QVERIFY(logs.first().first().toString().contains(QLatin1String("hello from logs")));

        svc.stop();
        QTRY_VERIFY(!svc.busy());
        QTRY_COMPARE(svc.state(), QStringLiteral("stopped"));
        QVERIFY(!QFile::exists(flag));
    }

    void failedActionIsReported()
    {
#ifdef Q_OS_WIN
        QSKIP("Uses sh scripts");
#endif
        const QJsonObject cfg{{"id", "bad"}, {"name", "Bad"}, {"kind", "command"},
                              {"statusCommand", QJsonArray{"false"}},
                              {"startCommand", QJsonArray{"sh", "-c", "echo port 8096 in use; exit 3"}}};
        ManagedService svc(cfg, nullptr);
        QSignalSpy failed(&svc, &ManagedService::actionFailed);
        svc.start();
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(failed.first().first().toString().contains(QLatin1String("port 8096 in use")));
        QTRY_COMPARE(svc.state(), QStringLiteral("stopped"));
    }

    void rejectsUnsafeNames()
    {
        const QJsonObject cfg{{"id", "x"}, {"kind", "windows-service"},
                              {"service", "Jellyfin'; Remove-Item C:\\ -Recurse; '"}};
        ManagedService svc(cfg, nullptr);
        QVERIFY(!svc.canControl());
        svc.start(); // must do nothing
        QVERIFY(!svc.busy());
    }

    void healthCheck()
    {
        FakeServer server;
        QVERIFY(server.start());
        QNetworkAccessManager nam;
        ManagedService up(QJsonObject{{"id", "a"}, {"kind", "command"},
                                      {"statusCommand", QJsonArray{"true"}},
                                      {"healthUrl", server.url() + "/health"}}, &nam);
        ManagedService down(QJsonObject{{"id", "b"}, {"kind", "command"},
                                        {"statusCommand", QJsonArray{"true"}},
                                        {"healthUrl", server.url() + "/nothing-here"}}, &nam);
        up.refresh();
        down.refresh();
        QTRY_COMPARE(up.health(), QStringLiteral("healthy"));
        QTRY_COMPARE(down.health(), QStringLiteral("down"));
    }

    void serviceListWritesDefaultsAndReloads()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("sub/services.json"));
        ServiceList list(nullptr, path);
        QVERIFY(QFile::exists(path));
        QVERIFY(list.loadError().isEmpty());
        QVERIFY(list.find(QStringLiteral("jellyfin")));

        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(QJsonDocument(QJsonObject{{"services", QJsonArray{
            QJsonObject{{"id", "one"}, {"name", "One"}, {"kind", "command"}, {"statusCommand", QJsonArray{"true"}}},
            QJsonObject{{"id", "two"}, {"name", "Two"}, {"kind", "docker-compose"}, {"directory", dir.filePath("nope")}}}}})
                    .toJson());
        f.close();
        QSignalSpy changed(&list, &ServiceList::servicesChanged);
        list.reload();
        QCOMPARE(changed.count(), 1);
        QCOMPARE(list.services().size(), 2);
        QTRY_COMPARE(list.find(QStringLiteral("two"))->state(), QStringLiteral("missing"));

        // Picking a folder in the UI rewrites that one field and reloads.
        QDir().mkpath(dir.filePath("clipper"));
        QVERIFY(list.setServiceField("two", "directory", QUrl::fromLocalFile(dir.filePath("clipper")).toString()));
        QVERIFY(!list.setServiceField("nobody", "directory", "x"));
        QTRY_COMPARE(list.find(QStringLiteral("two"))->target(),
                     QDir::toNativeSeparators(dir.filePath("clipper")));
        QCOMPARE(list.find(QStringLiteral("one"))->name(), QStringLiteral("One"));

        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("{ \"services\": [ oops ");
        f.close();
        list.reload();
        QVERIFY(!list.loadError().isEmpty());
        QCOMPARE(list.services().size(), 0);
    }
};

QTEST_GUILESS_MAIN(TstManagedService)
#include "tst_managedservice.moc"
