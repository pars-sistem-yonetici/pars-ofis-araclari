#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

namespace {
const QString LatestReleaseUrl =
    u"https://api.github.com/repos/pars-sistem-yonetici/pars-ofis-araclari/releases/latest"_s;
const QString SetupPrefix = u"Pars-Ofis-Araclari-Setup-"_s;
const QString PortablePrefix = u"Pars-Ofis-Araclari-Portable-"_s;
} // namespace

UpdateChecker::UpdateChecker(QObject *parent)
    : QObject(parent)
{
}

void UpdateChecker::check()
{
    auto *manager = new QNetworkAccessManager(this);
    QNetworkRequest request{ QUrl(LatestReleaseUrl) };
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      u"Pars-Ofis-Araclari/"_s + QCoreApplication::applicationVersion());
    request.setTransferTimeout(15000);

    QNetworkReply *reply = manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, manager] {
        UpdateInfo info;
        if (reply->error() != QNetworkReply::NoError) {
            info.error = reply->errorString();
        } else {
            const QJsonObject release = QJsonDocument::fromJson(reply->readAll()).object();
            QString tag = release.value(u"tag_name"_s).toString();
            if (tag.startsWith(u'v', Qt::CaseInsensitive))
                tag.remove(0, 1);
            info.version = tag;
            info.pageUrl = release.value(u"html_url"_s).toString();
            info.notes = release.value(u"body"_s).toString();
            for (const QJsonValue &asset : release.value(u"assets"_s).toArray()) {
                const QJsonObject object = asset.toObject();
                const QString name = object.value(u"name"_s).toString();
                const bool isSetup = name.startsWith(SetupPrefix) && name.endsWith(u".exe"_s);
                const bool isPortable = name.startsWith(PortablePrefix) && name.endsWith(u".zip"_s);
                if (!isSetup && !isPortable)
                    continue;
                const QString digest = object.value(u"digest"_s).toString();
                const QString sha = digest.startsWith(u"sha256:"_s) ? digest.mid(7) : QString();
                if (isSetup) {
                    info.setupUrl = object.value(u"browser_download_url"_s).toString();
                    info.setupSha256 = sha;
                } else {
                    info.portableUrl = object.value(u"browser_download_url"_s).toString();
                    info.portableSha256 = sha;
                }
                if (!info.setupUrl.isEmpty() && !info.portableUrl.isEmpty())
                    break;
            }

            info.status = statusForVersion(QCoreApplication::applicationVersion(), info.version,
                                           !info.setupUrl.isEmpty(), !info.portableUrl.isEmpty());
            if (info.status == UpdateInfo::Status::Failed && info.error.isEmpty())
                info.error = tr("Sürüm bilgisi okunamadı.");
        }
        reply->deleteLater();
        manager->deleteLater();
        emit finished(info);
    });
}

UpdateInfo::Status UpdateChecker::statusForVersion(const QString &current, const QString &latest,
                                                   bool hasSetup, bool hasPortable)
{
    const QVersionNumber currentVersion = QVersionNumber::fromString(current);
    const QVersionNumber latestVersion = QVersionNumber::fromString(latest);
    if (latestVersion.isNull())
        return UpdateInfo::Status::Failed;
    if (!hasSetup && !hasPortable)
        return UpdateInfo::Status::NoPackage;
    if (latestVersion > currentVersion)
        return UpdateInfo::Status::Available;
    return UpdateInfo::Status::UpToDate;
}
