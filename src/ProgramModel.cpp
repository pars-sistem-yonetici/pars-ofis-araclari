#include "ProgramModel.h"

#include "InstalledApps.h"

#include <QCoreApplication>
#include <QHash>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

QString categoryLabel(Program::Category category)
{
    switch (category) {
    case Program::Category::Microsoft:
        return QCoreApplication::translate("Program", "Microsoft Office");
    case Program::Category::Office:
        return QCoreApplication::translate("Program", "Ofis Paketleri");
    case Program::Category::Pdf:
        return QCoreApplication::translate("Program", "PDF ve Belgeler");
    case Program::Category::Utility:
        return QCoreApplication::translate("Program", "Yardımcı Araçlar");
    }
    return {};
}

QString licenseLabel(Program::License license)
{
    switch (license) {
    case Program::License::OpenSource:
        return QCoreApplication::translate("Program", "Açık kaynak");
    case Program::License::Free:
        return QCoreApplication::translate("Program", "Ücretsiz");
    case Program::License::Subscription:
        return QCoreApplication::translate("Program", "Abonelik");
    case Program::License::Volume:
        return QCoreApplication::translate("Program", "Toplu lisans");
    }
    return {};
}

QString formatSize(int megabytes)
{
    if (megabytes <= 0)
        return u"–"_s;
    if (megabytes >= 1024) {
        QString number = QString::number(megabytes / 1024.0, 'f', 1);
        number.replace(QString(u"."_s), QString(u","_s));
        return number + u" GB"_s;
    }
    return QString::number(megabytes) + u" MB"_s;
}

QString downloadUrlFor(const QString &id)
{
    // Verified direct installer links. Everything else opens the vendor page.
    static const QHash<QString, QString> urls {
        { u"libreoffice"_s, u"https://download.documentfoundation.org/libreoffice/stable/26.8.3/win/x86_64/LibreOffice_26.8.3_Win_x86-64.msi"_s },
        { u"notepadpp"_s, u"https://github.com/notepad-plus-plus/notepad-plus-plus/releases/download/v8.9.9.1/npp.8.9.9.1.Installer.x64.exe"_s },
        { u"pdf24"_s, u"https://download.pdf24.org/pdf24-creator.exe"_s },
        { u"sumatra"_s, u"https://www.sumatrapdfreader.org/dl/rel/3.6.1/SumatraPDF-3.6.1-64-install.exe"_s },
    };
    return urls.value(id);
}

QString wingetIdFor(const QString &id)
{
    static const QHash<QString, QString> packages {
        { u"m365"_s, u"Microsoft.Office"_s },
        { u"libreoffice"_s, u"TheDocumentFoundation.LibreOffice"_s },
        { u"wps"_s, u"Kingsoft.WPSOffice"_s },
        { u"onlyoffice"_s, u"ONLYOFFICE.DesktopEditors"_s },
        { u"openoffice"_s, u"Apache.OpenOffice"_s },
        { u"acrobat"_s, u"Adobe.Acrobat.Reader.64-bit"_s },
        { u"foxit"_s, u"Foxit.FoxitReader"_s },
        { u"sumatra"_s, u"SumatraPDF.SumatraPDF"_s },
        { u"pdf24"_s, u"geeksoftwareGmbH.PDF24Creator"_s },
        { u"calibre"_s, u"calibre.calibre"_s },
        { u"notepadpp"_s, u"Notepad++.Notepad++"_s },
        { u"powertoys"_s, u"Microsoft.PowerToys"_s },
        { u"sharex"_s, u"ShareX.ShareX"_s },
        { u"joplin"_s, u"Joplin.Joplin"_s },
        { u"appflowy"_s, u"AppFlowy.AppFlowy"_s },
        { u"drawio"_s, u"JGraph.Draw"_s },
        { u"syncthing"_s, u"Syncthing.Syncthing"_s },
        { u"marktext"_s, u"MarkText.MarkText"_s },
    };
    return packages.value(id);
}

namespace {

// The catalog search is forgiving: case and Turkish diacritics do not matter.
QString normalized(const QString &text)
{
    const QString folded = text.toCaseFolded().normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(folded.size());
    for (const QChar character : folded) {
        if (character.category() != QChar::Mark_NonSpacing)
            out.append(character);
    }
    out.replace(QString(u"ı"_s), QString(u"i"_s));
    return out;
}

} // namespace

ProgramModel::ProgramModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Field order follows Program in Program.h:
    // id, name, vendor, description, longDescription, requirements, site,
    // version, monogram, sizeMB, popularity, category, license, platforms, updated.
    m_programs = {
        {
            u"libreoffice"_s, u"LibreOffice"_s, u"The Document Foundation"_s,
            u"Belge, tablo, sunum ve çizim için eksiksiz ücretsiz ofis paketi."_s,
            u"Writer, Calc, Impress, Draw, Base ve Math uygulamalarını tek pakette sunar. DOCX, XLSX ve PPTX dosyalarını açar; Microsoft Office’e ücret ödemeden alternatif arayanlar için en olgun seçeneklerden biridir. Topluluk tarafından geliştirilir ve altı ayda bir büyük sürüm alır."_s,
            u"Windows 10/11, macOS 12+, Linux · 2 GB RAM · 1,5 GB boş disk"_s,
            u"https://www.libreoffice.org/"_s,
            u"26.8.3"_s, u"LO"_s,
            351, 98,
            Program::Category::Office, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 12)
        },
        {
            u"m365"_s, u"Microsoft 365"_s, u"Microsoft"_s,
            u"Word, Excel, PowerPoint ve Outlook’un resmi masaüstü sürümü."_s,
            u"Microsoft’un abonelik tabanlı ofis paketi. Masaüstü uygulamalarının yanında 1 TB OneDrive depolama ve düzenli güncellemeler sunar. Bu arayüz yalnızca kurulum paketini indirme akışını taklit eder; lisans Microsoft hesabından yönetilir."_s,
            u"Windows 10/11 (64-bit) veya macOS 13+ · 4 GB RAM · 9 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2026"_s, u"M"_s,
            8420, 99,
            Program::Category::Microsoft, Program::License::Subscription,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 10, 28)
        },
        {
            u"office2024"_s, u"Office 2024 Professional Plus"_s, u"Microsoft"_s,
            u"Word, Excel, PowerPoint ve Outlook’un 2024 sürümü."_s,
            u"Tek seferlik lisansla çalışan Office 2024 sürümü. Word, Excel, PowerPoint, Outlook ve OneNote içerir; Microsoft 365’e abone olmak istemeyenler için uygundur. Yeni özellikler aboneliğe göre daha yavaş gelir."_s,
            u"Windows 10/11, macOS 12+ · 4 GB RAM · 5 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2024"_s, u"24"_s,
            4900, 92,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 10, 20)
        },
        {
            u"office2024std"_s, u"Office 2024 Standard"_s, u"Microsoft"_s,
            u"Standart sürüm: Word, Excel, PowerPoint ve Outlook."_s,
            u"Office 2024’ün Standart sürümü. Professional Plus’tan farklı olarak Access ve Publisher içermez; kurumsal kullanım için toplu lisansla gelir."_s,
            u"Windows 10/11, macOS 12+ · 4 GB RAM · 4,8 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2024"_s, u"S"_s,
            4650, 84,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 10, 20)
        },
        {
            u"office2021"_s, u"Office 2021 Professional Plus"_s, u"Microsoft"_s,
            u"Kalıcı lisanslı Office 2021 sürümü."_s,
            u"Office 2021’in kalıcı lisanslı sürümü. Word, Excel, PowerPoint, Outlook ve OneNote uygulamalarını içerir; güvenlik güncellemeleri sınırlı bir süre devam eder."_s,
            u"Windows 10/11, macOS 11+ · 4 GB RAM · 4,5 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2021"_s, u"21"_s,
            4300, 86,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 9, 30)
        },
        {
            u"office2021std"_s, u"Office 2021 Standard"_s, u"Microsoft"_s,
            u"Office 2021’in Standart sürümü."_s,
            u"Office 2021’in Standart sürümü. Word, Excel, PowerPoint ve Outlook içerir; kurumsal kullanım için toplu lisansla gelir."_s,
            u"Windows 10/11, macOS 11+ · 4 GB RAM · 4,2 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2021"_s, u"S"_s,
            4100, 78,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 9, 30)
        },
        {
            u"office2019"_s, u"Office 2019 Professional Plus"_s, u"Microsoft"_s,
            u"Kalıcı lisanslı Office 2019 sürümü."_s,
            u"Office 2019’un kalıcı lisanslı sürümü. Temel belge, tablo ve sunum uygulamalarını içerir; bulut özellikleri Microsoft 365’e göre daha sınırlıdır."_s,
            u"Windows 10/11, macOS 10.14+ · 4 GB RAM · 4 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2019"_s, u"19"_s,
            3800, 75,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 8, 18)
        },
        {
            u"office2019std"_s, u"Office 2019 Standard"_s, u"Microsoft"_s,
            u"Office 2019’un Standart sürümü."_s,
            u"Office 2019’un Standart sürümü. Word, Excel, PowerPoint ve Outlook içerir; toplu lisansla kurumsal dağıtım için kullanılır."_s,
            u"Windows 10/11, macOS 10.14+ · 4 GB RAM · 3,6 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2019"_s, u"S"_s,
            3600, 66,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 8, 18)
        },
        {
            u"office2016"_s, u"Office 2016 Professional Plus"_s, u"Microsoft"_s,
            u"Arşiv amaçlı eski Office sürümü."_s,
            u"Office 2016 sürümü. Desteği sona ermiştir; yalnızca eski belgelerle uyumluluk için arşiv amaçlı kullanılmalıdır."_s,
            u"Windows 10/11 · 2 GB RAM · 3,5 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2016"_s, u"16"_s,
            3200, 58,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s },
            QDate(2026, 7, 12)
        },
        {
            u"visio2024"_s, u"Visio Professional 2024"_s, u"Microsoft"_s,
            u"Akış şemaları ve teknik diyagramlar için."_s,
            u"Akış şemaları, süreç haritaları ve teknik diyagramlar için Visio 2024. Windows üzerinde çalışır ve Office 2024 ile uyumludur."_s,
            u"Windows 10/11 · 2 GB RAM · 1 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2024"_s, u"V"_s,
            750, 47,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s },
            QDate(2026, 10, 20)
        },
        {
            u"project2024"_s, u"Project Professional 2024"_s, u"Microsoft"_s,
            u"Proje planlama ve kaynak yönetimi."_s,
            u"Proje planlama, kaynak yönetimi ve Gantt çizelgeleri için Project 2024. Windows üzerinde çalışır."_s,
            u"Windows 10/11 · 2 GB RAM · 1,2 GB boş disk"_s,
            u"https://www.microsoft.com/tr-tr/microsoft-365"_s,
            u"2024"_s, u"P"_s,
            950, 41,
            Program::Category::Microsoft, Program::License::Volume,
            { u"Windows"_s },
            QDate(2026, 10, 20)
        },
        {
            u"wps"_s, u"WPS Office"_s, u"Kingsoft"_s,
            u"Hafif, hızlı ve Office dosyalarıyla uyumlu paket."_s,
            u"Writer, Spreadsheet ve Presentation uygulamalarını bir arada sunar. Ücretsiz sürüm reklam gösterir ve bulut özellikleri için hesap ister; Pro sürüm reklamları kaldırır. Düşük donanımlı makinelerde akıcı çalışmasıyla öne çıkar."_s,
            u"Windows 7/10/11, macOS 11+, Linux · 2 GB RAM · 1 GB boş disk"_s,
            u"https://www.wps.com/"_s,
            u"12.1.0"_s, u"W"_s,
            248, 88,
            Program::Category::Office, Program::License::Free,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 3)
        },
        {
            u"onlyoffice"_s, u"ONLYOFFICE"_s, u"Ascensio System SIA"_s,
            u"DOCX, XLSX ve PPTX uyumluluğu güçlü, ekip çalışmasına yatkın paket."_s,
            u"Belge, tablo ve sunum editörlerinin yanında PDF düzenleme ve form doldurma içerir. Masaüstü sürümü çevrimdışı çalışır; isteğe bağlı olarak kurumsal sunucuya bağlanabilir. Açık kaynak çekirdeği ve ücretsiz masaüstü sürümüyle bilinir."_s,
            u"Windows 8.1/10/11, macOS 11+, Linux · 2 GB RAM · 1,2 GB boş disk"_s,
            u"https://www.onlyoffice.com/"_s,
            u"8.3.1"_s, u"OO"_s,
            312, 76,
            Program::Category::Office, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 9)
        },
        {
            u"openoffice"_s, u"Apache OpenOffice"_s, u"Apache Software Foundation"_s,
            u"Klasik açık kaynak ofis paketi."_s,
            u"Writer, Calc, Impress, Draw ve Base içerir. Yıllardır süren projede güncellemeler seyrektir; yeni kurulumlarda daha aktif bakılan LibreOffice genellikle daha iyi bir tercihtir. Eski belge formatlarıyla çalışırken hâlâ iş görür."_s,
            u"Windows 7/10/11, macOS 10.13+, Linux · 1 GB RAM · 640 MB boş disk"_s,
            u"https://www.openoffice.org/"_s,
            u"4.1.16"_s, u"AO"_s,
            168, 61,
            Program::Category::Office, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 9, 14)
        },
        {
            u"freeoffice"_s, u"FreeOffice"_s, u"SoftMaker"_s,
            u"SoftMaker’ın ücretsiz sürümü."_s,
            u"TextMaker, PlanMaker ve Presentations uygulamalarını içerir. DOCX, XLSX ve PPTX ile uyumludur ve ücretsiz sürümde bile hızlıdır; SoftMaker Office sürümü ek özellikler sunar."_s,
            u"Windows 7/10/11, macOS 10.13+, Linux · 1 GB RAM · 400 MB boş disk"_s,
            u"https://www.freeoffice.com/"_s,
            u"2024"_s, u"F"_s,
            132, 57,
            Program::Category::Office, Program::License::Free,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 8, 22)
        },
        {
            u"acrobat"_s, u"Acrobat Reader"_s, u"Adobe"_s,
            u"PDF görüntüleme, form doldurma ve imza için standart araç."_s,
            u"PDF’leri açar, yorumlar, form doldurur ve dijital imza atar. Adobe hesabı ve düzenli güvenlik güncellemeleri gerekir. Temel görüntüleme ücretsizdir; düzenleme özellikleri abonelikle açılır."_s,
            u"Windows 10/11 (64-bit) veya macOS 12+ · 2 GB RAM · 1 GB boş disk"_s,
            u"https://www.adobe.com/tr/acrobat/pdf-reader.html"_s,
            u"25.001"_s, u"A"_s,
            690, 90,
            Program::Category::Pdf, Program::License::Free,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 11, 6)
        },
        {
            u"foxit"_s, u"Foxit PDF Reader"_s, u"Foxit Software"_s,
            u"Hızlı ve hafif PDF okuyucu."_s,
            u"Acrobat’a göre daha hafif bir alternatif. Form doldurma, imza ve korumalı PDF görüntüleme sunar; ücretsiz sürümde isteğe bağlı araç çubukları görünür."_s,
            u"Windows 7/10/11, macOS 11+ · 1 GB RAM · 300 MB boş disk"_s,
            u"https://www.foxit.com/pdf-reader/"_s,
            u"2025.2"_s, u"F"_s,
            96, 70,
            Program::Category::Pdf, Program::License::Free,
            { u"Windows"_s, u"macOS"_s },
            QDate(2026, 11, 1)
        },
        {
            u"sumatra"_s, u"SumatraPDF"_s, u"Krzysztof Kowalczyk"_s,
            u"Çok hafif, açık kaynak PDF ve e-kitap okuyucu."_s,
            u"PDF, EPUB, MOBI, CBZ ve DJVU açar; tek bir EXE olarak çalışabilir. Sade arayüzü ve düşük kaynak kullanımıyla eski makinelerde bile akıcıdır. Windows odaklıdır."_s,
            u"Windows 10/11 · 20 MB boş disk"_s,
            u"https://www.sumatrapdfreader.org/"_s,
            u"3.6.1"_s, u"S"_s,
            8, 66,
            Program::Category::Pdf, Program::License::OpenSource,
            { u"Windows"_s },
            QDate(2026, 10, 18)
        },
        {
            u"pdf24"_s, u"PDF24 Creator"_s, u"GE Software"_s,
            u"PDF birleştirme, sıkıştırma ve dönüştürme araç seti."_s,
            u"PDF’leri birleştirir, böler, sıkıştırır ve Office dosyalarından PDF üretir. Ücretsizdir ve yerel olarak çalışır; bulut hesabı gerekmez."_s,
            u"Windows 10/11 (64-bit) · 2 GB RAM · 1 GB boş disk"_s,
            u"https://www.pdf24.org/tr/"_s,
            u"12.5"_s, u"24"_s,
            428, 72,
            Program::Category::Pdf, Program::License::Free,
            { u"Windows"_s },
            QDate(2026, 10, 30)
        },
        {
            u"calibre"_s, u"Calibre"_s, u"Kovid Goyal"_s,
            u"E-kitapları yönet, dönüştür ve oku."_s,
            u"EPUB, MOBI, PDF ve AZW gibi formatlar arasında dönüştürme yapar; kütüphaneni kapak, etiket ve cihaz senkronizasyonuyla yönetir. E-kitap okuyucunu takarsan içerikleri ona aktarır."_s,
            u"Windows 10/11, macOS 12+, Linux · 2 GB RAM · 500 MB boş disk"_s,
            u"https://calibre-ebook.com/"_s,
            u"8.2"_s, u"C"_s,
            214, 64,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 11)
        },
        {
            u"notepadpp"_s, u"Notepad++"_s, u"Don Ho"_s,
            u"Metin ve kod düzenleme için hafif editör."_s,
            u"Sekmeli düzenleme, sözdizimi renklendirme ve makro desteği sunar. Küçük boyutuna rağmen çok sayıda eklentiyle genişletilebilir. Windows’ta hızlı bir not defteri arayanlar için idealdir."_s,
            u"Windows 7/10/11 · 10 MB boş disk"_s,
            u"https://notepad-plus-plus.org/"_s,
            u"8.9.9.1"_s, u"N+"_s,
            5, 81,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s },
            QDate(2026, 10, 27)
        },
        {
            u"powertoys"_s, u"PowerToys"_s, u"Microsoft"_s,
            u"Pencere düzeni, renk seçici ve daha fazlası için Windows araç seti."_s,
            u"Microsoft’un açık kaynak Windows araç seti: FancyZones ile pencere düzeni, PowerRename ile toplu yeniden adlandırma, renk seçici, klavye kısayolu yöneticisi ve daha fazlası. Ofis ve iş yeri kurulumlarında tek tek küçük araç aramayı önler."_s,
            u"Windows 10/11 (64-bit)"_s,
            u"https://github.com/microsoft/PowerToys"_s,
            u"0.102"_s, u"PT"_s,
            0, 88,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s },
            QDate(2026, 12, 1)
        },
        {
            u"sharex"_s, u"ShareX"_s, u"ShareX Team"_s,
            u"Ekran görüntüsü, ekran kaydı ve hızlı paylaşım aracı."_s,
            u"Ekran görüntüsü alır, kaydeder, otomatik işler ve panoya ya da dosya hedefine yükler. Bölge seçimi, pencere yakalama, GIF/video kaydı ve kısayol desteğiyle ekip içi belgeleme ve hata bildirimi için pratiktir."_s,
            u"Windows 10/11"_s,
            u"https://github.com/ShareX/ShareX"_s,
            u"22.5.0"_s, u"SX"_s,
            0, 84,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s },
            QDate(2026, 11, 26)
        },
        {
            u"joplin"_s, u"Joplin"_s, u"Joplin"_s,
            u"Uçtan uca şifrelenebilen, senkronize not defteri."_s,
            u"Markdown tabanlı notlar, web kırpıcı ve uçtan uca şifreleme. Kendi sunucuna, WebDAV’a veya bulut depolamaya senkronize edebilirsin; toplantı notları ve bilgi tabanı için hafif bir çözümdür."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/laurent22/joplin"_s,
            u"3.7.24"_s, u"J"_s,
            0, 82,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 19)
        },
        {
            u"appflowy"_s, u"AppFlowy"_s, u"AppFlowy"_s,
            u"Notion benzeri, verisi sende kalan çalışma alanı."_s,
            u"Projeler, wiki’ler ve ekip notları için blok tabanlı açık kaynak çalışma alanı. Verileri yerel tutar ve kendi sunucunda barındırılabilir; küçük ekipler için bulut bağımlılığı olmadan düzen sağlar."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/AppFlowy-IO/AppFlowy"_s,
            u"0.15.2"_s, u"AF"_s,
            0, 80,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 12, 7)
        },
        {
            u"drawio"_s, u"draw.io Desktop"_s, u"JGraph"_s,
            u"Çevrimdışı çalışan diyagram ve akış şeması editörü."_s,
            u"Akış şemaları, organizasyon şemaları, ağ ve süreç diyagramları çizer. Çevrimdışı masaüstü sürümüdür; dosyaları Git ile saklayabilir ve PNG, SVG, PDF olarak dışa aktarabilirsin."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/jgraph/drawio-desktop"_s,
            u"32.8.0"_s, u"D"_s,
            0, 78,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 12, 3)
        },
        {
            u"syncthing"_s, u"Syncthing"_s, u"Syncthing"_s,
            u"Cihazlar arasında eşler arası klasör senkronizasyonu."_s,
            u"Klasörlerini bilgisayarlar ve telefonlar arasında doğrudan senkronize eder; bulut hesabı gerekmez. Ofiste dosya paylaşımı ve yedekleme için kullanılır. Sildiğin dosyalar diğer cihazlarda da silinir; yedek yerine geçmez."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/syncthing/syncthing"_s,
            u"2.2.0"_s, u"SY"_s,
            0, 76,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 12, 8)
        },
        {
            u"siyuan"_s, u"SiYuan"_s, u"SiYuan"_s,
            u"Yerel öncelikli, blok tabanlı bilgi tabanı."_s,
            u"Blok referansları ve iki yönlü bağlantılarla bilgi tabanı oluşturur. Veriler makinede kalır; isteğe bağlı senkronizasyon kendi depolama hesabınla yapılır. Uzun proje notları için uygundur."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/siyuan-note/siyuan"_s,
            u"3.8.12"_s, u"S"_s,
            0, 72,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 11, 24)
        },
        {
            u"marktext"_s, u"MarkText"_s, u"MarkText"_s,
            u"Canlı önizlemeli, sade Markdown editörü."_s,
            u"Markdown yazarken aynı pencerede canlı önizleme sunar. Tablolar, matematik, diyagramlar ve tema desteği vardır; README, toplantı tutanağı ve dokümantasyon taslakları için hızlıdır."_s,
            u"Windows 10/11, macOS 12+, Linux"_s,
            u"https://github.com/marktext/marktext"_s,
            u"0.24.0"_s, u"MT"_s,
            0, 70,
            Program::Category::Utility, Program::License::OpenSource,
            { u"Windows"_s, u"macOS"_s, u"Linux"_s },
            QDate(2026, 12, 1)
        }
    };

    m_installed = installedProgramVersions();
}

int ProgramModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_programs.size());   // a list has no children
}

QVariant ProgramModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Program &program = m_programs.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        return program.name;
    case Qt::ToolTipRole:
        return program.description;
    case IdRole:
        return program.id;
    case VendorRole:
        return program.vendor;
    case DescriptionRole:
        return program.description;
    case LongDescriptionRole:
        return program.longDescription;
    case CategoryRole:
        return int(program.category);
    case LicenseRole:
        return int(program.license);
    case VersionRole:
        return program.version;
    case SizeRole:
        return program.sizeMB;
    case PlatformsRole:
        return program.platforms.join(u", "_s);
    case PopularityRole:
        return program.popularity;
    case SiteRole:
        return program.site;
    case RequirementsRole:
        return program.requirements;
    case UpdatedRole:
        return program.updated;
    case MonogramRole:
        return program.monogram;
    case IconRole:
        return u":/appicons/"_s + program.id + u".png"_s;
    case InstalledRole: {
        if (!m_installed.contains(program.id))
            return QString();
        return hasUpdate(program) ? tr("Güncelleme var") : tr("Yüklü");
    }
    case UpdateAvailableRole:
        return hasUpdate(program);
    default:
        return {};
    }
}

bool ProgramModel::hasUpdate(const Program &program) const
{
    if (!m_installed.contains(program.id))
        return false;
    const QString installed = m_installed.value(program.id);
    if (installed.isEmpty())
        return false;
    const QVersionNumber installedVersion = QVersionNumber::fromString(installed);
    const QVersionNumber catalogVersion = QVersionNumber::fromString(program.version);
    // Year-like catalog versions ("2019") are product names, not versions,
    // so they are never compared with the installed build number.
    return !installedVersion.isNull() && !catalogVersion.isNull()
        && catalogVersion.segmentCount() >= 2 && installedVersion < catalogVersion;
}

const Program &ProgramModel::programAt(int row) const
{
    return m_programs.at(row);
}

const Program *ProgramModel::programById(const QString &id) const
{
    for (const Program &program : m_programs) {
        if (program.id == id)
            return &program;
    }
    return nullptr;
}

int ProgramModel::countInCategory(Program::Category category) const
{
    int count = 0;
    for (const Program &program : m_programs) {
        if (program.category == category)
            ++count;
    }
    return count;
}

void ProgramModel::addProgram(const Program &program)
{
    beginInsertRows({}, int(m_programs.size()), int(m_programs.size()));
    m_programs.append(program);
    endInsertRows();
}

void ProgramModel::refreshInstalled()
{
    m_installed = installedProgramVersions();
    if (!m_programs.isEmpty())
        emit dataChanged(index(0, 0), index(int(m_programs.size()) - 1, 0),
                         { InstalledRole, UpdateAvailableRole });
}

void ProgramModel::markInstalled(const QString &id)
{
    if (m_installed.contains(id))
        return;
    m_installed.insert(id, QString());
    for (int row = 0; row < m_programs.size(); ++row) {
        if (m_programs.at(row).id == id) {
            emit dataChanged(index(row, 0), index(row, 0), { InstalledRole, UpdateAvailableRole });
            break;
        }
    }
}

ProgramFilterProxy::ProgramFilterProxy(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);
}

void ProgramFilterProxy::setCategory(int category)
{
    if (m_category == category)
        return;
    m_category = category;
    invalidateFilter();
}

void ProgramFilterProxy::setInstalledOnly(bool installedOnly)
{
    if (m_installedOnly == installedOnly)
        return;
    m_installedOnly = installedOnly;
    invalidateFilter();
}

void ProgramFilterProxy::setQuery(const QString &query)
{
    if (m_query == query)
        return;
    m_query = query;
    invalidateFilter();
}

bool ProgramFilterProxy::filterAcceptsRow(int sourceRow, const QModelIndex &) const
{
    const auto *model = qobject_cast<ProgramModel *>(sourceModel());
    if (!model)
        return true;
    const Program &program = model->programAt(sourceRow);
    if (m_category >= 0 && int(program.category) != m_category)
        return false;
    if (m_installedOnly
        && model->data(model->index(sourceRow, 0), ProgramModel::InstalledRole).toString().isEmpty())
        return false;
    const QString query = normalized(m_query.trimmed());
    if (query.isEmpty())
        return true;
    const QString haystack = normalized(program.name + u" "_s + program.vendor + u" "_s
                                         + program.description + u" "_s + categoryLabel(program.category));
    return haystack.contains(query);
}
