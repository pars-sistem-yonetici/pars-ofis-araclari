#include "Leftovers.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QSettings>

// Leftover detection for the uninstall cleanup. Only the read-only scan is
// tested: the removal path elevates through PowerShell and belongs to manual
// verification, not CI.
class TestLeftovers : public QObject
{
    Q_OBJECT
private slots:
    void findsFoldersAndRegistryKeys()
    {
        const QString appFolder = qEnvironmentVariable("APPDATA") + "/ParsTestLeftoverApp";
        QDir().mkpath(appFolder);
        QFile sample(appFolder + "/data.bin");
        QVERIFY(sample.open(QIODevice::WriteOnly));
        sample.write(QByteArray(2048, 'x'));
        sample.close();

        const QString regKey = "HKEY_CURRENT_USER\\Software\\ParsTestLeftoverApp";
        QSettings registry(regKey, QSettings::NativeFormat);
        registry.setValue("deger", 7);
        registry.sync();

        const QList<LeftoverItem> items = findLeftovers("ParsTestLeftoverApp", "ParsTestVendor", {});
        bool folderFound = false;
        bool keyFound = false;
        for (const LeftoverItem &item : items) {
            if (item.kind == LeftoverItem::Kind::Folder
                && QDir::cleanPath(item.path).compare(QDir::cleanPath(appFolder), Qt::CaseInsensitive) == 0) {
                folderFound = true;
                QVERIFY(item.bytes >= 2048);
            }
            if (item.kind == LeftoverItem::Kind::RegistryKey
                && item.path.compare(regKey, Qt::CaseInsensitive) == 0)
                keyFound = true;
        }
        QVERIFY(folderFound);
        QVERIFY(keyFound);

        QDir(appFolder).removeRecursively();
        registry.remove(QString());
        registry.sync();
    }

    void genericVendorNamesAreIgnored()
    {
        // "Microsoft" must never become a match token on its own.
        const QList<LeftoverItem> items = findLeftovers("Microsoft Office", "Microsoft", {});
        for (const LeftoverItem &item : items)
            QVERIFY(QFileInfo(item.path).fileName().compare("Microsoft", Qt::CaseInsensitive) != 0);
    }

    void suffixNamesMatchButOthersDoNot()
    {
        // The exact token and "token 7"-style children match; a different
        // product sharing the prefix ("ParsTestLeftoverApp2") does not.
        const QString exact = qEnvironmentVariable("APPDATA") + "/ParsTestSuffixApp";
        const QString suffixed = qEnvironmentVariable("APPDATA") + "/ParsTestSuffixApp 7";
        const QString other = qEnvironmentVariable("APPDATA") + "/ParsTestSuffixApp2";
        for (const QString &folder : { exact, suffixed, other })
            QDir().mkpath(folder);

        const QList<LeftoverItem> items = findLeftovers("ParsTestSuffixApp", "", {});
        QStringList paths;
        for (const LeftoverItem &item : items)
            paths.append(QDir::cleanPath(item.path));
        QVERIFY(paths.contains(QDir::cleanPath(exact)));
        QVERIFY(paths.contains(QDir::cleanPath(suffixed)));
        QVERIFY(!paths.contains(QDir::cleanPath(other)));

        for (const QString &folder : { exact, suffixed, other })
            QDir(folder).removeRecursively();
    }

    void descriptionContainsPath()
    {
        LeftoverItem item;
        item.kind = LeftoverItem::Kind::RegistryKey;
        item.path = "HKEY_CURRENT_USER\\Software\\Example";
        QVERIFY(leftoverDescription(item).contains("Example"));
    }
};

QTEST_APPLESS_MAIN(TestLeftovers)
#include "tst_leftovers.moc"
