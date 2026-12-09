#pragma once

#include <QHash>
#include <QObject>
#include <QUrl>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;

// Real HTTP downloads with pause/resume (Range requests) and cancel.
// Files land in the user's Downloads folder, inside "Pars Ofis Araçları".
class DownloadManager : public QObject
{
    Q_OBJECT
public:
    enum class State { Running, Paused, Done, Failed, Cancelled };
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

    bool contains(const QString &key) const;
    State state(const QString &key) const;
    QString localPath(const QString &key) const;
    static QString downloadDirectory();
    static void openDownloadDirectory();

    bool anyRunning() const;
    bool anyActive() const;      // running or paused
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
        State state = State::Running;
        QString path;
    };

    void startRequest(const QString &key);
    void closeFile(Job &job);
    QString uniquePath(const QString &fileName) const;

    QNetworkAccessManager *m_network = nullptr;
    QHash<QString, Job> m_jobs;
};
