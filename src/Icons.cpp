#include "Icons.h"

#include "Theme.h"

#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

using namespace Qt::StringLiterals;

namespace {

class ThemedIconEngine : public QIconEngine
{
public:
    explicit ThemedIconEngine(const QString &path) : m_path(path) {}

    QIconEngine *clone() const override { return new ThemedIconEngine(m_path); }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal scale = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, scale));
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State, qreal scale) override
    {
        const Theme::Tokens &t = Theme::instance()->tokens();
        QColor color = t.textMuted;
        if (mode == QIcon::Disabled)
            color = t.textDisabled;
        else if (mode == QIcon::Selected)
            color = t.accentText;
        else if (mode == QIcon::Active)
            color = t.text;

        QPixmap pixmap(size * scale);          // physical pixels
        pixmap.setDevicePixelRatio(scale);     // painted in logical coordinates
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        QSvgRenderer renderer(m_path);
        renderer.setAspectRatioMode(Qt::KeepAspectRatio);
        const QRectF target(QPointF(0, 0), QSizeF(size));
        renderer.render(&painter, target);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);   // keep alpha, replace colour
        painter.fillRect(target, color);
        return pixmap;
    }

private:
    QString m_path;
};

} // namespace

QIcon themedIcon(const QString &name)
{
    return QIcon(new ThemedIconEngine(u":/icons/"_s + name + u".svg"_s));   // QIcon owns the engine
}
