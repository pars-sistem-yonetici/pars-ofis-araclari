#pragma once

#include <QWidget>

class QToolButton;

// Custom window chrome for the frameless main window: a draggable bar with
// the app name and the three window controls. Dragging uses the platform's
// own move loop, so snap and multi-monitor behaviour stay native.
class TitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit TitleBar(QWidget *parent = nullptr);

    void setMaximized(bool maximized);

signals:
    void minimizeRequested();
    void maximizeRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QToolButton *m_maximize = nullptr;
};
