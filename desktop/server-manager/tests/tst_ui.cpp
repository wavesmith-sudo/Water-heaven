#include "appsettings.h"
#include "fakeserver.h"
#include "jellyfinadmin.h"
#include "managedservice.h"
#include "servicelist.h"

#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

// Stand-in for the tray bridge in main.cpp.
class Desktop : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool trayAvailable READ trayAvailable CONSTANT)
public:
    bool trayAvailable() const { return false; }
    Q_INVOKABLE void notify(const QString &, const QString &) {}
};

static QStringList g_warnings;
static void collect(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (type != QtDebugMsg && type != QtInfoMsg)
        g_warnings << msg;
    fprintf(stderr, "%s\n", qPrintable(msg));
}

class TstUi : public QObject
{
    Q_OBJECT
    QTemporaryDir tmp;
    FakeServer server;

private slots:
    void loadsEveryPageWithoutWarnings()
    {
        QVERIFY(server.start());
        const QString flag = tmp.filePath(QStringLiteral("clipper-up"));
        QFile::remove(flag);
        QFile cfg(tmp.filePath(QStringLiteral("services.json")));
        QVERIFY(cfg.open(QIODevice::WriteOnly));
        cfg.write(QJsonDocument(QJsonObject{{"services", QJsonArray{
            QJsonObject{{"id", "jellyfin"}, {"name", "Jellyfin"}, {"kind", "command"},
                        {"statusCommand", QJsonArray{"true"}}, {"startCommand", QJsonArray{"true"}},
                        {"stopCommand", QJsonArray{"true"}},
                        {"healthUrl", server.url() + "/health"}, {"openUrl", server.url()}},
            QJsonObject{{"id", "clipper"}, {"name", "Clipper"}, {"kind", "command"},
                        {"statusCommand", QJsonArray{"test", "-f", flag}},
                        {"startCommand", QJsonArray{"touch", flag}},
                        {"stopCommand", QJsonArray{"rm", "-f", flag}},
                        {"logsCommand", QJsonArray{"echo", "clipper log line"}},
                        {"openUrl", "http://localhost:5173"}},
            QJsonObject{{"id", "elsewhere"}, {"name", "Compose app"}, {"kind", "docker-compose"},
                        {"directory", tmp.filePath("not-there")}}}}}).toJson());
        cfg.close();

        QNetworkAccessManager nam;
        ServiceList services(&nam, cfg.fileName());
        JellyfinAdmin jellyfin(&nam);
        jellyfin.setUrl(server.url());
        AppSettings settings;
        Desktop desktop;

        qInstallMessageHandler(collect);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("services"), &services);
        engine.rootContext()->setContextProperty(QStringLiteral("jellyfin"), &jellyfin);
        engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
        engine.rootContext()->setContextProperty(QStringLiteral("desktop"), &desktop);
        engine.rootContext()->setContextProperty(QStringLiteral("startMinimized"), false);
        engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const QString shots = qEnvironmentVariable("SCREENSHOT_DIR");
        auto shoot = [&](const QString &name) {
            QTest::qWait(400);
            if (!shots.isEmpty())
                window->grabWindow().save(shots + "/" + name + ".png");
        };

        // Before an API key: Jellyfin pages show the setup prompt.
        QTRY_COMPARE(services.find("jellyfin")->state(), QStringLiteral("running"));
        QTRY_COMPARE(services.find("clipper")->state(), QStringLiteral("stopped"));
        shoot(QStringLiteral("0-no-key"));

        jellyfin.saveApiKey(QStringLiteral("test-key"));
        QTRY_VERIFY(jellyfin.connected());
        QTRY_COMPARE(jellyfin.sessions().size(), 2);
        QTRY_COMPARE(jellyfin.libraries().size(), 2);
        services.find("clipper")->start();
        QTRY_COMPARE(services.find("clipper")->state(), QStringLiteral("running"));
        QTRY_COMPARE(services.find("jellyfin")->health(), QStringLiteral("healthy"));

        const QStringList pages{"Overview", "Streaming", "Libraries", "Logs", "Settings"};
        for (int i = 0; i < pages.size(); ++i) {
            window->setProperty("page", pages[i]);
            if (pages[i] == QLatin1String("Logs"))
                QTest::qWait(600);
            shoot(QString::number(i + 1) + "-" + pages[i].toLower());
        }
        qInstallMessageHandler(nullptr);
        QVERIFY2(g_warnings.isEmpty(), qPrintable(g_warnings.join(QLatin1Char('\n'))));
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("WaveServerManagerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("tst_ui"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    TstUi t;
    return QTest::qExec(&t, argc, argv);
}
#include "tst_ui.moc"
