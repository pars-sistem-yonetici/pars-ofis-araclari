#include "DetailPane.h"

#include "Icons.h"
#include "OfficeProducts.h"
#include "ProgramModel.h"
#include "Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStyle>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

void repolish(QWidget *widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

QString toneForCategory(Program::Category category)
{
    switch (category) {
    case Program::Category::Microsoft:
    case Program::Category::Office: return u"accent"_s;
    case Program::Category::Pdf: return u"warning"_s;
    case Program::Category::Utility: return u"success"_s;
    }
    return u"accent"_s;
}

QString toneForLicense(Program::License license)
{
    switch (license) {
    case Program::License::OpenSource: return u"success"_s;
    case Program::License::Volume:
    case Program::License::Free: return u"accent"_s;
    case Program::License::Subscription: return u"warning"_s;
    }
    return u"accent"_s;
}

} // namespace

DetailPane::DetailPane(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"detailPane"_s);
    setMinimumWidth(300);
    setMaximumWidth(380);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *content = new QWidget;
    content->setObjectName(u"detailContent"_s);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    layout->setSpacing(Metrics::SpaceMd);

    auto *head = new QHBoxLayout;
    head->setSpacing(Metrics::SpaceMd);
    m_tile = new QLabel(u"–"_s);
    m_tile->setObjectName(u"detailTile"_s);
    m_tile->setAlignment(Qt::AlignCenter);
    m_tile->setFixedSize(52, 52);
    m_tile->setProperty("tone", u"accent"_s);
    m_tile->setAttribute(Qt::WA_StyledBackground, true);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_name = new QLabel(tr("Program seçilmedi"));
    m_name->setProperty("role", u"heading"_s);
    m_name->setWordWrap(true);
    m_vendor = new QLabel;
    m_vendor->setProperty("role", u"muted"_s);
    titles->addWidget(m_name);
    titles->addWidget(m_vendor);

    head->addWidget(m_tile, 0, Qt::AlignTop);
    head->addLayout(titles, 1);
    layout->addLayout(head);

    auto *pills = new QHBoxLayout;
    pills->setSpacing(6);
    m_license = new QLabel;
    m_license->setProperty("pill", true);
    m_category = new QLabel;
    m_category->setProperty("pill", true);
    pills->addWidget(m_license);
    pills->addWidget(m_category);
    pills->addStretch(1);
    layout->addLayout(pills);

    m_desc = new QLabel;
    m_desc->setWordWrap(true);
    m_desc->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_desc);

    auto *facts = new QGridLayout;
    facts->setHorizontalSpacing(Metrics::SpaceLg);
    facts->setVerticalSpacing(Metrics::SpaceSm);
    facts->setColumnStretch(0, 1);
    facts->setColumnStretch(1, 1);
    const auto addFact = [facts](int index, const QString &caption, QLabel *&value) {
        const int row = (index / 2) * 2;
        const int column = index % 2;
        auto *captionLabel = new QLabel(caption);
        captionLabel->setProperty("role", u"meta"_s);
        value = new QLabel(u"–"_s);
        facts->addWidget(captionLabel, row, column);
        facts->addWidget(value, row + 1, column);
    };
    addFact(0, tr("Sürüm"), m_version);
    addFact(1, tr("Boyut"), m_size);
    addFact(2, tr("Platformlar"), m_platforms);
    addFact(3, tr("Son güncelleme"), m_updated);
    addFact(4, tr("Durum"), m_installed);
    layout->addLayout(facts);

    // Microsoft Office builds are deployed rather than downloaded directly,
    // so the catalog asks for the language and architecture here and hands
    // the choice over to the ISO page.
    m_officeOptions = new QWidget;
    auto *officeForm = new QFormLayout(m_officeOptions);
    officeForm->setContentsMargins(0, 0, 0, 0);
    officeForm->setHorizontalSpacing(Metrics::SpaceMd);
    officeForm->setVerticalSpacing(Metrics::SpaceSm);
    m_language = new QComboBox;
    for (const OfficeLanguage &language : officeLanguages())
        m_language->addItem(language.name, language.id);
    m_language->setAccessibleName(tr("Kurulum dili"));
    m_architecture = new QComboBox;
    m_architecture->addItem(tr("64-bit"), true);
    m_architecture->addItem(tr("32-bit"), false);
    m_architecture->setAccessibleName(tr("Kurulum mimarisi"));
    officeForm->addRow(tr("Dil:"), m_language);
    officeForm->addRow(tr("Mimari:"), m_architecture);
    layout->addWidget(m_officeOptions);
    m_officeOptions->hide();

    auto *reqCaption = new QLabel(tr("Sistem gereksinimleri"));
    reqCaption->setProperty("role", u"section"_s);
    m_req = new QLabel;
    m_req->setWordWrap(true);
    m_req->setProperty("role", u"muted"_s);
    layout->addWidget(reqCaption);
    layout->addWidget(m_req);

    layout->addStretch(1);

    auto *note = new QLabel(tr("İndirmeler seçili indirme klasörüne kaydedilir; doğrudan bağlantısı olmayan programlar winget ile sessizce kurulur, winget yoksa resmi indirme sayfası açılır."));
    note->setProperty("role", u"meta"_s);
    note->setWordWrap(true);
    layout->addWidget(note);

    m_download = new QPushButton(tr("İndir"));
    m_download->setProperty("variant", u"primary"_s);
    m_download->setIcon(themedIcon(u"download"_s));
    m_download->setIconSize({ 14, 14 });
    m_download->setEnabled(false);
    m_silent = new QCheckBox(tr("Sessiz kur"));
    m_silent->setToolTip(tr("Kurulumu penceresiz çalıştırır (destekleyen kurulumlar için)."));
    m_silent->setAccessibleName(tr("Sessiz kurulum"));
    m_silent->setChecked(QSettings().value(u"install/silent"_s, false).toBool());
    connect(m_silent, &QCheckBox::toggled, this,
            [](bool checked) { QSettings().setValue(u"install/silent"_s, checked); });
    m_officeOptionsButton = new QPushButton(tr("İndirme seçenekleri"));
    m_officeOptionsButton->setIcon(themedIcon(u"sliders"_s));
    m_officeOptionsButton->setIconSize({ 14, 14 });
    m_officeOptionsButton->setEnabled(false);
    m_officeOptionsButton->hide();
    m_winget = new QPushButton(tr("winget ile kur"));
    m_winget->setIcon(themedIcon(u"download"_s));
    m_winget->setIconSize({ 14, 14 });
    m_winget->setEnabled(false);
    m_winget->hide();
    m_uninstall = new QPushButton(tr("Kaldır"));
    m_uninstall->setProperty("variant", u"danger"_s);
    m_uninstall->setIcon(themedIcon(u"trash"_s));
    m_uninstall->setIconSize({ 14, 14 });
    m_uninstall->setEnabled(false);
    m_uninstall->hide();
    m_site = new QPushButton(tr("Resmi site"));
    m_site->setProperty("variant", u"link"_s);
    m_site->setIcon(themedIcon(u"external"_s));
    m_site->setIconSize({ 13, 13 });
    m_site->setEnabled(false);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(Metrics::SpaceSm);
    buttons->addWidget(m_download);
    buttons->addWidget(m_silent);
    buttons->addWidget(m_site);
    buttons->addStretch(1);
    auto *buttonColumn = new QVBoxLayout;
    buttonColumn->setSpacing(Metrics::SpaceSm);
    buttonColumn->addLayout(buttons);
    buttonColumn->addWidget(m_officeOptionsButton, 0, Qt::AlignLeft);
    buttonColumn->addWidget(m_winget, 0, Qt::AlignLeft);
    buttonColumn->addWidget(m_uninstall, 0, Qt::AlignLeft);
    layout->addLayout(buttonColumn);

    scroll->setWidget(content);
    outer->addWidget(scroll);

    connect(m_download, &QPushButton::clicked, this, [this] {
        if (!m_officeProductId.isEmpty()) {
            emit officeInstallRequested(m_officeProductId,
                                        m_language->currentData().toString(),
                                        m_architecture->currentData().toBool());
            return;
        }
        // "Güncelle" is one click: download and install, not just download.
        if (!m_id.isEmpty())
            emit downloadRequested(m_id, m_silent->isChecked() || m_updateAvailable);
    });
    connect(m_officeOptionsButton, &QPushButton::clicked, this, [this] {
        if (!m_officeProductId.isEmpty())
            emit officeSetupRequested(m_officeProductId,
                                      m_language->currentData().toString(),
                                      m_architecture->currentData().toBool());
    });
    connect(m_winget, &QPushButton::clicked, this, [this] {
        if (!m_wingetId.isEmpty())
            emit wingetRequested(m_wingetId);
    });
    connect(m_uninstall, &QPushButton::clicked, this, [this] {
        if (!m_id.isEmpty())
            emit uninstallRequested(m_id);
    });
    connect(m_site, &QPushButton::clicked, this, [this] {
        if (!m_url.isEmpty())
            emit siteRequested(m_url);
    });

    clear();
}

void DetailPane::setProgram(const Program &program)
{
    m_id = program.id;
    m_updateAvailable = false;   // refreshed by setUpdateAvailable() for the selection
    m_uninstallAvailable = false;
    m_uninstall->hide();
    m_url = program.site;
    m_officeProductId = officeProductIdForCatalog(program.id);
    const bool microsoft = !m_officeProductId.isEmpty();
    m_officeOptions->setVisible(microsoft);
    m_officeOptionsButton->setVisible(microsoft);
    m_officeOptionsButton->setEnabled(microsoft);
    m_wingetId = wingetIdFor(program.id);
    m_winget->setVisible(m_wingetAvailable && !m_wingetId.isEmpty());
    m_winget->setEnabled(m_wingetAvailable && !m_wingetId.isEmpty());
    m_downloadUrl = downloadUrlFor(program.id);
    updateDownloadLabel();
    // Office installs go through the ODT flow, which has its own settings.
    m_silent->setVisible(m_officeProductId.isEmpty());
    m_silent->setEnabled(true);

    const QIcon appIcon(u":/appicons/"_s + program.id + u".png"_s);
    const QPixmap appPixmap = appIcon.pixmap(QSize(40, 40), devicePixelRatioF());
    if (!appPixmap.isNull()) {
        m_tile->setPixmap(appPixmap);
        m_tile->setText(QString());
        m_tile->setProperty("tone", QVariant());
    } else {
        m_tile->setPixmap(QPixmap());
        m_tile->setText(program.monogram);
        m_tile->setProperty("tone", toneForCategory(program.category));
    }
    repolish(m_tile);

    m_name->setText(program.name);
    m_vendor->setText(program.vendor);
    setPill(m_license, licenseLabel(program.license), toneForLicense(program.license));
    setPill(m_category, categoryLabel(program.category), QString());
    m_license->show();
    m_category->show();
    m_desc->setText(program.longDescription);
    m_version->setText(program.version);
    m_size->setText(formatSize(program.sizeMB));
    m_platforms->setText(program.platforms.join(u", "_s));
    m_updated->setText(QLocale().toString(program.updated, QLocale::ShortFormat));
    m_installed->setText(tr("Yüklü değil"));
    m_req->setText(program.requirements);

    m_download->setEnabled(true);
    m_site->setEnabled(!program.site.isEmpty());
}

void DetailPane::setDownloadUrl(const QString &url)
{
    m_downloadUrl = url;
    updateDownloadLabel();
}

void DetailPane::updateDownloadLabel()
{
    if (!m_officeProductId.isEmpty()) {
        m_download->setText(tr("Kur"));
        m_download->setToolTip({});
        return;
    }
    if (m_updateAvailable && (!m_downloadUrl.isEmpty() || !m_wingetId.isEmpty())) {
        m_download->setText(tr("Güncelle"));
        m_download->setToolTip(tr("Yeni sürümü indirir ve kurar"));
        return;
    }
    if (!m_downloadUrl.isEmpty()) {
        m_download->setText(tr("İndir"));
        m_download->setToolTip({});
        return;
    }
    if (!m_wingetId.isEmpty()) {
        m_download->setText(tr("Kur"));
        m_download->setToolTip(tr("winget ile sessiz kur"));
        return;
    }
    m_download->setText(tr("Resmi site"));
    m_download->setToolTip(tr("Resmi indirme sayfasını açar"));
}

void DetailPane::setInstalledStatus(const QString &status)
{
    m_installed->setText(status.isEmpty() ? tr("Yüklü değil") : status);
}

void DetailPane::setUpdateAvailable(bool available)
{
    m_updateAvailable = available;
    updateDownloadLabel();
}

void DetailPane::setUninstallAvailable(bool available)
{
    m_uninstallAvailable = available;
    // Office products are managed through the ODT flows, not a registry uninstall.
    const bool show = available && m_officeProductId.isEmpty();
    m_uninstall->setVisible(show);
    m_uninstall->setEnabled(show);
}

void DetailPane::setWingetAvailable(bool available)
{
    m_wingetAvailable = available;
}

void DetailPane::clear()
{
    m_id.clear();
    m_updateAvailable = false;
    m_url.clear();
    m_officeProductId.clear();
    m_officeOptions->hide();
    m_officeOptionsButton->hide();
    m_officeOptionsButton->setEnabled(false);
    m_winget->hide();
    m_winget->setEnabled(false);
    m_download->setText(tr("İndir"));
    m_silent->show();
    m_silent->setEnabled(false);
    m_tile->setPixmap(QPixmap());
    m_tile->setText(u"–"_s);
    m_tile->setProperty("tone", u"accent"_s);
    repolish(m_tile);
    m_name->setText(tr("Program seçilmedi"));
    m_vendor->clear();
    m_license->clear();
    m_category->clear();
    m_license->hide();
    m_category->hide();
    m_desc->clear();
    m_version->setText(u"–"_s);
    m_size->setText(u"–"_s);
    m_platforms->setText(u"–"_s);
    m_updated->setText(u"–"_s);
    m_installed->setText(u"–"_s);
    m_req->clear();
    m_download->setEnabled(false);
    m_site->setEnabled(false);
}

void DetailPane::setPill(QLabel *label, const QString &text, const QString &tone)
{
    label->setText(text);
    label->setProperty("tone", tone.isEmpty() ? QVariant() : QVariant(tone));
    repolish(label);
}
