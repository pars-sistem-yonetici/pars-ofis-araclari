#pragma once

#include <QObject>

struct UpdateInfo
{
    enum class Status { Failed, NoPackage, UpToDate, Available };

    Status status = Status::Failed;
    QString error;
    QString version;
    QString setupUrl;
    QString setupSha256;   // from the release asset digest, empty when absent
    QString portableUrl;
    QString portableSha256;
    QString pageUrl;
    QString notes;
};

// Reads the latest GitHub release and the Setup and Portable packages
// attached to it.
class UpdateChecker : public QObject
{
    Q_OBJECT
public:
    explicit UpdateChecker(QObject *parent = nullptr);
    void check();

    // Decides what a check is worth: a newer version with at least one package
    // is Available; a release without assets is NoPackage; an unparsable tag is
    // Failed. Static and network-free so it can be unit tested.
    static UpdateInfo::Status statusForVersion(const QString &current, const QString &latest,
                                               bool hasSetup, bool hasPortable);

signals:
    void finished(const UpdateInfo &info);
};
