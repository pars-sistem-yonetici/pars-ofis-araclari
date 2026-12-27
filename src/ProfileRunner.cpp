#include "ProfileRunner.h"

#include "DownloadManager.h"
#include "OfficeSetup.h"
#include "ProgramModel.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

using namespace Qt::StringLiterals;

namespace {

QStringList splitList(const QString &value)
{
    QStringList items;
    for (QString item : value.split(u',')) {
        item = item.trimmed();
        if (!item.isEmpty())
            items.append(item);
    }
    return items;
}

bool isTrue(const QString &value)
{
    const QString lowered = value.trimmed().toLower();
    return lowered == u"true"_s || lowered == u"1"_s || lowered == u"yes"_s || lowered == u"on"_s;
}

} // namespace

ProfileRunner::ProfileRunner(QObject *parent)
    : QObject(parent)
    , m_downloads(new DownloadManager(this))
    , m_office(new OfficeSetup(this))
    , m_programs(new ProgramModel(this))
{
    connect(m_downloads, &DownloadManager::finished, this, [this](const QString &key, const QString &path) {
        if (key == m_current.value)
            finishStep(true, path);
    });
    connect(m_downloads, &DownloadManager::stateChanged, this,
            [this](const QString &key, DownloadManager::State state, const QString &message) {
                if (key != m_current.value)
                    return;
                if (state == DownloadManager::State::Failed)
                    finishStep(false, message);
            });
    connect(m_downloads, &DownloadManager::progress, this, [this](const QString &key, qint64 received, qint64 total) {
        if (key != m_current.value || total <= 0)
            return;
        const int percent = int(received * 100 / total);
        if (percent / 25 != m_lastPercent / 25) {
            m_lastPercent = percent;
            log(u"%1% (%2 / %3)"_s.arg(QString::number(percent),
                                       DownloadManager::formatBytes(received),
                                       DownloadManager::formatBytes(total)));
        }
    });
    connect(m_office, &OfficeSetup::log, this, &ProfileRunner::log);
    connect(m_office, &OfficeSetup::finished, this, [this](bool success, const QString &message) {
        finishStep(success, message);
    });
}

bool ProfileRunner::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    m_profileDir = QFileInfo(path).absolutePath();
    const QString text = QString::fromUtf8(file.readAll());
    file.close();

    QStringList downloads;
    QStringList winget;
    QString officeXml;
    QString logPath;

    const QString trimmed = text.trimmed();
    if (trimmed.startsWith(u'{')) {
        const QJsonObject object = QJsonDocument::fromJson(text.toUtf8()).object();
        const auto listOf = [](const QJsonValue &value) {
            if (value.isArray()) {
                QStringList items;
                for (const QJsonValue &item : value.toArray())
                    items.append(item.toString());
                return items;
            }
            return splitList(value.toString());
        };
        downloads = listOf(object.value(u"download"_s));
        winget = listOf(object.value(u"winget"_s));
        officeXml = object.value(u"office_xml"_s).toString();
        logPath = object.value(u"log"_s).toString();
        m_dryRun = object.value(u"dry_run"_s).toBool();
        m_continueOnError = object.value(u"continue_on_error"_s).toBool();
    } else {
        for (const QString &raw : text.split(u'\n')) {
            const QString line = raw.trimmed();
            if (line.isEmpty() || line.startsWith(u'#') || line.startsWith(u';'))
                continue;
            const int equals = line.indexOf(u'=');
            if (equals < 0)
                continue;
            const QString key = line.left(equals).trimmed().toLower();
            const QString value = line.mid(equals + 1).trimmed();
            if (key == u"download"_s)
                downloads += splitList(value);
            else if (key == u"winget"_s)
                winget += splitList(value);
            else if (key == u"office_xml"_s)
                officeXml = value;
            else if (key == u"log"_s)
                logPath = value;
            else if (key == u"dry_run"_s)
                m_dryRun = isTrue(value);
            else if (key == u"continue_on_error"_s)
                m_continueOnError = isTrue(value);
        }
    }

    if (downloads.isEmpty() && winget.isEmpty() && officeXml.isEmpty())
        return false;

    m_logPath = logPath.isEmpty() ? path + u".log"_s : logPath;
    if (QFileInfo(m_logPath).isRelative())
        m_logPath = QDir(m_profileDir).filePath(m_logPath);

    for (const QString &item : downloads)
        m_steps.enqueue({ StepType::Download, item });
    for (const QString &item : winget)
        m_steps.enqueue({ StepType::Winget, item });
    if (!officeXml.isEmpty()) {
        if (QFileInfo(officeXml).isRelative())
            officeXml = QDir(m_profileDir).filePath(officeXml);
        m_steps.enqueue({ StepType::Office, officeXml });
    }
    m_stepCount = int(m_steps.size());
    return true;
}

void ProfileRunner::run()
{
    if (m_running)
        return;
    m_running = true;
    QDir().mkpath(QFileInfo(m_logPath).absolutePath());
    log(tr("Profil çalışıyor: %1 adım").arg(m_stepCount));
    runNext();
}

void ProfileRunner::runNext()
{
    if (m_steps.isEmpty()) {
        finish(m_failed ? 1 : 0);
        return;
    }
    m_current = m_steps.dequeue();
    ++m_stepNumber;
    m_lastPercent = -1;
    switch (m_current.type) {
    case StepType::Download:
        startDownload(m_current);
        break;
    case StepType::Winget:
        startWinget(m_current);
        break;
    case StepType::Office:
        startOffice(m_current);
        break;
    }
}

void ProfileRunner::startDownload(const Step &step)
{
    const Program *program = m_programs->programById(step.value);
    if (!program) {
        for (int row = 0; row < m_programs->rowCount(); ++row) {
            const Program &candidate = m_programs->programAt(row);
            if (candidate.name.compare(step.value, Qt::CaseInsensitive) == 0) {
                program = &candidate;
                break;
            }
        }
    }
    if (!program) {
        finishStep(false, tr("Katalogda bulunamadı: %1").arg(step.value));
        return;
    }
    const QString url = downloadUrlFor(program->id);
    if (url.isEmpty()) {
        finishStep(false, tr("%1 için doğrudan indirme bağlantısı yok; winget anahtarını kullanın.").arg(program->name));
        return;
    }
    m_current.value = program->id;
    log(tr("[%1/%2] İndir: %3").arg(m_stepNumber).arg(m_stepCount).arg(program->name));
    if (m_dryRun) {
        log(u"    %1"_s.arg(url));
        finishStep(true, {});
        return;
    }
    m_downloads->start(program->id, program->name, QUrl(url));
}

void ProfileRunner::startWinget(const Step &step)
{
    log(tr("[%1/%2] winget ile kur: %3").arg(m_stepNumber).arg(m_stepCount).arg(step.value));
    if (m_dryRun) {
        log(u"    winget install --id %1 -e --silent --accept-package-agreements --accept-source-agreements"_s.arg(step.value));
        finishStep(true, {});
        return;
    }
    if (QStandardPaths::findExecutable(u"winget.exe"_s).isEmpty()) {
        finishStep(false, tr("winget bulunamadı."));
        return;
    }

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
#ifdef Q_OS_WIN
    m_process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *arguments) {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        if (m_process) {
            m_process->deleteLater();
            m_process = nullptr;
        }
        finishStep(false, tr("winget başlatılamadı."));
    });
    connect(m_process, &QProcess::finished, this, [this, process = m_process](int code, QProcess::ExitStatus) {
        const QString output = process ? QString::fromLocal8Bit(process->readAll()).trimmed() : QString();
        if (process)
            process->deleteLater();
        m_process = nullptr;
        if (code == 0) {
            finishStep(true, {});
        } else {
            const QString tail = output.right(400);
            finishStep(false, tr("winget çıkış kodu %1: %2").arg(code).arg(tail));
        }
    });
    m_process->start(u"winget.exe"_s, { u"install"_s, u"--id"_s, step.value, u"-e"_s, u"--silent"_s,
                                       u"--accept-package-agreements"_s, u"--accept-source-agreements"_s,
                                       u"--disable-interactivity"_s });
}

void ProfileRunner::startOffice(const Step &step)
{
    QFile file(step.value);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        finishStep(false, tr("Office yapılandırması okunamadı: %1").arg(step.value));
        return;
    }
    const QString xml = QString::fromUtf8(file.readAll());
    file.close();
    log(tr("[%1/%2] Office yapılandırması: %3").arg(m_stepNumber).arg(m_stepCount).arg(step.value));
    if (m_dryRun) {
        finishStep(true, {});
        return;
    }
    m_office->start(xml, true);
}

void ProfileRunner::finishStep(bool success, const QString &message)
{
    if (!m_running)
        return;
    if (success) {
        log(tr("    tamam"));
    } else {
        log(tr("    başarısız: %1").arg(message));
        m_failed = true;
        if (!m_continueOnError) {
            finish(1);
            return;
        }
    }
    runNext();
}

void ProfileRunner::finish(int exitCode)
{
    if (!m_running)
        return;
    m_running = false;
    log(exitCode == 0 ? tr("Profil tamamlandı.") : tr("Profil hatalarla bitti (çıkış kodu %1).").arg(exitCode));
    emit finished(exitCode);
}

void ProfileRunner::log(const QString &text)
{
    const QString line = QDateTime::currentDateTime().toString(u"yyyy-MM-dd HH:mm:ss"_s) + u"  "_s + text;
    qInfo("%s", qPrintable(text));
    QFile file(m_logPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        file.write(line.toUtf8());
        file.write("\n");
    }
}
