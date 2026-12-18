#pragma once

#include "Program.h"

#include <QFrame>

class QCheckBox;
class QLabel;
class QComboBox;
class QPushButton;

// The right-hand side of the master-detail layout: everything about the
// selected program, plus the actions that belong to it.
class DetailPane : public QFrame
{
    Q_OBJECT
public:
    explicit DetailPane(QWidget *parent = nullptr);

    void setProgram(const Program &program);
    void setDownloadUrl(const QString &url);
    void setInstalledStatus(const QString &status);
    void setUpdateAvailable(bool available);
    void setUninstallAvailable(bool available);
    void setWingetAvailable(bool available);
    void clear();

signals:
    void downloadRequested(const QString &id, bool silent);
    void siteRequested(const QString &url);
    // Microsoft Office entries: route to the ISO page with these choices.
    void officeSetupRequested(const QString &productId, const QString &languageId, bool x64);
    // Microsoft Office entries: download and install in one go.
    void officeInstallRequested(const QString &productId, const QString &languageId, bool x64);
    // A winget package was chosen for installation.
    void wingetRequested(const QString &packageId);
    // The installed program should be removed from the computer.
    void uninstallRequested(const QString &id);

private:
    void setPill(QLabel *label, const QString &text, const QString &tone);
    void updateDownloadLabel();

    QLabel *m_tile = nullptr;
    QLabel *m_name = nullptr;
    QLabel *m_vendor = nullptr;
    QLabel *m_license = nullptr;
    QLabel *m_category = nullptr;
    QLabel *m_desc = nullptr;
    QLabel *m_version = nullptr;
    QLabel *m_size = nullptr;
    QLabel *m_platforms = nullptr;
    QLabel *m_updated = nullptr;
    QLabel *m_installed = nullptr;
    QLabel *m_req = nullptr;
    QWidget *m_officeOptions = nullptr;
    QComboBox *m_language = nullptr;
    QComboBox *m_architecture = nullptr;
    QPushButton *m_download = nullptr;
    QCheckBox *m_silent = nullptr;
    QPushButton *m_officeOptionsButton = nullptr;
    QPushButton *m_winget = nullptr;
    QPushButton *m_uninstall = nullptr;
    QPushButton *m_site = nullptr;
    QString m_id;
    QString m_url;
    QString m_downloadUrl;
    QString m_officeProductId;
    QString m_wingetId;
    bool m_wingetAvailable = false;
    bool m_updateAvailable = false;
    bool m_uninstallAvailable = false;
};
