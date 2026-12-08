#include "LicensePage.h"

#include "Theme.h"
#include "Ui.h"

#include <QDir>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

using namespace Qt::StringLiterals;

namespace {

QFrame *card(const QString &title, const QString &subtitle)
{
    auto *frame = uiCard();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiLabel(title, "heading"));
    if (!subtitle.isEmpty()) {
        auto *sub = uiLabel(subtitle, "muted");
        sub->setWordWrap(true);
        layout->addWidget(sub);
    }
    return frame;
}

// Locates ospp.vbs in the usual Office installation folders.
QString findOspp()
{
    const QStringList roots = {
        qEnvironmentVariable("ProgramFiles"),
        qEnvironmentVariable("ProgramFiles(x86)"),
    };
    for (const QString &root : roots) {
        if (root.isEmpty())
            continue;
        for (const QString &version : { u"Office16"_s, u"Office15"_s }) {
            const QStringList relatives = {
                u"/Microsoft Office/"_s + version + u"/ospp.vbs"_s,
                u"/Microsoft Office/root/"_s + version + u"/ospp.vbs"_s,
            };
            for (const QString &relative : relatives) {
                const QString path = root + relative;
                if (QFileInfo::exists(path))
                    return path;
            }
        }
    }
    return {};
}

struct InstalledOffice
{
    QString name;
    QString version;
};

QString channelName(const QString &guid)
{
    if (guid.isEmpty())
        return {};
    if (guid == u"492350f6-3a01-4f97-b9c0-c7c6ddf67d60"_s)
        return u"Current Channel"_s;
    if (guid == u"55336b82-a18d-4dd6-b5f6-9e5095c314a6"_s)
        return u"Monthly Enterprise Channel"_s;
    if (guid == u"7ffbc6bf-bc32-4f92-8982-f9dd17fd3114"_s)
        return u"Semi-Annual Enterprise Channel"_s;
    if (guid == u"b8f9b850-328d-4355-9145-c59439a0c4cf"_s)
        return u"Semi-Annual Enterprise Channel (Preview)"_s;
    if (guid == u"5440fd1f-7ecb-4221-8110-145efaa6372f"_s)
        return u"Beta Channel"_s;
    if (guid == u"64256afe-f5d9-4f86-8936-8840a6a4f5be"_s)
        return u"Current Channel (Preview)"_s;
    if (guid == u"f2e724c1-748f-4b47-8fb8-8e0d210e9208"_s)
        return u"Perpetual VL 2019"_s;
    return guid;
}

QList<InstalledOffice> installedOffice()
{
    QList<InstalledOffice> result;
#ifdef Q_OS_WIN
    const QStringList roots = {
        u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"_s,
        u"HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"_s,
    };
    const QStringList skipWords = {
        u"Proofing"_s, u"Language"_s, u"Extensibility"_s, u"Telemetry"_s,
        u"Component"_s, u"Update"_s, u"Click-to-Run"_s, u"Licensing"_s, u"Tool"_s,
    };
    for (const QString &rootPath : roots) {
        QSettings uninstall(rootPath, QSettings::NativeFormat);
        for (const QString &group : uninstall.childGroups()) {
            uninstall.beginGroup(group);
            const QString name = uninstall.value(u"DisplayName"_s).toString().trimmed();
            const QString publisher = uninstall.value(u"Publisher"_s).toString();
            const QString version = uninstall.value(u"DisplayVersion"_s).toString();
            uninstall.endGroup();
            if (name.isEmpty() || !publisher.contains(u"Microsoft"_s))
                continue;
            const bool isOffice = name.startsWith(u"Microsoft 365"_s)
                || name.startsWith(u"Microsoft Office"_s)
                || name.startsWith(u"Office"_s)
                || name.contains(u"Visio"_s) || name.contains(u"Project"_s);
            if (!isOffice)
                continue;
            bool skip = false;
            for (const QString &word : skipWords) {
                if (name.contains(word, Qt::CaseInsensitive)) {
                    skip = true;
                    break;
                }
            }
            if (skip)
                continue;
            bool duplicate = false;
            for (const InstalledOffice &existing : result) {
                if (existing.name == name) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
                result.append({ name, version });
        }
    }
#endif
    return result;
}

} // namespace

LicensePage::LicensePage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("Lisanslar"), "title");
    auto *subtitle = uiLabel(tr("Kurulu Office ürünleri ve lisans durumu. Bu sayfa yalnızca okur; hiçbir şeyi etkinleştirmez veya değiştirmez."), "muted");
    subtitle->setWordWrap(true);
    auto *header = new QVBoxLayout;
    header->setSpacing(Metrics::SpaceXs);
    header->addWidget(title);
    header->addWidget(subtitle);
    outer->addLayout(header);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(Metrics::SpaceSm);
    m_refresh = uiButton(tr("Yenile"));
    m_osppStatus = uiLabel({}, "meta");
    actions->addWidget(m_refresh);
    actions->addWidget(m_osppStatus, 1);
    outer->addLayout(actions);
    connect(m_refresh, &QPushButton::clicked, this, &LicensePage::refresh);

    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Metrics::SpaceLg);

    auto *productsCard = card(tr("Kurulu Office ürünleri"),
                              tr("Windows kayıt defterinde bulunan Office bileşenleri."));
    auto *productsLayout = static_cast<QVBoxLayout *>(productsCard->layout());
    m_productLayout = new QVBoxLayout;
    m_productLayout->setSpacing(Metrics::SpaceSm);
    productsLayout->addLayout(m_productLayout);
    layout->addWidget(productsCard);

    auto *licensesCard = card(tr("Lisanslar (OSPP)"),
                              tr("ospp.vbs üzerinden okunan lisans durumları."));
    auto *licensesLayout = static_cast<QVBoxLayout *>(licensesCard->layout());
    m_licenseLayout = new QVBoxLayout;
    m_licenseLayout->setSpacing(Metrics::SpaceSm);
    licensesLayout->addLayout(m_licenseLayout);
    layout->addWidget(licensesCard);

    auto *channelCard = card(tr("Office güncelleme kanalı"),
                             tr("ClickToRun yapılandırmasından okunan sürüm ve kanal bilgisi."));
    auto *channelLayout = static_cast<QVBoxLayout *>(channelCard->layout());
    const QSettings clickToRun(u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Office\\ClickToRun\\Configuration"_s,
                               QSettings::NativeFormat);
    const QString officeVersion = clickToRun.value(u"VersionToReport"_s).toString();
    const QString officePlatform = clickToRun.value(u"Platform"_s).toString();
    const QString channelId = clickToRun.value(u"CDNBaseUrl"_s).toString().section(QString(u"/"_s), -1);
    if (officeVersion.isEmpty() && channelId.isEmpty()) {
        channelLayout->addWidget(uiLabel(tr("ClickToRun yapılandırması bulunamadı."), "muted"));
    } else {
        auto *row = new QFrame;
        row->setProperty("role", u"row"_s);
        auto *rowLayout = new QVBoxLayout(row);
        rowLayout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm);
        rowLayout->setSpacing(2);
        rowLayout->addWidget(uiLabel(tr("Office %1 (%2)").arg(officeVersion, officePlatform), "heading"));
        rowLayout->addWidget(uiLabel(tr("Kanal: %1").arg(channelName(channelId)), "meta"));
        channelLayout->addWidget(row);
    }
    layout->addWidget(channelCard);

    auto *repairCard = card(tr("Office onarımı"),
                            tr("Office açılmıyor veya normal yolla kaldırılamıyorsa Microsoft’un SaRA aracı en güvenilir yoldur."));
    auto *repairLayout = static_cast<QVBoxLayout *>(repairCard->layout());
    auto *repairText = uiLabel(tr("1. SaRA aracını indir ve çalıştır.\n"
                                 "2. “Office ürünlerini kaldır” senaryosunu seç.\n"
                                 "3. İşlem bitince Office’i yeniden kur."),
                              "muted");
    repairText->setWordWrap(true);
    repairLayout->addWidget(repairText);
    auto *saraButton = uiButton(tr("SaRA aracını aç"));
    connect(saraButton, &QPushButton::clicked, this, [] {
        const QString sara = QStandardPaths::findExecutable(u"SaRA.exe"_s);
        if (!sara.isEmpty())
            QProcess::startDetached(sara, {});
        else
            QDesktopServices::openUrl(QUrl(u"https://aka.ms/SaRA-officeUninstallFromPC"_s));
    });
    repairLayout->addWidget(saraButton, 0, Qt::AlignLeft);
    layout->addWidget(repairCard);

    auto *kmsCard = card(tr("KMS testi"), tr("Bir KMS sunucusuna 1688 portundan erişilebiliyor mu?"));
    auto *kmsLayout = static_cast<QVBoxLayout *>(kmsCard->layout());
    m_kmsHost = new QLineEdit;
    m_kmsHost->setPlaceholderText(tr("kms.sirket.local"));
    m_kmsHost->setAccessibleName(tr("KMS sunucusu"));
    auto *test = uiButton(tr("Bağlantıyı test et"), "primary");
    m_kmsResult = uiLabel({}, "meta");
    m_kmsResult->setWordWrap(true);
    auto *kmsRow = new QHBoxLayout;
    kmsRow->setSpacing(Metrics::SpaceSm);
    kmsRow->addWidget(m_kmsHost, 1);
    kmsRow->addWidget(test);
    kmsLayout->addLayout(kmsRow);
    kmsLayout->addWidget(m_kmsResult);
    connect(test, &QPushButton::clicked, this, &LicensePage::testKms);
    layout->addWidget(kmsCard);

    auto *note = uiLabel(tr("Yalnızca sahip olduğun lisansları yönet. Etkinleştirme ve lisans değişikliği için Microsoft’un kendi araçlarını kullan."), "muted");
    note->setWordWrap(true);
    layout->addWidget(note);

    layout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    refresh();
}

void LicensePage::clearLayout(QVBoxLayout *layout)
{
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }
}

void LicensePage::refresh()
{
    clearLayout(m_productLayout);
    clearLayout(m_licenseLayout);

    const QList<InstalledOffice> products = installedOffice();
    if (products.isEmpty())
        m_productLayout->addWidget(uiLabel(tr("Kayıt defterinde kurulu Office ürünü bulunamadı."), "muted"));
    else
        for (const InstalledOffice &product : products)
            addProductCard(product.name, product.version);

    queryOspp();
    emit statusMessage(tr("Office bilgileri yenilendi"));
}

void LicensePage::addProductCard(const QString &name, const QString &version)
{
    auto *row = new QFrame;
    row->setProperty("role", u"row"_s);
    auto *layout = new QVBoxLayout(row);
    layout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm);
    layout->setSpacing(2);
    layout->addWidget(uiLabel(name, "heading"));
    layout->addWidget(uiLabel(version.isEmpty() ? tr("Sürüm bilinmiyor") : tr("Sürüm %1").arg(version), "meta"));
    m_productLayout->addWidget(row);
}

void LicensePage::queryOspp()
{
    const QString ospp = findOspp();
    if (ospp.isEmpty()) {
        m_osppStatus->setText(tr("ospp.vbs bulunamadı; lisans ayrıntıları okunamıyor."));
        return;
    }
    m_osppStatus->setText(tr("Lisanslar sorgulanıyor…"));

    auto *process = new QProcess(this);
#ifdef Q_OS_WIN
    process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *arguments) {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    connect(process, &QProcess::finished, this, [this, process] {
        parseOspp(QString::fromLocal8Bit(process->readAllStandardOutput()));
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process] {
        m_osppStatus->setText(tr("Lisans sorgusu başarısız: %1").arg(process->errorString()));
        process->deleteLater();
    });
    process->start(u"cscript.exe"_s, { u"//nologo"_s, QDir::toNativeSeparators(ospp), u"/dstatus"_s });
}

void LicensePage::parseOspp(const QString &output)
{
    int found = 0;
    QString name;
    QString description;
    QString status;
    QString key;

    const auto flush = [&] {
        if (name.isEmpty())
            return;
        addLicenseCard(name, description, status, key);
        ++found;
        name.clear();
        description.clear();
        status.clear();
        key.clear();
    };

    const QStringList lines = output.split(QString(u"\n"_s));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        const auto valueOf = [&trimmed] {
            return trimmed.mid(trimmed.indexOf(QString(u":"_s)) + 1).trimmed();
        };
        if (trimmed.startsWith(u"LICENSE NAME:"_s)) {
            flush();
            name = valueOf();
        } else if (trimmed.startsWith(u"LICENSE DESCRIPTION:"_s)) {
            description = valueOf();
        } else if (trimmed.startsWith(u"LICENSE STATUS:"_s)) {
            status = valueOf();
        } else if (trimmed.startsWith(u"Last 5 characters"_s)) {
            key = valueOf();
        }
    }
    flush();

    if (found == 0)
        m_licenseLayout->addWidget(uiLabel(tr("Etkin Office lisansı bulunamadı."), "muted"));
    m_osppStatus->setText(tr("%1 lisans kaydı bulundu.").arg(found));
}

void LicensePage::addLicenseCard(const QString &name, const QString &description,
                                 const QString &status, const QString &key)
{
    auto *row = new QFrame;
    row->setProperty("role", u"row"_s);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm);
    layout->setSpacing(Metrics::SpaceMd);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addWidget(uiLabel(name, "heading"));
    if (!description.isEmpty())
        texts->addWidget(uiLabel(description, "meta"));
    if (!key.isEmpty())
        texts->addWidget(uiLabel(tr("Ürün anahtarı sonu: %1").arg(key), "meta"));

    auto *pill = new QLabel(status);
    pill->setProperty("pill", true);
    if (status.contains(u"LICENSED"_s))
        pill->setProperty("tone", u"success"_s);
    else if (!status.isEmpty())
        pill->setProperty("tone", u"warning"_s);

    layout->addLayout(texts, 1);
    layout->addWidget(pill, 0, Qt::AlignTop);
    m_licenseLayout->addWidget(row);
}

void LicensePage::testKms()
{
    const QString host = m_kmsHost->text().trimmed();
    if (host.isEmpty()) {
        m_kmsResult->setText(tr("Önce bir KMS sunucusu gir."));
        return;
    }
    m_kmsResult->setText(tr("Bağlanılıyor…"));

    auto *socket = new QTcpSocket(this);
    connect(socket, &QTcpSocket::connected, this, [this, socket] {
        socket->setProperty("done", true);
        m_kmsResult->setText(tr("Bağlantı başarılı: 1688 portu açık."));
        socket->disconnectFromHost();
        socket->deleteLater();
    });
    connect(socket, &QTcpSocket::errorOccurred, this, [this, socket] {
        if (socket->property("done").toBool())
            return;
        socket->setProperty("done", true);
        m_kmsResult->setText(tr("Bağlantı kurulamadı: %1").arg(socket->errorString()));
        socket->deleteLater();
    });
    QTimer::singleShot(6000, socket, [this, socket] {
        if (socket->property("done").toBool())
            return;
        socket->setProperty("done", true);
        m_kmsResult->setText(tr("Bağlantı zaman aşımına uğradı."));
        socket->abort();
        socket->deleteLater();
    });
    socket->connectToHost(host, 1688);
}
