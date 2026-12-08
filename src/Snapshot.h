#pragma once

#include <QString>

class MainWindow;

// `ofisindirici --snapshot <dir>` renders the main window in light and dark
// to PNG and exits. Run it with QT_QPA_PLATFORM=offscreen in CI or from an
// agent, then look at the images: it is the fastest honest check of a change.
namespace Snapshot {
int run(MainWindow &window, const QString &directory);
}
