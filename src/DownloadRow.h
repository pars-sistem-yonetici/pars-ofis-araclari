#pragma once

#include <QFrame>

class QLabel;
class QProgressBar;
class QToolButton;
class QPropertyAnimation;

// One row of the download tray: name, size, progress and pause/cancel.
// It shows state; MainWindow owns the state and drives this widget.
class DownloadRow : public QFrame
{
    Q_OBJECT
public:
    explicit DownloadRow(const QString &name, int sizeMB, QWidget *parent = nullptr);

    void setProgress(int percent, bool animate = false);
    void setStatusText(const QString &text);
    void setQueued();
    void setPaused(bool paused);
    void setDone();
    void setFailed(const QString &message);
    void setLocalFile(const QString &path);   // enables "show in folder" and "run"

signals:
    void pauseClicked();
    void cancelClicked();

private:
    QLabel *m_percent = nullptr;
    QLabel *m_status = nullptr;
    QProgressBar *m_bar = nullptr;
    QToolButton *m_pause = nullptr;
    QToolButton *m_cancel = nullptr;
    QToolButton *m_open = nullptr;
    QToolButton *m_run = nullptr;
    QPropertyAnimation *m_valueAnimation = nullptr;
    QString m_path;
    bool m_done = false;
};
