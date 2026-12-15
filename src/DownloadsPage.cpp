#include "DownloadsPage.h"

#include "Icons.h"
#include "Theme.h"
#include "Ui.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

DownloadsPage::DownloadsPage(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *header = new QVBoxLayout;
    header->setSpacing(Metrics::SpaceXs);
    header->addWidget(uiLabel(tr("İndirme geçmişi"), "title"));
    auto *subtitle = uiLabel(tr("Son indirilen dosyalar. Bir girişi tekrar indirebilir veya klasörünü açabilirsin."), "muted");
    subtitle->setWordWrap(true);
    header->addWidget(subtitle);
    outer->addLayout(header);

    auto *content = new QWidget;
    m_listLayout = new QVBoxLayout(content);
    m_listLayout->setContentsMargins(0, 0, 0, 0);
    m_listLayout->setSpacing(Metrics::SpaceSm);

    m_empty = uiLabel(tr("Henüz indirme kaydı yok."), "muted");
    m_empty->setAlignment(Qt::AlignCenter);
    m_listLayout->addWidget(m_empty, 0, Qt::AlignHCenter);
    m_listLayout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);

    reload();
}

void DownloadsPage::reload()
{
    // Drop the old rows; the empty label and the trailing stretch stay.
    while (m_listLayout->count() > 2) {
        QLayoutItem *item = m_listLayout->takeAt(0);
        if (QWidget *widget = item->widget(); widget && widget != m_empty)
            widget->deleteLater();
        delete item;
    }

    const QJsonArray history = QJsonDocument::fromJson(
        QSettings().value(u"downloads/history"_s).toString().toUtf8()).array();
    m_empty->setVisible(history.isEmpty());

    for (const QJsonValue &value : history) {
        const QJsonObject entry = value.toObject();
        const QString name = entry.value(u"name"_s).toString();
        const QString path = entry.value(u"path"_s).toString();
        const QString url = entry.value(u"url"_s).toString();
        const QString id = entry.value(u"id"_s).toString();
        const QDateTime date = QDateTime::fromString(entry.value(u"date"_s).toString(), Qt::ISODate);

        auto *row = new QFrame;
        row->setProperty("role", u"row"_s);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceMd, Metrics::SpaceSm);
        rowLayout->setSpacing(Metrics::SpaceMd);

        auto *icon = new QLabel;
        icon->setPixmap(themedIcon(u"file"_s).pixmap(16, 16));
        rowLayout->addWidget(icon, 0, Qt::AlignTop);

        auto *texts = new QVBoxLayout;
        texts->setSpacing(2);
        auto *nameLabel = new QLabel(name);
        nameLabel->setWordWrap(true);
        texts->addWidget(nameLabel);
        auto *pathLabel = uiLabel(QDir::toNativeSeparators(path), "meta");
        pathLabel->setWordWrap(true);
        texts->addWidget(pathLabel);
        if (date.isValid())
            texts->addWidget(uiLabel(QLocale().toString(date, QLocale::ShortFormat), "meta"));
        rowLayout->addLayout(texts, 1);

        const QString folder = QFileInfo(path).absolutePath();
        auto *openFolder = uiButton(tr("Klasörü aç"));
        openFolder->setIcon(themedIcon(u"drive"_s));
        connect(openFolder, &QPushButton::clicked, this, [this, folder] {
            if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))
                emit statusMessage(tr("Klasör açılamadı: %1").arg(QDir::toNativeSeparators(folder)));
        });
        rowLayout->addWidget(openFolder, 0, Qt::AlignVCenter);

        auto *again = uiButton(tr("Tekrar indir"));
        again->setIcon(themedIcon(u"download"_s));
        const bool canRedownload = !url.isEmpty() || !id.isEmpty();
        again->setEnabled(canRedownload);
        if (!canRedownload)
            again->setToolTip(tr("Bu giriş için bağlantı kaydedilmemiş."));
        connect(again, &QPushButton::clicked, this, [this, id, url, name] {
            emit redownloadRequested(id, url, name);
        });
        rowLayout->addWidget(again, 0, Qt::AlignVCenter);

        m_listLayout->insertWidget(m_listLayout->count() - 1, row);
    }
}
