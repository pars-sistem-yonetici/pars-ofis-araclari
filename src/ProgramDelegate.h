#pragma once

#include <QStyledItemDelegate>

// Paints a two-line row: a category-tinted monogram, the program name and
// vendor, and a licence pill. The row background (hover, selection) is still
// drawn by the style, so theme.qss controls it.
class ProgramDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
