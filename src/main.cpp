#include "DownloadManager.h"
#include "MainWindow.h"
#include "ProfileRunner.h"
#include "Snapshot.h"
#include "Theme.h"
#include "Translations.h"
#include "version.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    // High-DPI scaling is always on in Qt 6: no attributes to set.
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(u"Pars"_s);          // QSettings location
    QCoreApplication::setApplicationName(u"Pars Ofis Araçları"_s);
    QCoreApplication::setApplicationVersion(QString::fromLatin1(PARS_VERSION));

    // Fusion paints the same on every platform and honours QPalette fully,
    // which makes it the right base for a custom theme. Set it before any widget exists.
    QApplication::setStyle(QStyleFactory::create(u"Fusion"_s));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption snapshot(u"snapshot"_s,
                                      u"Ana pencerenin PNG görüntüsünü <dir> altına yaz ve çık."_s,
                                      u"dir"_s);
    parser.addOption(snapshot);
    const QCommandLineOption fetch(u"fetch"_s,
                                   u"URL’i indirip İndirilenler/Pars Ofis Araçları altına kaydet ve çık (başsız kontrol)."_s,
                                   u"url"_s);
    parser.addOption(fetch);
    const QCommandLineOption profile(u"install-profile"_s,
                                     u"Bir JSON/INI kurulum profilini arayüz açmadan çalıştır ve çık."_s,
                                     u"file"_s);
    parser.addOption(profile);
    parser.process(app);

    if (parser.isSet(profile)) {
        ProfileRunner runner;
        if (!runner.load(parser.value(profile))) {
            qCritical("Profile could not be read: %s", qPrintable(parser.value(profile)));
            return 1;
        }
        int exitCode = 0;
        bool done = false;
        QObject::connect(&runner, &ProfileRunner::finished, &app, [&](int code) {
            exitCode = code;
            done = true;
            app.exit(code);
        });
        runner.run();
        // A profile made only of dry-run steps finishes before the event loop
        // starts, where app.exit() has no effect.
        return done ? exitCode : app.exec();
    }

    if (parser.isSet(fetch)) {
        auto *manager = new DownloadManager(&app);
        QObject::connect(manager, &DownloadManager::finished, &app,
                         [&app](const QString &, const QString &path) {
                             qInfo("Downloaded: %s", qPrintable(path));
                             app.quit();
                         });
        QObject::connect(manager, &DownloadManager::stateChanged, &app,
                         [&app](const QString &, DownloadManager::State state, const QString &message) {
                             if (state == DownloadManager::State::Failed) {
                                 qCritical("Download failed: %s", qPrintable(message));
                                 app.exit(1);
                             }
                         });
        manager->start(u"fetch"_s, u"fetch"_s, QUrl(parser.value(fetch)));
        return app.exec();
    }

    if (parser.isSet(snapshot)) {
        Theme::instance()->apply(Theme::Mode::Light);
        MainWindow window;
        return Snapshot::run(window, parser.value(snapshot));
    }

    const QSettings settings;
    const int saved = settings.value(u"appearance/mode"_s, int(Theme::Mode::System)).toInt();
    Theme::instance()->apply(Theme::Mode(qBound(0, saved, 2)),
                             Theme::Palette(qBound(0, settings.value(u"appearance/palette"_s, 0).toInt(), 2)));
    applyLanguage(settings.value(u"appearance/language"_s, u"tr"_s).toString());

    // One window per user session: a second start asks the first window to
    // come forward instead of opening a second copy (or an error dialog).
    const QString serverName = u"ParsOfisAraclari-single"_s;
    QLocalSocket probe;
    probe.connectToServer(serverName);
    if (probe.waitForConnected(300)) {
        probe.write("show");
        probe.waitForBytesWritten(300);
        return 0;
    }

    // The loop rebuilds the window in-process when the language changes.
    int exitCode = 0;
    do {
        QLocalServer::removeServer(serverName);
        QLocalServer server;
        server.listen(serverName);

        MainWindow window;
        QObject::connect(&server, &QLocalServer::newConnection, &window, [&server, &window] {
            while (QLocalSocket *socket = server.nextPendingConnection()) {
                socket->readAll();
                window.showNormal();
                window.activateWindow();
                window.raise();
                socket->deleteLater();
            }
        });
        window.show();
        window.scheduleUpdateChecks();
        exitCode = app.exec();
    } while (exitCode == UiReloadExitCode);
    return exitCode;
}
