#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QUrl>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

// Real HTTP downloads with pause/resume (Range requests) and cancel.
// Files land in the user's Downloads folder, inside "Pars Ofis Araçları".
// A small queue honours the concurrent-download setting; a shared token
// bucket enforces the optional speed limit.
class DownloadManager : public QObject
{
    Q_OBJECT
public:
    enum class State { Queued, Running, Paused, Done, Failed, Cancelled };
    Q_ENUM(State)

    explicit DownloadManager(QObject *parent = nullptr);
    ~DownloadManager() override;

    void start(const QString &key, const QString &displayName, const QUrl &url);
    void pause(const QString &key);
    void resume(const QString &key);
    void cancel(const QString &key);
    void pauseAll();
    void resumeAll();
    // Forgets a finished job without touching the downloaded file.
    void forgetFinished(const QString &key);

    // Re-reads the speed limit and proxy from QSettings, then fills free slots.
    void applyNetworkSettings();

    bool contains(const QString &key) const;
    State state(const QString &key) const;
    QString localPath(const QString &key) const;
    static QString downloadDirectory();
    static void openDownloadDirectory();

    bool anyRunning() const;
    bool anyActive() const;      // running, queued or paused
    bool anyFinished() const;    // done

    struct Record
    {
        QString key;
        QString name;
        QString path;
        QUrl url;
        qint64 received = 0;
    };
    QList<Record> activeJobs() const;
    // Recreates a paused job from a previous session; the file on disk is the
    // source of truth for how much was already downloaded.
    void restore(const QString &key, const QString &name, const QUrl &url, const QString &path);

    static QString formatBytes(qint64 bytes);

signals:
    void progress(const QString &key, qint64 received, qint64 total);
    void stateChanged(const QString &key, DownloadManager::State state, const QString &message);
    void finished(const QString &key, const QString &path);

private:
    struct Job
    {
        QString name;
        QUrl url;
        QNetworkReply *reply = nullptr;
        QFile *file = nullptr;
        qint64 received = 0;
        qint64 total = -1;
        State state = State::Queued;
        QString path;
        bool draining = false;   // transfer ended; still flushing through the rate limit
    };

    void startRequest(const QString &key);
    void closeFile(Job &job);
    QString uniquePath(const QString &fileName) const;
    // Marks a drained job as done and frees its slot.
    void finishJob(const QString &key);
    // Starts queued jobs while fewer than the configured number run.
    void pump();
    int maxConcurrent() const;
    // Moves received bytes to disk, respecting the shared speed limit.
    void readFromReply(const QString &key);
    // Bytes this read may consume; -1 means unlimited, 0 means wait.
    qint64 takeBudget();

    QNetworkAccessManager *m_network = nullptr;
    QHash<QString, Job> m_jobs;
    QStringList m_queue;             // keys waiting for a free slot, in order
    QTimer *m_throttleTimer = nullptr;
    QElapsedTimer m_tokenClock;
    double m_tokens = 0.0;
    qint64 m_rateLimit = 0;           // bytes per second, 0 = unlimited
};
