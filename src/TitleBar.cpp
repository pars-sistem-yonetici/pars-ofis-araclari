#include "TitleBar.h"

#include "Icons.h"
#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QToolButton>
#include <QWindow>

using namespace Qt::StringLiterals;

TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(u"titleBar"_s);
    setAttribute(Qt::WA_StyledBackground, true);   // let theme.qss paint the chrome background
    setFixedHeight(38);   // deliberate chrome height: fits the controls below

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(Metrics::SpaceMd, 0, 0, 0);
    layout->setSpacing(Metrics::SpaceSm);

    auto *mark = new QLabel;
    mark->setPixmap(QIcon(u":/icons/app.png"_s).pixmap(18, 18));
    mark->setFixedSize(18, 18);
    layout->addWidget(mark);

    auto *title = new QLabel(tr("Pars Ofis Araçları"));
    title->setObjectName(u"titleBarTitle"_s);
    layout->addWidget(title);
    layout->addStretch(1);

    const auto addControl = [this, layout](const QString &iconName, const QString &objectName,
                                          const QString &tooltip) {
        auto *button = new QToolButton;
        button->setObjectName(objectName);
        button->setIcon(themedIcon(iconName));
        button->setIconSize({ 14, 14 });
        button->setToolTip(tooltip);
        button->setAccessibleName(tooltip);
        button->setAutoRaise(true);
        button->setFixedSize(40, 28);   // icon controls, not text controls
        button->setFocusPolicy(Qt::TabFocus);
        layout->addWidget(button);
        return button;
    };

    QToolButton *minimize = addControl(u"minimize"_s, u"windowButton"_s, tr("Küçült"));
    m_maximize = addControl(u"maximize"_s, u"windowButton"_s, tr("Büyüt"));
    QToolButton *close = addControl(u"close"_s, u"windowCloseButton"_s, tr("Kapat"));

    connect(minimize, &QToolButton::clicked, this, &TitleBar::minimizeRequested);
    connect(m_maximize, &QToolButton::clicked, this, &TitleBar::maximizeRequested);
    connect(close, &QToolButton::clicked, this, &TitleBar::closeRequested);
}

void TitleBar::setMaximized(bool maximized)
{
    m_maximize->setIcon(themedIcon(maximized ? u"restore"_s : u"maximize"_s));
    m_maximize->setToolTip(maximized ? tr("Geri yükle") : tr("Büyüt"));
    m_maximize->setAccessibleName(m_maximize->toolTip());
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (QWindow *handle = window()->windowHandle())
            handle->startSystemMove();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit maximizeRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}
