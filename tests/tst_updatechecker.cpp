#include "UpdateChecker.h"

#include <QtTest>

// The network-free decision logic of the update check.
class TestUpdateChecker : public QObject
{
    Q_OBJECT
private slots:
    void newerVersionWithAPackageIsAvailable()
    {
        QCOMPARE(int(UpdateChecker::statusForVersion("1.4.1", "1.5.0", true, true)),
                 int(UpdateInfo::Status::Available));
        // Either package alone is enough for the matching install kind.
        QCOMPARE(int(UpdateChecker::statusForVersion("1.4.1", "1.5.0", true, false)),
                 int(UpdateInfo::Status::Available));
        QCOMPARE(int(UpdateChecker::statusForVersion("1.4.1", "1.5.0", false, true)),
                 int(UpdateInfo::Status::Available));
    }

    void releaseWithoutAssetsHasNoPackage()
    {
        QCOMPARE(int(UpdateChecker::statusForVersion("1.4.1", "1.5.0", false, false)),
                 int(UpdateInfo::Status::NoPackage));
    }

    void sameOrOlderIsUpToDate()
    {
        QCOMPARE(int(UpdateChecker::statusForVersion("1.5.0", "1.5.0", true, true)),
                 int(UpdateInfo::Status::UpToDate));
        QCOMPARE(int(UpdateChecker::statusForVersion("2.0.0", "1.5.0", true, true)),
                 int(UpdateInfo::Status::UpToDate));
    }

    void unparsableTagFails()
    {
        QCOMPARE(int(UpdateChecker::statusForVersion("1.5.0", "", true, true)),
                 int(UpdateInfo::Status::Failed));
        QCOMPARE(int(UpdateChecker::statusForVersion("1.5.0", "sürüm", true, true)),
                 int(UpdateInfo::Status::Failed));
    }
};

QTEST_APPLESS_MAIN(TestUpdateChecker)
#include "tst_updatechecker.moc"
