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

signals:
    void finished(const UpdateInfo &info);
};
