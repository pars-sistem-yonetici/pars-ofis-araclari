#pragma once

#include <QPersistentModelIndex>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QVariantAnimation>

// Paints a two-line row: a category-tinted monogram, the program name and
// vendor, and a licence pill. The row background (hover, selection) is still
// drawn by the style, so theme.qss controls it; the hover fill itself fades in
// and out through a small animation instead of snapping.
class ProgramDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    void trackHover(const QModelIndex &index, bool hovered, const QWidget *view) const;
    void startHoverAnimation(qreal target) const;

    mutable QPersistentModelIndex m_hoverIndex;
    mutable QPointer<QWidget> m_hoverView;
    mutable QVariantAnimation *m_hoverAnimation = nullptr;
    mutable qreal m_hover = 0.0;
};
