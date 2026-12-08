#include "OfficeUtils.h"

#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

namespace {

QString readme()
{
    return QString::fromUtf8(R"TEXT(Pars Ofis Araçları - ISO hazırlık klasörü
======================================

Bu klasörde configuration.xml hazır. Kurulum dosyalarını indirip ISO oluşturmak için:

1. Microsoft Office Deployment Tool (setup.exe) indir:
   https://www.microsoft.com/download/details.aspx?id=49117
2. setup.exe dosyasını bu klasöre çıkar.
3. Kurulum dosyalarını indir:
   setup.exe /download configuration.xml
4. ISO oluşturmak için (Windows ADK içindeki oscdimg):
   oscdimg -m -o -u2 -udfver102 -lOFIS_ISO . ..\OFIS_ISO.iso

Not: Bu klasör yalnızca hazırlık içindir; indirme ve ISO yazma adımları
Microsoft'un kendi araçlarıyla yapılır.
)TEXT");
}

} // namespace

bool OfficeUtils::writeIsoPreparation(const QString &directory, const QString &xml, QString *errorMessage)
{
    const QDir dir(directory);

    QFile xmlFile(dir.filePath(u"configuration.xml"_s));
    if (!xmlFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage)
            *errorMessage = xmlFile.errorString();
        return false;
    }
    xmlFile.write(xml.toUtf8());
    xmlFile.close();

    QFile readmeFile(dir.filePath(u"OKUBENI.txt"_s));
    if (readmeFile.open(QIODevice::WriteOnly | QIODevice::Text))
        readmeFile.write(readme().toUtf8());
    return true;
}
