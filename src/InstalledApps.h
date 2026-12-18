#pragma once

#include <QHash>
#include <QString>

// What the uninstall registry entry of a catalog program says.
struct InstalledAppDetails
{
    QString name;                  // DisplayName
    QString version;               // DisplayVersion
    QString uninstallString;       // usually interactive
    QString quietUninstallString;  // silent when the vendor provides it
};

// Installed versions of known programs, keyed by catalog id. Empty on
// platforms where the registry scan does not apply.
QHash<QString, QString> installedProgramVersions();

// The uninstall entry behind a catalog id (empty fields when unknown), from
// the newest installed version when there are several.
InstalledAppDetails installedProgramDetails(const QString &id);
