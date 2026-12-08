#pragma once

#include <QList>
#include <QString>

// The Microsoft Office products and update channels the app knows about.
// Shared by the deployment builder and the ISO page so the two lists cannot
// drift apart.
struct OfficeProduct
{
    QString name;
    QString id;
};

struct OfficeChannel
{
    QString name;
    QString id;   // empty when the product does not take a Channel attribute
};

struct OfficeLanguage
{
    QString name;
    QString id;
};

QList<OfficeProduct> officeProducts();
QList<OfficeChannel> officeChannels(const QString &productId);
QList<OfficeLanguage> officeLanguages();

// Maps a catalog entry (Program::id) to the ODT product id used for
// deployment. Empty when the entry is not a Microsoft Office build.
QString officeProductIdForCatalog(const QString &catalogId);

// Direct link to Microsoft's Office Deployment Tool (setup.exe).
QString officeDeploymentToolUrl();
