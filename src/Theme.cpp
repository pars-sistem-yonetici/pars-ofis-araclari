#include "Theme.h"

#include <QApplication>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QStyleHints>

using namespace Qt::StringLiterals;

namespace {

Theme::Tokens lightTokens()
{
    Theme::Tokens t;
    t.bg = QColor(0xE9E5D9);
    t.chrome = QColor(0xF0EBDF);
    t.surface = QColor(0xF8F5EC);
    t.surfaceAlt = QColor(0xE9E3D3);
    t.surfaceRaised = QColor(0xFFFDF7);
    t.border = QColor(0xD6CFBD);
    t.borderStrong = QColor(0x85826F);
    t.text = QColor(0x1C232E);
    t.textMuted = QColor(0x5C6370);
    t.textDisabled = QColor(0x9CA1A8);
    t.accent = QColor(0x24417F);
    t.accentHover = QColor(0x1B3264);
    t.accentPressed = QColor(0x152649);
    t.onAccent = QColor(0xFFFFFF);
    t.accentText = QColor(0x24417F);
    t.accentSoft = QColor(0xDDE4F4);
    t.danger = QColor(0xB42318);
    t.dangerText = QColor(0xB42318);
    t.dangerSoft = QColor(0xF8E2DE);
    t.success = QColor(0x1F6B41);
    t.successSoft = QColor(0xDCEBE0);
    t.warning = QColor(0x8A5B00);
    t.warningSoft = QColor(0xF6E9C6);
    return t;
}

Theme::Tokens darkTokens()
{
    Theme::Tokens t;
    t.bg = QColor(0x111317);
    t.chrome = QColor(0x14171B);
    t.surface = QColor(0x181B20);
    t.surfaceAlt = QColor(0x22262D);
    t.surfaceRaised = QColor(0x1E2228);
    t.border = QColor(0x2A2F37);
    t.borderStrong = QColor(0x5C6470);
    t.text = QColor(0xE9E7E1);
    t.textMuted = QColor(0x9AA0AA);
    t.textDisabled = QColor(0x5F6670);
    t.accent = QColor(0x8FA8F0);
    t.accentHover = QColor(0xA9BDF6);
    t.accentPressed = QColor(0x728ACA);
    t.onAccent = QColor(0x10131A);
    t.accentText = QColor(0xA9BDF6);
    t.accentSoft = QColor(0x232C42);
    t.danger = QColor(0xC9483D);
    t.dangerText = QColor(0xF1998E);
    t.dangerSoft = QColor(0x33201E);
    t.success = QColor(0x7CC79A);
    t.successSoft = QColor(0x1D2E24);
    t.warning = QColor(0xE5B45B);
    t.warningSoft = QColor(0x302816);
    return t;
}

QString px(int value)
{
    return QString::number(value) + u"px"_s;
}

// Palettes only retint the surfaces and the accent; text and status colours
// are shared, so a new palette cannot silently break their contrast.
Theme::Tokens tinted(Theme::Tokens t, Theme::Palette palette, bool dark)
{
    switch (palette) {
    case Theme::Palette::Paper:
        break;
    case Theme::Palette::Midnight:
        if (dark) {
            t.bg = QColor(0x0C1017); t.chrome = QColor(0x0F141C);
            t.surface = QColor(0x131A24); t.surfaceAlt = QColor(0x1C2431);
            t.surfaceRaised = QColor(0x17202C); t.border = QColor(0x263041);
            t.borderStrong = QColor(0x566178);
            t.accent = QColor(0x8FA8F0); t.accentHover = QColor(0xA9BDF6);
            t.accentPressed = QColor(0x728ACA); t.accentText = QColor(0xA9BDF6);
            t.accentSoft = QColor(0x1D2A45);
        } else {
            t.bg = QColor(0xE4E8F0); t.chrome = QColor(0xEDF0F6);
            t.surface = QColor(0xF7F9FC); t.surfaceAlt = QColor(0xE2E7F0);
            t.surfaceRaised = QColor(0xFCFDFF); t.border = QColor(0xD2D8E3);
            t.borderStrong = QColor(0x7B8496);
            t.accent = QColor(0x1E3A6E); t.accentHover = QColor(0x16305C);
            t.accentPressed = QColor(0x102447); t.accentText = QColor(0x1E3A6E);
            t.accentSoft = QColor(0xD8E2F4);
        }
        break;
    case Theme::Palette::Sage:
        if (dark) {
            t.bg = QColor(0x0E1310); t.chrome = QColor(0x111711);
            t.surface = QColor(0x151C17); t.surfaceAlt = QColor(0x1F2921);
            t.surfaceRaised = QColor(0x19221B); t.border = QColor(0x28342A);
            t.borderStrong = QColor(0x59685B);
            t.accent = QColor(0x8FC7A4); t.accentHover = QColor(0xA9D8B9);
            t.accentPressed = QColor(0x74AE8A); t.accentText = QColor(0xA9D8B9);
            t.accentSoft = QColor(0x213328);
        } else {
            t.bg = QColor(0xE5E8DE); t.chrome = QColor(0xEDF0E6);
            t.surface = QColor(0xF6F8F0); t.surfaceAlt = QColor(0xE3E7D8);
            t.surfaceRaised = QColor(0xFBFDF6); t.border = QColor(0xD2D7C5);
            t.borderStrong = QColor(0x7E856E);
            t.accent = QColor(0x2D5A42); t.accentHover = QColor(0x244A36);
            t.accentPressed = QColor(0x1B3929); t.accentText = QColor(0x2D5A42);
            t.accentSoft = QColor(0xDCEADF);
        }
        break;
    }
    return t;
}

} // namespace

Theme *Theme::instance()
{
    static Theme *theme = new Theme(qApp);   // owned by the application
    return theme;
}

Theme::Theme(QObject *parent)
    : QObject(parent)
{
    QFile file(u":/theme.qss"_s);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        m_template = QString::fromUtf8(file.readAll());
    else
        qWarning("Theme: :/theme.qss is missing from the resources");

    // Follow the OS when the user has not chosen a side.
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (m_mode == Mode::System && !m_applying)
            refresh();
    });
}

void Theme::apply(Mode mode)
{
    apply(mode, m_palette);
}

void Theme::apply(Mode mode, Palette palette)
{
    m_mode = mode;
    m_palette = palette;
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // Tell the platform as well, so title bars, native dialogs and menus
    // match. Before 6.8 only our own palette and style sheet switch.
    m_applying = true;
    QStyleHints *hints = QGuiApplication::styleHints();
    if (mode == Mode::System)
        hints->unsetColorScheme();
    else
        hints->setColorScheme(mode == Mode::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    m_applying = false;
#endif
    refresh();
}

void Theme::refresh()
{
    const bool systemDark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    m_dark = m_mode == Mode::Dark || (m_mode == Mode::System && systemDark);
    m_tokens = tinted(m_dark ? darkTokens() : lightTokens(), m_palette, m_dark);

    QApplication::setPalette(palette());
    qApp->setStyleSheet(styleSheet());   // one application-wide sheet; never per-widget
    emit changed();
}

QPalette Theme::palette() const
{
    const Tokens &t = m_tokens;
    QPalette p;
    p.setColor(QPalette::Window, t.bg);
    p.setColor(QPalette::WindowText, t.text);
    p.setColor(QPalette::Base, t.surface);
    p.setColor(QPalette::AlternateBase, t.surfaceAlt);
    p.setColor(QPalette::Text, t.text);
    p.setColor(QPalette::Button, t.surface);
    p.setColor(QPalette::ButtonText, t.text);
    p.setColor(QPalette::BrightText, t.onAccent);
    p.setColor(QPalette::PlaceholderText, t.textMuted);
    p.setColor(QPalette::Highlight, t.accent);
    p.setColor(QPalette::HighlightedText, t.onAccent);
    p.setColor(QPalette::ToolTipBase, t.surfaceRaised);
    p.setColor(QPalette::ToolTipText, t.text);
    p.setColor(QPalette::Link, t.accentText);
    p.setColor(QPalette::LinkVisited, t.accentText);
    // Fusion derives frames and bevels from these.
    p.setColor(QPalette::Light, t.surface);
    p.setColor(QPalette::Midlight, t.surfaceAlt);
    p.setColor(QPalette::Mid, t.border);
    p.setColor(QPalette::Dark, t.borderStrong);
    p.setColor(QPalette::Shadow, m_dark ? QColor(Qt::black) : t.borderStrong);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    p.setColor(QPalette::Accent, t.accent);
#endif
    for (QPalette::ColorRole role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        p.setColor(QPalette::Disabled, role, t.textDisabled);
    p.setColor(QPalette::Disabled, QPalette::Highlight, t.border);
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, t.textDisabled);
    return p;
}

// Qt style sheets have no variables, so theme.qss uses @tokens and this
// substitutes them. An unknown token is a bug: it is logged and left visible.
QString Theme::styleSheet() const
{
    const Tokens &t = m_tokens;
    const QHash<QString, QString> values {
        { u"bg"_s, t.bg.name() },
        { u"chrome"_s, t.chrome.name() },
        { u"surface"_s, t.surface.name() },
        { u"surfaceAlt"_s, t.surfaceAlt.name() },
        { u"surfaceRaised"_s, t.surfaceRaised.name() },
        { u"border"_s, t.border.name() },
        { u"borderStrong"_s, t.borderStrong.name() },
        { u"text"_s, t.text.name() },
        { u"textMuted"_s, t.textMuted.name() },
        { u"textDisabled"_s, t.textDisabled.name() },
        { u"accent"_s, t.accent.name() },
        { u"accentHover"_s, t.accentHover.name() },
        { u"accentPressed"_s, t.accentPressed.name() },
        { u"onAccent"_s, t.onAccent.name() },
        { u"accentText"_s, t.accentText.name() },
        { u"accentSoft"_s, t.accentSoft.name() },
        { u"danger"_s, t.danger.name() },
        { u"dangerHover"_s, mix(t.danger, QColor(Qt::black), 0.12).name() },
        { u"dangerText"_s, t.dangerText.name() },
        { u"dangerSoft"_s, t.dangerSoft.name() },
        { u"success"_s, t.success.name() },
        { u"successSoft"_s, t.successSoft.name() },
        { u"warning"_s, t.warning.name() },
        { u"warningSoft"_s, t.warningSoft.name() },
        // QSS cannot tint an SVG, so the theme picks the file that matches it.
        { u"checkImage"_s, m_dark ? u"url(:/icons/check-ink.svg)"_s : u"url(:/icons/check-white.svg)"_s },
        { u"chevronImage"_s, m_dark ? u"url(:/icons/chevron-pale.svg)"_s : u"url(:/icons/chevron-muted.svg)"_s },
        { u"spaceXs"_s, px(Metrics::SpaceXs) },
        { u"spaceSm"_s, px(Metrics::SpaceSm) },
        { u"spaceMd"_s, px(Metrics::SpaceMd) },
        { u"spaceLg"_s, px(Metrics::SpaceLg) },
        { u"radius"_s, px(Metrics::Radius) },
        { u"radiusSm"_s, px(Metrics::RadiusSm) },
        // Controls have a 1px border on each side, so the content box is 2px shorter.
        { u"controlInner"_s, px(Metrics::ControlHeight - 2) },
    };

    static const QRegularExpression token(u"@([A-Za-z]+)"_s);
    QString out;
    out.reserve(m_template.size());
    qsizetype last = 0;
    auto it = token.globalMatch(m_template);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        out += QStringView(m_template).mid(last, match.capturedStart() - last);
        const auto value = values.constFind(match.captured(1));
        if (value != values.cend()) {
            out += *value;
        } else {
            qWarning("Theme: unknown token %s in theme.qss", qPrintable(match.captured(0)));
            out += match.captured(0);
        }
        last = match.capturedEnd();
    }
    out += QStringView(m_template).mid(last);
    return out;
}

QColor Theme::mix(const QColor &from, const QColor &to, qreal t)
{
    t = qBound(0.0, t, 1.0);
    return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * t,
                            from.greenF() + (to.greenF() - from.greenF()) * t,
                            from.blueF() + (to.blueF() - from.blueF()) * t,
                            from.alphaF() + (to.alphaF() - from.alphaF()) * t);
}
