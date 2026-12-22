#include "OfficeUtils.h"

#include <QtTest>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

// The ISO preparation folder written by the ISO page.
class TestOfficeUtils : public QObject
{
    Q_OBJECT
private slots:
    void writesConfigurationAndReadme()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString xml = "<Configuration><Add OfficeClientEdition=\"64\" /></Configuration>";
        QString error;
        QVERIFY(OfficeUtils::writeIsoPreparation(dir.path(), xml, &error));
        QVERIFY2(error.isEmpty(), qPrintable(error));

        QFile config(dir.filePath("configuration.xml"));
        QVERIFY(config.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(config.readAll()), xml);
        config.close();
        QVERIFY(QFileInfo::exists(dir.filePath("OKUBENI.txt")));
    }

    void missingDirectoryFails()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString error;
        QVERIFY(!OfficeUtils::writeIsoPreparation(dir.filePath("yok/burada"), "<Configuration/>", &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_APPLESS_MAIN(TestOfficeUtils)
#include "tst_officeutils.moc"
