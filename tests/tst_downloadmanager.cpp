#include "DownloadManager.h"

#include <QtTest>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

// Exercises the real download engine against a local HTTP server: the
// concurrency queue and the shared speed limit. The test gives the process its
// own QSettings scope, so it never touches the application's settings.
class TestDownloadManager : public QObject
{
    Q_OBJECT
private:
    QTcpServer m_server;
    QByteArray m_body;
    QTemporaryDir m_dir;

    QUrl urlFor(const QString &file) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/%2").arg(m_server.serverPort()).arg(file));
    }

    void answerRequests()
    {
        while (m_server.hasPendingConnections()) {
            QTcpSocket *socket = m_server.nextPendingConnection();
            const auto respond = [this, socket] {
                if (socket->property("answered").toBool())
                    return;
                const QByteArray request = socket->property("request").toByteArray() + socket->readAll();
                socket->setProperty("request", request);
                if (!request.contains("\r\n\r\n"))
                    return;
                socket->setProperty("answered", true);
                int start = 0;
                const QRegularExpression range(QStringLiteral("Range: bytes=(\\d+)-"),
                                               QRegularExpression::CaseInsensitiveOption);
                const auto match = range.match(QString::fromLatin1(request));
                if (match.hasMatch())
                    start = match.captured(1).toInt();
                const QByteArray chunk = m_body.mid(start);
                QByteArray header = "HTTP/1.1 ";
                header += start > 0 ? "206 Partial Content\r\n" : "200 OK\r\n";
                header += "Content-Length: " + QByteArray::number(chunk.size()) + "\r\n";
                if (start > 0) {
                    header += "Content-Range: bytes " + QByteArray::number(start) + "-"
                        + QByteArray::number(m_body.size() - 1) + "/" + QByteArray::number(m_body.size()) + "\r\n";
                }
                header += "Connection: close\r\n\r\n";
                socket->write(header);
                socket->write(chunk);
                // The socket owns buffered writes until the peer hangs up:
                // deleting it here would cut the body short.
                connect(socket, &QTcpSocket::disconnected, socket, &QTcpSocket::deleteLater);
                socket->disconnectFromHost();
            };
            connect(socket, &QTcpSocket::readyRead, socket, respond);
            if (socket->bytesAvailable() > 0)
                respond();
        }
    }

private slots:
    void initTestCase()
    {
        // Isolated settings scope: DownloadManager reads the same QSettings().
        QCoreApplication::setOrganizationName(QStringLiteral("ParsTest"));
        QCoreApplication::setApplicationName(QStringLiteral("DownloadManagerTest"));
        QSettings().clear();
        QVERIFY(m_dir.isValid());
        QSettings().setValue(QStringLiteral("downloads/directory"), m_dir.path());

        m_body = QByteArray(256 * 1024, '\0');
        for (int i = 0; i < m_body.size(); ++i)
            m_body[i] = char('a' + i % 23);

        QVERIFY(m_server.listen(QHostAddress::LocalHost));
        connect(&m_server, &QTcpServer::newConnection, this, &TestDownloadManager::answerRequests);
    }

    void cleanupTestCase()
    {
        QSettings().clear();
    }

    void formatBytesUsesReadableUnits()
    {
        QVERIFY(DownloadManager::formatBytes(512 * 1024).endsWith(QStringLiteral("MB")));
        QVERIFY(DownloadManager::formatBytes(qint64(3) * 1024 * 1024 * 1024).endsWith(QStringLiteral("GB")));
        QCOMPARE(DownloadManager::formatBytes(0), QStringLiteral("0,0 MB"));
    }

    void concurrentLimitQueuesTheRest()
    {
        QSettings().setValue(QStringLiteral("downloads/maxConcurrent"), 1);
        QSettings().setValue(QStringLiteral("downloads/rateLimitKBps"), 0);
        DownloadManager manager;
        int running = 0;
        int maxRunning = 0;
        connect(&manager, &DownloadManager::stateChanged, this,
                [&running, &maxRunning](const QString &, DownloadManager::State state, const QString &) {
                    if (state == DownloadManager::State::Running) {
                        ++running;
                        maxRunning = qMax(maxRunning, running);
                    } else if (state == DownloadManager::State::Done
                               || state == DownloadManager::State::Failed) {
                        --running;
                    }
                });
        QSignalSpy finished(&manager, &DownloadManager::finished);
        manager.start("a", "a", urlFor("a.bin"));
        manager.start("b", "b", urlFor("b.bin"));
        manager.start("c", "c", urlFor("c.bin"));
        QVERIFY(finished.wait(30000));
        QTRY_COMPARE(finished.count(), 3);
        QCOMPARE(maxRunning, 1);
    }

    void speedLimitPacesTheDownload()
    {
        QSettings().setValue(QStringLiteral("downloads/maxConcurrent"), 3);
        QSettings().setValue(QStringLiteral("downloads/rateLimitKBps"), 100);   // 100 KB/s
        DownloadManager manager;
        QSignalSpy finished(&manager, &DownloadManager::finished);
        QElapsedTimer clock;
        clock.start();
        manager.start("slow", "slow", urlFor("slow.bin"));
        QVERIFY(finished.wait(30000));
        const qint64 elapsed = clock.elapsed();
        // 256 KB at 100 KB/s cannot finish faster than about 2,5 s.
        QVERIFY2(elapsed >= 2000, qPrintable(QStringLiteral("elapsed: %1 ms").arg(elapsed)));

        QFile file(manager.localPath("slow"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), m_body);
        QSettings().setValue(QStringLiteral("downloads/rateLimitKBps"), 0);
    }
};

QTEST_GUILESS_MAIN(TestDownloadManager)
#include "tst_downloadmanager.moc"
