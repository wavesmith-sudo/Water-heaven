#include "appsettings.h"
#include "jellyfinadmin.h"
#include "servicelist.h"

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QPainter>
#include <QPainterPath>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSystemTrayIcon>

namespace {
// Navy tile with a yellow wave, drawn at runtime so no binary icon is needed.
QIcon makeIcon()
{
    QIcon icon;
    for (int size : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor(0x0c, 0x22, 0x44));
        p.setPen(QPen(QColor(0x29, 0xe8, 0xf2), qMax(1.0, size / 24.0)));
        const qreal r = size * 0.2;
        p.drawRoundedRect(QRectF(0.5, 0.5, size - 1, size - 1), r, r);
        QPainterPath wave;
        const qreal y = size * 0.55, a = size * 0.14;
        wave.moveTo(size * 0.14, y);
        wave.cubicTo(size * 0.3, y - 2 * a, size * 0.42, y - 2 * a, size * 0.5, y);
        wave.cubicTo(size * 0.58, y + 2 * a, size * 0.7, y + 2 * a, size * 0.86, y);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0xff, 0xd2, 0x3f), qMax(1.5, size / 9.0), Qt::SolidLine, Qt::RoundCap));
        p.drawPath(wave);
        icon.addPixmap(pm);
    }
    return icon;
}
} // namespace

// Lets QML show tray notifications and know whether a tray exists.
class Desktop : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool trayAvailable READ trayAvailable CONSTANT)
public:
    explicit Desktop(QSystemTrayIcon *tray, QObject *parent = nullptr) : QObject(parent), m_tray(tray) {}
    bool trayAvailable() const { return m_tray != nullptr; }
    Q_INVOKABLE void notify(const QString &title, const QString &message)
    {
        if (m_tray)
            m_tray->showMessage(title, message, QSystemTrayIcon::Information, 6000);
    }
private:
    QSystemTrayIcon *m_tray;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Wave Culture"));
    QApplication::setApplicationName(QStringLiteral("Server Manager"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setQuitOnLastWindowClosed(false);
    const QIcon icon = makeIcon();
    QApplication::setWindowIcon(icon);

    const bool startMinimized = app.arguments().contains(QStringLiteral("--minimized"));

    QNetworkAccessManager nam;
    ServiceList services(&nam);
    JellyfinAdmin jellyfin(&nam);
    AppSettings settings;

    QSystemTrayIcon *tray = nullptr;
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        tray = new QSystemTrayIcon(icon, &app);
        tray->setToolTip(QStringLiteral("Wave Culture Server Manager"));
    }
    Desktop desktop(tray);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("services"), &services);
    engine.rootContext()->setContextProperty(QStringLiteral("jellyfin"), &jellyfin);
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("desktop"), &desktop);
    engine.rootContext()->setContextProperty(QStringLiteral("startMinimized"),
                                             startMinimized && tray);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());

    auto showWindow = [window]() {
        window->show();
        window->raise();
        window->requestActivate();
    };
    if (tray) {
        auto *menu = new QMenu();
        QObject::connect(menu->addAction(QObject::tr("Open Server Manager")), &QAction::triggered, showWindow);
        QObject::connect(menu->addAction(QObject::tr("Refresh")), &QAction::triggered, [&]() {
            services.refreshAll();
            jellyfin.refresh();
        });
        menu->addSeparator();
        QObject::connect(menu->addAction(QObject::tr("Quit")), &QAction::triggered, &app, &QApplication::quit);
        tray->setContextMenu(menu);
        QObject::connect(tray, &QSystemTrayIcon::activated, [showWindow](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick)
                showWindow();
        });
        tray->show();
    } else {
        QApplication::setQuitOnLastWindowClosed(true);
    }
    return app.exec();
}

#include "main.moc"
