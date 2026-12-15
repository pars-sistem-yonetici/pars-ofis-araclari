#include "ProgramDelegate.h"

#include "ProgramModel.h"
#include "Theme.h"

#include <QApplication>
#include <QEasingCurve>
#include <QFontMetrics>
#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QStyle>
#include <QWidget>

void ProgramDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();                                   // we draw the text ourselves
    const QWidget *widget = opt.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, widget);

    const Theme::Tokens &t = Theme::instance()->tokens();
    const bool enabled = opt.state & QStyle::State_Enabled;

    // Hover fill: animated instead of the stylesheet's instant switch.
    trackHover(index, opt.state & QStyle::State_MouseOver, opt.widget);
    if (!(opt.state & QStyle::State_Selected) && m_hoverIndex == index && m_hover > 0.001) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(Theme::mix(t.surface, t.surfaceAlt, m_hover));
        painter->drawRoundedRect(QRectF(opt.rect).adjusted(1, 1, -1, -1), Metrics::Radius, Metrics::Radius);
        painter->restore();
    }

    const QRect content = opt.rect.adjusted(Metrics::SpaceMd, Metrics::SpaceSm, -Metrics::SpaceMd, -Metrics::SpaceSm);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);

    // Monogram tile, tinted by category so the colour carries meaning.
    const auto category = Program::Category(index.data(ProgramModel::CategoryRole).toInt());
    QColor tileBg = t.accentSoft;
    QColor tileInk = t.accentText;
    if (category == Program::Category::Pdf) {
        tileBg = t.warningSoft;
        tileInk = t.warning;
    } else if (category == Program::Category::Utility) {
        tileBg = t.successSoft;
        tileInk = t.success;
    }
    const int tileSide = qMin(content.height(), 40);
    const QRect tileRect(content.left(), content.center().y() - tileSide / 2, tileSide, tileSide);

    // The vendor's own icon, cached per resource path. Falls back to a
    // category-tinted monogram when an icon is missing.
    static QHash<QString, QIcon> iconCache;
    const QString iconPath = index.data(ProgramModel::IconRole).toString();
    QIcon appIcon;
    if (!iconPath.isEmpty()) {
        const auto cached = iconCache.constFind(iconPath);
        if (cached != iconCache.cend()) {
            appIcon = *cached;
        } else {
            appIcon = QIcon(iconPath);
            iconCache.insert(iconPath, appIcon);
        }
    }

    if (!appIcon.isNull()) {
        const int side = qMin(tileSide, 32);
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        const QPixmap pixmap = appIcon.pixmap(QSize(side, side), dpr);
        if (!pixmap.isNull()) {
            const QSizeF logical = pixmap.deviceIndependentSize();
            painter->drawPixmap(QPointF(tileRect.center().x() - logical.width() / 2.0,
                                        tileRect.center().y() - logical.height() / 2.0),
                                pixmap);
        }
    } else {
        painter->setPen(Qt::NoPen);
        painter->setBrush(enabled ? tileBg : t.surfaceAlt);
        painter->drawRoundedRect(tileRect, Metrics::Radius, Metrics::Radius);
        QFont monogram = opt.font;
        monogram.setWeight(QFont::DemiBold);
        monogram.setPointSizeF(opt.font.pointSizeF() * 0.95);
        painter->setFont(monogram);
        painter->setPen(enabled ? tileInk : t.textDisabled);
        painter->drawText(tileRect, Qt::AlignCenter, index.data(ProgramModel::MonogramRole).toString());
    }

    // Licence pill, right aligned. The installed badge sits on the vendor line
    // at the same edge, so the pill moves up to the name line when both exist
    // instead of overlapping the badge.
    const auto license = Program::License(index.data(ProgramModel::LicenseRole).toInt());
    const QString pillText = licenseLabel(license);
    QColor tone = t.accentText;
    if (license == Program::License::OpenSource)
        tone = t.success;
    else if (license == Program::License::Subscription)
        tone = t.warning;
    QFont small = opt.font;
    small.setPointSizeF(opt.font.pointSizeF() * 0.85);
    const QFontMetrics smallMetrics(small);
    const QSize pillSize(smallMetrics.horizontalAdvance(pillText) + 2 * Metrics::SpaceSm,
                         smallMetrics.height() + Metrics::SpaceXs / 2);

    const int textLeft = tileRect.right() + Metrics::SpaceMd;
    QFont strong = opt.font;
    strong.setWeight(QFont::DemiBold);
    strong.setPointSizeF(opt.font.pointSizeF() * 1.05);
    const QFontMetrics strongMetrics(strong);
    const QFontMetrics bodyMetrics(opt.font);
    const int lineGap = 1;
    const int blockHeight = strongMetrics.height() + lineGap + bodyMetrics.height();
    const int blockTop = content.center().y() - blockHeight / 2;

    const QString installed = index.data(ProgramModel::InstalledRole).toString();
    const int pillY = installed.isEmpty()
        ? content.center().y() - pillSize.height() / 2
        : blockTop + (strongMetrics.height() - pillSize.height()) / 2;
    const QRect pillRect(content.right() - pillSize.width() + 1, pillY,
                         pillSize.width(), pillSize.height());
    painter->setPen(Qt::NoPen);
    painter->setBrush(Theme::mix(t.surface, tone, 0.16));
    painter->drawRoundedRect(pillRect, pillRect.height() / 2.0, pillRect.height() / 2.0);
    painter->setFont(small);
    painter->setPen(enabled ? tone : t.textDisabled);
    painter->drawText(pillRect, Qt::AlignCenter, pillText);

    // Name and vendor share the remaining width and elide instead of clipping.
    const int textWidth = pillRect.left() - Metrics::SpaceMd - textLeft;
    int y = blockTop;

    painter->setFont(strong);
    painter->setPen(enabled ? t.text : t.textDisabled);
    painter->drawText(QRect(textLeft, y, textWidth, strongMetrics.height()),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      strongMetrics.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, textWidth));
    y += strongMetrics.height() + lineGap;
    painter->setFont(opt.font);
    painter->setPen(enabled ? t.textMuted : t.textDisabled);

    // Installed/update badge sits at the right of the vendor line.
    int vendorWidth = textWidth;
    QRect installedRect;
    if (!installed.isEmpty()) {
        const QFontMetrics badgeMetrics(small);
        const QSize badgeSize(badgeMetrics.horizontalAdvance(installed) + 2 * Metrics::SpaceSm,
                              badgeMetrics.height() + Metrics::SpaceXs / 2);
        installedRect = QRect(content.right() - badgeSize.width() + 1,
                              y + (bodyMetrics.height() - badgeSize.height()) / 2,
                              badgeSize.width(), badgeSize.height());
        vendorWidth = installedRect.left() - Metrics::SpaceSm - textLeft;
    }
    painter->drawText(QRect(textLeft, y, vendorWidth, bodyMetrics.height()),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      bodyMetrics.elidedText(index.data(ProgramModel::VendorRole).toString(), Qt::ElideRight, vendorWidth));

    if (!installed.isEmpty()) {
        const QColor tone = installed.startsWith(u"Güncelle") ? t.warning : t.success;
        painter->setPen(Qt::NoPen);
        painter->setBrush(Theme::mix(t.surface, tone, 0.16));
        painter->drawRoundedRect(installedRect, installedRect.height() / 2.0, installedRect.height() / 2.0);
        painter->setFont(small);
        painter->setPen(tone);
        painter->drawText(installedRect, Qt::AlignCenter, installed);
    }

    painter->restore();
}

QSize ProgramDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    // Derived from the font, so it grows with the user's text size.
    const QFontMetrics metrics(option.font);
    return { 320, 2 * metrics.height() + 2 + 2 * Metrics::SpaceSm + Metrics::SpaceXs };
}

void ProgramDelegate::trackHover(const QModelIndex &index, bool hovered, const QWidget *view) const
{
    // Only update() is called on the view, so dropping its constness is safe.
    m_hoverView = const_cast<QWidget *>(view);
    if (hovered) {
        if (m_hoverIndex != index) {
            m_hoverIndex = QPersistentModelIndex(index);
            m_hover = 0.0;
        }
        startHoverAnimation(1.0);
    } else if (m_hoverIndex == index) {
        startHoverAnimation(0.0);
    }
}

void ProgramDelegate::startHoverAnimation(qreal target) const
{
    if (!m_hoverAnimation) {
        m_hoverAnimation = new QVariantAnimation(const_cast<ProgramDelegate *>(this));
        m_hoverAnimation->setDuration(140);
        m_hoverAnimation->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_hoverAnimation, &QVariantAnimation::valueChanged,
                         const_cast<ProgramDelegate *>(this), [this](const QVariant &value) {
                             m_hover = value.toReal();
                             if (m_hoverView)
                                 m_hoverView->update();
                         });
    }
    if (m_hoverAnimation->state() == QAbstractAnimation::Running
        && qFuzzyCompare(m_hoverAnimation->endValue().toReal() + 1.0, target + 1.0))
        return;
    if (m_hoverAnimation->state() != QAbstractAnimation::Running
        && qFuzzyCompare(m_hover + 1.0, target + 1.0))
        return;   // already there; a zero-length run would only repaint
    m_hoverAnimation->stop();
    m_hoverAnimation->setStartValue(m_hover);
    m_hoverAnimation->setEndValue(target);
    m_hoverAnimation->start();
}
