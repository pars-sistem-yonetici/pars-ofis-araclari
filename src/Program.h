#pragma once

#include <QDate>
#include <QList>
#include <QString>
#include <QStringList>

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

QString categoryLabel(Program::Category category);
QString licenseLabel(Program::License license);
QString formatSize(int megabytes);

// Direct installer URL for a program, or an empty string when the vendor has
// no stable direct link (the UI then opens the official page instead).
QString downloadUrlFor(const QString &id);

// winget package id for a catalog entry, empty when there is none.
QString wingetIdFor(const QString &id);
