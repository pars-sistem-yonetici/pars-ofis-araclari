#include "InstallerArgs.h"

#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

QStringList silentInstallArguments(const QString &path)
{
    if (path.endsWith(u".msi"_s, Qt::CaseInsensitive))
        return { u"/i"_s, QDir::toNativeSeparators(path), u"/qn"_s, u"/norestart"_s };

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // Markers live in the executable header of these installers, so the first
    // few megabytes are enough without reading multi-hundred-MB packages.
    const QByteArray head = file.read(8 * 1024 * 1024);
    const auto has = [&head](const char *marker) { return head.contains(marker); };

    if (has("Inno Setup") || has("InnoSetup"))
        return { u"/VERYSILENT"_s, u"/SUPPRESSMSGBOXES"_s, u"/NORESTART"_s };
    if (has("Nullsoft"))
        return { u"/S"_s };
    if (has("InstallShield"))
        return { u"/s"_s, u"/v/qn"_s };
    if (has("WixBundle") || has("wixburn"))
        return { u"/quiet"_s, u"/norestart"_s };
    if (has("Squirrel"))
        return { u"--silent"_s };
    return {};
}
