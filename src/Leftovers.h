#pragma once

#include <QList>
#include <QString>

// A file-system folder or registry key that a program left behind after it
// was uninstalled.
struct LeftoverItem
{
    enum class Kind { Folder, RegistryKey };
    Kind kind = Kind::Folder;
    QString path;      // native folder path or registry key (HKEY_... form)
    qint64 bytes = 0;  // folders only
};

// Finds leftovers of a just-uninstalled program. Matching is conservative:
// exact child names derived from the display name and the publisher, never
// generic words ("Microsoft" and friends are ignored).
QList<LeftoverItem> findLeftovers(const QString &displayName, const QString &vendor,
                                  const QString &installLocation);

// Human-readable one-liner for the confirmation list.
QString leftoverDescription(const LeftoverItem &item);

// Deletes the given items through one elevated PowerShell (registry keys and
// folders both go through Remove-Item). Returns a per-item report.
QStringList removeLeftovers(const QList<LeftoverItem> &items);
