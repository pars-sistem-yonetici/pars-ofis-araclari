#include "InstalledApps.h"

#include <QSettings>

using namespace Qt::StringLiterals;

namespace {

struct InstalledEntry
{
    QString name;
    QString version;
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
            uninstall.endGroup();
            if (!name.isEmpty())
                entries.append({ name, version });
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
                result.insert(it.key(), entry.version);
                break;
            }
        }
    }
    return result;
}
