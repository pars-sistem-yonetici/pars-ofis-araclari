#include "IsoPage.h"

#include "Icons.h"
#include "DownloadManager.h"
#include "OfficeProducts.h"
#include "OfficeSetup.h"
#include "OfficeUtils.h"
#include "Program.h"
#include "Theme.h"
#include "Ui.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>
#include <QXmlStreamWriter>

using namespace Qt::StringLiterals;

IsoPage::IsoPage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("ISO indir"), "title");
    auto *subtitle = uiLabel(tr("Microsoft Office kurulum dosyalarını indirip ISO oluşturmak için hazırla."), "muted");
    subtitle->setWordWrap(true);
    auto *header = new QVBoxLayout;
    header->setSpacing(Metrics::SpaceXs);
    header->addWidget(title);
    header->addWidget(subtitle);
    outer->addLayout(header);

    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Metrics::SpaceLg);
    m_setup = new OfficeSetup(this);
    layout->addWidget(buildSourceCard());
    layout->addWidget(buildSummaryCard());
    layout->addWidget(buildSetupCard());
    layout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    refreshChannels();
    updateSummary();
}

void IsoPage::configure(const QString &productId, const QString &languageId, bool x64)
{
    const int productIndex = m_product->findData(productId);
    if (productIndex >= 0)
        m_product->setCurrentIndex(productIndex);
    refreshChannels();
    const int languageIndex = m_language->findData(languageId);
    if (languageIndex >= 0)
        m_language->setCurrentIndex(languageIndex);
    m_64->setChecked(x64);
    m_32->setChecked(!x64);
    updateSummary();
}

void IsoPage::startInstall()
{
    if (m_setup->isRunning())
        return;
    const auto answer = QMessageBox::question(
        this, tr("Office kurulumu"),
        tr("Office kurulum dosyaları indirilip kurulacak. İndirme birkaç GB tutabilir ve yönetici izni istenebilir. Devam edilsin mi?"));
    if (answer != QMessageBox::Yes)
        return;
    beginSetup(true);
}

void IsoPage::beginSetup(bool install)
{
    if (m_setup->isRunning())
        return;
    m_log->clear();
    m_startSetup->setEnabled(false);
    m_installSetup->setEnabled(false);
    m_isoSetup->setEnabled(false);
    m_cancelSetup->setEnabled(true);
    m_makeIso->setEnabled(false);
    if (!m_isoFolder->text().trimmed().isEmpty())
        m_setup->setWorkDirectory(m_isoFolder->text());
    m_setup->setExpectedSizeMB(estimatedSizeMB());
    m_setup->start(m_xml->toPlainText(), install);
}

QWidget *IsoPage::buildSourceCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiHeading(tr("ISO kaynağı"), themedIcon(u"disc"_s)));
    layout->addWidget(uiLabel(tr("Hangi Office sürümü, mimari ve dil indirilecek?"), "muted"));

    auto *formHolder = new QWidget;
    auto *form = new QFormLayout(formHolder);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(Metrics::SpaceLg);
    form->setVerticalSpacing(Metrics::SpaceMd);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    m_product = new QComboBox;
    for (const OfficeProduct &product : officeProducts())
        m_product->addItem(product.name, product.id);
    m_product->setMinimumWidth(260);
    form->addRow(tr("Ürün:"), m_product);
    connect(m_product, &QComboBox::currentIndexChanged, this, [this] {
        refreshChannels();
        updateSummary();
    });

    auto *architecture = new QWidget;
    auto *architectureRow = new QHBoxLayout(architecture);
    architectureRow->setContentsMargins(0, 0, 0, 0);
    architectureRow->setSpacing(Metrics::SpaceLg);
    m_64 = new QRadioButton(tr("64-bit (önerilen)"));
    m_64->setChecked(true);
    m_32 = new QRadioButton(tr("32-bit"));
    architectureRow->addWidget(m_64);
    architectureRow->addWidget(m_32);
    architectureRow->addStretch(1);
    form->addRow(tr("Mimari:"), architecture);
    connect(m_64, &QRadioButton::toggled, this, &IsoPage::updateSummary);

    m_language = new QComboBox;
    for (const OfficeLanguage &language : officeLanguages())
        m_language->addItem(language.name, language.id);
    form->addRow(tr("Dil:"), m_language);
    connect(m_language, &QComboBox::currentIndexChanged, this, &IsoPage::updateSummary);

    m_channel = new QComboBox;
    form->addRow(tr("Güncelleme kanalı:"), m_channel);
    connect(m_channel, &QComboBox::currentIndexChanged, this, &IsoPage::updateSummary);

    layout->addWidget(formHolder);
    layout->addStretch(1);
    return card;
}

QWidget *IsoPage::buildSummaryCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiHeading(tr("İndirme özeti"), themedIcon(u"download"_s)));

    m_summary = uiLabel({}, "muted");
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

    m_xml = new QPlainTextEdit;
    m_xml->setReadOnly(true);
    m_xml->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_xml->setMinimumHeight(170);
    m_xml->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_xml->setAccessibleName(tr("ISO indirmesi için yapılandırma XML’i"));
    layout->addWidget(m_xml);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(Metrics::SpaceSm);
    auto *download = uiButton(tr("ODT’yi indir"), "primary");
    auto *folder = uiButton(tr("ISO hazırlık klasörü…"));
    auto *odt = uiButton(tr("ODT sayfasını aç"), "link");
    actions->addWidget(download);
    actions->addWidget(folder);
    actions->addWidget(odt);
    actions->addStretch(1);
    layout->addLayout(actions);

    connect(download, &QPushButton::clicked, this, &IsoPage::enqueueIso);
    connect(folder, &QPushButton::clicked, this, &IsoPage::prepareFolder);
    connect(odt, &QPushButton::clicked, this, &IsoPage::openOdtPage);

    auto *note = uiLabel(tr("ISO dosyası, indirilen kurulum dosyalarından Microsoft’un oscdimg aracıyla oluşturulur; "
                           "hazırlık klasörü gerekli configuration.xml ve adımları içerir."),
                         "meta");
    note->setWordWrap(true);
    layout->addWidget(note);
    return card;
}

QWidget *IsoPage::buildSetupCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiHeading(tr("Kurulum dosyalarını indir"), themedIcon(u"download"_s)));
    auto *sub = uiLabel(tr("Seçili ürün ve dil için Microsoft’un ODT aracıyla gerçek indirme. Birkaç GB tutabilir."), "muted");
    sub->setWordWrap(true);
    layout->addWidget(sub);

    auto *folderRow = new QHBoxLayout;
    folderRow->setSpacing(Metrics::SpaceSm);
    folderRow->addWidget(uiLabel(tr("İndirme klasörü"), "muted"));
    m_isoFolder = new QLineEdit(QSettings().value(
        u"iso/workDirectory"_s,
        QDir::cleanPath(DownloadManager::downloadDirectory() + u"/OfficeSetup"_s)).toString());
    m_isoFolder->setReadOnly(true);
    m_isoFolder->setAccessibleName(tr("ISO kurulum dosyalarının indirileceği klasör"));
    folderRow->addWidget(m_isoFolder, 1);
    auto *browseFolder = uiButton(tr("Gözat…"));
    auto *defaultFolder = uiButton(tr("Varsayılan"));
    folderRow->addWidget(browseFolder);
    folderRow->addWidget(defaultFolder);
    layout->addLayout(folderRow);
    connect(browseFolder, &QPushButton::clicked, this, [this] {
        const QString directory = QFileDialog::getExistingDirectory(
            this, tr("ISO indirme klasörünü seç"), m_isoFolder->text());
        if (directory.isEmpty())
            return;
        m_isoFolder->setText(QDir::cleanPath(directory));
        QSettings().setValue(u"iso/workDirectory"_s, m_isoFolder->text());
    });
    connect(defaultFolder, &QPushButton::clicked, this, [this] {
        m_isoFolder->setText(QDir::cleanPath(DownloadManager::downloadDirectory() + u"/OfficeSetup"_s));
        QSettings().remove(u"iso/workDirectory"_s);
    });

    m_progress = new QProgressBar;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    layout->addWidget(m_progress);

    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(400);
    m_log->setMaximumHeight(150);
    m_log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_log->setPlaceholderText(tr("İndirme günlüğü burada görünecek."));
    layout->addWidget(m_log);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(Metrics::SpaceSm);
    m_startSetup = uiButton(tr("İndir"));
    m_installSetup = uiButton(tr("İndir ve kur"), "primary");
    m_isoSetup = uiButton(tr("İndir ve ISO oluştur…"));
    m_cancelSetup = uiButton(tr("İptal"));
    m_cancelSetup->setEnabled(false);
    m_makeIso = uiButton(tr("ISO oluştur…"));
    m_makeIso->setEnabled(false);
    actions->addWidget(m_installSetup);
    actions->addWidget(m_startSetup);
    actions->addWidget(m_isoSetup);
    actions->addWidget(m_cancelSetup);
    actions->addWidget(m_makeIso);
    actions->addStretch(1);
    layout->addLayout(actions);

    const QString oscdimg = m_setup->oscdimgPath();
    m_isoHint = uiLabel(oscdimg.isEmpty()
                            ? tr("ISO oluşturmak için Windows ADK (oscdimg) gerekir.")
                            : tr("ISO için oscdimg hazır: %1").arg(QDir::toNativeSeparators(oscdimg)),
                        "meta");
    m_isoHint->setWordWrap(true);
    layout->addWidget(m_isoHint);

    m_installAdk = uiButton(tr("ADK’yı kur (oscdimg)"));
    m_installAdk->setIcon(themedIcon(u"download"_s));
    m_installAdk->setToolTip(tr("Windows ADK’nın Deployment Tools bileşenini indirip sessizce kurar."));
    connect(m_installAdk, &QPushButton::clicked, this, &IsoPage::installAdk);
    layout->addWidget(m_installAdk, 0, Qt::AlignLeft);
    refreshIsoState();

    connect(m_startSetup, &QPushButton::clicked, this, [this] { beginSetup(false); });
    connect(m_installSetup, &QPushButton::clicked, this, &IsoPage::startInstall);
    connect(m_isoSetup, &QPushButton::clicked, this, [this] {
        if (m_setup->oscdimgPath().isEmpty()) {
            QMessageBox::warning(this, tr("ISO oluşturulamadı"),
                                 tr("oscdimg kurulu değil. Önce ADK’yı kur düğmesini kullan."));
            return;
        }
        const QString path = QFileDialog::getSaveFileName(this, tr("ISO dosyasını kaydet"),
                                                          u"OFIS_ISO.iso"_s,
                                                          tr("ISO dosyası (*.iso)"));
        if (path.isEmpty())
            return;
        m_pendingIsoPath = path;
        beginSetup(false);
    });
    connect(m_cancelSetup, &QPushButton::clicked, this, [this] { m_setup->cancel(); });
    connect(m_makeIso, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("ISO dosyasını kaydet"),
                                                          u"OFIS_ISO.iso"_s,
                                                          tr("ISO dosyası (*.iso)"));
        if (path.isEmpty())
            return;
        if (!m_setup->createIso(path)) {
            QMessageBox::warning(this, tr("ISO oluşturulamadı"),
                                 tr("Önce kurulum dosyalarını indir ve oscdimg’nin kurulu olduğundan emin ol."));
        }
    });
    connect(m_setup, &OfficeSetup::log, this, [this](const QString &text) { m_log->appendPlainText(text); });
    connect(m_setup, &OfficeSetup::progress, this, [this](int percent) {
        if (percent < 0) {
            m_progress->setRange(0, 0);
        } else {
            m_progress->setRange(0, 100);
            m_progress->setValue(percent);
        }
    });
    connect(m_setup, &OfficeSetup::finished, this, [this](bool success, const QString &message) {
        m_startSetup->setEnabled(true);
        m_installSetup->setEnabled(true);
        m_isoSetup->setEnabled(true);
        m_cancelSetup->setEnabled(false);
        m_payloadReady = success;
        refreshIsoState();
        emit statusMessage(message);
        // "İndir ve ISO oluştur": finish the job the button promised.
        const QString pending = m_pendingIsoPath;
        m_pendingIsoPath.clear();
        if (success && !pending.isEmpty())
            m_setup->createIso(pending);
    });
    connect(m_setup, &OfficeSetup::isoFinished, this, [this](bool success, const QString &message) {
        emit statusMessage(message);
        if (success)
            QMessageBox::information(this, tr("ISO hazır"), message);
    });
    return card;
}

void IsoPage::refreshIsoState()
{
    const QString oscdimg = m_setup->oscdimgPath();
    m_isoHint->setText(oscdimg.isEmpty()
                           ? tr("ISO oluşturmak için Windows ADK (oscdimg) gerekir.")
                           : tr("ISO için oscdimg hazır: %1").arg(QDir::toNativeSeparators(oscdimg)));
    m_installAdk->setVisible(oscdimg.isEmpty());
    m_installAdk->setEnabled(oscdimg.isEmpty() && !m_adkInstalling);
    m_makeIso->setEnabled(m_payloadReady && !oscdimg.isEmpty());
}

void IsoPage::installAdk()
{
    if (m_adkInstalling)
        return;
    // oscdimg cannot ship inside the app (Microsoft's ADK licence), so the
    // Deployment Tools component is installed on demand, silently.
    if (QMessageBox::question(this, tr("ADK kurulumu"),
                              tr("Windows ADK’nın Deployment Tools bileşeni (ISO için oscdimg) indirilip "
                                 "sessizce kurulacak. Yönetici izni istenebilir. Devam edilsin mi?"))
        != QMessageBox::Yes)
        return;

    m_adkInstalling = true;
    refreshIsoState();
    m_log->appendPlainText(tr("Windows ADK indiriliyor ve kuruluyor… (yönetici izni istenirse onaylayın)"));

    const QString script =
        u"$ErrorActionPreference = 'Stop'; "
        "$target = Join-Path $env:TEMP 'adksetup.exe'; "
        "Invoke-WebRequest 'https://go.microsoft.com/fwlink/?linkid=2289980' -OutFile $target -UseBasicParsing; "
        "$p = Start-Process -FilePath $target -ArgumentList '/quiet','/features','OptionId.DeploymentTools','/ceip','off','/norestart' "
        "-Verb RunAs -Wait -PassThru; exit $p.ExitCode"_s;
    const QByteArray encoded = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();

    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::readyRead, this, [this, process] {
        const QString text = QString::fromLocal8Bit(process->readAll()).trimmed();
        if (!text.isEmpty())
            m_log->appendPlainText(text);
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus) {
        process->deleteLater();
        m_adkInstalling = false;
        if (code == 0)
            m_log->appendPlainText(tr("ADK kurulumu tamamlandı."));
        else
            m_log->appendPlainText(tr("Windows ADK kurulamadı (kod %1). Yönetici iznini onayladınız mı?").arg(code));
        refreshIsoState();
        if (code == 0 && !m_setup->oscdimgPath().isEmpty())
            emit statusMessage(tr("oscdimg hazır"));
    });
    process->start(u"powershell.exe"_s,
                   { u"-NoProfile"_s, u"-WindowStyle"_s, u"Hidden"_s, u"-EncodedCommand"_s,
                     QString::fromLatin1(encoded) });
}

void IsoPage::refreshChannels()
{
    const QString previous = m_channel->currentData().toString();
    m_channel->blockSignals(true);
    m_channel->clear();
    for (const OfficeChannel &channel : officeChannels(m_product->currentData().toString()))
        m_channel->addItem(channel.name, channel.id);
    const int index = m_channel->findData(previous);
    m_channel->setCurrentIndex(index >= 0 ? index : 0);
    m_channel->blockSignals(false);
}

QString IsoPage::buildXml() const
{
    QString xml;
    QXmlStreamWriter writer(&xml);
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
    writer.writeStartElement(u"Configuration"_s);

    writer.writeStartElement(u"Add"_s);
    writer.writeAttribute(u"OfficeClientEdition"_s, m_64->isChecked() ? u"64"_s : u"32"_s);
    const QString channel = m_channel->currentData().toString();
    if (!channel.isEmpty())
        writer.writeAttribute(u"Channel"_s, channel);
    writer.writeStartElement(u"Product"_s);
    writer.writeAttribute(u"ID"_s, m_product->currentData().toString());
    writer.writeStartElement(u"Language"_s);
    writer.writeAttribute(u"ID"_s, m_language->currentData().toString());
    writer.writeEndElement();   // Language
    writer.writeEndElement();   // Product
    writer.writeEndElement();   // Add

    writer.writeStartElement(u"Display"_s);
    writer.writeAttribute(u"Level"_s, u"None"_s);
    writer.writeAttribute(u"AcceptEULA"_s, u"TRUE"_s);
    writer.writeEndElement();   // Display

    writer.writeEndElement();   // Configuration
    writer.writeEndDocument();
    return xml;
}

int IsoPage::estimatedSizeMB() const
{
    const QString id = m_product->currentData().toString();
    int size = 3100;
    if (id.startsWith(u"O365"_s))
        size = 4300;
    else if (id.contains(u"2024"_s))
        size = 3900;
    else if (id.contains(u"2021"_s))
        size = 3500;
    else if (id == u"ProPlusRetail"_s)
        size = 2900;
    if (id.contains(u"Visio"_s))
        size = 800;
    if (id.contains(u"Project"_s))
        size = 900;
    return size + 150;   // the language pack
}

void IsoPage::updateSummary()
{
    if (!m_xml)
        return;
    m_xml->setPlainText(buildXml());
    m_summary->setText(tr("%1, %2-bit, %3, %4, tahmini %5")
                           .arg(m_product->currentText())
                           .arg(m_64->isChecked() ? u"64"_s : u"32"_s)
                           .arg(m_channel->currentText())
                           .arg(m_language->currentText())
                           .arg(formatSize(estimatedSizeMB())));
}

void IsoPage::enqueueIso()
{
    // The Office payload itself comes from setup.exe /download; what can be
    // fetched directly is Microsoft's deployment tool.
    emit downloadRequested(tr("Office Deployment Tool (setup.exe)"), 4);
    emit statusMessage(tr("Office Deployment Tool indirme kuyruğuna eklendi"));
}

void IsoPage::prepareFolder()
{
    const QString directory = QFileDialog::getExistingDirectory(this, tr("ISO hazırlık klasörünü seç"));
    if (directory.isEmpty())
        return;
    QString error;
    if (!OfficeUtils::writeIsoPreparation(directory, m_xml->toPlainText(), &error)) {
        QMessageBox::warning(this, tr("Klasör yazılamadı"), error);
        return;
    }
    emit statusMessage(tr("ISO hazırlık klasörü oluşturuldu: %1").arg(QDir::toNativeSeparators(directory)));
}

void IsoPage::openOdtPage()
{
    QDesktopServices::openUrl(QUrl(u"https://www.microsoft.com/en-us/download/details.aspx?id=49117"_s));
}
