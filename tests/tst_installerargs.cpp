#include "InstallerArgs.h"

#include <QtTest>
#include <QDir>
#include <QTemporaryDir>

// Silent switches recognised from the installer's own markers.
class TestInstallerArgs : public QObject
{
    Q_OBJECT
private slots:
    void msiUsesMsiexec()
    {
        const QString path = "C:/setup/urun.msi";
        QCOMPARE(silentInstallArguments(path),
                 (QStringList { "/i", QDir::toNativeSeparators(path), "/qn", "/norestart" }));
    }

    void marker_data()
    {
        QTest::addColumn<QByteArray>("marker");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("inno") << QByteArray("Inno Setup")
                             << QStringList { "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" };
        QTest::newRow("nsis") << QByteArray("Nullsoft") << QStringList { "/S" };
        QTest::newRow("installshield") << QByteArray("InstallShield") << QStringList { "/s", "/v/qn" };
        QTest::newRow("wix") << QByteArray("WixBundle") << QStringList { "/quiet", "/norestart" };
        QTest::newRow("squirrel") << QByteArray("Squirrel") << QStringList { "--silent" };
    }

    void marker()
    {
        QFETCH(QByteArray, marker);
        QFETCH(QStringList, expected);
        QTemporaryDir dir;
        const QString path = dir.filePath("kurulum.exe");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray("MZ") + QByteArray(1024, '\0') + marker);
        file.close();
        QCOMPARE(silentInstallArguments(path), expected);
    }

    void unknownOrMissingInstallerGivesNothing()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("bilinmeyen.exe");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray("MZ") + QByteArray(4096, '\0'));
        file.close();
        QVERIFY(silentInstallArguments(path).isEmpty());
        QVERIFY(silentInstallArguments(dir.filePath("yok.exe")).isEmpty());
    }
};

QTEST_APPLESS_MAIN(TestInstallerArgs)
#include "tst_installerargs.moc"
