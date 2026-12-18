#pragma once

#include "Theme.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMainWindow>
#include <QStringList>
#include <QUrl>

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListView;
class QButtonGroup;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;
class QPropertyAnimation;
class QSystemTrayIcon;
class QProcess;
class QTimer;
class DeployPage;
class DetailPane;
class DownloadManager;
class DownloadRow;
class DownloadsPage;
class IsoPage;
class LicensePage;
struct UpdateInfo;
class ProgramFilterProxy;
class ProgramModel;
class SettingsPage;
class TitleBar;
class ToolsPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // --snapshot only: leaves the tray in a representative state so the
    // screenshot shows the download UI as well as the catalog.
    void seedPreview();

    // 0 = catalog, 1 = deployment, 2 = licenses, 3 = tools, 4 = ISO, 5 = settings.
    void showPage(int index);

    // Snapshot mode turns transitions off so the grabbed frames are final.
    void setAnimationsEnabled(bool enabled);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    void buildUi();
    QWidget *buildSidebar();
    QWidget *buildContent();
    QWidget *buildCatalogPage();
    QWidget *buildTray();
    void updateContentState();
    void updateBulkUpdateState();
    void updateTrayHeader();
    void setTrayExpanded(bool expanded);
    void fadeIn(QWidget *widget);
    bool motionAllowed() const;
    void addCustomProgram();
    void addCustomEntry(const QJsonObject &object);
    void loadCustomPrograms();
    void loadRemotePrograms();
    void showCommandPalette();
    void installWithWinget(const QStringList &packageIds, bool silent = false, bool upgrade = false);
    void uninstallProgram(const QString &id);
    void applyUpdate(const QString &downloadedPath);
    void handleUpdate(const UpdateInfo &info, bool manual);

public:
    void checkForUpdates(bool manual);

    // Starts the automatic update checks from the saved interval preference:
    // on launch, and then every N hours when an interval is chosen.
    void scheduleUpdateChecks(bool checkNow = true);

private:
    void startDownload(const QString &id, bool silent = false);
    void enqueueDownload(const QString &key, const QString &name, const QUrl &url, int sizeHintMB,
                         bool silent = false);
    DownloadRow *createDownloadRow(const QString &key, const QString &name, int sizeHintMB);
    void runSilentInstall(const QString &key, const QString &path);
    void saveDownloadSession();
    void restoreDownloadSession();

    ProgramModel *m_model = nullptr;
    ProgramFilterProxy *m_proxy = nullptr;
    TitleBar *m_titleBar = nullptr;
    QButtonGroup *m_navGroup = nullptr;
    QHash<int, QPushButton *> m_categoryButtons;
    QHash<int, QPushButton *> m_toolButtons;
    QLineEdit *m_search = nullptr;
    QComboBox *m_sort = nullptr;
    QListView *m_list = nullptr;
    QStackedWidget *m_stack = nullptr;        // list / empty state
    QWidget *m_emptyPanel = nullptr;
    QLabel *m_count = nullptr;
    QPushButton *m_updateAll = nullptr;
    DetailPane *m_detail = nullptr;

    QStackedWidget *m_pages = nullptr;        // catalog / deploy / licenses / tools
    QWidget *m_catalogPage = nullptr;
    DeployPage *m_deployPage = nullptr;
    IsoPage *m_isoPage = nullptr;
    LicensePage *m_licensePage = nullptr;
    ToolsPage *m_toolsPage = nullptr;
    DownloadsPage *m_downloadsPage = nullptr;
    SettingsPage *m_settingsPage = nullptr;

    QFrame *m_tray = nullptr;
    QScrollArea *m_trayScroll = nullptr;
    QLabel *m_downloadPath = nullptr;
    QWidget *m_downloadHost = nullptr;
    QVBoxLayout *m_downloadLayout = nullptr;
    QLabel *m_trayBadge = nullptr;
    QToolButton *m_trayChevron = nullptr;
    QToolButton *m_pauseAll = nullptr;
    QToolButton *m_clearDone = nullptr;
    QPropertyAnimation *m_trayAnimation = nullptr;
    QSystemTrayIcon *m_trayIcon = nullptr;
    QProcess *m_installProcess = nullptr;
    QTimer *m_updateTimer = nullptr;
    bool m_updatePending = false;
    QString m_updateSha256;
    QString m_updatePortableSha256;
    bool m_animate = true;

    DownloadManager *m_manager = nullptr;
    QHash<QString, DownloadRow *> m_downloadRows;
    QHash<QString, bool> m_silentInstalls;
    QHash<QString, QString> m_customUrls;
    QHash<QString, QString> m_customHashes;
    QJsonArray m_customEntries;
    bool m_trayExpanded = true;
    int m_selectedCategory = -1;
};
