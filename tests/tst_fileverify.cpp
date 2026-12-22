#include "FileVerify.h"

#include <QtTest>
#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>

// SHA-256 of downloaded files (used to verify installers and updates).
class TestFileVerify : public QObject
{
    Q_OBJECT
private slots:
    void sha256OfKnownContent()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("data.bin");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray content = "hello pars ofis";
        file.write(content);
        file.close();

        const QString expected = QString::fromLatin1(
            QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex());
        QCOMPARE(fileSha256(path), expected);
    }

    void missingFileIsEmpty()
    {
        QVERIFY(fileSha256("C:/bu/dosya/yok.bin").isEmpty());
    }
};

QTEST_APPLESS_MAIN(TestFileVerify)
#include "tst_fileverify.moc"
