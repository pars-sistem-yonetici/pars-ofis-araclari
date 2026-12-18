#include "InstalledApps.h"

#include <QSettings>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

namespace {

struct InstalledEntry
{
    QString name;
    QString version;
    QString uninstall;
    QString quietUninstall;
};

QList<InstalledEntry> uninstallEntries()
{
    QList<InstalledEntry> entries;
#ifdef Q_OS_WIN
    const QStringList roots = {
        u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"_s,
        u"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"_s,
        u"HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"_s,
    };
    for (const QString &root : roots) {
        QSettings uninstall(root, QSettings::NativeFormat);
        for (const QString &group : uninstall.childGroups()) {
            uninstall.beginGroup(group);
            const QString name = uninstall.value(u"DisplayName"_s).toString();
            const QString version = uninstall.value(u"DisplayVersion"_s).toString();
            const QString uninstallString = uninstall.value(u"UninstallString"_s).toString();
            const QString quietUninstallString = uninstall.value(u"QuietUninstallString"_s).toString();
            uninstall.endGroup();
            if (!name.isEmpty())
                entries.append({ name, version, uninstallString, quietUninstallString });
        }
    }
#endif
    return entries;
}

// Conservative name patterns: a wrong match would claim an app is installed.
const QHash<QString, QStringList> &namePatterns()
{
    static const QHash<QString, QStringList> patterns {
        { u"libreoffice"_s, { u"LibreOffice"_s } },
        { u"wps"_s, { u"WPS Office"_s } },
        { u"onlyoffice"_s, { u"ONLYOFFICE"_s } },
        { u"openoffice"_s, { u"OpenOffice"_s } },
        { u"freeoffice"_s, { u"FreeOffice"_s } },
        { u"acrobat"_s, { u"Adobe Acrobat"_s } },
        { u"foxit"_s, { u"Foxit"_s } },
        { u"sumatra"_s, { u"SumatraPDF"_s } },
        { u"pdf24"_s, { u"PDF24"_s } },
        { u"calibre"_s, { u"Calibre"_s } },
        { u"notepadpp"_s, { u"Notepad++"_s } },
        { u"powertoys"_s, { u"PowerToys"_s } },
        { u"sharex"_s, { u"ShareX"_s } },
        { u"joplin"_s, { u"Joplin"_s } },
        { u"appflowy"_s, { u"AppFlowy"_s } },
        { u"drawio"_s, { u"draw.io"_s } },
        { u"syncthing"_s, { u"Syncthing"_s } },
        { u"siyuan"_s, { u"SiYuan"_s } },
        { u"marktext"_s, { u"MarkText"_s } },
        { u"m365"_s, { u"Microsoft 365"_s } },
    };
    return patterns;
}

// Office ClickToRun keeps the real product ids and build number in one place,
// which the uninstall entries do not reliably expose per edition.
void addClickToRunEntries(QHash<QString, QString> &result)
{
#ifdef Q_OS_WIN
    const QSettings configuration(u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Office\\ClickToRun\\Configuration"_s,
                                  QSettings::NativeFormat);
    const QString version = configuration.value(u"VersionToReport"_s).toString();
    const QStringList products = configuration.value(u"ProductReleaseIds"_s).toString().split(u',');
    for (const QString &raw : products) {
        const QString product = raw.trimmed();
        if (product.isEmpty())
            continue;
        if (product.startsWith(u"O365"_s) || product.startsWith(u"M365"_s)) {
            result.insert(u"m365"_s, version);
            continue;
        }
        if (product.contains(u"Visio"_s, Qt::CaseInsensitive) && product.contains(u"2024"_s)) {
            result.insert(u"visio2024"_s, version);
            continue;
        }
        if (product.contains(u"Project"_s, Qt::CaseInsensitive) && product.contains(u"2024"_s)) {
            result.insert(u"project2024"_s, version);
            continue;
        }
        QString year;
        for (const QString &candidate : { u"2016"_s, u"2019"_s, u"2021"_s, u"2024"_s }) {
            if (product.contains(candidate)) {
                year = candidate;
                break;
            }
        }
        if (year.isEmpty())
            continue;
        const bool standard = product.contains(u"Standard"_s, Qt::CaseInsensitive);
        result.insert(u"office"_s + year + (standard ? u"std"_s : QString()), version);
    }
#else
    Q_UNUSED(result)
#endif
}

} // namespace

QHash<QString, QString> installedProgramVersions()
{
    QHash<QString, QString> result;
    const QList<InstalledEntry> entries = uninstallEntries();
    for (auto it = namePatterns().cbegin(); it != namePatterns().cend(); ++it) {
        for (const InstalledEntry &entry : entries) {
            bool match = false;
            for (const QString &needle : it.value()) {
                if (entry.name.contains(needle, Qt::CaseInsensitive)) {
                    match = true;
                    break;
                }
            }
            if (match) {
                // Several uninstall entries can describe the same product (for
                // example an old and a new VLC side by side): keep the newest.
                const auto current = result.constFind(it.key());
                const QVersionNumber candidate = QVersionNumber::fromString(entry.version);
                const QVersionNumber existing = current == result.cend()
                    ? QVersionNumber() : QVersionNumber::fromString(*current);
                if (current == result.cend() || candidate > existing)
                    result.insert(it.key(), entry.version);
            }
        }
    }
    addClickToRunEntries(result);
    return result;
}

InstalledAppDetails installedProgramDetails(const QString &id)
{
    InstalledAppDetails details;
    const auto patterns = namePatterns().constFind(id);
    if (patterns == namePatterns().cend())
        return details;

    InstalledEntry best;
    QVersionNumber bestVersion;
    for (const InstalledEntry &entry : uninstallEntries()) {
        bool match = false;
        for (const QString &needle : patterns.value()) {
            if (entry.name.contains(needle, Qt::CaseInsensitive)) {
                match = true;
                break;
            }
        }
        if (!match)
            continue;
        // Same rule as installedProgramVersions(): the newest entry wins.
        const QVersionNumber candidate = QVersionNumber::fromString(entry.version);
        if (best.name.isEmpty() || candidate > bestVersion) {
            best = entry;
            bestVersion = candidate;
        }
    }
    details.name = best.name;
    details.version = best.version;
    details.uninstallString = best.uninstall;
    details.quietUninstallString = best.quietUninstall;
    return details;
}
