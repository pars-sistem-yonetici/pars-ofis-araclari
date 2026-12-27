#include "DownloadManager.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

DownloadManager::DownloadManager(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
    // One timer drives every throttled reply: it keeps reading in small
    // slices while the token bucket refills.
    m_throttleTimer = new QTimer(this);
    m_throttleTimer->setInterval(50);
    connect(m_throttleTimer, &QTimer::timeout, this, [this] {
        bool waiting = false;
        for (auto it = m_jobs.begin(); it != m_jobs.end(); ++it) {
            if (it->reply && it->state == State::Running && it->reply->bytesAvailable() > 0) {
                readFromReply(it.key());
                if (it->reply && it->reply->bytesAvailable() > 0)
                    waiting = true;
            }
        }
        if (!waiting)
            m_throttleTimer->stop();
    });
    applyNetworkSettings();
}

DownloadManager::~DownloadManager()
{
    for (auto it = m_jobs.begin(); it != m_jobs.end(); ++it) {
        if (it->reply) {
            it->reply->disconnect(this);
            it->reply->abort();
            it->reply->deleteLater();
        }
        delete it->file;
    }
    m_jobs.clear();
}

QString DownloadManager::downloadDirectory()
{
    const QString custom = QSettings().value(u"downloads/directory"_s).toString().trimmed();
    if (!custom.isEmpty())
        return QDir::cleanPath(custom);
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + u"/Pars Ofis Araçları"_s;
}

void DownloadManager::openDownloadDirectory()
{
    QDir().mkpath(downloadDirectory());
    QDesktopServices::openUrl(QUrl::fromLocalFile(downloadDirectory()));
}

QString DownloadManager::uniquePath(const QString &fileName) const
{
    const QDir dir(downloadDirectory());
    QString candidate = dir.filePath(fileName);
    if (!QFileInfo::exists(candidate))
        return candidate;
    const QFileInfo info(candidate);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix();
    for (int i = 1; i < 1000; ++i) {
        const QString numbered = suffix.isEmpty()
            ? QStringLiteral("%1 (%2)").arg(base).arg(i)
            : QStringLiteral("%1 (%2).%3").arg(base).arg(i).arg(suffix);
        candidate = dir.filePath(numbered);
        if (!QFileInfo::exists(candidate))
            return candidate;
    }
    return dir.filePath(fileName);
}

void DownloadManager::start(const QString &key, const QString &displayName, const QUrl &url)
{
    if (m_jobs.contains(key))
        return;

    QDir().mkpath(downloadDirectory());

    Job job;
    job.name = displayName;
    job.url = url;
    QString fileName = url.fileName();
    if (fileName.isEmpty())
        fileName = displayName;
    fileName = fileName.left(120);
    job.path = uniquePath(fileName);
    job.file = new QFile(job.path);
    if (!job.file->open(QIODevice::WriteOnly)) {
        const QString error = job.file->errorString();
        delete job.file;
        job.file = nullptr;
        emit stateChanged(key, State::Failed, tr("Dosya yazılamadı: %1").arg(error));
        return;
    }

    m_jobs.insert(key, job);
    m_queue.append(key);
    emit stateChanged(key, State::Queued, tr("Sırada"));
    pump();
}

int DownloadManager::maxConcurrent() const
{
    return qBound(1, QSettings().value(u"downloads/maxConcurrent"_s, 3).toInt(), 6);
}

void DownloadManager::pump()
{
    int running = 0;
    for (const Job &job : m_jobs) {
        if (job.state == State::Running)
            ++running;
    }
    const int limit = maxConcurrent();
    while (running < limit && !m_queue.isEmpty()) {
        const QString key = m_queue.takeFirst();
        auto it = m_jobs.find(key);
        if (it == m_jobs.end() || it->state != State::Queued)
            continue;
        emit stateChanged(key, State::Running, tr("İndiriliyor"));
        startRequest(key);
        ++running;
    }
}

void DownloadManager::startRequest(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end())
        return;
    Job &job = it.value();

    if (job.received > 0) {
        // Resuming: append to what is already on disk and ask for the rest.
        if (!job.file)
            job.file = new QFile(job.path);
        if (!job.file->isOpen() && !job.file->open(QIODevice::Append)) {
            job.state = State::Failed;
            emit stateChanged(key, State::Failed, tr("Devam ettirilemedi: %1").arg(job.file->errorString()));
            return;
        }
    }

    QNetworkRequest request(job.url);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"OfisIndirici/1.0 (Qt)"_s);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    if (job.received > 0)
        request.setRawHeader("Range", "bytes=" + QByteArray::number(job.received) + "-");

    job.state = State::Running;
    job.reply = m_network->get(request);
    if (m_rateLimit > 0)
        job.reply->setReadBufferSize(64 * 1024);   // backpressure instead of buffering it all

    connect(job.reply, &QNetworkReply::metaDataChanged, this, [this, key] {
        auto jobIt = m_jobs.find(key);
        if (jobIt == m_jobs.end() || !jobIt->reply)
            return;
        Job &current = jobIt.value();
        const int status = current.reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            // The server ignored our Range request: start the file over.
            if (current.received > 0) {
                current.received = 0;
                if (current.file) {
                    current.file->resize(0);
                    current.file->seek(0);
                }
            }
            current.total = current.reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        } else if (status == 206) {
            const QByteArray range = current.reply->rawHeader("Content-Range");
            const int slash = range.lastIndexOf('/');
            if (slash >= 0)
                current.total = range.mid(slash + 1).toLongLong();
        }
    });

    connect(job.reply, &QNetworkReply::readyRead, this, [this, key] { readFromReply(key); });

    connect(job.reply, &QNetworkReply::finished, this, [this, key] {
        auto jobIt = m_jobs.find(key);
        if (jobIt == m_jobs.end())
            return;
        Job &current = jobIt.value();
        QNetworkReply *reply = current.reply;
        if (!reply)
            return;

        if (current.state == State::Running && reply->error() == QNetworkReply::NoError
            && m_rateLimit > 0 && reply->bytesAvailable() > 0) {
            // The transfer ended but buffered bytes are still unread: drain
            // them through the token bucket so the limit holds end to end.
            current.draining = true;
            readFromReply(key);
            return;   // finishJob() deletes the reply when the drain is done
        }

        current.reply = nullptr;
        if (current.state == State::Running && reply->error() != QNetworkReply::NoError) {
            closeFile(current);
            current.state = State::Failed;
            emit stateChanged(key, State::Failed, reply->errorString());
        } else if (current.state == State::Running) {
            const QByteArray rest = reply->readAll();
            if (current.file && !rest.isEmpty()) {
                current.file->write(rest);
                current.received += rest.size();
            }
            if (current.file)
                current.file->flush();
            closeFile(current);
            current.state = State::Done;
            if (current.total > 0)
                emit progress(key, current.total, current.total);
            emit stateChanged(key, State::Done, tr("Tamamlandı"));
            emit finished(key, current.path);
        } else {
            // Paused or cancelled: keep the partial file for a resume.
            closeFile(current);
        }
        reply->deleteLater();
        pump();   // a slot just freed up
    });
}

void DownloadManager::finishJob(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end() || !it->reply)
        return;
    Job &current = it.value();
    QNetworkReply *reply = current.reply;
    current.reply = nullptr;
    current.draining = false;
    if (current.file)
        current.file->flush();
    closeFile(current);
    current.state = State::Done;
    if (current.total > 0)
        emit progress(key, current.total, current.total);
    emit stateChanged(key, State::Done, tr("Tamamlandı"));
    emit finished(key, current.path);
    reply->deleteLater();
    pump();
}

void DownloadManager::readFromReply(const QString &key)
{
    auto jobIt = m_jobs.find(key);
    if (jobIt == m_jobs.end() || !jobIt->reply || !jobIt->file)
        return;
    Job &current = jobIt.value();
    const qint64 budget = takeBudget();
    if (budget == 0) {
        if (!m_throttleTimer->isActive())
            m_throttleTimer->start();
        return;
    }
    const QByteArray data = budget < 0 ? current.reply->readAll() : current.reply->read(budget);
    if (data.isEmpty())
        return;
    if (current.file->write(data) != data.size()) {
        current.reply->abort();
        return;
    }
    current.received += data.size();
    emit progress(key, current.received, current.total);
    if (current.draining && current.reply->bytesAvailable() == 0) {
        finishJob(key);   // the last throttled bytes are on disk
        return;
    }
    if (budget >= 0 && current.reply->bytesAvailable() > 0 && !m_throttleTimer->isActive())
        m_throttleTimer->start();
}

qint64 DownloadManager::takeBudget()
{
    if (m_rateLimit <= 0)
        return -1;
    if (!m_tokenClock.isValid()) {
        m_tokenClock.start();
        m_tokens = 0.0;
    }
    const qint64 elapsedMs = m_tokenClock.restart();
    // Refill from elapsed time; the bucket holds at most one second of data.
    m_tokens = qMin<double>(m_rateLimit, m_tokens + double(m_rateLimit) * double(elapsedMs) / 1000.0);
    const qint64 take = qint64(qMin<double>(m_tokens, 256.0 * 1024.0));
    m_tokens -= double(take);
    return take;
}

void DownloadManager::applyNetworkSettings()
{
    QSettings settings;
    m_rateLimit = qint64(qMax(0, settings.value(u"downloads/rateLimitKBps"_s, 0).toInt())) * 1024;
    m_tokens = 0.0;
    m_tokenClock.invalidate();
    if (m_rateLimit <= 0 && m_throttleTimer)
        m_throttleTimer->stop();

    // An empty proxy field means "follow the system"; otherwise
    // http://host:port or socks5://host:port, optionally user:password@.
    const QString proxy = settings.value(u"network/proxy"_s).toString().trimmed();
    if (proxy.isEmpty()) {
        QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::DefaultProxy));
    } else {
        const QUrl url = proxy.contains(u"://"_s) ? QUrl(proxy) : QUrl(u"http://"_s + proxy);
        QNetworkProxy application;
        application.setType(url.scheme().compare(u"socks5"_s, Qt::CaseInsensitive) == 0
                                ? QNetworkProxy::Socks5Proxy
                                : QNetworkProxy::HttpProxy);
        application.setHostName(url.host());
        application.setPort(quint16(url.port(8080)));
        if (!url.userName().isEmpty()) {
            application.setUser(url.userName());
            application.setPassword(url.password());
        }
        QNetworkProxy::setApplicationProxy(application);
    }
    pump();
}

void DownloadManager::pause(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end())
        return;
    if (it->state == State::Queued) {
        m_queue.removeAll(key);
        it->state = State::Paused;
        emit stateChanged(key, State::Paused, tr("Duraklatıldı"));
        pump();
        return;
    }
    if (it->state != State::Running || !it->reply)
        return;
    it->state = State::Paused;
    emit stateChanged(key, State::Paused, tr("Duraklatıldı"));
    it->reply->abort();   // the finished handler closes the file
}

void DownloadManager::resume(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end() || it->state != State::Paused)
        return;
    it->state = State::Queued;
    emit stateChanged(key, State::Queued, tr("Sırada"));
    m_queue.append(key);
    pump();
}

void DownloadManager::cancel(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end())
        return;
    m_queue.removeAll(key);
    const Job job = it.value();
    m_jobs.erase(it);
    if (job.reply) {
        job.reply->abort();
        job.reply->deleteLater();
    }
    if (job.file) {
        job.file->close();
        job.file->remove();
        delete job.file;
    }
    emit stateChanged(key, State::Cancelled, tr("İptal edildi"));
    pump();
}

void DownloadManager::pauseAll()
{
    const QStringList keys = m_jobs.keys();
    for (const QString &key : keys) {
        if (!m_jobs.contains(key))
            continue;
        const State state = m_jobs.value(key).state;
        if (state == State::Running || state == State::Queued)
            pause(key);
    }
}

void DownloadManager::resumeAll()
{
    const QStringList keys = m_jobs.keys();
    for (const QString &key : keys) {
        if (!m_jobs.contains(key))
            continue;
        if (m_jobs.value(key).state == State::Paused)
            resume(key);
    }
}

void DownloadManager::forgetFinished(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end())
        return;
    if (it->state != State::Done && it->state != State::Failed && it->state != State::Cancelled)
        return;
    delete it->file;   // the downloaded file itself stays on disk
    m_jobs.erase(it);
}

bool DownloadManager::contains(const QString &key) const
{
    return m_jobs.contains(key);
}

DownloadManager::State DownloadManager::state(const QString &key) const
{
    return m_jobs.value(key).state;
}

QString DownloadManager::localPath(const QString &key) const
{
    return m_jobs.value(key).path;
}

bool DownloadManager::anyRunning() const
{
    for (const Job &job : m_jobs) {
        if (job.state == State::Running)
            return true;
    }
    return false;
}

bool DownloadManager::anyActive() const
{
    for (const Job &job : m_jobs) {
        if (job.state == State::Running || job.state == State::Paused || job.state == State::Queued)
            return true;
    }
    return false;
}

bool DownloadManager::anyFinished() const
{
    for (const Job &job : m_jobs) {
        if (job.state == State::Done)
            return true;
    }
    return false;
}

QList<DownloadManager::Record> DownloadManager::activeJobs() const
{
    QList<Record> records;
    for (auto it = m_jobs.cbegin(); it != m_jobs.cend(); ++it) {
        if (it->state == State::Done || it->state == State::Failed || it->state == State::Cancelled)
            continue;
        records.append({ it.key(), it->name, it->path, it->url, it->received });
    }
    return records;
}

void DownloadManager::restore(const QString &key, const QString &name, const QUrl &url, const QString &path)
{
    const QFileInfo info(path);
    if (m_jobs.contains(key) || !info.exists())
        return;
    Job job;
    job.name = name;
    job.url = url;
    job.path = path;
    job.received = info.size();
    job.state = State::Paused;
    job.file = new QFile(path);
    m_jobs.insert(key, job);
    emit stateChanged(key, State::Paused, tr("Duraklatıldı"));
}

QString DownloadManager::formatBytes(qint64 bytes)
{
    const double megabytes = double(bytes) / (1024.0 * 1024.0);
    if (megabytes >= 1024.0) {
        QString number = QString::number(megabytes / 1024.0, 'f', 1);
        number.replace(QString(u"."_s), QString(u","_s));
        return number + u" GB"_s;
    }
    QString number = QString::number(qMax(0.0, megabytes), 'f', 1);
    number.replace(QString(u"."_s), QString(u","_s));
    return number + u" MB"_s;
}

void DownloadManager::closeFile(Job &job)
{
    if (!job.file)
        return;
    job.file->flush();
    job.file->close();
}
