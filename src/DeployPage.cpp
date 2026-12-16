#include "DeployPage.h"

#include "Icons.h"
#include "OfficeProducts.h"
#include "OfficeUtils.h"
#include "Theme.h"
#include "Ui.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QVBoxLayout>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QIcon officeProductIcon(const QString &productId)
{
    static const QHash<QString, QString> icons {
        { u"O365ProPlusRetail"_s, u"m365"_s },
        { u"O365BusinessRetail"_s, u"m365"_s },
        { u"ProPlus2024Volume"_s, u"office2024"_s },
        { u"Standard2024Volume"_s, u"office2024std"_s },
        { u"ProPlus2021Volume"_s, u"office2021"_s },
        { u"Standard2021Volume"_s, u"office2021std"_s },
        { u"ProPlus2019Volume"_s, u"office2019"_s },
        { u"Standard2019Volume"_s, u"office2019std"_s },
        { u"ProPlusRetail"_s, u"office2016"_s },
        { u"VisioPro2024Volume"_s, u"visio2024"_s },
        { u"VisioPro2021Volume"_s, u"visio2024"_s },
        { u"ProjectPro2024Volume"_s, u"project2024"_s },
        { u"ProjectPro2021Volume"_s, u"project2024"_s },
    };
    return QIcon(u":/appicons/"_s + icons.value(productId, u"office-current"_s) + u".png"_s);
}

// Brand-coloured letter tiles for the Office applications, which have no
// individual logo files in the resources.
QIcon officeAppIcon(const QString &letter, const QColor &color)
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(1, 1, 30, 30), 8, 8);
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(19);
    painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, letter);
    painter.end();
    pixmap.setDevicePixelRatio(2);
    return QIcon(pixmap);
}

} // namespace

DeployPage::DeployPage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("Dağıtım oluştur"), "title");
    auto *subtitle = uiLabel(tr("Office kurulum yapılandırmasını hazırla, XML olarak dışa aktar veya indirme kuyruğuna ekle."), "muted");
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
    layout->addWidget(buildProductCard());
    layout->addWidget(buildInstallCard());
    layout->addWidget(buildConfigCard());
    layout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    refreshChannels();
    refreshProfiles();
    updatePreview();
}

QWidget *DeployPage::buildProductCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiHeading(tr("Ürün ve uygulamalar"), themedIcon(u"microsoft"_s)));
    layout->addWidget(uiLabel(tr("Hangi Office sürümü ve uygulamaları kurulacak?"), "muted"));

    auto *formHolder = new QWidget;
    auto *form = new QFormLayout(formHolder);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(Metrics::SpaceLg);
    form->setVerticalSpacing(Metrics::SpaceMd);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    m_product = new QComboBox;
    for (const OfficeProduct &product : officeProducts())
        m_product->addItem(officeProductIcon(product.id), product.name, product.id);
    m_product->setMinimumWidth(240);
    form->addRow(tr("Ürün:"), m_product);
    connect(m_product, &QComboBox::currentIndexChanged, this, [this] {
        refreshChannels();
        updatePreview();
    });

    auto *appsWidget = new QWidget;
    auto *apps = new QGridLayout(appsWidget);
    apps->setContentsMargins(0, 0, 0, 0);
    apps->setHorizontalSpacing(Metrics::SpaceLg);
    apps->setVerticalSpacing(Metrics::SpaceSm);

    struct AppOption { const char *name; const char *id; const char *letter; const char *color; bool on; };
    const AppOption appOptions[] = {
        { "Word", "Word", "W", "#2B579A", true },
        { "Excel", "Excel", "X", "#217346", true },
        { "PowerPoint", "PowerPoint", "P", "#D24726", true },
        { "Outlook", "Outlook", "O", "#0F6CBD", true },
        { "OneNote", "OneNote", "N", "#7719AA", true },
        { "Access", "Access", "A", "#A4373A", false },
        { "Publisher", "Publisher", "P", "#077568", false },
        { "Teams", "Teams", "T", "#6264A7", false },
    };
    int row = 0;
    int column = 0;
    for (const AppOption &option : appOptions) {
        auto *box = new QCheckBox(tr(option.name));
        box->setIcon(officeAppIcon(QString::fromLatin1(option.letter), QColor(QString::fromLatin1(option.color))));
        box->setIconSize({ 16, 16 });
        box->setChecked(option.on);
        m_apps.append({ QString::fromLatin1(option.id), box });
        apps->addWidget(box, row, column);
        if (++column == 2) {
            column = 0;
            ++row;
        }
        connect(box, &QCheckBox::toggled, this, &DeployPage::updatePreview);
    }
    form->addRow(tr("Uygulamalar:"), appsWidget);

    layout->addWidget(formHolder);
    layout->addStretch(1);
    return card;
}

QWidget *DeployPage::buildInstallCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);
    layout->addWidget(uiHeading(tr("Kurulum ayarları"), themedIcon(u"sliders"_s)));
    layout->addWidget(uiLabel(tr("Mimari, dil ve kurulum davranışı."), "muted"));

    auto *formHolder = new QWidget;
    auto *form = new QFormLayout(formHolder);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(Metrics::SpaceLg);
    form->setVerticalSpacing(Metrics::SpaceMd);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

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
    connect(m_64, &QRadioButton::toggled, this, &DeployPage::updatePreview);

    m_channel = new QComboBox;
    form->addRow(tr("Güncelleme kanalı:"), m_channel);
    connect(m_channel, &QComboBox::currentIndexChanged, this, &DeployPage::updatePreview);

    m_language = new QComboBox;
    for (const OfficeLanguage &language : officeLanguages())
        m_language->addItem(language.name, language.id);
    form->addRow(tr("Dil:"), m_language);
    connect(m_language, &QComboBox::currentIndexChanged, this, &DeployPage::updatePreview);

    auto *options = new QWidget;
    auto *optionsLayout = new QVBoxLayout(options);
    optionsLayout->setContentsMargins(0, 0, 0, 0);
    optionsLayout->setSpacing(Metrics::SpaceSm);
    m_removePrevious = new QCheckBox(tr("Önceki Office sürümlerini kaldır"));
    m_removePrevious->setChecked(true);
    m_sharedComputer = new QCheckBox(tr("Paylaşımlı bilgisayar etkinleştirmesi"));
    m_disableUpdates = new QCheckBox(tr("Otomatik güncellemeleri kapat"));
    optionsLayout->addWidget(m_removePrevious);
    optionsLayout->addWidget(m_sharedComputer);
    optionsLayout->addWidget(m_disableUpdates);
    form->addRow(tr("Seçenekler:"), options);
    for (QCheckBox *box : { m_removePrevious, m_sharedComputer, m_disableUpdates })
        connect(box, &QCheckBox::toggled, this, &DeployPage::updatePreview);

    layout->addWidget(formHolder);
    layout->addStretch(1);
    return card;
}

QWidget *DeployPage::buildConfigCard()
{
    auto *card = uiCard();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg, Metrics::SpaceLg);
    layout->setSpacing(Metrics::SpaceMd);

    auto *titleRow = new QHBoxLayout;
    titleRow->setSpacing(Metrics::SpaceMd);
    titleRow->addWidget(uiHeading(tr("Yapılandırma"), themedIcon(u"file"_s)));
    titleRow->addStretch(1);
    m_summary = uiLabel({}, "muted");
    m_summary->setWordWrap(true);
    titleRow->addWidget(m_summary);
    layout->addLayout(titleRow);

    auto *profileRow = new QHBoxLayout;
    profileRow->setSpacing(Metrics::SpaceSm);
    profileRow->addWidget(uiLabel(tr("Profil:"), "muted"));
    m_profiles = new QComboBox;
    m_profiles->setMinimumWidth(180);
    m_profiles->setAccessibleName(tr("Dağıtım profili"));
    profileRow->addWidget(m_profiles);
    auto *saveProfile = uiButton(tr("Kaydet…"));
    auto *deleteProfile = uiButton(tr("Sil"));
    profileRow->addWidget(saveProfile);
    profileRow->addWidget(deleteProfile);
    profileRow->addStretch(1);
    layout->addLayout(profileRow);

    connect(m_profiles, &QComboBox::activated, this, [this](int index) {
        const QString name = m_profiles->itemData(index).toString();
        if (name.isEmpty())
            return;
        QString error;
        if (!applyXml(QSettings().value(u"deploy/profiles/"_s + name).toString(), &error))
            emit statusMessage(tr("Profil yüklenemedi: %1").arg(error));
        else
            emit statusMessage(tr("Profil yüklendi: %1").arg(name));
    });
    connect(saveProfile, &QPushButton::clicked, this, [this] {
        bool ok = false;
        QString name = QInputDialog::getText(this, tr("Profili kaydet"), tr("Profil adı:"),
                                            QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty())
            return;
        name.replace(QString(u"/"_s), QString(u"-"_s));
        QSettings().setValue(u"deploy/profiles/"_s + name, m_xml->toPlainText());
        refreshProfiles(name);
        emit statusMessage(tr("Profil kaydedildi: %1").arg(name));
    });
    connect(deleteProfile, &QPushButton::clicked, this, [this] {
        const QString name = m_profiles->currentData().toString();
        if (name.isEmpty())
            return;
        QSettings().remove(u"deploy/profiles/"_s + name);
        refreshProfiles();
        emit statusMessage(tr("Profil silindi: %1").arg(name));
    });

    m_xml = new QPlainTextEdit;
    m_xml->setReadOnly(true);
    m_xml->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_xml->setMinimumHeight(220);
    m_xml->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_xml->setAccessibleName(tr("Oluşturulan yapılandırma XML’i"));
    layout->addWidget(m_xml);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(Metrics::SpaceSm);
    auto *copy = uiButton(tr("XML’i kopyala"));
    auto *save = uiButton(tr("XML olarak kaydet…"));
    auto *load = uiButton(tr("XML’den yükle…"));
    auto *iso = uiButton(tr("ISO hazırlık klasörü…"));
    m_install = uiButton(tr("ODT’yi indir"), "primary");
    m_install->setIcon(themedIcon(u"download"_s));
    m_install->setIconSize({ 14, 14 });
    actions->addWidget(copy);
    actions->addWidget(save);
    actions->addWidget(load);
    actions->addWidget(iso);
    actions->addStretch(1);
    actions->addWidget(m_install);
    layout->addLayout(actions);

    connect(copy, &QPushButton::clicked, this, &DeployPage::copyXml);
    connect(save, &QPushButton::clicked, this, &DeployPage::saveXml);
    connect(load, &QPushButton::clicked, this, &DeployPage::loadXmlFile);
    connect(iso, &QPushButton::clicked, this, &DeployPage::prepareIsoFolder);
    connect(m_install, &QPushButton::clicked, this, &DeployPage::enqueueInstall);
    return card;
}

void DeployPage::refreshChannels()
{
    const QString productId = m_product->currentData().toString();
    const QString previous = m_channel->currentData().toString();
    m_channel->blockSignals(true);
    m_channel->clear();
    for (const OfficeChannel &channel : officeChannels(productId))
        m_channel->addItem(channel.name, channel.id);
    const int index = m_channel->findData(previous);
    m_channel->setCurrentIndex(index >= 0 ? index : 0);
    m_channel->blockSignals(false);
}

QString DeployPage::buildXml() const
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
    writer.writeEndElement();
    for (const auto &[id, box] : m_apps) {
        if (box->isChecked())
            continue;
        writer.writeStartElement(u"ExcludeApp"_s);
        writer.writeAttribute(u"ID"_s, id);
        writer.writeEndElement();
    }
    writer.writeEndElement();   // Product
    writer.writeEndElement();   // Add

    if (m_disableUpdates->isChecked()) {
        writer.writeStartElement(u"Updates"_s);
        writer.writeAttribute(u"Enabled"_s, u"FALSE"_s);
        writer.writeEndElement();
    }

    writer.writeStartElement(u"Display"_s);
    // Silent install: ODT shows no UI of its own (UAC may still prompt).
    writer.writeAttribute(u"Level"_s, u"None"_s);
    writer.writeAttribute(u"AcceptEULA"_s, u"TRUE"_s);
    writer.writeEndElement();

    if (m_sharedComputer->isChecked()) {
        writer.writeStartElement(u"Property"_s);
        writer.writeAttribute(u"Name"_s, u"SharedComputerLicensing"_s);
        writer.writeAttribute(u"Value"_s, u"1"_s);
        writer.writeEndElement();
    }
    if (m_removePrevious->isChecked())
        writer.writeEmptyElement(u"RemoveMSI"_s);

    writer.writeEndElement();   // Configuration
    writer.writeEndDocument();
    return xml;
}

void DeployPage::updatePreview()
{
    if (!m_xml)
        return;
    m_xml->setPlainText(buildXml());
    const int appCount = int(std::count_if(m_apps.cbegin(), m_apps.cend(),
                                           [](const auto &pair) { return pair.second->isChecked(); }));
    m_summary->setText(tr("%1, %2-bit, %3, %4")
                           .arg(m_product->currentText())
                           .arg(m_64->isChecked() ? u"64"_s : u"32"_s)
                           .arg(m_channel->currentText())
                           .arg(m_language->currentText()));
    m_install->setEnabled(appCount > 0);
}

void DeployPage::copyXml()
{
    QApplication::clipboard()->setText(m_xml->toPlainText());
    emit statusMessage(tr("XML panoya kopyalandı"));
}

void DeployPage::saveXml()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Yapılandırmayı kaydet"),
                                                     u"configuration.xml"_s,
                                                     tr("XML dosyası (*.xml)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Kaydedilemedi"),
                             tr("%1 dosyası yazılamadı.").arg(QDir::toNativeSeparators(path)));
        return;
    }
    file.write(m_xml->toPlainText().toUtf8());
    emit statusMessage(tr("Yapılandırma kaydedildi: %1").arg(QDir::toNativeSeparators(path)));
}

void DeployPage::loadXmlFile()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Yapılandırma dosyasını aç"), QString(),
                                                     tr("XML dosyası (*.xml)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Dosya açılamadı"), QDir::toNativeSeparators(path));
        return;
    }
    QString error;
    if (!applyXml(QString::fromUtf8(file.readAll()), &error)) {
        QMessageBox::warning(this, tr("Yapılandırma okunamadı"), error);
        return;
    }
    emit statusMessage(tr("Yapılandırma yüklendi: %1").arg(QDir::toNativeSeparators(path)));
}

bool DeployPage::applyXml(const QString &xml, QString *errorMessage)
{
    QXmlStreamReader reader(xml);
    QString channel;
    bool productSeen = false;

    // The XML describes deviations from a full install: start from the defaults.
    for (auto &pair : m_apps)
        pair.second->setChecked(true);
    m_removePrevious->setChecked(false);
    m_sharedComputer->setChecked(false);
    m_disableUpdates->setChecked(false);

    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement())
            continue;
        const QXmlStreamAttributes attributes = reader.attributes();
        if (reader.name() == u"Add"_s) {
            if (attributes.value(u"OfficeClientEdition"_s) == u"32"_s)
                m_32->setChecked(true);
            else
                m_64->setChecked(true);
            channel = attributes.value(u"Channel"_s).toString();
        } else if (reader.name() == u"Product"_s) {
            productSeen = true;
            const int index = m_product->findData(attributes.value(u"ID"_s).toString());
            if (index >= 0)
                m_product->setCurrentIndex(index);
        } else if (reader.name() == u"Language"_s) {
            const int index = m_language->findData(attributes.value(u"ID"_s).toString());
            if (index >= 0)
                m_language->setCurrentIndex(index);
        } else if (reader.name() == u"ExcludeApp"_s) {
            const QString id = attributes.value(u"ID"_s).toString();
            for (auto &pair : m_apps) {
                if (pair.first == id)
                    pair.second->setChecked(false);
            }
        } else if (reader.name() == u"RemoveMSI"_s) {
            m_removePrevious->setChecked(true);
        } else if (reader.name() == u"Updates"_s) {
            m_disableUpdates->setChecked(attributes.value(u"Enabled"_s) == u"FALSE"_s);
        } else if (reader.name() == u"Property"_s
                   && attributes.value(u"Name"_s) == u"SharedComputerLicensing"_s) {
            m_sharedComputer->setChecked(attributes.value(u"Value"_s) == u"1"_s);
        }
    }
    if (reader.hasError()) {
        if (errorMessage)
            *errorMessage = reader.errorString();
        return false;
    }
    if (!productSeen) {
        if (errorMessage)
            *errorMessage = tr("XML içinde Office ürünü bulunamadı.");
        return false;
    }
    if (const int index = m_channel->findData(channel); index >= 0)
        m_channel->setCurrentIndex(index);
    updatePreview();
    return true;
}

void DeployPage::prepareIsoFolder()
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

void DeployPage::enqueueInstall()
{
    // The Office payload itself comes from setup.exe /download; what can be
    // fetched directly is Microsoft's deployment tool.
    emit downloadRequested(tr("Office Deployment Tool (setup.exe)"), 4);
    emit statusMessage(tr("Office Deployment Tool indirme listesine eklendi"));
}

void DeployPage::refreshProfiles(const QString &select)
{
    const QSignalBlocker blocker(m_profiles);
    m_profiles->clear();
    m_profiles->addItem(tr("Profil seç…"), QString());
    QSettings settings;
    settings.beginGroup(u"deploy/profiles"_s);
    const QStringList names = settings.childKeys();
    for (const QString &name : names)
        m_profiles->addItem(name, name);
    settings.endGroup();
    const int index = m_profiles->findData(select);
    m_profiles->setCurrentIndex(index >= 0 ? index : 0);
}
