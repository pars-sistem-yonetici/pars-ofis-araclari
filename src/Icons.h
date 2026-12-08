#pragma once

#include <QIcon>
#include <QString>

// A monochrome SVG from :/icons/<name>.svg, tinted with the current theme at
// paint time. It stays sharp at any device pixel ratio and recolours itself
// when the theme changes, so call sites never rebuild their icons.
QIcon themedIcon(const QString &name);
