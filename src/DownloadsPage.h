#pragma once

#include <QWidget>

class QLabel;
class QVBoxLayout;

// The download history kept in QSettings ("downloads/history"): every row can
// be downloaded again (through its saved URL or catalog id) or open its folder.
class DownloadsPage : public QWidget
{
    Q_OBJECT
public:
    explicit DownloadsPage(QWidget *parent = nullptr);

    // Re-reads the history from QSettings and rebuilds the rows.
    void reload();

signals:
    // id is the catalog id, url the saved direct link; either may be empty.
    void redownloadRequested(const QString &id, const QString &url, const QString &name);
    void statusMessage(const QString &message);

private:
    QVBoxLayout *m_listLayout = nullptr;
    QLabel *m_empty = nullptr;
};
