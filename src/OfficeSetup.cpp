#include "OfficeSetup.h"

#include "DownloadManager.h"
#include "FileVerify.h"
#include "OfficeProducts.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

QString findExistingTool()
{
    const QDir dir(DownloadManager::downloadDirectory());
    const QFileInfoList files = dir.entryInfoList({ u"officedeploymenttool*.exe"_s },
                                                  QDir::Files, QDir::Name);
    return files.isEmpty() ? QString() : files.constFirst().absoluteFilePath();
}

QString findOscdimg()
{
    const QString fromPath = QStandardPaths::findExecutable(u"oscdimg.exe"_s);
    if (!fromPath.isEmpty())
        return fromPath;
    const QString programFilesX86 = qEnvironmentVariable("ProgramFiles(x86)");
    const QString candidate = programFilesX86
        + u"/Windows Kits/10/Assessment and Deployment Kit/Deployment Tools/amd64/Oscdimg/oscdimg.exe"_s;
    return QFileInfo::exists(candidate) ? candidate : QString();
}

} // namespace

OfficeSetup::OfficeSetup(QObject *parent)
    : QObject(parent)
    , m_downloader(new DownloadManager(this))
{
    m_workDir = DownloadManager::downloadDirectory() + u"/OfficeSetup"_s;

    connect(m_downloader, &DownloadManager::finished, this, [this](const QString &, const QString &path) {
        m_odtPath = path;
        extractDeploymentTool();
    });
    connect(m_downloader, &DownloadManager::stateChanged, this,
            [this](const QString &, DownloadManager::State state, const QString &message) {
                if (state == DownloadManager::State::Failed)
                    finish(false, tr("Office Deployment Tool indirilemedi: %1").arg(message));
            });
}

OfficeSetup::~OfficeSetup()
{
    // A running ODT process emits from QProcess's destructor; disconnect first
    // so the handlers cannot touch half-destroyed widgets during teardown.
    for (QProcess *process : findChildren<QProcess *>()) {
        process->disconnect(this);
        process->kill();
    }
}

void OfficeSetup::setWorkDirectory(const QString &directory)
{
    if (m_running || directory.trimmed().isEmpty())
        return;
    const QString cleaned = QDir::cleanPath(directory.trimmed());
    if (cleaned == m_workDir)
        return;
    m_workDir = cleaned;
    m_hasPayload = false;   // a new folder means the old payload no longer applies
    m_setupPath = m_workDir + u"/setup.exe"_s;
}

QString OfficeSetup::oscdimgPath() const
{
    return findOscdimg();
}

void OfficeSetup::start(const QString &configurationXml, bool installAfterDownload)
{
    if (m_running)
        return;
    m_running = true;
    m_cancelled = false;
    m_install = installAfterDownload;
    m_configureOnly = false;
    m_downloadAttempts = 0;
    QDir().mkpath(m_workDir);

    m_configPath = m_workDir + u"/configuration.xml"_s;
    QFile file(m_configPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        finish(false, tr("Yapılandırma yazılamadı: %1").arg(file.errorString()));
        return;
    }
    file.write(configurationXml.toUtf8());
    file.close();

    ensureDeploymentTool();
}

void OfficeSetup::configure(const QString &configurationXml)
{
    if (m_running)
        return;
    m_running = true;
    m_cancelled = false;
    m_install = false;
    m_configureOnly = true;
    QDir().mkpath(m_workDir);

    m_configPath = m_workDir + u"/configuration.xml"_s;
    QFile file(m_configPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        finish(false, tr("Yapılandırma yazılamadı: %1").arg(file.errorString()));
        return;
    }
    file.write(configurationXml.toUtf8());
    file.close();

    ensureDeploymentTool();
}

void OfficeSetup::ensureDeploymentTool()
{
    m_odtPath = findExistingTool();
    if (!m_odtPath.isEmpty()) {
        emit log(tr("Mevcut Office Deployment Tool kullanılıyor: %1").arg(QDir::toNativeSeparators(m_odtPath)));
        extractDeploymentTool();
        return;
    }
    emit log(tr("Office Deployment Tool indiriliyor…"));
    emit progress(-1);
    m_downloader->start(u"odt"_s, u"Office Deployment Tool"_s, QUrl(officeDeploymentToolUrl()));
}

void OfficeSetup::extractDeploymentTool()
{
    QString error;
    if (!hasMicrosoftSignature(m_odtPath, &error)) {
        finish(false, tr("Office Deployment Tool imzası doğrulanamadı: %1").arg(error));
        return;
    }
    emit log(tr("Office Deployment Tool imzası doğrulandı."));

    m_setupPath = m_workDir + u"/setup.exe"_s;
    if (QFileInfo::exists(m_setupPath)) {
        verifySetupAndRun();
        return;
    }
    emit log(tr("Office Deployment Tool açılıyor…"));
    emit log(tr("Yönetici izni istenirse onaylayın."));

    // The ODT extractor is marked requireAdministrator: CreateProcess (what
    // QProcess uses) cannot start it without elevation and fails silently from
    // the user's point of view. ShellExecute can raise the UAC prompt, so the
    // extraction goes through PowerShell's Start-Process -Verb RunAs.
    const auto quoted = [](QString path) {
        return QDir::toNativeSeparators(path).replace(u"'"_s, u"''"_s);
    };
    const QString script =
        u"$p = Start-Process -FilePath '%1' -ArgumentList '/extract:\"%2\" /quiet' -Verb RunAs -Wait -PassThru; exit $p.ExitCode"_s
            .arg(quoted(m_odtPath), quoted(m_workDir));
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();

    auto *process = new QProcess(this);
    m_process = process;
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_process = nullptr;
        process->deleteLater();
        finish(false, tr("Office Deployment Tool başlatılamadı."));
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus) {
        m_process = nullptr;
        process->deleteLater();
        if (m_cancelled) {
            finish(false, tr("İptal edildi"));
            return;
        }
        if (code != 0 || !QFileInfo::exists(m_setupPath)) {
            finish(false, tr("Office Deployment Tool açılamadı (kod %1)").arg(code));
            return;
        }
        verifySetupAndRun();
    });
    process->start(u"powershell.exe"_s,
                   { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                     QString::fromLatin1(encoded) });
}

void OfficeSetup::verifySetupAndRun()
{
    QString error;
    if (!hasMicrosoftSignature(m_setupPath, &error)) {
        finish(false, tr("Office setup.exe imzası doğrulanamadı: %1").arg(error));
        return;
    }
    if (m_configureOnly)
        runInstall();
    else
        runDownload();
}

void OfficeSetup::runDownload()
{
    emit log(tr("Office kurulum dosyaları indiriliyor; bu birkaç GB tutabilir…"));
    emit progress(m_expectedSizeMB > 0 ? 0 : -1);

    auto *process = new QProcess(this);
    m_process = process;
    process->setWorkingDirectory(m_workDir);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_process = nullptr;
        process->deleteLater();
        finish(false, tr("Office indirmesi başlatılamadı."));
    });

    // ODT shows no percentage of its own when its UI is off, so the on-disk
    // size of the payload is the progress source.
    auto *watch = new QTimer(process);
    watch->setInterval(1500);
    connect(watch, &QTimer::timeout, this, [this] {
        if (!m_running)
            return;
        qint64 bytes = 0;
        QDirIterator it(m_workDir, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            bytes += it.fileInfo().size();
        }
        const qint64 expected = qint64(m_expectedSizeMB) * 1024 * 1024;
        emit progress(expected > 0 ? qBound(0, int(bytes * 100 / expected), 99) : -1);
    });
    watch->start();

    connect(process, &QProcess::readyRead, this, [this, process] {
        appendLog(QString::fromLocal8Bit(process->readAll()));
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus) {
        m_process = nullptr;
        process->deleteLater();
        if (m_cancelled) {
            finish(false, tr("İptal edildi"));
            return;
        }
        if (code == 0) {
            m_hasPayload = true;
            emit progress(100);
            if (m_install) {
                runInstall();
                return;
            }
            finish(true, tr("Office kurulum dosyaları indirildi: %1").arg(QDir::toNativeSeparators(m_workDir)));
        } else if (m_downloadAttempts < 2) {
            // The C2R transport occasionally fails on a file lock and picks up
            // again on a new run; ODT resumes from the files already on disk.
            ++m_downloadAttempts;
            emit log(tr("İndirme başarısız (kod %1); yeniden denenecek (%2/3)…")
                         .arg(code).arg(m_downloadAttempts + 1));
            QTimer::singleShot(5000, this, [this] {
                if (m_running && !m_cancelled)
                    runDownload();
            });
        } else {
            finish(false, tr("Office indirmesi başarısız oldu (kod %1)").arg(code));
        }
    });
    process->start(m_setupPath, { u"/download"_s, m_configPath });
}

void OfficeSetup::runInstall()
{
    emit log(m_configureOnly ? tr("Office yapılandırması uygulanıyor… Yönetici izni istenebilir.")
                             : tr("Office kuruluyor… Yönetici izni istenebilir."));
    emit progress(-1);

    auto *process = new QProcess(this);
    m_process = process;
    process->setWorkingDirectory(m_workDir);
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, &QProcess::readyRead, this, [this, process] {
        appendLog(QString::fromLocal8Bit(process->readAll()));
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus) {
        m_process = nullptr;
        process->deleteLater();
        if (m_cancelled) {
            finish(false, tr("İptal edildi"));
            return;
        }
        finish(code == 0, code == 0 ? tr("Office kurulumu tamamlandı")
                                    : tr("Office kurulumu başarısız oldu (kod %1)").arg(code));
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_process = nullptr;
        process->deleteLater();
        finish(false, tr("Office kurulumu başlatılamadı."));
    });
    process->start(m_setupPath, { u"/configure"_s, m_configPath });
}

void OfficeSetup::appendLog(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (!trimmed.isEmpty())
        emit log(trimmed);

    static const QRegularExpression percent(u"(\\d{1,3})%"_s);
    auto it = percent.globalMatch(text);
    int last = -1;
    while (it.hasNext())
        last = it.next().captured(1).toInt();
    if (last >= 0)
        emit progress(qBound(0, last, 100));
}

void OfficeSetup::cancel()
{
    if (!m_running)
        return;
    m_cancelled = true;
    if (m_process) {
        m_process->kill();
        return;
    }
    if (m_downloader->contains(u"odt"_s))
        m_downloader->cancel(u"odt"_s);
    finish(false, tr("İptal edildi"));
}

void OfficeSetup::setExpectedSizeMB(int megabytes)
{
    m_expectedSizeMB = qMax(0, megabytes);
}

bool OfficeSetup::createIso(const QString &isoPath)
{
    const QString oscdimg = findOscdimg();
    if (oscdimg.isEmpty() || !m_hasPayload)
        return false;

    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        emit isoFinished(false, tr("ISO oluşturulamadı."));
        process->deleteLater();
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus) {
        emit isoFinished(code == 0,
                         code == 0 ? tr("ISO oluşturuldu") : tr("ISO oluşturulamadı (kod %1)").arg(code));
        process->deleteLater();
    });
    process->start(oscdimg, { u"-m"_s, u"-o"_s, u"-u2"_s, u"-udfver102"_s,
                              u"-lPARS_OFFICE"_s,
                              QDir::toNativeSeparators(m_workDir),
                              QDir::toNativeSeparators(isoPath) });
    return true;
}

void OfficeSetup::finish(bool success, const QString &message)
{
    if (!m_running)
        return;
    m_running = false;
    emit log(message);
    emit finished(success, message);
}
