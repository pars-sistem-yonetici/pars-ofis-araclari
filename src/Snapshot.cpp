#include "Snapshot.h"

#include "MainWindow.h"
#include "Theme.h"

#include <QCoreApplication>
#include <QDir>

#include <utility>

using namespace Qt::StringLiterals;

namespace {
void settle()
{
    // Let polish, layout and paint events run before grabbing.
    for (int i = 0; i < 3; ++i) {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
}
} // namespace

int Snapshot::run(MainWindow &window, const QString &directory)
{
    if (!QDir().mkpath(directory)) {
        qCritical("Snapshot: cannot create %s", qPrintable(directory));
        return 1;
    }
    const QDir dir(directory);
    window.resize(1280, 800);     // fixed size: snapshots are comparable between runs
    window.setAnimationsEnabled(false);
    window.show();
    window.seedPreview();

    const std::pair<Theme::Mode, QString> modes[] = {
        { Theme::Mode::Light, u"light"_s },
        { Theme::Mode::Dark, u"dark"_s },
    };
    const std::pair<int, QString> pages[] = {
        { 0, u"catalog"_s },
        { 1, u"deploy"_s },
        { 4, u"iso"_s },
        { 2, u"licenses"_s },
        { 3, u"tools"_s },
        { 5, u"settings"_s },
    };
    for (const auto &[mode, modeName] : modes) {
        Theme::instance()->apply(mode);
        for (const auto &[page, pageName] : pages) {
            window.showPage(page);
            settle();
            const QString path = dir.filePath(u"ofis-indirici-"_s + pageName + u"-"_s + modeName + u".png"_s);
            if (!window.grab().save(path)) {
                qCritical("Snapshot: cannot write %s", qPrintable(path));
                return 1;
            }
            qInfo("Snapshot: %s", qPrintable(path));
        }
    }
    return 0;
}
