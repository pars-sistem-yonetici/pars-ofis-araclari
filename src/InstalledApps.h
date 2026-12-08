#pragma once

#include <QHash>
#include <QString>

// Installed versions of known programs, keyed by catalog id. Empty on
// platforms where the registry scan does not apply.
QHash<QString, QString> installedProgramVersions();
