#pragma once

#include <QColor>
#include <QObject>
#include <QPalette>
#include <QString>

// Spacing and shape tokens. Every margin, gap and radius in the app comes
// from here (C++) or from the same names in theme.qss (@spaceSm, @radius).
namespace Metrics {
inline constexpr int SpaceXs = 4;
inline constexpr int SpaceSm = 8;
inline constexpr int SpaceMd = 12;
inline constexpr int SpaceLg = 16;
inline constexpr int SpaceXl = 24;
inline constexpr int Radius = 7;
inline constexpr int RadiusSm = 4;
inline constexpr int ControlHeight = 32;
inline constexpr int SidebarWidth = 216;
inline constexpr int TrayMaxHeight = 210;
}

// One source of truth for colour. apply() pushes the tokens into three places
// that must never disagree: QPalette (native-painted parts, item views),
// the style sheet (theme.qss with @tokens substituted), and tokens() for
// custom paintEvent code.
class Theme : public QObject
{
    Q_OBJECT
public:
    enum class Mode { System, Light, Dark };
    Q_ENUM(Mode)
    // A palette tints the surface and accent colours; the text and status
    // colours are shared because they already meet contrast on every surface.
    enum class Palette { Paper, Midnight, Sage };
    Q_ENUM(Palette)

    struct Tokens {
        QColor bg;             // window background
        QColor chrome;         // sidebar and title bar
        QColor surface;        // inputs, cards, lists
        QColor surfaceAlt;     // hover fill
        QColor surfaceRaised;  // menus, popups, tooltips
        QColor border;         // hairlines, dividers
        QColor borderStrong;   // control outlines (3:1 against surface)
        QColor text;
        QColor textMuted;
        QColor textDisabled;
        QColor accent;         // filled controls; onAccent sits on it
        QColor accentHover;
        QColor accentPressed;
        QColor onAccent;
        QColor accentText;     // links, focus rings, selected icons (4.5:1 on surface)
        QColor accentSoft;     // selection fill; text stays `text`
        QColor danger;         // filled destructive button
        QColor dangerText;     // error borders and messages
        QColor dangerSoft;     // tinted destructive hover fill
        QColor success;
        QColor successSoft;
        QColor warning;
        QColor warningSoft;
    };

    static Theme *instance();

    void apply(Mode mode);
    void apply(Mode mode, Palette palette);
    Mode mode() const { return m_mode; }
    Palette colorPalette() const { return m_palette; }
    bool isDark() const { return m_dark; }
    const Tokens &tokens() const { return m_tokens; }

    // Linear blend, t in [0, 1]. Used for animated and tinted fills.
    static QColor mix(const QColor &from, const QColor &to, qreal t);

signals:
    void changed();

private:
    explicit Theme(QObject *parent = nullptr);
    void refresh();
    QPalette palette() const;
    QString styleSheet() const;

    Mode m_mode = Mode::System;
    Palette m_palette = Palette::Paper;
    bool m_dark = false;
    bool m_applying = false;
    Tokens m_tokens;
    QString m_template;
};
