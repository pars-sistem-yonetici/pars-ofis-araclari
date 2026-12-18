#include "Leftovers.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace {

// Names too generic to attribute to one program.
bool isGenericToken(const QString &token)
{
    static const QStringList blocked = {
        u"microsoft"_s, u"windows"_s, u"google"_s, u"adobe"_s, u"apple"_s, u"mozilla"_s,
        u"the"_s, u"inc"_s, u"ltd"_s, u"llc"_s, u"gmbh"_s, u"software"_s, u"corporation"_s,
        u"company"_s, u"team"_s, u"foundation"_s, u"project"_s, u"office"_s, u"player"_s,
        u"utilities"_s, u"tools"_s, u"program"_s,
    };
    return token.size() < 3 || blocked.contains(token.toLower());
}

// "Notepad++ (64-bit x64)" -> "Notepad++"; "Foo 2.1.3" -> "Foo".
QString cleanName(const QString &text)
{
    QString name = text;
    const int paren = name.indexOf(u'(');
    if (paren > 0)
        name = name.left(paren);
    static const QRegularExpression version(u"\\s+v?\\d+(\\.\\d+)+.*$"_s);
    name.remove(version);
    return name.trimmed();
}

QStringList tokensFor(const QString &displayName, const QString &vendor)
{
    QStringList tokens;
    const auto add = [&tokens](const QString &raw) {
        const QString token = cleanName(raw);
        if (!isGenericToken(token) && !tokens.contains(token, Qt::CaseInsensitive))
            tokens.append(token);
    };
    add(displayName);
    add(vendor);
    return tokens;
}

// Exact name, or a name with a suffix ("LibreOffice 7"); never a prefix that
// could belong to a different product ("Notepad" vs "Notepad2").
bool nameMatches(const QString &child, const QString &token)
{
    if (child.compare(token, Qt::CaseInsensitive) == 0)
        return true;
    return child.startsWith(token + u' ', Qt::CaseInsensitive)
        || child.startsWith(token + u'-', Qt::CaseInsensitive)
        || child.startsWith(token + u'_', Qt::CaseInsensitive);
}

} // namespace

QList<LeftoverItem> findLeftovers(const QString &displayName, const QString &vendor,
                                  const QString &installLocation)
{
    QList<LeftoverItem> items;
    const QStringList tokens = tokensFor(displayName, vendor);
    if (tokens.isEmpty())
        return items;

    const auto seen = [&items](LeftoverItem::Kind kind, const QString &path) {
        for (const LeftoverItem &item : items) {
            if (item.kind == kind && item.path.compare(path, Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    };
    const auto addFolder = [&items, &seen](const QString &path) {
        if (path.isEmpty() || !QFileInfo(path).isDir() || seen(LeftoverItem::Kind::Folder, path))
            return;
        LeftoverItem item;
        item.kind = LeftoverItem::Kind::Folder;
        item.path = QDir::cleanPath(path);
        qint64 bytes = 0;
        QDirIterator it(item.path, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            bytes += it.fileInfo().size();
        }
        item.bytes = bytes;
        items.append(item);
    };
    const auto addKey = [&items, &seen](const QString &key) {
        QSettings probe(key, QSettings::NativeFormat);
        if (probe.childKeys().isEmpty() && probe.childGroups().isEmpty())
            return;   // the key does not exist or holds nothing
        if (seen(LeftoverItem::Kind::RegistryKey, key))
            return;
        LeftoverItem item;
        item.kind = LeftoverItem::Kind::RegistryKey;
        item.path = key;
        items.append(item);
    };

    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    const QStringList folderRoots = {
        qEnvironmentVariable("APPDATA"),
        localAppData,
        localAppData + u"/Programs"_s,
        qEnvironmentVariable("PROGRAMDATA"),
    };
    for (const QString &root : folderRoots) {
        if (root.isEmpty())
            continue;
        const QDir dir(root);
        const QStringList children = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &child : children) {
            for (const QString &token : tokens) {
                if (nameMatches(child, token)) {
                    addFolder(dir.filePath(child));
                    break;
                }
            }
        }
    }
    // The install folder itself, but only when its name is clearly the program's.
    if (!installLocation.isEmpty()) {
        const QString leaf = QFileInfo(installLocation).fileName();
        for (const QString &token : tokens) {
            if (nameMatches(leaf, token)) {
                addFolder(installLocation);
                break;
            }
        }
    }

    const QStringList registryRoots = {
        u"HKEY_CURRENT_USER\\Software"_s,
        u"HKEY_LOCAL_MACHINE\\SOFTWARE"_s,
        u"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node"_s,
    };
    for (const QString &root : registryRoots) {
        QSettings registry(root, QSettings::NativeFormat);
        const QStringList children = registry.childGroups();
        for (const QString &child : children) {
            for (const QString &token : tokens) {
                if (nameMatches(child, token)) {
                    addKey(root + u'\\' + child);
                    break;
                }
            }
        }
    }
    return items;
}

QString leftoverDescription(const LeftoverItem &item)
{
    if (item.kind == LeftoverItem::Kind::RegistryKey)
        return QCoreApplication::translate("Leftovers", "Kayıt defteri: %1").arg(item.path);
    return QCoreApplication::translate("Leftovers", "Klasör: %1 (%2 MB)")
        .arg(QDir::toNativeSeparators(item.path), QString::number(item.bytes / (1024.0 * 1024.0), 'f', 1));
}

// Remove-Item speaks the PowerShell provider syntax (HKCU:\...), not the
// native registry path.
QString providerPath(const QString &path)
{
    if (path.startsWith(u"HKEY_CURRENT_USER\\"_s, Qt::CaseInsensitive))
        return u"HKCU:"_s + path.mid(17);
    if (path.startsWith(u"HKEY_LOCAL_MACHINE\\"_s, Qt::CaseInsensitive))
        return u"HKLM:"_s + path.mid(18);
    if (path.startsWith(u"HKEY_CLASSES_ROOT\\"_s, Qt::CaseInsensitive))
        return u"HKCR:"_s + path.mid(18);
    return path;
}

QStringList removeLeftovers(const QList<LeftoverItem> &items)
{
    QStringList report;
    if (items.isEmpty())
        return report;

    // One elevated script deletes everything; it reports through a log file
    // because the elevated process cannot write to our captured stdout.
    const QString logPath = QDir::tempPath() + u"/pars-ofis-leftovers.log"_s;
    const QString scriptPath = QDir::tempPath() + u"/pars-ofis-leftovers.ps1"_s;
    QFile::remove(logPath);

    QString script = u"$log = New-Object System.Collections.Generic.List[string]\n"_s;
    for (const LeftoverItem &item : items) {
        const QString path = QString(providerPath(item.path)).replace(u"'"_s, u"''"_s);
        script += u"try { Remove-Item -LiteralPath '%1' -Recurse -Force -ErrorAction Stop; "
                  "$log.Add('OK|%1') } catch { $log.Add('FAIL|%1|' + $_.Exception.Message) }\n"_s
                      .arg(path);
    }
    script += u"$log -join [Environment]::NewLine | Out-File -FilePath '%1' -Encoding utf8\n"_s
                  .arg(QString(logPath).replace(u"'"_s, u"''"_s));
    QFile scriptFile(scriptPath);
    if (!scriptFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return { QCoreApplication::translate("Leftovers", "Temizlik betiği yazılamadı.") };
    scriptFile.write(script.toUtf8());
    scriptFile.close();

    const QString outer =
        u"$p = Start-Process -FilePath 'powershell.exe' "
        "-ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','%1' "
        "-Verb RunAs -Wait -PassThru; exit $p.ExitCode"_s
            .arg(QString(scriptPath).replace(u"'"_s, u"''"_s));
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(outer.utf16()), outer.size() * 2).toBase64();

    QProcess process;
    process.start(u"powershell.exe"_s,
                  { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                    QString::fromLatin1(encoded) });
    process.waitForFinished(120000);

    QFile logFile(logPath);
    if (logFile.open(QIODevice::ReadOnly)) {
        const QStringList lines = QString::fromUtf8(logFile.readAll()).split(u'\n', Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QStringList parts = line.trimmed().split(u'|');
            if (parts.value(0) == u"OK")
                report.append(QCoreApplication::translate("Leftovers", "Silindi: %1").arg(parts.value(1)));
            else
                report.append(QCoreApplication::translate("Leftovers", "Silinemedi: %1 (%2)")
                                  .arg(parts.value(1), parts.value(2)));
        }
    } else {
        report.append(QCoreApplication::translate("Leftovers",
                                                  "Temizlik çalıştırılamadı (yönetici izni verilmedi?)."));
    }    QFile::remove(scriptPath);
    QFile::remove(logPath);
    return report;
}
