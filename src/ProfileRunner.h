#pragma once

#include <QObject>
#include <QQueue>

class DownloadManager;
class OfficeSetup;
class ProgramModel;
class QProcess;

// Runs an install profile without the main window so RMM tools can call it:
//   ParsOfisAraclari.exe --install-profile profile.json
// The profile is a JSON object or an INI file with these keys:
//   download          catalog program ids or names, comma separated
//   winget            winget package ids, comma separated
//   office_xml        path to an Office configuration.xml (downloaded and installed)
//   dry_run           true: only log what would run
//   continue_on_error true: keep going after a failed step
//   log               log file path (defaults to <profile>.log)
// Exit code is 0 when every step succeeded, 1 otherwise.
class ProfileRunner : public QObject
{
    Q_OBJECT
public:
    explicit ProfileRunner(QObject *parent = nullptr);

    bool load(const QString &path);
    void run();

signals:
    void finished(int exitCode);

private:
    enum class StepType { Download, Winget, Office };
    struct Step
    {
        StepType type = StepType::Winget;
        QString value;
    };

    void runNext();
    void finishStep(bool success, const QString &message);
    void finish(int exitCode);
    void log(const QString &text);
    void startDownload(const Step &step);
    void startWinget(const Step &step);
    void startOffice(const Step &step);

    DownloadManager *m_downloads = nullptr;
    OfficeSetup *m_office = nullptr;
    ProgramModel *m_programs = nullptr;
    QProcess *m_process = nullptr;
    QQueue<Step> m_steps;
    Step m_current;
    QString m_logPath;
    QString m_profileDir;
    int m_stepNumber = 0;
    int m_stepCount = 0;
    int m_lastPercent = -1;
    bool m_dryRun = false;
    bool m_continueOnError = false;
    bool m_failed = false;
    bool m_running = false;
};
