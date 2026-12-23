#pragma once

#include <QWidget>

class QComboBox;

// Appearance, folders, about and quit: everything the old menu bar offered,
// plus the application settings, in one page at the bottom of the navigation.
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);

signals:
    void statusMessage(const QString &message);
    void remoteCatalogUpdated();
    void downloadFolderChanged(const QString &path);
    void checkUpdatesRequested();
    void updateIntervalChanged(int hours);
    void downloadSettingsChanged();

private:
    QComboBox *m_theme = nullptr;
    QComboBox *m_palette = nullptr;
    void exportDiagnostics();
};
