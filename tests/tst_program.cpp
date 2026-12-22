#include "Program.h"

#include <QtTest>

// Version comparison behind the "Güncelleme var" badge and the Güncelle action.
class TestProgram : public QObject
{
    Q_OBJECT
private slots:
    void updateAvailableWhenInstalledIsOlder()
    {
        QVERIFY(updateAvailableFor("8.8.0", "8.9.9.1"));
        QVERIFY(updateAvailableFor("1.0", "1.0.1"));
        QVERIFY(updateAvailableFor("15.9", "16.0"));
    }

    void noUpdateWhenEqualOrNewer()
    {
        QVERIFY(!updateAvailableFor("8.9.9.1", "8.9.9.1"));
        QVERIFY(!updateAvailableFor("9.0", "8.9.9.1"));
    }

    void yearLikeCatalogVersionIsNotCompared()
    {
        // "2019" is a product name, not a version: never an update.
        QVERIFY(!updateAvailableFor("16.0.19127", "2019"));
        QVERIFY(!updateAvailableFor("16.0.19127", "2024"));
        QVERIFY(!updateAvailableFor("16.0.19127", "S"));
    }

    void unknownVersionsNeverUpdate()
    {
        QVERIFY(!updateAvailableFor("", "1.2.3"));
        QVERIFY(!updateAvailableFor("abc", "1.2.3"));
        QVERIFY(!updateAvailableFor("1.2.3", ""));
    }
};

QTEST_APPLESS_MAIN(TestProgram)
#include "tst_program.moc"
