#pragma once

#include <QHash>
#include <QString>
#include <QTranslator>

// Exit code that tells main() to rebuild the window with a new language
// instead of quitting the process.
inline constexpr int UiReloadExitCode = 124;

// Installs (or removes) the English translator for the given language id.
void applyLanguage(const QString &language);

// Loads the English strings from :/i18n/en_*.txt. Each line is
// "Turkish<TAB>English", with \n, \t, \" and \\ escapes. Unknown strings fall
// back to the Turkish source text.
class Translations : public QTranslator
{
public:
    explicit Translations(QObject *parent = nullptr);

    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;

private:
    void load(const QString &path);
    static QString unescape(const QString &text);

    QHash<QString, QString> m_map;
};
