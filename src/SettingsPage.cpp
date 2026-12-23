#include "SettingsPage.h"

#include "Icons.h"
#include "Theme.h"
#include "Translations.h"
#include "Ui.h"
#include "DownloadManager.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>
#include <QVersionNumber>

#include "InstalledApps.h"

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

} // namespace

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("Ayarlar"), "title");
    auto *subtitle = uiLabel(tr("Görünüm, klasörler ve uygulama hakkında."), "muted");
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

    /* ---- Appearance ---- */
    auto *themeCard = card(tr("Görünüm"), tr("Uygulama sistem temasını izler; buradan sabitleyebilirsin."), u"sun"_s);
    auto *themeLayout = static_cast<QVBoxLayout *>(themeCard->layout());
    m_theme = new QComboBox;
    m_theme->addItem(tr("Sistemi izle"), int(Theme::Mode::System));
    m_theme->addItem(tr("Açık"), int(Theme::Mode::Light));
    m_theme->addItem(tr("Koyu"), int(Theme::Mode::Dark));
    m_theme->setCurrentIndex(m_theme->findData(int(Theme::instance()->mode())));
    m_theme->setMaximumWidth(240);
    m_theme->setAccessibleName(tr("Tema"));
    connect(m_theme, &QComboBox::currentIndexChanged, this, [this](int index) {
        const auto mode = Theme::Mode(m_theme->itemData(index).toInt());
        Theme::instance()->apply(mode);
        QSettings().setValue(u"appearance/mode"_s, int(mode));
    });
    connect(Theme::instance(), &Theme::changed, m_theme, [this] {
        const QSignalBlocker blocker(m_theme);
        m_theme->setCurrentIndex(m_theme->findData(int(Theme::instance()->mode())));
    });
    themeLayout->addWidget(m_theme, 0, Qt::AlignLeft);

    m_palette = new QComboBox;
    m_palette->addItem(tr("Sıcak kâğıt"), int(Theme::Palette::Paper));
    m_palette->addItem(tr("Gece mavisi"), int(Theme::Palette::Midnight));
    m_palette->addItem(tr("Adaçayı"), int(Theme::Palette::Sage));
    m_palette->setCurrentIndex(m_palette->findData(int(Theme::instance()->colorPalette())));
    m_palette->setMaximumWidth(240);
    m_palette->setAccessibleName(tr("Renk paleti"));
    connect(m_palette, &QComboBox::currentIndexChanged, this, [this](int index) {
        const auto palette = Theme::Palette(m_palette->itemData(index).toInt());
        Theme::instance()->apply(Theme::instance()->mode(), palette);
        QSettings().setValue(u"appearance/palette"_s, int(palette));
    });
    connect(Theme::instance(), &Theme::changed, m_palette, [this] {
        const QSignalBlocker blocker(m_palette);
        m_palette->setCurrentIndex(m_palette->findData(int(Theme::instance()->colorPalette())));
    });
    themeLayout->addWidget(m_palette, 0, Qt::AlignLeft);

    auto *language = new QComboBox;
    language->addItem(u"Türkçe"_s, u"tr"_s);
    language->addItem(u"English"_s, u"en"_s);
    language->setCurrentIndex(language->findData(
        QSettings().value(u"appearance/language"_s, u"tr"_s).toString()));
    language->setMaximumWidth(240);
    language->setAccessibleName(tr("Arayüz dili"));
    connect(language, &QComboBox::currentIndexChanged, this, [language](int index) {
        const QString selected = language->itemData(index).toString();
        QSettings settings;
        settings.setValue(u"appearance/language"_s, selected);
        settings.sync();
        applyLanguage(selected);
        // main() rebuilds the window in-process; the application stays alive.
        qApp->exit(UiReloadExitCode);
    });
    themeLayout->addWidget(language, 0, Qt::AlignLeft);
    themeLayout->addWidget(uiLabel(tr("Dil seçilince arayüz yeniden kurulur."), "meta"));
    layout->addWidget(themeCard);

    /* ---- Folders ---- */
    auto *folderCard = card(tr("İndirme klasörü"), QString(), u"folder"_s);
    auto *folderLayout = static_cast<QVBoxLayout *>(folderCard->layout());
    auto *folder = uiLabel(QDir::toNativeSeparators(DownloadManager::downloadDirectory()), "meta");
    folder->setWordWrap(true);
    folder->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *openFolder = uiButton(tr("Klasörü aç"));
    openFolder->setIcon(themedIcon(u"drive"_s));
    connect(openFolder, &QPushButton::clicked, this, [] { DownloadManager::openDownloadDirectory(); });
    auto *chooseFolder = uiButton(tr("Değiştir"));
    chooseFolder->setIcon(themedIcon(u"folder"_s));
    connect(chooseFolder, &QPushButton::clicked, this, [this, folder] {
        const QString directory = QFileDialog::getExistingDirectory(
            this, tr("İndirme klasörünü seç"), DownloadManager::downloadDirectory());
        if (directory.isEmpty())
            return;
        QSettings().setValue(u"downloads/directory"_s, QDir::cleanPath(directory));
        folder->setText(QDir::toNativeSeparators(DownloadManager::downloadDirectory()));
        emit downloadFolderChanged(DownloadManager::downloadDirectory());
        emit statusMessage(tr("İndirme klasörü değiştirildi"));
    });
    auto *defaultFolder = uiButton(tr("Varsayılan"));
    connect(defaultFolder, &QPushButton::clicked, this, [this, folder] {
        QSettings().remove(u"downloads/directory"_s);
        folder->setText(QDir::toNativeSeparators(DownloadManager::downloadDirectory()));
        emit downloadFolderChanged(DownloadManager::downloadDirectory());
        emit statusMessage(tr("İndirme klasörü varsayılana döndü"));
    });
    auto *folderButtons = new QHBoxLayout;
    folderButtons->setSpacing(Metrics::SpaceSm);
    folderButtons->addWidget(openFolder);
    folderButtons->addWidget(chooseFolder);
    folderButtons->addWidget(defaultFolder);
    folderButtons->addStretch(1);
    folderLayout->addWidget(folder);
    folderLayout->addLayout(folderButtons);
    layout->addWidget(folderCard);

    /* ---- Download settings ---- */
    auto *downloadCard = card(tr("İndirme ayarları"),
                              tr("Eşzamanlı indirme sayısı, hız sınırı ve proxy."), u"sliders"_s);
    auto *downloadLayout = static_cast<QVBoxLayout *>(downloadCard->layout());
    auto *concurrent = new QComboBox;
    for (int i = 1; i <= 6; ++i)
        concurrent->addItem(QString::number(i), i);
    concurrent->setCurrentIndex(qMax(0, concurrent->findData(
        QSettings().value(u"downloads/maxConcurrent"_s, 3).toInt())));
    concurrent->setMaximumWidth(120);
    concurrent->setAccessibleName(tr("Eşzamanlı indirme sayısı"));
    auto *rate = new QComboBox;
    rate->addItem(tr("Sınırsız"), 0);
    rate->addItem(u"512 KB/s"_s, 512);
    rate->addItem(u"1 MB/s"_s, 1024);
    rate->addItem(u"2 MB/s"_s, 2048);
    rate->addItem(u"5 MB/s"_s, 5120);
    rate->addItem(u"10 MB/s"_s, 10240);
    rate->setCurrentIndex(qMax(0, rate->findData(
        QSettings().value(u"downloads/rateLimitKBps"_s, 0).toInt())));
    rate->setMaximumWidth(160);
    rate->setAccessibleName(tr("İndirme hız sınırı"));
    auto *proxy = new QLineEdit;
    proxy->setPlaceholderText(u"http://host:port"_s);
    proxy->setText(QSettings().value(u"network/proxy"_s).toString());
    proxy->setAccessibleName(tr("Proxy adresi"));
    proxy->setToolTip(tr("Boş bırakılırsa sistem proxy'si kullanılır."));

    const auto notify = [this] { emit downloadSettingsChanged(); };
    connect(concurrent, &QComboBox::currentIndexChanged, this, [concurrent, notify](int index) {
        QSettings().setValue(u"downloads/maxConcurrent"_s, concurrent->itemData(index).toInt());
        notify();
    });
    connect(rate, &QComboBox::currentIndexChanged, this, [rate, notify](int index) {
        QSettings().setValue(u"downloads/rateLimitKBps"_s, rate->itemData(index).toInt());
        notify();
    });
    connect(proxy, &QLineEdit::editingFinished, this, [proxy, notify] {
        QSettings().setValue(u"network/proxy"_s, proxy->text().trimmed());
        notify();
    });

    auto *downloadForm = new QFormLayout;
    downloadForm->setHorizontalSpacing(Metrics::SpaceLg);
    downloadForm->setVerticalSpacing(Metrics::SpaceSm);
    downloadForm->addRow(tr("Eşzamanlı indirme:"), concurrent);
    downloadForm->addRow(tr("Hız sınırı:"), rate);
    downloadForm->addRow(tr("Proxy:"), proxy);
    downloadLayout->addLayout(downloadForm);
    downloadLayout->addWidget(uiLabel(
        tr("Proxy boşsa sistem ayarları kullanılır; hız sınırı tüm indirmeleri birlikte kapsar."), "meta"));
    layout->addWidget(downloadCard);

    /* ---- Download history ---- */
    auto *historyCard = card(tr("Son indirmeler"), tr("Tamamlanan indirmeler. Bir kayda çift tıklayınca klasörü açılır."), u"download"_s);
    auto *historyLayout = static_cast<QVBoxLayout *>(historyCard->layout());
    auto *history = new QListWidget;
    history->setMaximumHeight(160);
    const QJsonArray entries = QJsonDocument::fromJson(
        QSettings().value(u"downloads/history"_s).toString().toUtf8()).array();
    for (const auto &value : entries) {
        const QJsonObject object = value.toObject();
        auto *item = new QListWidgetItem(object.value(u"name"_s).toString(), history);
        item->setData(Qt::UserRole, object.value(u"path"_s).toString());
        item->setToolTip(object.value(u"path"_s).toString());
    }
    if (entries.isEmpty())
        historyLayout->addWidget(uiLabel(tr("Henüz tamamlanan indirme yok."), "muted"));
    else
        historyLayout->addWidget(history);
    connect(history, &QListWidget::itemActivated, this, [](QListWidgetItem *item) {
        const QString path = item->data(Qt::UserRole).toString();
        if (!path.isEmpty())
            QProcess::startDetached(u"explorer.exe"_s, { u"/select,"_s, QDir::toNativeSeparators(path) });
    });
    auto *clearHistory = uiButton(tr("Geçmişi temizle"));
    connect(clearHistory, &QPushButton::clicked, this, [this, history] {
        QSettings().remove(u"downloads/history"_s);
        history->clear();
        emit statusMessage(tr("İndirme geçmişi temizlendi"));
    });
    historyLayout->addWidget(clearHistory, 0, Qt::AlignLeft);
    layout->addWidget(historyCard);

    /* ---- Remote catalog ---- */
    auto *remoteCard = card(tr("Uzak katalog"), tr("Bir JSON adresinden katalog girdilerini güncelle."), u"external"_s);
    auto *remoteLayout = static_cast<QVBoxLayout *>(remoteCard->layout());
    auto *remoteUrl = new QLineEdit;
    remoteUrl->setPlaceholderText(u"https://ornek.com/katalog.json"_s);
    remoteUrl->setText(QSettings().value(u"catalog/remoteUrl"_s).toString());
    auto *remoteUpdate = uiButton(tr("Kataloğu güncelle"), "primary");
    auto *remoteStatus = uiLabel({}, "meta");
    auto *remoteRow = new QHBoxLayout;
    remoteRow->setSpacing(Metrics::SpaceSm);
    remoteRow->addWidget(remoteUrl, 1);
    remoteRow->addWidget(remoteUpdate);
    remoteLayout->addLayout(remoteRow);
    remoteLayout->addWidget(remoteStatus);
    connect(remoteUpdate, &QPushButton::clicked, this, [this, remoteUrl, remoteStatus] {
        const QString url = remoteUrl->text().trimmed();
        if (url.isEmpty()) {
            remoteStatus->setText(tr("Önce bir adres gir."));
            return;
        }
        QSettings().setValue(u"catalog/remoteUrl"_s, url);
        remoteStatus->setText(tr("İndiriliyor…"));
        auto *manager = new QNetworkAccessManager(this);
        auto *reply = manager->get(QNetworkRequest(QUrl(url)));
        connect(reply, &QNetworkReply::finished, this, [this, reply, manager, remoteStatus] {
            const QByteArray body = reply->readAll();
            if (reply->error() != QNetworkReply::NoError) {
                remoteStatus->setText(tr("Bağlantı hatası: %1").arg(reply->errorString()));
            } else {
                const QJsonDocument document = QJsonDocument::fromJson(body);
                if (!document.isArray()) {
                    remoteStatus->setText(tr("Geçersiz katalog: bir JSON dizisi bekleniyordu."));
                } else {
                    QSettings().setValue(u"catalog/remote"_s,
                                         QString::fromUtf8(document.toJson(QJsonDocument::Compact)));
                    remoteStatus->setText(tr("%1 girdi alındı.").arg(document.array().size()));
                    emit remoteCatalogUpdated();
                }
            }
            reply->deleteLater();
            manager->deleteLater();
        });
    });
    layout->addWidget(remoteCard);

    /* ---- Updates ---- */
    auto *updateCard = card(tr("Güncellemeler"), tr("Yeni sürümler GitHub sürüm sayfasından denetlenir."), u"refresh"_s);
    auto *updateLayout = static_cast<QVBoxLayout *>(updateCard->layout());
    auto *checkUpdates = uiButton(tr("Güncellemeleri kontrol et"), "primary");
    auto *updateStatus = uiLabel(tr("Geçerli sürüm: %1").arg(QCoreApplication::applicationVersion()), "meta");
    updateLayout->addWidget(checkUpdates, 0, Qt::AlignLeft);
    updateLayout->addWidget(uiLabel(tr("Otomatik denetim"), "section"));
    auto *interval = new QComboBox;
    interval->addItem(tr("Yalnızca açılışta"), 0);
    interval->addItem(tr("Her 6 saatte bir"), 6);
    interval->addItem(tr("Her 12 saatte bir"), 12);
    interval->addItem(tr("Her 24 saatte bir"), 24);
    interval->addItem(tr("Hiçbir zaman"), -1);
    interval->setCurrentIndex(qMax(0, interval->findData(QSettings().value(u"updates/intervalHours"_s, 0).toInt())));
    interval->setMaximumWidth(240);
    interval->setAccessibleName(tr("Otomatik güncelleme denetimi"));
    connect(interval, &QComboBox::currentIndexChanged, this, [this, interval](int index) {
        const int hours = interval->itemData(index).toInt();
        QSettings().setValue(u"updates/intervalHours"_s, hours);
        emit updateIntervalChanged(hours);
    });
    updateLayout->addWidget(interval, 0, Qt::AlignLeft);
    updateLayout->addWidget(updateStatus);
    connect(checkUpdates, &QPushButton::clicked, this, [this] { emit checkUpdatesRequested(); });
    layout->addWidget(updateCard);

    /* ---- Application ---- */
    auto *appCard = card(tr("Uygulama"), tr("Pars Ofis Araçları; Office dağıtımı, yazılım indirme ve lisans işlemleri için bir masaüstü uygulaması."), u"settings"_s);
    auto *appLayout = static_cast<QVBoxLayout *>(appCard->layout());
    auto *appActions = new QHBoxLayout;
    appActions->setSpacing(Metrics::SpaceSm);
    auto *about = uiButton(tr("Hakkında"));
    about->setIcon(themedIcon(u"file"_s));
    auto *diagnostics = uiButton(tr("Tanılama bilgisini dışa aktar"));
    diagnostics->setIcon(themedIcon(u"download"_s));
    diagnostics->setToolTip(tr("Sürüm, sistem, ayarlar ve kurulu program bilgilerini tek bir metin dosyasına yazar."));
    auto *quit = uiButton(tr("Uygulamadan çık"));
    quit->setIcon(themedIcon(u"close"_s));
    appActions->addWidget(diagnostics);
    appActions->addWidget(about);
    appActions->addWidget(quit);
    appActions->addStretch(1);
    appLayout->addLayout(appActions);
    connect(diagnostics, &QPushButton::clicked, this, &SettingsPage::exportDiagnostics);
    connect(about, &QPushButton::clicked, this, [this] {
        QMessageBox::about(this, tr("Pars Ofis Araçları"),
                           tr("<b>Pars Ofis Araçları</b><br>"
                              "Ofis yazılımlarını tek yerden indirmek ve Office dağıtımını "
                              "hazırlamak için bir arayüz prototipi."
                              "<br><br>İndirmeler gerçektir; doğrudan bağlantısı olmayan programlarda "
                              "resmi indirme sayfası açılır."));
    });
    connect(quit, &QPushButton::clicked, this, [this] { window()->close(); });
    layout->addWidget(appCard);

    /* ---- Backup ---- */
    auto *backupCard = card(tr("Ayar yedeği"), tr("Tema, pencere ve son kullanılan ayarları bir dosyaya aktar veya geri yükle."), u"file"_s);
    auto *backupLayout = static_cast<QVBoxLayout *>(backupCard->layout());
    auto *backupActions = new QHBoxLayout;
    backupActions->setSpacing(Metrics::SpaceSm);
    auto *exportButton = uiButton(tr("Dışa aktar…"));
    auto *importButton = uiButton(tr("İçe aktar…"));
    backupActions->addWidget(exportButton);
    backupActions->addWidget(importButton);
    backupActions->addStretch(1);
    backupLayout->addLayout(backupActions);

    connect(exportButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, tr("Ayarları dışa aktar"),
                                                          u"pars-ayarlar.json"_s,
                                                          tr("JSON dosyası (*.json)"));
        if (path.isEmpty())
            return;
        QJsonObject object;
        const QSettings settings;
        for (const QString &key : settings.allKeys())
            object.insert(key, QJsonValue::fromVariant(settings.value(key)));
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("Yazılamadı"), QDir::toNativeSeparators(path));
            return;
        }
        file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
        emit statusMessage(tr("Ayarlar dışa aktarıldı"));
    });

    connect(importButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Ayarları içe aktar"), QString(),
                                                          tr("JSON dosyası (*.json)"));
        if (path.isEmpty())
            return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("Dosya açılamadı"), QDir::toNativeSeparators(path));
            return;
        }
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        if (!document.isObject()) {
            QMessageBox::warning(this, tr("Geçersiz dosya"), tr("Bu dosya bir ayar yedeği değil."));
            return;
        }
        QSettings settings;
        const QJsonObject object = document.object();
        for (auto it = object.begin(); it != object.end(); ++it)
            settings.setValue(it.key(), it.value().toVariant());
        Theme::instance()->apply(Theme::Mode(settings.value(u"appearance/mode"_s, 0).toInt()));
        emit statusMessage(tr("Ayarlar içe aktarıldı"));
    });
    layout->addWidget(backupCard);

    /* ---- Reset settings ---- */
    auto *resetCard = card(tr("Ayarları sıfırla"), tr("Pencere konumu, tema ve son kullanılan ayarları temizle."), u"trash"_s);
    auto *resetLayout = static_cast<QVBoxLayout *>(resetCard->layout());
    auto *reset = uiButton(tr("Ayarları sıfırla"), "danger");
    connect(reset, &QPushButton::clicked, this, [this] {
        const auto answer = QMessageBox::question(this, tr("Ayarları sıfırla"),
                                                 tr("Kaydedilmiş tüm uygulama ayarları silinsin mi?"));
        if (answer != QMessageBox::Yes)
            return;
        QSettings().clear();
        Theme::instance()->apply(Theme::Mode::System);
        emit statusMessage(tr("Ayarlar sıfırlandı"));
    });
    resetLayout->addWidget(reset, 0, Qt::AlignLeft);
    layout->addWidget(resetCard);

    layout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);
}

// One text file with everything a bug report needs: versions, system,
// settings (secrets redacted), installed programs and recent downloads.
void SettingsPage::exportDiagnostics()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Tanılama raporunu kaydet"),
        QDir::homePath() + u"/Pars-Ofis-tanilama.txt"_s, tr("Metin dosyası (*.txt)"));
    if (path.isEmpty())
        return;

    QString report;
    QTextStream out(&report);
    out << "Pars Ofis Araçları - " << tr("tanılama raporu") << "\n";
    out << tr("Tarih") << ": " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
    out << tr("Sürüm") << ": " << QCoreApplication::applicationVersion() << "\n";
    out << "Qt: " << qVersion() << "\n";
    out << tr("İşletim sistemi") << ": " << QSysInfo::prettyProductName()
        << " (" << QSysInfo::currentCpuArchitecture() << ")\n";
    const QSettings settings;
    out << tr("Tema") << ": " << settings.value(u"appearance/mode"_s, 0).toString()
        << ", " << tr("palet") << ": " << settings.value(u"appearance/palette"_s, 0).toString()
        << ", " << tr("dil") << ": " << settings.value(u"appearance/language"_s, u"tr"_s).toString() << "\n";
    out << tr("İndirme klasörü") << ": " << QDir::toNativeSeparators(DownloadManager::downloadDirectory()) << "\n";
    out << "winget: " << (QStandardPaths::findExecutable(u"winget.exe"_s).isEmpty() ? tr("yok") : tr("var")) << "\n";

    out << "\n--- " << tr("Ayarlar") << " ---\n";
    for (const QString &key : settings.allKeys()) {
        QString value = settings.value(key).toString();
        // The proxy value can carry credentials.
        if (key.contains(u"proxy"_s) && !value.isEmpty())
            value = tr("(gizlendi)");
        out << key << " = " << value << "\n";
    }

    out << "\n--- " << tr("Kurulu program sürümleri") << " ---\n";
    const QHash<QString, QString> installed = installedProgramVersions();
    for (auto it = installed.cbegin(); it != installed.cend(); ++it)
        out << it.key() << " = " << (it.value().isEmpty() ? tr("bilinmiyor") : it.value()) << "\n";

    out << "\n--- " << tr("Son indirmeler") << " ---\n";
    const QJsonArray history = QJsonDocument::fromJson(
        settings.value(u"downloads/history"_s).toString().toUtf8()).array();
    for (const QJsonValue &value : history) {
        const QJsonObject entry = value.toObject();
        out << entry.value(u"date"_s).toString() << "  " << entry.value(u"name"_s).toString()
            << "  " << entry.value(u"path"_s).toString() << "\n";
    }
    out.flush();

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Tanılama"), tr("Dosya yazılamadı: %1").arg(file.errorString()));
        return;
    }
    file.write(report.toUtf8());
    emit statusMessage(tr("Tanılama raporu kaydedildi: %1").arg(QDir::toNativeSeparators(path)));
}
