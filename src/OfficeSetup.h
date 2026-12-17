#pragma once

#include <QObject>
#include <QString>

class DownloadManager;
class QProcess;

// Downloads Microsoft's Office Deployment Tool, runs setup.exe /download with
// a configuration, and can pack the downloaded files into an ISO with the
// Windows ADK's oscdimg when it is installed.
class OfficeSetup : public QObject
{
    Q_OBJECT
public:
    explicit OfficeSetup(QObject *parent = nullptr);
    ~OfficeSetup() override;

    bool isRunning() const { return m_running; }
    bool hasPayload() const { return m_hasPayload; }
    QString workDirectory() const { return m_workDir; }
    // Where the ODT payload is downloaded (and what the ISO is built from).
    void setWorkDirectory(const QString &directory);
    // Rough total of the download, used to turn the on-disk size into a
    // percentage while ODT gives no progress output of its own.
    void setExpectedSizeMB(int megabytes);
    QString oscdimgPath() const;

    void start(const QString &configurationXml, bool installAfterDownload = false);
    // Applies a configuration to the installed Office without downloading
    // payload first: used for in-place repair and update channel changes.
    void configure(const QString &configurationXml);
    void cancel();
    bool createIso(const QString &isoPath);

signals:
    void log(const QString &text);
    void progress(int percent);          // -1 = indeterminate
    void finished(bool success, const QString &message);
    void isoFinished(bool success, const QString &message);

private:
    void ensureDeploymentTool();
    void extractDeploymentTool();
    void verifySetupAndRun();
    void runDownload();
    void runInstall();
    void appendLog(const QString &text);
    void finish(bool success, const QString &message);

    DownloadManager *m_downloader = nullptr;
    QProcess *m_process = nullptr;
    QString m_workDir;
    QString m_odtPath;
    QString m_setupPath;
    QString m_configPath;
    int m_expectedSizeMB = 0;
    int m_downloadAttempts = 0;
    bool m_running = false;
    bool m_hasPayload = false;
    bool m_cancelled = false;
    bool m_install = false;
    bool m_configureOnly = false;
};
