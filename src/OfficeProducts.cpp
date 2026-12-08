#include "OfficeProducts.h"

#include <QCoreApplication>

#include <QHash>

using namespace Qt::StringLiterals;

namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("OfficeProducts", text);
}
} // namespace

QList<OfficeProduct> officeProducts()
{
    return {
        { tr("Microsoft 365 Kurumsal"), u"O365ProPlusRetail"_s },
        { tr("Microsoft 365 İş"), u"O365BusinessRetail"_s },
        { tr("Office 2024 Professional Plus"), u"ProPlus2024Volume"_s },
        { tr("Office 2024 Standard"), u"Standard2024Volume"_s },
        { tr("Office 2021 Professional Plus"), u"ProPlus2021Volume"_s },
        { tr("Office 2021 Standard"), u"Standard2021Volume"_s },
        { tr("Office 2019 Professional Plus"), u"ProPlus2019Volume"_s },
        { tr("Office 2019 Standard"), u"Standard2019Volume"_s },
        { tr("Office 2016 Professional Plus"), u"ProPlusRetail"_s },
        { tr("Visio Professional 2024"), u"VisioPro2024Volume"_s },
        { tr("Visio Professional 2021"), u"VisioPro2021Volume"_s },
        { tr("Project Professional 2024"), u"ProjectPro2024Volume"_s },
        { tr("Project Professional 2021"), u"ProjectPro2021Volume"_s },
    };
}

QList<OfficeChannel> officeChannels(const QString &productId)
{
    if (productId.startsWith(u"O365"_s)) {
        return {
            { tr("Güncel Kanal"), u"Current"_s },
            { tr("Aylık Kurumsal"), u"MonthlyEnterprise"_s },
            { tr("Yarı Yıllık Kurumsal"), u"SemiAnnual"_s },
            { tr("Yarı Yıllık Kurumsal (Önizleme)"), u"SemiAnnualPreview"_s },
        };
    }
    if (productId == u"ProPlusRetail"_s)   // Office 2016 has no Channel attribute
        return { { tr("Kanal gerekmiyor"), QString() } };
    if (productId.contains(u"2024"_s))
        return { { tr("Kalıcı Kurumsal 2024"), u"PerpetualVL2024"_s } };
    if (productId.contains(u"2021"_s))
        return { { tr("Kalıcı Kurumsal 2021"), u"PerpetualVL2021"_s } };
    return { { tr("Kalıcı Kurumsal 2019"), u"PerpetualVL2019"_s } };
}

QString officeDeploymentToolUrl()
{
    return u"https://download.microsoft.com/download/6c1eeb25-cf8b-41d9-8d0d-cc1dbc032140/officedeploymenttool_20527-20150.exe"_s;
}

QList<OfficeLanguage> officeLanguages()
{
    return {
        { tr("Türkçe"), u"tr-tr"_s },
        { tr("İngilizce (ABD)"), u"en-us"_s },
        { tr("İngilizce (Birleşik Krallık)"), u"en-gb"_s },
        { tr("Almanca"), u"de-de"_s },
        { tr("Fransızca"), u"fr-fr"_s },
        { tr("İspanyolca"), u"es-es"_s },
        { tr("İtalyanca"), u"it-it"_s },
        { tr("Portekizce (Brezilya)"), u"pt-br"_s },
        { tr("Portekizce"), u"pt-pt"_s },
        { tr("Hollandaca"), u"nl-nl"_s },
        { tr("Lehçe"), u"pl-pl"_s },
        { tr("Rusça"), u"ru-ru"_s },
        { tr("Ukraynaca"), u"uk-ua"_s },
        { tr("Arapça"), u"ar-sa"_s },
        { tr("Farsça"), u"fa-ir"_s },
        { tr("Azerice"), u"az-latn-az"_s },
        { tr("Hintçe"), u"hi-in"_s },
        { tr("Japonca"), u"ja-jp"_s },
        { tr("Korece"), u"ko-kr"_s },
        { tr("Çince (Basitleştirilmiş)"), u"zh-cn"_s },
        { tr("Çince (Geleneksel)"), u"zh-tw"_s },
    };
}

QString officeProductIdForCatalog(const QString &catalogId)
{
    static const QHash<QString, QString> map {
        { u"m365"_s, u"O365ProPlusRetail"_s },
        { u"office2024"_s, u"ProPlus2024Volume"_s },
        { u"office2024std"_s, u"Standard2024Volume"_s },
        { u"office2021"_s, u"ProPlus2021Volume"_s },
        { u"office2021std"_s, u"Standard2021Volume"_s },
        { u"office2019"_s, u"ProPlus2019Volume"_s },
        { u"office2019std"_s, u"Standard2019Volume"_s },
        { u"office2016"_s, u"ProPlusRetail"_s },
        { u"visio2024"_s, u"VisioPro2024Volume"_s },
        { u"project2024"_s, u"ProjectPro2024Volume"_s },
    };
    return map.value(catalogId);
}
