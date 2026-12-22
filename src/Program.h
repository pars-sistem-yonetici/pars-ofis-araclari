#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVersionNumber>

// One catalog entry. This is plain data: it lives in ProgramModel, never in a
// widget, and every view reads it through model roles.
struct Program
{
    enum class Category { Microsoft, Office, Pdf, Utility };
    enum class License { OpenSource, Free, Subscription, Volume };

    QString id;
    QString name;
    QString vendor;
    QString description;        // one line, shown in the list
    QString longDescription;    // shown in the detail pane
    QString requirements;
    QString site;
    QString version;
    QString monogram;
    int sizeMB = 0;
    int popularity = 0;
    Category category = Category::Office;
    License license = License::Free;
    QStringList platforms;
    QDate updated;

    bool operator==(const Program &other) const { return id == other.id; }
};

// True when the installed build is older than the catalog version. Year-like
// catalog versions ("2019") are product names, not versions, so they are never
// compared. Kept free-standing so it can be tested without the model.
inline bool updateAvailableFor(const QString &installedVersion, const QString &catalogVersion)
{
    if (installedVersion.isEmpty())
        return false;
    const QVersionNumber installed = QVersionNumber::fromString(installedVersion);
    const QVersionNumber catalog = QVersionNumber::fromString(catalogVersion);
    return !installed.isNull() && !catalog.isNull()
        && catalog.segmentCount() >= 2 && installed < catalog;
}

QString categoryLabel(Program::Category category);
QString licenseLabel(Program::License license);
QString formatSize(int megabytes);

// Direct installer URL for a program, or an empty string when the vendor has
// no stable direct link (the UI then opens the official page instead).
QString downloadUrlFor(const QString &id);

// winget package id for a catalog entry, empty when there is none.
QString wingetIdFor(const QString &id);
