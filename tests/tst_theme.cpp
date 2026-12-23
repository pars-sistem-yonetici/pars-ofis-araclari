#include "Theme.h"

#include <QApplication>
#include <QtTest>

namespace {

double luminance(const QColor &color)
{
    const auto linear = [](double channel) {
        return channel <= 0.03928 ? channel / 12.92 : qPow((channel + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF())
        + 0.0722 * linear(color.blueF());
}

double contrastRatio(const QColor &a, const QColor &b)
{
    const double high = qMax(luminance(a), luminance(b));
    const double low = qMin(luminance(a), luminance(b));
    return (high + 0.05) / (low + 0.05);
}

} // namespace

// Every palette in both modes must stay readable: WCAG AA for text (4.5:1),
// 3:1 for control outlines and disabled text.
class TestTheme : public QObject
{
    Q_OBJECT
private slots:
    void contrast_data()
    {
        QTest::addColumn<int>("palette");
        QTest::addColumn<int>("mode");
        const auto add = [](const char *paletteName, Theme::Palette palette) {
            QTest::newRow(qPrintable(QStringLiteral("%1 light").arg(paletteName)))
                << int(palette) << int(Theme::Mode::Light);
            QTest::newRow(qPrintable(QStringLiteral("%1 dark").arg(paletteName)))
                << int(palette) << int(Theme::Mode::Dark);
        };
        add("paper", Theme::Palette::Paper);
        add("midnight", Theme::Palette::Midnight);
        add("sage", Theme::Palette::Sage);
    }

    void contrast()
    {
        QFETCH(int, palette);
        QFETCH(int, mode);
        Theme::instance()->apply(Theme::Mode(mode), Theme::Palette(palette));
        const Theme::Tokens &t = Theme::instance()->tokens();

        const struct {
            const char *what;
            QColor color;
            QColor background;
            double minimum;
        } checks[] = {
            { "text/surface", t.text, t.surface, 4.5 },
            { "text/bg", t.text, t.bg, 4.5 },
            { "muted/surface", t.textMuted, t.surface, 4.5 },
            { "muted/bg", t.textMuted, t.bg, 4.5 },
            { "accentText/surface", t.accentText, t.surface, 4.5 },
            { "accentText/accentSoft", t.accentText, t.accentSoft, 4.5 },
            { "onAccent/accent", t.onAccent, t.accent, 4.5 },
            { "success/successSoft", t.success, t.successSoft, 4.5 },
            { "warning/warningSoft", t.warning, t.warningSoft, 4.5 },
            { "dangerText/dangerSoft", t.dangerText, t.dangerSoft, 4.5 },
            { "borderStrong/surface", t.borderStrong, t.surface, 3.0 },
            { "disabled/surface", t.textDisabled, t.surface, 3.0 },
        };
        for (const auto &check : checks) {
            const double ratio = contrastRatio(check.color, check.background);
            QVERIFY2(ratio >= check.minimum,
                     qPrintable(QStringLiteral("%1: %2 (min %3)")
                                    .arg(QLatin1String(check.what))
                                    .arg(ratio, 0, 'f', 2)
                                    .arg(check.minimum)));
        }
    }

    void mixBlendsLinearly()
    {
        const QColor black(Qt::black);
        const QColor white(Qt::white);
        QCOMPARE(Theme::mix(black, white, 0.0), black);
        QCOMPARE(Theme::mix(black, white, 1.0), white);
        // Out-of-range factors are clamped.
        QCOMPARE(Theme::mix(black, white, 2.0), white);
        QCOMPARE(Theme::mix(black, white, -1.0), black);
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");   // no display in CI
    QApplication app(argc, argv);
    TestTheme test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_theme.moc"
