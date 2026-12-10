#pragma once

#include <QString>
#include <QStringList>

// Best-effort silent switches for a downloaded installer, recognised from the
// installer's own markers (MSI, Inno Setup, NSIS, InstallShield, WiX Burn,
// Squirrel). Empty when the installer type is unknown.
QStringList silentInstallArguments(const QString &path);
