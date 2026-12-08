#include "SettingsPage.h"

#include "Icons.h"
#include "Theme.h"
#include "Translations.h"
#include "Ui.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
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
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>
#include <QVersionNumber>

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
    auto *themeCard = card(tr("Görünüm"), tr("Uygulama sistem temasını izler; buradan sabitleyebilirsin."));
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
    auto *folderCard = card(tr("İndirme klasörü"), QString());
    auto *folderLayout = static_cast<QVBoxLayout *>(folderCard->layout());
    auto *folder = uiLabel(QDir::toNativeSeparators(
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)), "meta");
    folder->setWordWrap(true);
    folder->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *openFolder = uiButton(tr("Klasörü aç"));
    openFolder->setIcon(themedIcon(u"drive"_s));
    connect(openFolder, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(
            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)));
    });
    folderLayout->addWidget(folder);
    folderLayout->addWidget(openFolder, 0, Qt::AlignLeft);
    layout->addWidget(folderCard);

    /* ---- Download history ---- */
    auto *historyCard = card(tr("Son indirmeler"), tr("Tamamlanan indirmeler. Bir kayda çift tıklayınca klasörü açılır."));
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
    auto *remoteCard = card(tr("Uzak katalog"), tr("Bir JSON adresinden katalog girdilerini güncelle."));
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
    auto *updateCard = card(tr("Güncellemeler"), tr("Bir JSON güncelleme bildiriminden yeni sürüm kontrolü."));
    auto *updateLayout = static_cast<QVBoxLayout *>(updateCard->layout());
    auto *manifestUrl = new QLineEdit;
    manifestUrl->setPlaceholderText(u"https://ornek.com/pars-update.json"_s);
    manifestUrl->setText(QSettings().value(u"update/manifestUrl"_s).toString());
    auto *checkUpdates = uiButton(tr("Güncellemeleri kontrol et"), "primary");
    auto *updateStatus = uiLabel(tr("Geçerli sürüm: %1").arg(QCoreApplication::applicationVersion()), "meta");
    auto *updateRow = new QHBoxLayout;
    updateRow->setSpacing(Metrics::SpaceSm);
    updateRow->addWidget(manifestUrl, 1);
    updateRow->addWidget(checkUpdates);
    updateLayout->addLayout(updateRow);
    updateLayout->addWidget(updateStatus);
    connect(checkUpdates, &QPushButton::clicked, this, [this, manifestUrl, updateStatus] {
        const QString url = manifestUrl->text().trimmed();
        if (url.isEmpty()) {
            updateStatus->setText(tr("Önce bildirim adresini gir."));
            return;
        }
        QSettings().setValue(u"update/manifestUrl"_s, url);
        updateStatus->setText(tr("Kontrol ediliyor…"));
        auto *manager = new QNetworkAccessManager(this);
        auto *reply = manager->get(QNetworkRequest(QUrl(url)));
        connect(reply, &QNetworkReply::finished, this, [this, reply, manager, updateStatus] {
            const QByteArray body = reply->readAll();
            if (reply->error() != QNetworkReply::NoError) {
                updateStatus->setText(tr("Bağlantı hatası: %1").arg(reply->errorString()));
            } else {
                const QJsonObject object = QJsonDocument::fromJson(body).object();
                const QString version = object.value(u"version"_s).toString();
                const QString fileUrl = object.value(u"url"_s).toString();
                const QString notes = object.value(u"notes"_s).toString();
                const QVersionNumber current = QVersionNumber::fromString(QCoreApplication::applicationVersion());
                const QVersionNumber available = QVersionNumber::fromString(version);
                if (version.isEmpty() || fileUrl.isEmpty()) {
                    updateStatus->setText(tr("Geçersiz güncelleme bildirimi."));
                } else if (!available.isNull() && available <= current) {
                    updateStatus->setText(tr("Uygulama güncel (%1).").arg(QCoreApplication::applicationVersion()));
                } else {
                    updateStatus->setText(tr("Yeni sürüm: %1").arg(version));
                    const auto answer = QMessageBox::question(
                        this, tr("Güncelleme"),
                        tr("Sürüm %1 indirilsin mi?\n\n%2").arg(version, notes));
                    if (answer == QMessageBox::Yes)
                        emit updateRequested(fileUrl, version);
                }
            }
            reply->deleteLater();
            manager->deleteLater();
        });
    });
    layout->addWidget(updateCard);

    /* ---- Application ---- */
    auto *appCard = card(tr("Uygulama"), tr("Pars Ofis Araçları, Office dağıtımı ve indirme için bir arayüz prototipi."));
    auto *appLayout = static_cast<QVBoxLayout *>(appCard->layout());
    auto *appActions = new QHBoxLayout;
    appActions->setSpacing(Metrics::SpaceSm);
    auto *about = uiButton(tr("Hakkında"));
    about->setIcon(themedIcon(u"file"_s));
    auto *quit = uiButton(tr("Uygulamadan çık"));
    quit->setIcon(themedIcon(u"close"_s));
    appActions->addWidget(about);
    appActions->addWidget(quit);
    appActions->addStretch(1);
    appLayout->addLayout(appActions);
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
    auto *backupCard = card(tr("Ayar yedeği"), tr("Tema, pencere ve son kullanılan ayarları bir dosyaya aktar veya geri yükle."));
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
    auto *resetCard = card(tr("Ayarları sıfırla"), tr("Pencere konumu, tema ve son kullanılan ayarları temizle."));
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
