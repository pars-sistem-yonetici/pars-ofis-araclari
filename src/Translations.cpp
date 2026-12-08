#include "Translations.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

void applyLanguage(const QString &language)
{
    static QTranslator *translator = nullptr;
    if (translator) {
        QCoreApplication::removeTranslator(translator);
        delete translator;
        translator = nullptr;
    }
    if (language == u"en"_s) {
        translator = new Translations(QCoreApplication::instance());
        QCoreApplication::installTranslator(translator);
    }
}

Translations::Translations(QObject *parent)
    : QTranslator(parent)
{
    const QDir directory(u":/i18n"_s);
    const QStringList files = directory.entryList({ u"en_*.txt"_s }, QDir::Files, QDir::Name);
    for (const QString &file : files)
        load(directory.filePath(file));
}

QString Translations::translate(const char *, const char *sourceText, const char *, int n) const
{
    if (!sourceText)
        return {};
    const auto it = m_map.constFind(QString::fromUtf8(sourceText));
    if (it == m_map.cend())
        return {};
    QString english = *it;
    if (n >= 0)
        english.replace(u"%n"_s, QString::number(n));
    return english;
}

void Translations::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QString(u"\n"_s));
    for (const QString &line : lines) {
        if (line.isEmpty() || line.startsWith(QString(u"#"_s)))
            continue;
        const int tab = line.indexOf(QLatin1Char('\t'));
        if (tab < 0)
            continue;
        m_map.insert(unescape(line.left(tab)), unescape(line.mid(tab + 1)));
    }
}

QString Translations::unescape(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar character = text.at(i);
        if (character == QLatin1Char('\\') && i + 1 < text.size()) {
            const QChar next = text.at(++i);
            if (next == QLatin1Char('n'))
                out += QLatin1Char('\n');
            else if (next == QLatin1Char('t'))
                out += QLatin1Char('\t');
            else if (next == QLatin1Char('"'))
                out += QLatin1Char('"');
            else if (next == QLatin1Char('\\'))
                out += QLatin1Char('\\');
            else {
                out += QLatin1Char('\\');
                out += next;
            }
        } else {
            out += character;
        }
    }
    return out;
}
