#include "LicensePage.h"

#include "Icons.h"
#include "OfficeSetup.h"
#include "Theme.h"
#include "Ui.h"

#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

using namespace Qt::StringLiterals;

namespace {

QFrame *card(const QString &title, const QString &subtitle, const QString &iconName = {})
{
    auto *frame = uiCard();
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(iconName.isEmpty() ? uiLabel(title, "heading")
                                         : uiHeading(title, themedIcon(iconName)));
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

struct ChannelChoice
{
    const char *name;
    const char *odt;
    const char *guid;
};

const ChannelChoice kChannelChoices[] = {
    { "Current Channel", "Current", "492350f6-3a01-4f97-b9c0-c7c6ddf67d60" },
    { "Monthly Enterprise Channel", "MonthlyEnterprise", "55336b82-a18d-4dd6-b5f6-9e5095c314a6" },
    { "Semi-Annual Enterprise Channel", "SemiAnnual", "7ffbc6bf-bc32-4f92-8982-f9dd17fd3114" },
    { "Semi-Annual Enterprise Channel (Preview)", "SemiAnnualPreview", "b8f9b850-328d-4355-9145-c59439a0c4cf" },
    { "Current Channel (Preview)", "CurrentPreview", "64256afe-f5d9-4f86-8936-8840a6a4f5be" },
    { "Beta Channel", "BetaChannel", "5440fd1f-7ecb-4221-8110-145efaa6372f" },
};

QString clickToRunValue(const QString &key)
{
    const QSettings configuration(u"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Office\\ClickToRun\\Configuration"_s,
                                  QSettings::NativeFormat);
    return configuration.value(key).toString();
}

QStringList clickToRunProducts()
{
    QStringList products;
    const QStringList parts = clickToRunValue(u"ProductReleaseIds"_s).split(u',');
    for (const QString &part : parts) {
        const QString product = part.trimmed();
        if (!product.isEmpty())
            products.append(product);
    }
    return products;
}

QString clickToRunChannelGuid()
{
    const QString audience = clickToRunValue(u"AudienceId"_s).trimmed();
    return audience.isEmpty() ? clickToRunValue(u"CDNBaseUrl"_s).section(u'/', -1) : audience;
}

QString odtChannelForGuid(const QString &guid)
{
    for (const ChannelChoice &choice : kChannelChoices) {
        if (QString::fromLatin1(choice.guid).compare(guid, Qt::CaseInsensitive) == 0)
            return QString::fromLatin1(choice.odt);
    }
    return u"Current"_s;
}

// Only Microsoft 365 subscription products can move between update channels.
bool isSubscriptionProduct(const QStringList &products)
{
    for (const QString &product : products) {
        if (product.startsWith(u"O365"_s) || product.startsWith(u"M365"_s)
            || product.contains(u"Subscription"_s, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

QString clickToRunLanguage()
{
    const QString culture = clickToRunValue(u"ClientCulture"_s).trimmed().toLower();
    return culture.isEmpty() ? u"MatchOS"_s : culture;
}

QString xmlAttribute(QString value)
{
    value.replace(u'&', u"&amp;"_s);
    value.replace(u'<', u"&lt;"_s);
    value.replace(u'>', u"&gt;"_s);
    value.replace(u'"', u"&quot;"_s);
    return value;
}

} // namespace

LicensePage::LicensePage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("Lisanslar"), "title");
    auto *subtitle = uiLabel(tr("Kurulu Office ürünleri ve lisans durumu. Lisanslar yalnızca okunur; onarım yalnızca Office dosyalarını onarır."), "muted");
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
                              tr("Windows kayıt defterinde bulunan Office bileşenleri."), u"microsoft"_s);
    auto *productsLayout = static_cast<QVBoxLayout *>(productsCard->layout());
    m_productLayout = new QVBoxLayout;
    m_productLayout->setSpacing(Metrics::SpaceSm);
    productsLayout->addLayout(m_productLayout);
    layout->addWidget(productsCard);

    auto *licensesCard = card(tr("Lisanslar (OSPP)"),
                              tr("ospp.vbs üzerinden okunan lisans durumları."), u"key"_s);
    auto *licensesLayout = static_cast<QVBoxLayout *>(licensesCard->layout());
    m_licenseLayout = new QVBoxLayout;
    m_licenseLayout->setSpacing(Metrics::SpaceSm);
    licensesLayout->addLayout(m_licenseLayout);
    layout->addWidget(licensesCard);

    auto *channelCard = card(tr("Office güncelleme kanalı"),
                             tr("ClickToRun yapılandırmasından okunan sürüm ve kanal bilgisi."), u"sliders"_s);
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

    const QStringList installedProducts = clickToRunProducts();
    const QString installedPlatform = clickToRunValue(u"Platform"_s).trimmed();
    auto *repairCard = card(tr("Office onarımı ve güncelleme kanalı"),
                            tr("Kurulu Office sürümü Office Deployment Tool ile yerinde onarılır. Kanal değişikliği yalnızca Microsoft 365 abonelik ürünlerinde desteklenir. Lisanslar etkinleştirilmez veya değiştirilmez."),
                            u"wrench"_s);
    auto *repairLayout = static_cast<QVBoxLayout *>(repairCard->layout());

    m_channel = new QComboBox;
    for (const ChannelChoice &choice : kChannelChoices)
        m_channel->addItem(QString::fromLatin1(choice.name), QString::fromLatin1(choice.odt));
    const QString currentOdtChannel = odtChannelForGuid(clickToRunChannelGuid());
    for (int i = 0; i < m_channel->count(); ++i) {
        if (m_channel->itemData(i).toString() == currentOdtChannel) {
            m_channel->setCurrentIndex(i);
            break;
        }
    }

    m_repair = uiButton(tr("Office'ı onar"), "primary");
    m_changeChannel = uiButton(tr("Kanalı değiştir"));
    m_cancelRepair = uiButton(tr("İptal"));
    m_cancelRepair->hide();
    auto *repairRow = new QHBoxLayout;
    repairRow->setSpacing(Metrics::SpaceSm);
    repairRow->addWidget(m_channel, 1);
    repairRow->addWidget(m_repair);
    repairRow->addWidget(m_changeChannel);
    repairRow->addWidget(m_cancelRepair);
    repairLayout->addLayout(repairRow);

    m_repairStatus = uiLabel(installedProducts.isEmpty()
                                 ? tr("Kurulu Office ürünü bulunamadı.")
                                 : tr("Kurulu ürün: %1 (%2) · Kanal: %3")
                                       .arg(installedProducts.join(u", "),
                                            installedPlatform.isEmpty() ? tr("bilinmiyor") : installedPlatform,
                                            channelName(clickToRunChannelGuid())),
                             "meta");
    m_repairStatus->setWordWrap(true);
    repairLayout->addWidget(m_repairStatus);

    m_repairLog = new QPlainTextEdit;
    m_repairLog->setReadOnly(true);
    m_repairLog->setMaximumBlockCount(300);
    m_repairLog->setFixedHeight(120);
    m_repairLog->hide();
    repairLayout->addWidget(m_repairLog);

    m_changeChannel->setEnabled(isSubscriptionProduct(installedProducts));
    if (!m_changeChannel->isEnabled())
        m_changeChannel->setToolTip(tr("Kanal değişikliği yalnızca Microsoft 365 abonelik ürünlerinde desteklenir."));
    if (installedProducts.isEmpty()) {
        m_repair->setEnabled(false);
        m_channel->setEnabled(false);
    }

    connect(m_repair, &QPushButton::clicked, this, [this] { startOfficeSetup(false); });
    connect(m_changeChannel, &QPushButton::clicked, this, [this] { startOfficeSetup(true); });
    connect(m_cancelRepair, &QPushButton::clicked, this, [this] {
        if (m_office)
            m_office->cancel();
    });

    m_office = new OfficeSetup(this);
    connect(m_office, &OfficeSetup::log, this, &LicensePage::appendRepairLog);
    connect(m_office, &OfficeSetup::progress, this, [this](int percent) {
        if (percent >= 0)
            m_repairStatus->setText(tr("İşlem sürüyor… %1%").arg(percent));
    });
    connect(m_office, &OfficeSetup::finished, this, [this](bool success, const QString &message) {
        setRepairRunning(false);
        m_repairStatus->setText(message);
        emit statusMessage(message);
        if (success) {
            m_repairLog->hide();
            refresh();
        }
    });
    layout->addWidget(repairCard);

    auto *kmsCard = card(tr("KMS testi"), tr("Bir KMS sunucusuna 1688 portundan erişilebiliyor mu?"), u"globe"_s);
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

LicensePage::~LicensePage()
{
    // A running ospp query emits from QProcess's destructor; without this the
    // lambdas below would touch widgets that are already destroyed during
    // window teardown.
    if (m_osppProcess) {
        m_osppProcess->disconnect(this);
        m_osppProcess->kill();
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

    // One query at a time: a refresh must not pile up cscript processes.
    if (m_osppProcess) {
        m_osppProcess->disconnect(this);
        m_osppProcess->kill();
        m_osppProcess->deleteLater();
    }
    auto *process = new QProcess(this);
    m_osppProcess = process;
#ifdef Q_OS_WIN
    process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *arguments) {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    connect(process, &QProcess::finished, this, [this, process] {
        m_osppProcess = nullptr;
        parseOspp(QString::fromLocal8Bit(process->readAllStandardOutput()));
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process] {
        m_osppProcess = nullptr;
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


QString LicensePage::officeConfiguration(bool changeChannel) const
{
    const QStringList products = clickToRunProducts();
    if (products.isEmpty())
        return {};

    QString xml = u"<Configuration>\n"_s;
    if (changeChannel) {
        // Microsoft's documented way to move an existing install to another
        // channel: a bare Updates element applied with setup.exe /configure.
        xml += u"  <Updates Channel=\"%1\" />\n"_s.arg(xmlAttribute(m_channel->currentData().toString()));
    } else {
        const bool x86 = clickToRunValue(u"Platform"_s).compare(u"x86"_s, Qt::CaseInsensitive) == 0;
        const QString channel = odtChannelForGuid(clickToRunChannelGuid());
        xml += u"  <Add OfficeClientEdition=\"%1\"%2>\n"_s.arg(
            x86 ? u"32"_s : u"64"_s,
            isSubscriptionProduct(products) ? u" Channel=\"%1\""_s.arg(xmlAttribute(channel)) : QString());
        for (const QString &product : products) {
            xml += u"    <Product ID=\"%1\">\n"_s.arg(xmlAttribute(product));
            xml += u"      <Language ID=\"%1\" />\n"_s.arg(xmlAttribute(clickToRunLanguage()));
            xml += u"    </Product>\n"_s;
        }
        xml += u"  </Add>\n"_s;
        xml += u"  <Property Name=\"FORCEAPPSHUTDOWN\" Value=\"TRUE\" />\n"_s;
    }
    xml += u"  <Display Level=\"None\" AcceptEULA=\"TRUE\" />\n"_s;
    xml += u"</Configuration>\n"_s;
    return xml;
}

void LicensePage::startOfficeSetup(bool changeChannel)
{
    if (!m_office || m_office->isRunning())
        return;
    const QString configuration = officeConfiguration(changeChannel);
    if (configuration.isEmpty()) {
        m_repairStatus->setText(tr("Kurulu Office ürünü bulunamadı."));
        return;
    }
    setRepairRunning(true);
    m_repairLog->clear();
    m_repairLog->show();
    appendRepairLog(changeChannel ? tr("Güncelleme kanalı değiştiriliyor: %1").arg(m_channel->currentText())
                                  : tr("Office onarılıyor…"));
    m_office->configure(configuration);
}

void LicensePage::appendRepairLog(const QString &text)
{
    m_repairLog->appendPlainText(text);
}

void LicensePage::setRepairRunning(bool running)
{
    const QStringList products = clickToRunProducts();
    m_repair->setEnabled(!running && !products.isEmpty());
    m_changeChannel->setEnabled(!running && isSubscriptionProduct(products));
    m_channel->setEnabled(!running && !products.isEmpty());
    m_cancelRepair->setVisible(running);
    if (running)
        m_repairStatus->setText(tr("İşlem sürüyor…"));
}