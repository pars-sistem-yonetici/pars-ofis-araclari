#include "MainWindow.h"

#include "DeployPage.h"
#include "DetailPane.h"
#include "DownloadsPage.h"
#include "FileVerify.h"
#include "InstallerArgs.h"
#include "DownloadManager.h"
#include "DownloadRow.h"
#include "Icons.h"
#include "InstalledApps.h"
#include "IsoPage.h"
#include "Leftovers.h"
#include "LicensePage.h"
#include "OfficeProducts.h"
#include "Program.h"
#include "ProgramDelegate.h"
#include "ProgramModel.h"
#include "SettingsPage.h"
#include "TitleBar.h"
#include "ToolsPage.h"
#include "Ui.h"
#include "UpdateChecker.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEasingCurve>
#include <QEvent>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QFutureWatcher>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QSettings>
#include <QSharedPointer>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <functional>
#include <utility>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <windowsx.h>
#endif

using namespace Qt::StringLiterals;

namespace {

QLabel *label(const QString &text, const char *role)
{
    auto *widget = new QLabel(text);
    widget->setProperty("role", QString::fromLatin1(role));   // styled as QLabel[role="..."]
    return widget;
}

QString psQuote(const QString &value)
{
    QString escaped = value;
    escaped.replace(u'\'', u"''"_s);
    return u"'"_s + escaped + u"'"_s;
}

QString sha256OfFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

// Lists the leftovers of an uninstalled program with check boxes; returns the
// ones the user wants removed (empty when cancelled).
QList<LeftoverItem> askLeftovers(QWidget *parent, const QList<LeftoverItem> &items)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QCoreApplication::translate("MainWindow", "Kalan kayıt ve veriler"));
    dialog.resize(680, 380);

    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(QCoreApplication::translate(
        "MainWindow", "Kaldırma sonrası programa ait şu kayıt ve veriler kaldı. Silinecekleri işaretleyin:"));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *list = new QListWidget;
    for (int i = 0; i < items.size(); ++i) {
        auto *entry = new QListWidgetItem(leftoverDescription(items.at(i)), list);
        entry->setFlags(entry->flags() | Qt::ItemIsUserCheckable);
        entry->setCheckState(Qt::Checked);
        entry->setData(Qt::UserRole, i);
    }
    layout->addWidget(list, 1);
    auto *buttons = new QDialogButtonBox;
    auto *remove = buttons->addButton(QCoreApplication::translate("MainWindow", "Sil"),
                                     QDialogButtonBox::DestructiveRole);
    buttons->addButton(QCoreApplication::translate("MainWindow", "İptal"), QDialogButtonBox::RejectRole);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(remove, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return {};
    QList<LeftoverItem> chosen;
    for (int row = 0; row < list->count(); ++row) {
        const QListWidgetItem *entry = list->item(row);
        if (entry->checkState() == Qt::Checked)
            chosen.append(items.at(entry->data(Qt::UserRole).toInt()));
    }
    return chosen;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_model(new ProgramModel(this))
    , m_proxy(new ProgramFilterProxy(this))
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);   // the title bar is ours
    setWindowTitle(tr("Pars Ofis Araçları"));
    setWindowIcon(QIcon(u":/icons/app.png"_s));
    // The smallest size at which the sidebar, list and detail pane still work.
    setMinimumSize(1000, 640);

    m_proxy->setSourceModel(m_model);
    m_proxy->setSortRole(ProgramModel::PopularityRole);
    m_proxy->sort(0, Qt::DescendingOrder);
    loadCustomPrograms();
    loadRemotePrograms();

    m_manager = new DownloadManager(this);
    connect(m_manager, &DownloadManager::progress, this,
            [this](const QString &key, qint64 received, qint64 total) {
                if (DownloadRow *row = m_downloadRows.value(key)) {
                    if (total > 0) {
                        row->setProgress(int(received * 100 / total), motionAllowed());
                        row->setStatusText(tr("%1 / %2").arg(DownloadManager::formatBytes(received),
                                                            DownloadManager::formatBytes(total)));
                    } else {
                        row->setStatusText(tr("%1 indirildi").arg(DownloadManager::formatBytes(received)));
                    }
                }
            });
    connect(m_manager, &DownloadManager::stateChanged, this,
            [this](const QString &key, DownloadManager::State state, const QString &message) {
                if (DownloadRow *row = m_downloadRows.value(key)) {
                    switch (state) {
                    case DownloadManager::State::Queued:
                        row->setQueued();
                        break;
                    case DownloadManager::State::Running:
                        row->setPaused(false);
                        break;
                    case DownloadManager::State::Paused:
                        row->setPaused(true);
                        break;
                    case DownloadManager::State::Done:
                        row->setDone();
                        break;
                    case DownloadManager::State::Failed:
                        row->setFailed(message);
                        break;
                    case DownloadManager::State::Cancelled:
                        break;
                    }
                }
                updateTrayHeader();
                saveDownloadSession();
            });
    connect(m_manager, &DownloadManager::finished, this,
            [this](const QString &key, const QString &path) {
                if (key == u"update"_s && m_updatePending) {
                    m_updatePending = false;
                    applyUpdate(path);
                }
                if (key == u"update-portable"_s && !m_updatePortableSha256.isEmpty()) {
                    // Reuse the generic post-download verification for the package.
                    m_customHashes.insert(key, m_updatePortableSha256);
                    m_updatePortableSha256.clear();
                }
                if (DownloadRow *row = m_downloadRows.value(key))
                    row->setLocalFile(path);
                if (m_silentInstalls.take(key))
                    runSilentInstall(key, path);
                statusBar()->showMessage(tr("İndirildi: %1").arg(QDir::toNativeSeparators(path)), 6000);
                QSettings settings;
                QJsonArray history = QJsonDocument::fromJson(settings.value(u"downloads/history"_s).toString().toUtf8()).array();
                QJsonObject entry;
                entry.insert(u"name"_s, QFileInfo(path).fileName());
                entry.insert(u"path"_s, path);
                entry.insert(u"date"_s, QDateTime::currentDateTime().toString(Qt::ISODate));
                // What the history page needs to download the file again later:
                // the direct link we used, or the catalog id to resolve it.
                const QString customUrl = m_customUrls.value(key);
                const QString sourceUrl = customUrl.isEmpty() ? downloadUrlFor(key) : customUrl;
                if (!sourceUrl.isEmpty())
                    entry.insert(u"url"_s, sourceUrl);
                if (m_model->programById(key))
                    entry.insert(u"id"_s, key);
                history.prepend(entry);
                while (history.size() > 25)
                    history.removeLast();
                settings.setValue(u"downloads/history"_s,
                                  QString::fromUtf8(QJsonDocument(history).toJson(QJsonDocument::Compact)));
                if (m_downloadsPage && m_downloadsPage->isVisible())
                    m_downloadsPage->reload();
                if (m_trayIcon) {
                    m_trayIcon->showMessage(tr("İndirme tamamlandı"),
                                            QFileInfo(path).fileName(),
                                            QSystemTrayIcon::Information, 4000);
                }

                // Verify (or at least fingerprint) the file off the GUI thread.
                auto *watcher = new QFutureWatcher<QString>(this);
                connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, key, path] {
                    const QString actual = watcher->result();
                    watcher->deleteLater();
                    if (actual.isEmpty())
                        return;
                    DownloadRow *row = m_downloadRows.value(key);
                    const QString expected = m_customHashes.value(key);
                    const bool mismatch = !expected.isEmpty() && actual.compare(expected, Qt::CaseInsensitive) != 0;
                    if (mismatch) {
                        if (row)
                            row->setFailed(tr("SHA-256 uyuşmuyor"));
                        statusBar()->showMessage(tr("Dosya doğrulanamadı: %1").arg(QFileInfo(path).fileName()), 8000);
                        if (key == u"update-portable"_s) {
                            QFile::remove(path);
                            QMessageBox::critical(this, tr("Güncelleme"),
                                                  tr("SHA-256 doğrulaması başarısız: paket bozuk veya değiştirilmiş. Dosya silinecek."));
                        }
                        return;
                    }
                    if (!expected.isEmpty()) {
                        if (row)
                            row->setStatusText(tr("Doğrulandı (SHA-256)"));
                        statusBar()->showMessage(tr("SHA-256 doğrulandı: %1").arg(QFileInfo(path).fileName()), 6000);
                    } else {
                        if (row) {
                            row->setStatusText(tr("SHA-256 hesaplandı"));
                            row->setToolTip(actual);
                        }
                        statusBar()->showMessage(tr("SHA-256: %1").arg(actual), 8000);
                    }
                    if (key == u"update-portable"_s) {
                        if (QMessageBox::question(this, tr("Güncelleme"),
                                                  tr("Taşınabilir güncelleme indirildi:\n%1\n\nZip dosyasını açıp uygulama klasörünün üzerine kopyalayın. Klasör açılsın mı?")
                                                      .arg(QDir::toNativeSeparators(path)))
                            == QMessageBox::Yes)
                            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
                    }
                });
                watcher->setFuture(QtConcurrent::run(sha256OfFile, path));
            });

    buildUi();

    m_titleBar = new TitleBar;
    setMenuWidget(m_titleBar);
    connect(m_titleBar, &TitleBar::minimizeRequested, this, &QWidget::showMinimized);
    connect(m_titleBar, &TitleBar::maximizeRequested, this, [this] {
        if (isMaximized())
            showNormal();
        else
            showMaximized();
    });
    connect(m_titleBar, &TitleBar::closeRequested, this, &QWidget::close);

    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        m_trayIcon = new QSystemTrayIcon(QIcon(u":/icons/app.png"_s), this);
        m_trayIcon->setToolTip(tr("Pars Ofis Araçları"));
        auto *trayMenu = new QMenu(this);
        trayMenu->addAction(tr("Göster"), this, [this] {
            showNormal();
            activateWindow();
        });
        trayMenu->addAction(tr("Çıkış"), this, &QWidget::close);
        m_trayIcon->setContextMenu(trayMenu);
        m_trayIcon->show();
    }

    auto *find = new QAction(this);
    find->setShortcut(QKeySequence::Find);
    addAction(find);
    connect(find, &QAction::triggered, this, [this] {
        if (QPushButton *button = m_categoryButtons.value(m_selectedCategory))
            button->setChecked(true);
        m_pages->setCurrentIndex(0);
        fadeIn(m_catalogPage);
        m_proxy->setInstalledOnly(m_selectedCategory == -2);
        m_proxy->setCategory(m_selectedCategory >= 0 ? m_selectedCategory : -1);
        updateContentState();
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });

    auto *palette = new QAction(this);
    palette->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    addAction(palette);
    connect(palette, &QAction::triggered, this, &MainWindow::showCommandPalette);

    updateContentState();   // fills the count and selects the first program
    restoreDownloadSession();
    statusBar()->showMessage(tr("Hazır"));

    // A theme switch restyles every widget at once; a short fade hides the
    // hard repaint. The entry fade gives the window the same soft start.
    connect(Theme::instance(), &Theme::changed, this, [this] { fadeIn(centralWidget()); });
    QTimer::singleShot(0, this, [this] { fadeIn(centralWidget()); });

    // A language change exits the event loop with UiReloadExitCode; keep the
    // download session and window geometry across that rebuild.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        saveDownloadSession();
        QSettings settings;
        settings.setValue(u"window/geometry"_s, saveGeometry());
    });

    // Come back where the user left off.
    const QSettings settings;
    if (!restoreGeometry(settings.value(u"window/geometry"_s).toByteArray()))
        resize(1280, 800);
}

MainWindow::~MainWindow()
{
    // Child processes emit signals from their destructor; disconnect them all
    // before the widgets around them are destroyed, or the handlers run on
    // half-destroyed pages (a crash at exit, intermittently).
    const QList<QProcess *> processes = findChildren<QProcess *>();
    for (QProcess *process : processes) {
        process->disconnect();
        process->kill();
    }
}

void MainWindow::buildUi()
{
    auto *central = new QWidget;
    central->setObjectName(u"central"_s);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(buildSidebar());
    root->addWidget(buildContent(), 1);      // the content takes every spare pixel
    setCentralWidget(central);
}

QWidget *MainWindow::buildSidebar()
{
    auto *sidebar = new QFrame;
    sidebar->setObjectName(u"sidebar"_s);
    sidebar->setFixedWidth(Metrics::SidebarWidth);

    auto *layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceLg, Metrics::SpaceMd, Metrics::SpaceMd);
    layout->setSpacing(Metrics::SpaceSm);

    auto *brand = new QLabel(tr("Pars Ofis Araçları"));
    brand->setObjectName(u"brand"_s);
    auto *brandSub = new QLabel(tr("Office dağıtım ve indirme"));
    brandSub->setObjectName(u"brandSub"_s);
    layout->addWidget(brand);
    layout->addWidget(brandSub);
    layout->addSpacing(Metrics::SpaceMd);

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    const auto addSection = [layout](const QString &text) {
        auto *section = new QLabel(text);
        section->setProperty("role", u"section"_s);
        section->setContentsMargins(Metrics::SpaceSm, Metrics::SpaceSm, 0, 0);
        layout->addWidget(section);
    };
    const auto addNavButton = [this, layout](const QString &text, const QString &iconName) {
        auto *button = new QPushButton(text);
        button->setCheckable(true);
        button->setProperty("variant", u"nav"_s);
        button->setIcon(themedIcon(iconName));
        button->setIconSize({ 16, 16 });
        button->setCursor(Qt::PointingHandCursor);
        m_navGroup->addButton(button);
        layout->addWidget(button);
        return button;
    };

    addSection(tr("Kitaplık"));
    const std::pair<int, QString> categories[] = {
        { -1, tr("Tümü") },
        { -2, tr("Kurulu") },
        { int(Program::Category::Microsoft), tr("Microsoft Office") },
        { int(Program::Category::Office), tr("Ofis Paketleri") },
        { int(Program::Category::Pdf), tr("PDF ve Belgeler") },
        { int(Program::Category::Utility), tr("Yardımcı Araçlar") },
    };
    const QString categoryIcons[] = { u"grid"_s, u"check"_s, u"microsoft"_s, u"package"_s, u"file"_s, u"wrench"_s };
    int categoryIndex = 0;
    for (const auto &[category, name] : categories) {
        QPushButton *button = addNavButton(name, categoryIcons[categoryIndex++]);
        m_categoryButtons.insert(category, button);
        connect(button, &QPushButton::clicked, this, [this, category] {
            m_selectedCategory = category;
            m_proxy->setInstalledOnly(category == -2);
            m_proxy->setCategory(category >= 0 ? category : -1);
            m_pages->setCurrentIndex(0);
            fadeIn(m_catalogPage);
            updateContentState();
        });
    }

    addSection(tr("Office araçları"));
    const std::pair<int, QString> tools[] = {
        { 1, tr("Dağıtım oluştur") },
        { 4, tr("ISO indir") },
        { 2, tr("Lisanslar") },
        { 3, tr("Araçlar") },
    };
    const QString toolIcons[] = { u"sliders"_s, u"disc"_s, u"key"_s, u"wrench"_s };
    int toolIndex = 0;
    for (const auto &[page, name] : tools) {
        QPushButton *button = addNavButton(name, toolIcons[toolIndex++]);
        m_toolButtons.insert(page, button);
        connect(button, &QPushButton::clicked, this, [this, page] {
            m_pages->setCurrentIndex(page);
            fadeIn(m_pages->widget(page));
        });
    }

    addSection(tr("İndirilenler"));
    QPushButton *history = addNavButton(tr("İndirme geçmişi"), u"download"_s);
    m_toolButtons.insert(6, history);
    connect(history, &QPushButton::clicked, this, [this] {
        m_downloadsPage->reload();
        m_pages->setCurrentIndex(6);
        fadeIn(m_downloadsPage);
    });

    addSection(tr("Ayarlar"));
    QPushButton *settings = addNavButton(tr("Ayarlar"), u"settings"_s);
    m_toolButtons.insert(5, settings);
    connect(settings, &QPushButton::clicked, this, [this] {
        m_pages->setCurrentIndex(5);
        fadeIn(m_settingsPage);
    });

    m_categoryButtons.value(-1)->setChecked(true);

    layout->addStretch(1);

    auto *folderCaption = new QLabel(tr("İndirme klasörü"));
    folderCaption->setProperty("role", u"meta"_s);
    auto *folder = new QLabel(QDir::toNativeSeparators(DownloadManager::downloadDirectory()));
    folder->setObjectName(u"downloadPath"_s);
    m_downloadPath = folder;
    folder->setWordWrap(true);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSizeF(mono.pointSizeF() * 0.9);
    folder->setFont(mono);
    auto *openFolder = uiButton(tr("Klasörü aç"));
    openFolder->setIcon(themedIcon(u"drive"_s));
    connect(openFolder, &QPushButton::clicked, this, [] { DownloadManager::openDownloadDirectory(); });
    layout->addWidget(folderCaption);
    layout->addWidget(folder);
    layout->addWidget(openFolder, 0, Qt::AlignLeft);

    auto *version = new QLabel(u"v"_s + QCoreApplication::applicationVersion());
    version->setProperty("role", u"meta"_s);
    layout->addWidget(version);

    return sidebar;
}

QWidget *MainWindow::buildContent()
{
    auto *column = new QWidget;
    auto *root = new QVBoxLayout(column);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_catalogPage = buildCatalogPage();
    m_deployPage = new DeployPage;
    m_isoPage = new IsoPage;
    m_licensePage = new LicensePage;
    m_toolsPage = new ToolsPage;
    m_downloadsPage = new DownloadsPage;
    m_settingsPage = new SettingsPage;

    m_pages = new QStackedWidget;
    m_pages->addWidget(m_catalogPage);   // 0
    m_pages->addWidget(m_deployPage);    // 1
    m_pages->addWidget(m_licensePage);   // 2
    m_pages->addWidget(m_toolsPage);     // 3
    m_pages->addWidget(m_isoPage);       // 4
    m_pages->addWidget(m_settingsPage);  // 5
    m_pages->addWidget(m_downloadsPage); // 6

    connect(m_deployPage, &DeployPage::downloadRequested, this,
            [this](const QString &name, int sizeMB) {
                enqueueDownload(u"odt"_s, name, QUrl(officeDeploymentToolUrl()), sizeMB);
            });
    connect(m_isoPage, &IsoPage::downloadRequested, this,
            [this](const QString &name, int sizeMB) {
                enqueueDownload(u"odt"_s, name, QUrl(officeDeploymentToolUrl()), sizeMB);
            });
    connect(m_deployPage, &DeployPage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_isoPage, &IsoPage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_settingsPage, &SettingsPage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_settingsPage, &SettingsPage::remoteCatalogUpdated, this, &MainWindow::loadRemotePrograms);
    connect(m_settingsPage, &SettingsPage::downloadFolderChanged, this, [this](const QString &path) {
        if (m_downloadPath)
            m_downloadPath->setText(QDir::toNativeSeparators(path));
    });
    connect(m_settingsPage, &SettingsPage::checkUpdatesRequested, this, [this] { checkForUpdates(true); });
    connect(m_settingsPage, &SettingsPage::updateIntervalChanged, this, [this] { scheduleUpdateChecks(false); });
    connect(m_settingsPage, &SettingsPage::downloadSettingsChanged, this, [this] { m_manager->applyNetworkSettings(); });
    connect(m_licensePage, &LicensePage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_toolsPage, &ToolsPage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_downloadsPage, &DownloadsPage::statusMessage, this, [this](const QString &message) {
        statusBar()->showMessage(message, 4000);
    });
    connect(m_downloadsPage, &DownloadsPage::redownloadRequested, this,
            [this](const QString &id, const QString &url, const QString &name) {
                if (!url.isEmpty())
                    enqueueDownload(u"history:"_s + url, name, QUrl(url), 0);
                else if (!id.isEmpty())
                    startDownload(id);
            });

    root->addWidget(m_pages, 1);
    root->addWidget(buildTray());
    return column;
}

QWidget *MainWindow::buildCatalogPage()
{
    auto *page = new QWidget;
    page->setObjectName(u"page"_s);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    layout->setSpacing(Metrics::SpaceLg);

    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Program ara"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(themedIcon(u"search"_s), QLineEdit::LeadingPosition);
    m_search->setMaximumWidth(260);
    m_search->setAccessibleName(tr("Program ara"));
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_proxy->setQuery(text);
        updateContentState();
    });

    m_sort = new QComboBox;
    m_sort->addItem(tr("Önerilen"));
    m_sort->addItem(tr("İsme göre (A–Z)"));
    m_sort->addItem(tr("Boyut (küçükten büyüğe)"));
    m_sort->setMaximumWidth(190);
    m_sort->setAccessibleName(tr("Sıralama"));
    connect(m_sort, &QComboBox::currentIndexChanged, this, [this](int index) {
        switch (index) {
        case 1:
            m_proxy->setSortRole(Qt::DisplayRole);
            m_proxy->sort(0, Qt::AscendingOrder);
            break;
        case 2:
            m_proxy->setSortRole(ProgramModel::SizeRole);
            m_proxy->sort(0, Qt::AscendingOrder);
            break;
        default:
            m_proxy->setSortRole(ProgramModel::PopularityRole);
            m_proxy->sort(0, Qt::DescendingOrder);
            break;
        }
        updateContentState();
    });

    auto *header = new QHBoxLayout;
    header->setSpacing(Metrics::SpaceMd);
    auto *catalogIcon = new QLabel;
    catalogIcon->setPixmap(themedIcon(u"package"_s).pixmap(20, 20));
    header->addWidget(catalogIcon);
    header->addWidget(label(tr("Ofis yazılımları"), "title"));
    m_count = label(QString(), "muted");
    header->addWidget(m_count);
    header->addStretch(1);
    header->addWidget(m_search);
    header->addWidget(m_sort);

    auto *bulk = new QPushButton(tr("Toplu indir"));
    bulk->setIcon(themedIcon(u"download"_s));
    bulk->setToolTip(tr("Listelenen programlardan doğrudan bağlantısı olanları indir"));
    connect(bulk, &QPushButton::clicked, this, [this] {
        int started = 0;
        int skipped = 0;
        for (int row = 0; row < m_proxy->rowCount(); ++row) {
            const QString id = m_proxy->index(row, 0).data(ProgramModel::IdRole).toString();
            const QString custom = m_customUrls.value(id);
            const QString url = custom.isEmpty() ? downloadUrlFor(id) : custom;
            if (url.isEmpty()) {
                ++skipped;
                continue;
            }
            startDownload(id);
            ++started;
        }
        statusBar()->showMessage(tr("%1 program indirme listesine eklendi; %2 program atlandı (resmi sayfa gerekli)")
                                     .arg(started).arg(skipped), 5000);
    });
    header->addWidget(bulk);

    auto *bulkInstall = new QPushButton(tr("Toplu kur"));
    bulkInstall->setIcon(themedIcon(u"check"_s));
    bulkInstall->setToolTip(tr("Listelenen programları winget ile sırayla kur"));
    connect(bulkInstall, &QPushButton::clicked, this, [this] {
        QStringList ids;
        for (int row = 0; row < m_proxy->rowCount(); ++row) {
            const QString id = m_proxy->index(row, 0).data(ProgramModel::IdRole).toString();
            const QString winget = wingetIdFor(id);
            if (!winget.isEmpty() && !ids.contains(winget))
                ids.append(winget);
        }
        if (ids.isEmpty()) {
            statusBar()->showMessage(tr("Listede winget paketi olan program yok"), 4000);
            return;
        }
        if (QMessageBox::question(this, tr("Toplu kurulum"),
                                  tr("%1 program winget ile sırayla kurulacak. Devam edilsin mi?").arg(ids.size()))
            != QMessageBox::Yes)
            return;
        installWithWinget(ids);
    });
    header->addWidget(bulkInstall);

    m_updateAll = new QPushButton(tr("Tümünü güncelle"));
    m_updateAll->setIcon(themedIcon(u"download"_s));
    m_updateAll->setToolTip(tr("Kurulu sürümü eskimiş tüm programları winget ile sırayla güncelle"));
    m_updateAll->setEnabled(false);
    connect(m_updateAll, &QPushButton::clicked, this, [this] {
        QStringList ids;
        QStringList skipped;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QModelIndex index = m_model->index(row, 0);
            if (!index.data(ProgramModel::UpdateAvailableRole).toBool())
                continue;
            const QString winget = wingetIdFor(index.data(ProgramModel::IdRole).toString());
            if (winget.isEmpty())
                skipped.append(index.data(Qt::DisplayRole).toString());
            else if (!ids.contains(winget))
                ids.append(winget);
        }
        if (ids.isEmpty()) {
            QMessageBox::information(this, tr("Toplu güncelleme"),
                                     skipped.isEmpty()
                                         ? tr("Güncellenecek program yok.")
                                         : tr("Güncellenecek programların winget paketi yok: %1").arg(skipped.join(u", "_s)));
            return;
        }
        QString question = tr("%1 program winget ile sırayla güncellenecek. Devam edilsin mi?").arg(ids.size());
        if (!skipped.isEmpty())
            question += u"\n\n"_s + tr("winget paketi olmayanlar atlanacak: %1").arg(skipped.join(u", "_s));
        if (QMessageBox::question(this, tr("Toplu güncelleme"), question) != QMessageBox::Yes)
            return;
        installWithWinget(ids, true, true);
    });
    header->addWidget(m_updateAll);
    connect(m_model, &QAbstractItemModel::dataChanged, this, [this] { updateBulkUpdateState(); });
    connect(m_model, &QAbstractItemModel::rowsInserted, this, [this] { updateBulkUpdateState(); });
    connect(m_model, &QAbstractItemModel::modelReset, this, [this] { updateBulkUpdateState(); });

    auto *addProgram = new QPushButton(tr("Program ekle"));
    addProgram->setIcon(themedIcon(u"plus"_s));
    connect(addProgram, &QPushButton::clicked, this, &MainWindow::addCustomProgram);
    header->addWidget(addProgram);

    layout->addLayout(header);

    m_list = new QListView;
    m_list->setObjectName(u"programList"_s);
    m_list->setModel(m_proxy);
    m_list->setItemDelegate(new ProgramDelegate(m_list));
    m_list->setMouseTracking(true);                 // ::item:hover needs it
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setUniformItemSizes(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setAccessibleName(tr("Program listesi"));
    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex &current) {
                if (!current.isValid())
                    return;
                const QModelIndex source = m_proxy->mapToSource(current);
                const Program &program = m_model->programAt(source.row());
                m_detail->setProgram(program);
                const QString custom = m_customUrls.value(program.id);
                m_detail->setDownloadUrl(custom.isEmpty() ? downloadUrlFor(program.id) : custom);
                m_detail->setInstalledStatus(current.data(ProgramModel::InstalledRole).toString());
                m_detail->setUpdateAvailable(current.data(ProgramModel::UpdateAvailableRole).toBool());
                m_detail->setUninstallAvailable(!current.data(ProgramModel::InstalledRole).toString().isEmpty());
                fadeIn(m_detail);   // the pane's content changes as a whole, so cross-fade it
            });
    connect(m_list, &QListView::activated, this, [this](const QModelIndex &index) {
        if (index.isValid())
            startDownload(index.data(ProgramModel::IdRole).toString());
    });

    m_emptyPanel = new QFrame;
    m_emptyPanel->setObjectName(u"emptyPanel"_s);
    auto *emptyLayout = new QVBoxLayout(m_emptyPanel);
    emptyLayout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    emptyLayout->setSpacing(Metrics::SpaceSm);
    emptyLayout->addStretch(1);
    auto *emptyTitle = label(tr("Sonuç bulunamadı"), "heading");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto *emptyText = label(tr("Aramanla eşleşen program yok. Farklı bir kelime dene veya tüm kategorilere dön."), "muted");
    emptyText->setAlignment(Qt::AlignCenter);
    emptyText->setWordWrap(true);
    emptyText->setMaximumWidth(420);
    auto *reset = new QPushButton(tr("Filtreleri temizle"));
    reset->setProperty("variant", u"primary"_s);
    connect(reset, &QPushButton::clicked, this, [this] {
        m_search->clear();
        m_selectedCategory = -1;
        m_proxy->setInstalledOnly(false);
        m_proxy->setCategory(-1);
        if (QPushButton *button = m_categoryButtons.value(-1))
            button->setChecked(true);
        m_pages->setCurrentIndex(0);
        updateContentState();
        m_search->setFocus();
    });
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyText, 0, Qt::AlignHCenter);
    emptyLayout->addWidget(reset, 0, Qt::AlignHCenter);
    emptyLayout->addStretch(1);

    m_stack = new QStackedWidget;
    m_stack->setMinimumWidth(340);
    m_stack->addWidget(m_list);
    m_stack->addWidget(m_emptyPanel);

    m_detail = new DetailPane;
    m_detail->setWingetAvailable(!QStandardPaths::findExecutable(u"winget.exe"_s).isEmpty());
    connect(m_detail, &DetailPane::wingetRequested, this, [this](const QString &packageId) {
        installWithWinget({ packageId });
    });
    connect(m_detail, &DetailPane::uninstallRequested, this, &MainWindow::uninstallProgram);
    connect(m_detail, &DetailPane::downloadRequested, this,
            [this](const QString &id, bool silent) { startDownload(id, silent); });
    connect(m_detail, &DetailPane::siteRequested, this, [this](const QString &url) {
        QDesktopServices::openUrl(QUrl(url));
    });
    connect(m_detail, &DetailPane::officeSetupRequested, this,
            [this](const QString &productId, const QString &languageId, bool x64) {
                m_isoPage->configure(productId, languageId, x64);
                m_pages->setCurrentIndex(4);
                fadeIn(m_isoPage);
                if (QPushButton *button = m_toolButtons.value(4))
                    button->setChecked(true);
                statusBar()->showMessage(tr("ISO indir sayfasında dil ve mimari hazır"), 4000);
            });
    connect(m_detail, &DetailPane::officeInstallRequested, this,
            [this](const QString &productId, const QString &languageId, bool x64) {
                m_isoPage->configure(productId, languageId, x64);
                m_pages->setCurrentIndex(4);
                fadeIn(m_isoPage);
                if (QPushButton *button = m_toolButtons.value(4))
                    button->setChecked(true);
                m_isoPage->startInstall();
            });

    auto *body = new QHBoxLayout;
    body->setSpacing(Metrics::SpaceMd);
    body->addWidget(m_stack, 1);
    body->addWidget(m_detail);
    layout->addLayout(body, 1);

    connect(m_proxy, &QAbstractItemModel::modelReset, this, &MainWindow::updateContentState);
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, &MainWindow::updateContentState);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &MainWindow::updateContentState);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, &MainWindow::updateContentState);

    return page;
}

QWidget *MainWindow::buildTray()
{
    m_tray = new QFrame;
    m_tray->setObjectName(u"tray"_s);
    auto *layout = new QVBoxLayout(m_tray);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *head = new QWidget;
    auto *headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceSm, Metrics::SpaceLg, Metrics::SpaceSm);
    headLayout->setSpacing(Metrics::SpaceSm);

    m_trayChevron = new QToolButton;
    m_trayChevron->setIcon(themedIcon(u"chevron-up"_s));
    m_trayChevron->setToolTip(tr("İndirme panelini daralt"));
    m_trayChevron->setAccessibleName(tr("İndirme panelini daralt"));
    headLayout->addWidget(m_trayChevron);

    auto *trayIcon = new QLabel;
    trayIcon->setPixmap(themedIcon(u"download"_s).pixmap(16, 16));
    headLayout->addWidget(trayIcon);
    auto *title = new QLabel(tr("İndirmeler"));
    title->setProperty("role", u"heading"_s);
    m_trayBadge = new QLabel(u"0"_s);
    m_trayBadge->setProperty("pill", true);
    m_trayBadge->setProperty("tone", u"accent"_s);
    headLayout->addWidget(title);
    headLayout->addWidget(m_trayBadge);
    headLayout->addStretch(1);

    m_pauseAll = new QToolButton;
    m_pauseAll->setText(tr("Tümünü duraklat"));
    m_pauseAll->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_clearDone = new QToolButton;
    m_clearDone->setText(tr("Temizle"));
    m_clearDone->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_clearDone->setEnabled(false);
    headLayout->addWidget(m_pauseAll);
    headLayout->addWidget(m_clearDone);
    layout->addWidget(head);

    m_downloadHost = new QWidget;
    m_downloadLayout = new QVBoxLayout(m_downloadHost);
    m_downloadLayout->setContentsMargins(Metrics::SpaceLg, 0, Metrics::SpaceLg, Metrics::SpaceLg);
    m_downloadLayout->setSpacing(Metrics::SpaceSm);
    m_downloadLayout->addStretch(1);

    m_trayScroll = new QScrollArea;
    m_trayScroll->setWidgetResizable(true);
    m_trayScroll->setFrameShape(QFrame::NoFrame);
    m_trayScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_trayScroll->setMaximumHeight(Metrics::TrayMaxHeight);
    m_trayScroll->setWidget(m_downloadHost);
    layout->addWidget(m_trayScroll);

    connect(m_trayChevron, &QToolButton::clicked, this, [this] {
        setTrayExpanded(!m_trayExpanded);
    });

    connect(m_pauseAll, &QToolButton::clicked, this, [this] {
        if (m_manager->anyRunning())
            m_manager->pauseAll();
        else
            m_manager->resumeAll();
        updateTrayHeader();
    });

    connect(m_clearDone, &QToolButton::clicked, this, [this] {
        const QStringList keys = m_downloadRows.keys();
        for (const QString &key : keys) {
            if (m_manager->state(key) != DownloadManager::State::Done)
                continue;
            if (DownloadRow *row = m_downloadRows.take(key))
                row->deleteLater();
            m_manager->forgetFinished(key);
            m_silentInstalls.remove(key);
        }
        if (m_downloadRows.isEmpty())
            m_tray->hide();
        updateTrayHeader();
    });

    m_trayAnimation = new QPropertyAnimation(this);
    m_trayAnimation->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_trayAnimation, &QPropertyAnimation::finished, this, [this] {
        m_trayScroll->setMaximumHeight(Metrics::TrayMaxHeight);
        m_trayScroll->setVisible(m_trayExpanded);
    });

    m_tray->hide();
    return m_tray;
}

void MainWindow::updateContentState()
{
    const int rows = m_proxy->rowCount();
    m_stack->setCurrentWidget(rows > 0 ? static_cast<QWidget *>(m_list) : m_emptyPanel);

    updateBulkUpdateState();

    const bool filtering = !m_search->text().trimmed().isEmpty() || m_selectedCategory >= 0;
    if (filtering)
        m_count->setText(rows == 1 ? tr("1 sonuç") : tr("%1 sonuç").arg(rows));
    else
        m_count->setText(rows == 1 ? tr("1 program") : tr("%1 program").arg(rows));

    if (rows == 0)
        m_detail->clear();
    else if (!m_list->currentIndex().isValid())
        m_list->setCurrentIndex(m_proxy->index(0, 0));
}

// The bulk update button counts outdated programs across the whole catalog,
// not just the filtered list: an update stays reachable behind a filter.
void MainWindow::updateBulkUpdateState()
{
    if (!m_updateAll)
        return;
    int updates = 0;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->index(row, 0).data(ProgramModel::UpdateAvailableRole).toBool())
            ++updates;
    }
    m_updateAll->setEnabled(updates > 0);
    m_updateAll->setText(updates > 0 ? tr("Tümünü güncelle (%1)").arg(updates) : tr("Tümünü güncelle"));
}

void MainWindow::updateTrayHeader()
{
    m_trayBadge->setText(QString::number(m_downloadRows.size()));
    m_pauseAll->setVisible(m_manager->anyActive());
    m_pauseAll->setText(m_manager->anyRunning() ? tr("Tümünü duraklat") : tr("Tümünü sürdür"));
    m_clearDone->setEnabled(m_manager->anyFinished());
}

void MainWindow::setTrayExpanded(bool expanded)
{
    m_trayExpanded = expanded;
    m_trayChevron->setIcon(themedIcon(expanded ? u"chevron-up"_s : u"chevron-down"_s));
    const QString text = expanded ? tr("İndirme panelini daralt") : tr("İndirme panelini genişlet");
    m_trayChevron->setToolTip(text);
    m_trayChevron->setAccessibleName(text);

    if (!m_trayAnimation || !motionAllowed()) {
        m_trayScroll->setVisible(expanded);
        m_trayScroll->setMaximumHeight(Metrics::TrayMaxHeight);
        return;
    }

    m_trayAnimation->stop();
    m_trayAnimation->setTargetObject(m_trayScroll);
    m_trayAnimation->setPropertyName("maximumHeight");
    m_trayAnimation->setDuration(170);
    if (expanded) {
        m_trayScroll->setVisible(true);
        m_trayAnimation->setStartValue(0);
        m_trayAnimation->setEndValue(qMin(m_downloadHost->sizeHint().height(), Metrics::TrayMaxHeight));
    } else {
        m_trayAnimation->setStartValue(m_trayScroll->height());
        m_trayAnimation->setEndValue(0);
    }
    m_trayAnimation->start();
}

void MainWindow::setAnimationsEnabled(bool enabled)
{
    m_animate = enabled;
    if (enabled || !centralWidget())
        return;
    // Stop fades that started before animations were switched off (the
    // constructor fades the detail pane in): a half-run opacity effect would
    // leave the widget washed out forever without an event loop to finish it.
    const QList<QGraphicsOpacityEffect *> effects = centralWidget()->findChildren<QGraphicsOpacityEffect *>();
    for (QGraphicsOpacityEffect *effect : effects) {
        if (auto *widget = qobject_cast<QWidget *>(effect->parent()))
            widget->setGraphicsEffect(nullptr);   // deletes the effect, the animation loses its target
    }
}

bool MainWindow::motionAllowed() const
{
    if (!m_animate)
        return false;
#ifdef Q_OS_WIN
    // Respect the system "show animations" setting.
    BOOL animations = TRUE;
    if (::SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations)
        return false;
#endif
    return true;
}

void MainWindow::fadeIn(QWidget *widget)
{
    if (!widget || !motionAllowed())
        return;
    auto *effect = new QGraphicsOpacityEffect(widget);
    widget->setGraphicsEffect(effect);
    auto *animation = new QPropertyAnimation(effect, "opacity", widget);
    animation->setDuration(150);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    // Drop the effect only if it is still the one we installed: a newer fade
    // on the same widget replaces (and deletes) it before this one finishes.
    const QPointer<QGraphicsOpacityEffect> guard(effect);
    connect(animation, &QPropertyAnimation::finished, widget, [widget, guard] {
        // Delete the effect on the next event-loop turn, never from inside the
        // animation's own signal: the animation still touches its target
        // while it finishes.
        QTimer::singleShot(0, widget, [widget, guard] {
            if (guard && widget->graphicsEffect() == guard.data())
                widget->setGraphicsEffect(nullptr);
        });
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::startDownload(const QString &id, bool silent)
{
    const Program *program = m_model->programById(id);
    if (!program)
        return;
    const QString custom = m_customUrls.value(id);
    const QString url = custom.isEmpty() ? downloadUrlFor(id) : custom;
    if (url.isEmpty()) {
        // No stable direct link: install through winget when possible instead
        // of sending the user to the vendor's download page.
        const QString wingetId = wingetIdFor(id);
        if (!wingetId.isEmpty()) {
            // The primary action installs silently; the separate "winget ile
            // kur" button in the details pane stays interactive.
            installWithWinget({ wingetId }, true);
            statusBar()->showMessage(tr("%1 sessizce kuruluyor").arg(program->name), 4000);
            return;
        }
        QDesktopServices::openUrl(QUrl(program->site));
        statusBar()->showMessage(tr("%1 için resmi indirme sayfası açıldı").arg(program->name), 4000);
        return;
    }
    enqueueDownload(id, program->name, QUrl(url), program->sizeMB, silent);
}

DownloadRow *MainWindow::createDownloadRow(const QString &key, const QString &name, int sizeHintMB)
{
    auto *row = new DownloadRow(name, sizeHintMB);
    connect(row, &DownloadRow::pauseClicked, this, [this, key] {
        if (m_manager->state(key) == DownloadManager::State::Paused)
            m_manager->resume(key);
        else
            m_manager->pause(key);
    });
    connect(row, &DownloadRow::cancelClicked, this, [this, key] {
        m_manager->cancel(key);
        m_silentInstalls.remove(key);
        if (DownloadRow *old = m_downloadRows.take(key))
            old->deleteLater();
        if (m_downloadRows.isEmpty())
            m_tray->hide();
        updateTrayHeader();
        saveDownloadSession();
        statusBar()->showMessage(tr("İndirme iptal edildi"), 3000);
    });
    m_downloadLayout->insertWidget(m_downloadLayout->count() - 1, row);
    m_downloadRows.insert(key, row);
    return row;
}

void MainWindow::saveDownloadSession()
{
    QJsonArray entries;
    for (const DownloadManager::Record &record : m_manager->activeJobs()) {
        QJsonObject object;
        object.insert(u"key"_s, record.key);
        object.insert(u"name"_s, record.name);
        object.insert(u"url"_s, record.url.toString());
        object.insert(u"path"_s, record.path);
        object.insert(u"received"_s, double(record.received));
        entries.append(object);
    }
    QSettings().setValue(u"downloads/session"_s,
                         QString::fromUtf8(QJsonDocument(entries).toJson(QJsonDocument::Compact)));
}

void MainWindow::restoreDownloadSession()
{
    const QJsonArray entries = QJsonDocument::fromJson(
        QSettings().value(u"downloads/session"_s).toString().toUtf8()).array();
    for (const auto &value : entries) {
        const QJsonObject object = value.toObject();
        const QString key = object.value(u"key"_s).toString();
        const QString name = object.value(u"name"_s).toString();
        const QString path = object.value(u"path"_s).toString();
        const QUrl url(object.value(u"url"_s).toString());
        if (key.isEmpty() || !QFileInfo::exists(path) || !url.isValid())
            continue;
        if (m_downloadRows.contains(key))
            continue;
        createDownloadRow(key, name, 0);
        m_manager->restore(key, name, url, path);
    }
    if (!m_downloadRows.isEmpty()) {
        m_tray->show();
        setTrayExpanded(true);
        updateTrayHeader();
    }
}

void MainWindow::uninstallProgram(const QString &id)
{
    const Program *program = m_model->programById(id);
    if (!program)
        return;
    const QString name = program->name;

    const InstalledAppDetails details = installedProgramDetails(id);
    QString command = details.quietUninstallString;
    if (command.isEmpty())
        command = details.uninstallString;
    const QString winget = wingetIdFor(id);

    if (command.isEmpty() && winget.isEmpty()) {
        QMessageBox::information(this, tr("Programı kaldır"),
                                 tr("Bu program için kaldırma bilgisi bulunamadı."));
        return;
    }
    if (QMessageBox::question(this, tr("Programı kaldır"),
                              tr("%1 bilgisayardan kaldırılsın mı?").arg(name))
        != QMessageBox::Yes)
        return;
    if (m_installProcess) {
        statusBar()->showMessage(tr("Başka bir kurulum veya kaldırma sürüyor"), 4000);
        return;
    }

    if (command.isEmpty()) {
        command = u"winget uninstall --id %1 -e --silent"_s.arg(winget);
    } else if (command.contains(u"msiexec"_s, Qt::CaseInsensitive)) {
        // The registry usually stores the maintenance command; /X uninstalls
        // and /qn keeps it silent.
        command.replace(u"/I"_s, u"/X"_s, Qt::CaseInsensitive);
        if (!command.contains(u"/q"_s, Qt::CaseInsensitive))
            command += u" /qn /norestart"_s;
    }

    // Split into executable and arguments; the executable goes through
    // ShellExecute (Start-Process -Verb RunAs) so the UAC prompt can appear.
    QString executable = command;
    QString arguments;
    if (command.startsWith(u'"')) {
        const int end = command.indexOf(u'"', 1);
        executable = command.mid(1, end - 1);
        arguments = command.mid(end + 1).trimmed();
    } else {
        // Unquoted paths may contain spaces ("C:\Program Files\...\uninst.exe /S").
        // Walk forward until the accumulated prefix is an existing file; fall back
        // to the first token when nothing matches.
        int pos = 0;
        bool resolved = false;
        while (true) {
            const int nextSpace = command.indexOf(u' ', pos);
            if (nextSpace < 0) {
                executable = command;
                arguments.clear();
                break;
            }
            const QString candidate = command.left(nextSpace);
            if (QFileInfo(candidate).isFile()) {
                executable = candidate;
                arguments = command.mid(nextSpace + 1).trimmed();
                resolved = true;
                break;
            }
            pos = nextSpace + 1;
            if (pos >= command.size()) {
                const int sp = command.indexOf(u' ');
                executable = command.left(sp);
                arguments = command.mid(sp + 1).trimmed();
                break;
            }
        }
        Q_UNUSED(resolved)
    }

    const auto quote = [](QString text) { return text.replace(u"'"_s, u"''"_s); };
    const QString script =
        u"$p = Start-Process -FilePath '%1' -ArgumentList '%2' -Verb RunAs -Wait -PassThru; exit $p.ExitCode"_s
            .arg(quote(executable), quote(arguments));
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();
    const QString installLocation = QFileInfo(executable).isFile()
        ? QFileInfo(executable).absolutePath() : QString();

    auto *process = new QProcess(this);
    m_installProcess = process;   // one install or uninstall at a time
    connect(process, &QProcess::finished, this,
            [this, process, id, name, displayName = details.name, vendor = program->vendor,
             installLocation](int code, QProcess::ExitStatus) {
        m_installProcess = nullptr;
        process->deleteLater();
        m_model->refreshInstalled();
        updateContentState();
        const QModelIndex current = m_list->currentIndex();
        if (current.isValid() && current.data(ProgramModel::IdRole).toString() == id) {
            const QString installed = current.data(ProgramModel::InstalledRole).toString();
            m_detail->setInstalledStatus(installed);
            m_detail->setUpdateAvailable(current.data(ProgramModel::UpdateAvailableRole).toBool());
            m_detail->setUninstallAvailable(!installed.isEmpty());
        }
        if (code == 0) {
            // Offer to remove what the uninstaller left behind.
            const QList<LeftoverItem> found = findLeftovers(displayName, vendor, installLocation);
            if (!found.isEmpty()) {
                const QList<LeftoverItem> chosen = askLeftovers(this, found);
                if (!chosen.isEmpty()) {
                    const QStringList report = removeLeftovers(chosen);
                    if (!report.isEmpty())
                        QMessageBox::information(this, tr("Temizlik"), report.join(u'\n'));
                }
            }
        }
        statusBar()->showMessage(code == 0 ? tr("%1 kaldırıldı").arg(name)
                                           : tr("%1 kaldırılamadı (kod %2)").arg(name).arg(code),
                                 8000);
    });
    process->start(u"powershell.exe"_s,
                   { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                     QString::fromLatin1(encoded) });
    statusBar()->showMessage(tr("%1 kaldırılıyor…").arg(name), 5000);
}

void MainWindow::runSilentInstall(const QString &key, const QString &path)
{
    const Program *program = m_model->programById(key);
    const QString name = program ? program->name : QFileInfo(path).fileName();
    QStringList args = silentInstallArguments(path);
    QString executable = path;
    if (path.endsWith(u".msi"_s, Qt::CaseInsensitive)) {
        executable = u"msiexec.exe"_s;
    } else if (args.isEmpty() && program) {
        const QString wingetId = wingetIdFor(program->id);
        if (!wingetId.isEmpty()) {
            executable = u"winget.exe"_s;
            args = { u"install"_s, u"--id"_s, wingetId, u"-e"_s, u"--silent"_s,
                     u"--accept-package-agreements"_s, u"--accept-source-agreements"_s };
        }
    }
    if (args.isEmpty()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        statusBar()->showMessage(tr("%1 için sessiz kurulum parametresi tanınamadı; normal kurulum açıldı").arg(name), 5000);
        return;
    }
    if (m_installProcess) {
        statusBar()->showMessage(tr("Başka bir kurulum sürüyor; %1 başlatılmadı").arg(name), 5000);
        return;
    }

    // Start-Process goes through ShellExecute, so Windows can show the UAC
    // prompt when the installer needs administrator rights, and -Wait gives us
    // the installer's exit code when it finishes.
    QStringList quoted;
    quoted.reserve(args.size());
    for (const QString &arg : args)
        quoted.append(psQuote(arg));
    const QString script =
        u"$p = Start-Process -FilePath %1 -ArgumentList %2 -Wait -PassThru; if ($p) { exit $p.ExitCode } else { exit 1 }"_s
            .arg(psQuote(executable), quoted.join(u','));
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();

    auto *process = new QProcess(this);
    m_installProcess = process;
    process->setWorkingDirectory(QFileInfo(path).absolutePath());
    connect(process, &QProcess::finished, this,
            [this, process, key, name](int code, QProcess::ExitStatus status) {
                m_installProcess = nullptr;
                process->deleteLater();
                // 3010 and 1641 mean success with a pending restart.
                const bool success = status == QProcess::NormalExit
                    && (code == 0 || code == 3010 || code == 1641);
                if (DownloadRow *row = m_downloadRows.value(key))
                    row->setStatusText(success ? tr("Kuruldu · Yüklü") : tr("Kurulum başarısız"));
                if (!success) {
                    statusBar()->showMessage(tr("%1 kurulumu başarısız (kod %2)").arg(name).arg(code), 8000);
                    if (m_trayIcon)
                        m_trayIcon->showMessage(tr("Kurulum başarısız"), name, QSystemTrayIcon::Warning, 6000);
                    return;
                }
                // Refresh from the registry first, then make sure the program
                // is shown as installed even when its uninstall entry is named
                // in a way the detector does not recognise.
                m_model->refreshInstalled();
                m_model->markInstalled(key);
                const QModelIndex current = m_list->currentIndex();
                if (current.isValid() && current.data(ProgramModel::IdRole).toString() == key) {
                    m_detail->setInstalledStatus(current.data(ProgramModel::InstalledRole).toString());
                    m_detail->setUpdateAvailable(current.data(ProgramModel::UpdateAvailableRole).toBool());
                    m_detail->setUninstallAvailable(!current.data(ProgramModel::InstalledRole).toString().isEmpty());
                }
                statusBar()->showMessage(tr("%1 kuruldu").arg(name), 6000);
                if (m_trayIcon)
                    m_trayIcon->showMessage(tr("Kurulum tamamlandı"),
                                            tr("%1 kuruldu; katalogda yüklü olarak işaretlendi.").arg(name),
                                            QSystemTrayIcon::Information, 6000);
            });
    connect(process, &QProcess::errorOccurred, this, [this, process, name](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_installProcess = nullptr;
        process->deleteLater();
        statusBar()->showMessage(tr("Sessiz kurulum başlatılamadı: %1").arg(name), 5000);
    });
    process->start(u"powershell.exe"_s,
                   { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                     QString::fromLatin1(encoded) });
    statusBar()->showMessage(tr("%1 sessiz kurulumu başlatıldı").arg(name), 5000);
}

void MainWindow::enqueueDownload(const QString &key, const QString &name, const QUrl &url, int sizeHintMB,
                                 bool silent)
{
    if (m_downloadRows.contains(key)) {
        const DownloadManager::State state = m_manager->state(key);
        if (state == DownloadManager::State::Paused) {
            m_manager->resume(key);
            return;
        }
        if (state == DownloadManager::State::Running) {
            statusBar()->showMessage(tr("%1 zaten indiriliyor").arg(name), 3000);
            return;
        }
        if (DownloadRow *old = m_downloadRows.take(key))
            old->deleteLater();
        m_manager->forgetFinished(key);
    }

    m_silentInstalls.insert(key, silent);
    auto *row = createDownloadRow(key, name, sizeHintMB);
    fadeIn(row);

    m_tray->show();
    setTrayExpanded(true);
    m_manager->start(key, name, url);
    updateTrayHeader();
    statusBar()->showMessage(tr("%1 indirme listesine eklendi").arg(name), 3000);
}

void MainWindow::seedPreview()
{
    // Snapshot mode only: no network, just rows in representative states.
    const auto addRow = [this](const QString &name, int sizeMB, int percent, bool done) {
        auto *row = new DownloadRow(name, sizeMB);
        row->setProgress(percent);
        row->setStatusText(tr("%1 / %2").arg(
            DownloadManager::formatBytes(qint64(sizeMB) * 1024 * 1024 * percent / 100),
            DownloadManager::formatBytes(qint64(sizeMB) * 1024 * 1024)));
        if (done)
            row->setDone();
        m_downloadLayout->insertWidget(m_downloadLayout->count() - 1, row);
    };
    addRow(u"LibreOffice"_s, 351, 62, false);
    addRow(u"SumatraPDF"_s, 8, 100, true);
    m_tray->show();
    setTrayExpanded(true);
    m_trayBadge->setText(u"2"_s);
    m_pauseAll->hide();
    m_clearDone->setEnabled(true);
}

void MainWindow::showPage(int index)
{
    if (index <= 0) {
        if (QPushButton *button = m_categoryButtons.value(m_selectedCategory))
            button->setChecked(true);
        m_pages->setCurrentIndex(0);
        fadeIn(m_catalogPage);
        return;
    }
    if (QPushButton *button = m_toolButtons.value(index))
        button->setChecked(true);
    if (index == 6)
        m_downloadsPage->reload();
    m_pages->setCurrentIndex(index);
    fadeIn(m_pages->widget(index));
}

void MainWindow::loadCustomPrograms()
{
    const QSettings settings;
    m_customEntries = QJsonDocument::fromJson(settings.value(u"catalog/custom"_s).toString().toUtf8()).array();
    for (const auto &value : m_customEntries)
        addCustomEntry(value.toObject());
}

void MainWindow::loadRemotePrograms()
{
    const QJsonArray entries = QJsonDocument::fromJson(
        QSettings().value(u"catalog/remote"_s).toString().toUtf8()).array();
    for (const auto &value : entries) {
        QJsonObject object = value.toObject();
        const QString name = object.value(u"name"_s).toString();
        if (name.isEmpty())
            continue;
        const QString seed = name + object.value(u"url"_s).toString();
        const QString id = u"remote:"_s + QString::fromLatin1(
            QCryptographicHash::hash(seed.toUtf8(), QCryptographicHash::Sha1).toHex().left(10));
        if (m_customUrls.contains(id))
            continue;
        object.insert(u"id"_s, id);
        addCustomEntry(object);
    }
}

void MainWindow::addCustomEntry(const QJsonObject &object)
{
    Program program;
    program.id = object.value(u"id"_s).toString();
    if (program.id.isEmpty())
        return;
    program.name = object.value(u"name"_s).toString();
    program.vendor = u"Özel"_s;
    program.description = object.value(u"description"_s).toString();
    program.longDescription = program.description;
    program.requirements = tr("İndirme bağlantısı sağlayıcıya göre değişir.");
    program.site = object.value(u"site"_s).toString();
    program.version = u"–"_s;
    const QStringList words = program.name.split(QString(u" "_s), Qt::SkipEmptyParts);
    for (const QString &word : words) {
        program.monogram += word.left(1).toUpper();
        if (program.monogram.size() == 2)
            break;
    }
    program.sizeMB = 0;
    program.popularity = 50;
    program.category = Program::Category(object.value(u"category"_s).toInt());
    program.license = Program::License::Free;
    program.platforms = { u"Windows"_s };
    program.updated = QDate::currentDate();
    m_customUrls.insert(program.id, object.value(u"url"_s).toString());
    m_customHashes.insert(program.id, object.value(u"sha256"_s).toString());
    m_model->addProgram(program);
}

void MainWindow::addCustomProgram()
{
    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Program ekle"));
    dialog->setMinimumWidth(460);

    auto *name = new QLineEdit;
    auto *description = new QLineEdit;
    auto *url = new QLineEdit;
    url->setPlaceholderText(u"https://…/kurulum.exe"_s);
    auto *site = new QLineEdit;
    site->setPlaceholderText(u"https://…"_s);
    auto *hash = new QLineEdit;
    hash->setPlaceholderText(u"SHA-256 (isteğe bağlı)"_s);
    hash->setToolTip(tr("Beklenen SHA-256 özeti; girilirse indirme sonrası doğrulanır."));
    auto *category = new QComboBox;
    category->addItem(tr("Ofis Paketleri"), int(Program::Category::Office));
    category->addItem(tr("Microsoft Office"), int(Program::Category::Microsoft));
    category->addItem(tr("PDF ve Belgeler"), int(Program::Category::Pdf));
    category->addItem(tr("Yardımcı Araçlar"), int(Program::Category::Utility));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    ok->setText(tr("Ekle"));
    ok->setEnabled(false);
    connect(name, &QLineEdit::textChanged, ok, [ok](const QString &text) {
        ok->setEnabled(!text.trimmed().isEmpty());
    });
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    connect(dialog, &QDialog::accepted, this, [this, name, description, url, site, hash, category] {
        QJsonObject object;
        object.insert(u"id"_s, u"custom:"_s + QUuid::createUuid().toString(QUuid::WithoutBraces));
        object.insert(u"name"_s, name->text().trimmed());
        object.insert(u"description"_s, description->text().trimmed());
        object.insert(u"url"_s, url->text().trimmed());
        object.insert(u"site"_s, site->text().trimmed().isEmpty() ? url->text().trimmed()
                                                                  : site->text().trimmed());
        object.insert(u"category"_s, category->currentData().toInt());
        if (!hash->text().trimmed().isEmpty())
            object.insert(u"sha256"_s, hash->text().trimmed());
        m_customEntries.append(object);
        QSettings().setValue(u"catalog/custom"_s,
                             QString::fromUtf8(QJsonDocument(m_customEntries).toJson(QJsonDocument::Compact)));
        addCustomEntry(object);
        statusBar()->showMessage(tr("Program kataloğa eklendi"), 4000);
    });

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(Metrics::SpaceLg);
    form->setVerticalSpacing(Metrics::SpaceMd);
    form->addRow(tr("Ad:"), name);
    form->addRow(tr("Açıklama:"), description);
    form->addRow(tr("İndirme bağlantısı:"), url);
    form->addRow(tr("Resmi site:"), site);
    form->addRow(tr("SHA-256:"), hash);
    form->addRow(tr("Kategori:"), category);

    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceXl);
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog->open();
}

void MainWindow::showCommandPalette()
{
    struct Command
    {
        QString title;
        std::function<void()> run;
    };
    const auto setTheme = [](Theme::Mode mode) {
        Theme::instance()->apply(mode);
        QSettings().setValue(u"appearance/mode"_s, int(mode));
    };
    const QList<Command> commands = {
        { tr("Katalog"), [this] { showPage(0); } },
        { tr("Dağıtım oluştur"), [this] { showPage(1); } },
        { tr("ISO indir"), [this] { showPage(4); } },
        { tr("Lisanslar"), [this] { showPage(2); } },
        { tr("Araçlar"), [this] { showPage(3); } },
        { tr("Ayarlar"), [this] { showPage(5); } },
        { tr("Program ara"), [this] { showPage(0); m_search->setFocus(Qt::ShortcutFocusReason); } },
        { tr("Açık tema"), [setTheme] { setTheme(Theme::Mode::Light); } },
        { tr("Koyu tema"), [setTheme] { setTheme(Theme::Mode::Dark); } },
        { tr("Sistem teması"), [setTheme] { setTheme(Theme::Mode::System); } },
        { tr("İndirme klasörünü aç"), [] { DownloadManager::openDownloadDirectory(); } },
        { tr("Program ekle"), [this] { addCustomProgram(); } },
    };

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Komut paleti"));
    dialog.setMinimumWidth(460);
    auto *search = new QLineEdit;
    search->setPlaceholderText(tr("Komut ara…"));
    auto *list = new QListWidget;
    list->setMinimumHeight(260);
    for (int i = 0; i < commands.size(); ++i) {
        auto *item = new QListWidgetItem(commands[i].title, list);
        item->setData(Qt::UserRole, i);
    }
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceSm);
    layout->addWidget(search);
    layout->addWidget(list);

    const auto filter = [list, search] {
        const QString text = search->text();
        QListWidgetItem *first = nullptr;
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem *item = list->item(i);
            const bool matches = item->text().contains(text, Qt::CaseInsensitive);
            item->setHidden(!matches);
            if (matches && !first)
                first = item;
        }
        list->setCurrentItem(first);
    };
    connect(search, &QLineEdit::textChanged, list, filter);

    int chosen = -1;
    const auto trigger = [&] {
        QListWidgetItem *item = list->currentItem();
        if (!item || item->isHidden())
            return;
        chosen = item->data(Qt::UserRole).toInt();
        dialog.accept();
    };
    connect(list, &QListWidget::itemActivated, &dialog, trigger);
    connect(search, &QLineEdit::returnPressed, &dialog, trigger);

    filter();
    search->setFocus();
    dialog.exec();
    if (chosen >= 0 && chosen < commands.size())
        commands[chosen].run();
}

void MainWindow::installWithWinget(const QStringList &packageIds, bool silent, bool upgrade)
{
    if (packageIds.isEmpty())
        return;

    auto *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(upgrade ? tr("winget ile güncelleme") : tr("winget ile kurulum"));
    dialog->resize(640, 360);

    auto *log = new QPlainTextEdit;
    log->setReadOnly(true);
    log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *cancel = new QPushButton(tr("İptal"));
    auto *closeButton = new QPushButton(tr("Kapat"));
    closeButton->setEnabled(false);

    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(log, 1);
    auto *actions = new QHBoxLayout;
    actions->addStretch(1);
    actions->addWidget(cancel);
    actions->addWidget(closeButton);
    layout->addLayout(actions);

    auto *process = new QProcess(dialog);
    process->setProcessChannelMode(QProcess::MergedChannels);

    auto remaining = QSharedPointer<QStringList>::create(packageIds);
    const auto startNext = [process, remaining, log, cancel, closeButton, silent, upgrade]() {
        if (remaining->isEmpty()) {
            log->appendPlainText(upgrade ? tr("Tüm güncellemeler tamamlandı.") : tr("Tüm kurulumlar tamamlandı."));
            cancel->setEnabled(false);
            closeButton->setEnabled(true);
            return;
        }
        const QString id = remaining->takeFirst();
        log->appendPlainText(upgrade ? tr("winget upgrade --id %1").arg(id) : tr("winget install --id %1").arg(id));
        QStringList args { upgrade ? u"upgrade"_s : u"install"_s, u"--id"_s, id, u"-e"_s,
                           u"--accept-source-agreements"_s, u"--accept-package-agreements"_s };
        if (silent)
            args.append(u"--silent"_s);
        process->start(u"winget.exe"_s, args);
    };

    connect(process, &QProcess::errorOccurred, dialog, [process, log, cancel, closeButton, remaining](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->setProperty("cancelled", true);
        remaining->clear();
        log->appendPlainText(tr("winget başlatılamadı."));
        cancel->setEnabled(false);
        closeButton->setEnabled(true);
    });
    connect(process, &QProcess::readyRead, dialog, [process, log] {
        const QString text = QString::fromLocal8Bit(process->readAll()).trimmed();
        if (!text.isEmpty())
            log->appendPlainText(text);
    });
    connect(process, &QProcess::finished, dialog, [process, startNext](int, QProcess::ExitStatus) {
        if (process->property("cancelled").toBool())
            return;
        // The dialog owns the widgets startNext touches; if it closes first,
        // the timer must not fire into deleted objects.
        QTimer::singleShot(150, process->parent(), startNext);
    });
    connect(cancel, &QPushButton::clicked, dialog, [process, cancel, closeButton] {
        process->setProperty("cancelled", true);
        process->kill();
        cancel->setEnabled(false);
        closeButton->setEnabled(true);
    });
    connect(closeButton, &QPushButton::clicked, dialog, &QDialog::close);
    connect(dialog, &QDialog::finished, dialog, [process] {
        if (process->state() != QProcess::NotRunning) {
            process->setProperty("cancelled", true);
            process->kill();
        }
    });
    if (upgrade) {
        // The badges and the bulk button come from the registry: re-read it
        // once the dialog closes so upgraded programs drop off the list.
        connect(dialog, &QDialog::finished, this, [this] {
            m_model->refreshInstalled();
            updateContentState();
        });
    }

    startNext();
    dialog->open();
}

void MainWindow::scheduleUpdateChecks(bool checkNow)
{
    const int hours = QSettings().value(u"updates/intervalHours"_s, 0).toInt();
    if (checkNow && hours >= 0)   // -1 means the user turned automatic checks off
        QTimer::singleShot(3000, this, [this] { checkForUpdates(false); });
    if (hours > 0) {
        if (!m_updateTimer) {
            m_updateTimer = new QTimer(this);
            connect(m_updateTimer, &QTimer::timeout, this, [this] { checkForUpdates(false); });
        }
        m_updateTimer->start(hours * 60 * 60 * 1000);
    } else if (m_updateTimer) {
        m_updateTimer->stop();
    }
}

void MainWindow::checkForUpdates(bool manual)
{
    auto *checker = new UpdateChecker(this);
    connect(checker, &UpdateChecker::finished, this, [this, checker, manual](const UpdateInfo &info) {
        checker->deleteLater();
        handleUpdate(info, manual);
    });
    checker->check();
}

void MainWindow::handleUpdate(const UpdateInfo &info, bool manual)
{
    using Status = UpdateInfo::Status;
    switch (info.status) {
    case Status::Failed:
        if (manual)
            QMessageBox::warning(this, tr("Güncelleme"), tr("Güncelleme denetlenemedi: %1").arg(info.error));
        return;
    case Status::NoPackage:
        if (manual)
            QMessageBox::information(this, tr("Güncelleme"), tr("Bu sürümde kurulum paketi bulunamadı."));
        return;
    case Status::UpToDate:
        if (manual)
            QMessageBox::information(this, tr("Güncelleme"),
                                     tr("Uygulama güncel (%1).").arg(QCoreApplication::applicationVersion()));
        return;
    case Status::Available:
        break;
    }

    // The Setup package can only upgrade a copy installed by it (its uninstaller sits next to the exe).
    const bool installed = !QDir(QCoreApplication::applicationDirPath())
                                .entryList({ u"unins*.exe"_s }, QDir::Files)
                                .isEmpty();
    if (!installed) {
        // A portable copy updates by downloading the portable package; the
        // in-app downloader gives it progress, pause/resume and a SHA-256 check.
        if (!info.portableUrl.isEmpty()) {
            if (QMessageBox::question(this, tr("Güncelleme"),
                                      tr("Yeni sürüm %1 yayımlandı. Taşınabilir paket indirilsin mi?\n\n%2")
                                          .arg(info.version, info.notes.left(600)))
                != QMessageBox::Yes)
                return;
            m_updatePortableSha256 = info.portableSha256;
            enqueueDownload(u"update-portable"_s, tr("Güncelleme %1 (taşınabilir)").arg(info.version),
                            QUrl(info.portableUrl), 0);
            return;
        }
        if (QMessageBox::question(this, tr("Güncelleme"),
                                  tr("Yeni sürüm %1 yayımlandı. Taşınabilir sürüm otomatik güncellenmez; sürüm sayfası açılsın mı?")
                                      .arg(info.version))
            == QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl(info.pageUrl));
        return;
    }

    if (info.setupUrl.isEmpty()) {
        if (QMessageBox::question(this, tr("Güncelleme"),
                                  tr("Yeni sürüm %1 yayımlandı. Bu sürümde kurulum paketi yok; sürüm sayfası açılsın mı?")
                                      .arg(info.version))
            == QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl(info.pageUrl));
        return;
    }

    if (QMessageBox::question(this, tr("Güncelleme"),
                              tr("Yeni sürüm %1 yayımlandı. İndirilsin mi?\n\n%2")
                                  .arg(info.version, info.notes.left(600)))
        != QMessageBox::Yes)
        return;
    m_updatePending = true;
    m_updateSha256 = info.setupSha256;
    enqueueDownload(u"update"_s, tr("Güncelleme %1").arg(info.version), QUrl(info.setupUrl), 0);
}

void MainWindow::applyUpdate(const QString &downloadedPath)
{
    QFile file(downloadedPath);
    if (!file.open(QIODevice::ReadOnly) || file.size() < 100 * 1024 || file.read(2) != "MZ") {
        QMessageBox::warning(this, tr("Güncelleme"),
                             tr("İndirilen dosya geçerli bir uygulama değil."));
        return;
    }
    file.close();

    // The Setup package is not code signed, so its integrity is checked
    // against the SHA-256 digest GitHub publishes for the release asset.
    const QString actual = fileSha256(downloadedPath);
    if (m_updateSha256.isEmpty()) {
        if (QMessageBox::question(this, tr("Güncelleme"),
                                  tr("İndirilen paketin SHA-256 özeti sürümde yayımlanmamış. Yine de kurulsun mu?"))
            != QMessageBox::Yes) {
            return;
        }
    } else if (actual.compare(m_updateSha256, Qt::CaseInsensitive) != 0) {
        QMessageBox::critical(this, tr("Güncelleme"),
                              tr("SHA-256 doğrulaması başarısız: paket bozuk veya değiştirilmiş. Dosya silinecek."));
        QFile::remove(downloadedPath);
        return;
    }

    if (QMessageBox::question(this, tr("Güncelleme"),
                              tr("Yeni sürüm indirildi. Uygulama kapanıp güncellenecek. Devam edilsin mi?"))
        != QMessageBox::Yes) {
        return;
    }

    // Windows batch files read Unicode paths in the OEM code page, which breaks
    // folders such as "Pars Ofis Araçları". PowerShell takes the steps from an
    // encoded command instead: wait for this process, run the Setup package
    // silently (it upgrades the installed copy in place) and start the app again.
    const auto quoted = [](QString path) {
        return QDir::toNativeSeparators(path).replace(u"'"_s, u"''"_s);
    };
    const QString script = u"Wait-Process -Id %1 -ErrorAction SilentlyContinue; "
                           "Start-Process -FilePath '%2' -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/CLOSEAPPLICATIONS' -Wait; "
                           "Start-Process -FilePath '%3'"_s
                               .arg(QCoreApplication::applicationPid())
                               .arg(quoted(downloadedPath), quoted(QCoreApplication::applicationFilePath()));
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();
    QProcess::startDetached(u"powershell.exe"_s,
                            { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                              QString::fromLatin1(encoded) });
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveDownloadSession();
    QSettings settings;
    settings.setValue(u"window/geometry"_s, saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::WindowStateChange && m_titleBar)
        m_titleBar->setMaximized(isMaximized());
    QMainWindow::changeEvent(event);
}

// A frameless window loses the native resize border, so the hit test is
// answered here: the outer few pixels become the platform's resize edges.
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
#ifdef Q_OS_WIN
    if ((eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") && !isMaximized()) {
        auto *msg = static_cast<MSG *>(message);
        if (msg->message == WM_NCHITTEST) {
            const int x = GET_X_LPARAM(msg->lParam);
            const int y = GET_Y_LPARAM(msg->lParam);
            RECT rect;
            ::GetWindowRect(reinterpret_cast<HWND>(winId()), &rect);
            constexpr int Border = 6;
            const bool left = x >= rect.left && x < rect.left + Border;
            const bool right = x <= rect.right && x > rect.right - Border;
            const bool top = y >= rect.top && y < rect.top + Border;
            const bool bottom = y <= rect.bottom && y > rect.bottom - Border;
            if (top && left) { *result = HTTOPLEFT; return true; }
            if (top && right) { *result = HTTOPRIGHT; return true; }
            if (bottom && left) { *result = HTBOTTOMLEFT; return true; }
            if (bottom && right) { *result = HTBOTTOMRIGHT; return true; }
            if (left) { *result = HTLEFT; return true; }
            if (right) { *result = HTRIGHT; return true; }
            if (top) { *result = HTTOP; return true; }
            if (bottom) { *result = HTBOTTOM; return true; }
        }
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}
