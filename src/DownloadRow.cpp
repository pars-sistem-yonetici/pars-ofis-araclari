#include "DownloadRow.h"

#include "Icons.h"
#include "Program.h"
#include "Theme.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QGridLayout>
#include <QEasingCurve>
#include <QLabel>
#include <QProcess>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QStyle>
#include <QToolButton>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

// A dynamic property changed after the widget was shown needs a re-polish
// before the style sheet notices it.
void repolish(QWidget *widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

} // namespace

DownloadRow::DownloadRow(const QString &name, int sizeMB, QWidget *parent)
    : QFrame(parent)
{
    setObjectName(u"downloadRow"_s);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceSm, Metrics::SpaceSm, Metrics::SpaceSm);
    layout->setHorizontalSpacing(Metrics::SpaceSm);
    layout->setVerticalSpacing(Metrics::SpaceXs);
    layout->setColumnStretch(0, 1);

    auto *title = new QLabel(name);
    title->setProperty("role", u"heading"_s);
    title->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *size = new QLabel(formatSize(sizeMB));
    size->setProperty("role", u"meta"_s);

    m_percent = new QLabel(u"%0"_s);
    m_percent->setProperty("role", u"meta"_s);
    m_percent->setMinimumWidth(34);
    m_percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_pause = new QToolButton;
    m_pause->setIcon(themedIcon(u"pause"_s));
    m_pause->setToolTip(tr("Duraklat"));
    m_pause->setAccessibleName(tr("%1 indirmesini duraklat").arg(name));

    m_cancel = new QToolButton;
    m_cancel->setIcon(themedIcon(u"close"_s));
    m_cancel->setToolTip(tr("İptal et"));
    m_cancel->setAccessibleName(tr("%1 indirmesini iptal et").arg(name));

    m_open = new QToolButton;
    m_open->setIcon(themedIcon(u"drive"_s));
    m_open->setToolTip(tr("Klasörde göster"));
    m_open->setAccessibleName(tr("İndirilen dosyayı klasörde göster"));
    m_open->hide();
    m_run = new QToolButton;
    m_run->setIcon(themedIcon(u"play"_s));
    m_run->setToolTip(tr("Dosyayı çalıştır"));
    m_run->setAccessibleName(tr("İndirilen dosyayı çalıştır"));
    m_run->hide();
    m_silent = new QCheckBox(tr("Sessiz kur"));
    m_silent->setToolTip(tr("Kurulumu penceresiz çalıştırır (destekleyen kurulumlar için)."));
    m_silent->setAccessibleName(tr("Sessiz kurulum"));
    m_silent->hide();

    layout->addWidget(title, 0, 0);
    layout->addWidget(size, 0, 1);
    layout->addWidget(m_percent, 0, 2);
    layout->addWidget(m_open, 0, 3);
    layout->addWidget(m_run, 0, 4);
    layout->addWidget(m_pause, 0, 5);
    layout->addWidget(m_cancel, 0, 6);

    m_bar = new QProgressBar;
    m_bar->setRange(0, 100);
    m_bar->setValue(0);
    m_bar->setTextVisible(false);
    m_bar->setAccessibleName(tr("%1 indirme ilerlemesi").arg(name));
    layout->addWidget(m_bar, 1, 0, 1, 7);

    m_status = new QLabel(tr("İndiriliyor"));
    m_status->setProperty("role", u"meta"_s);
    layout->addWidget(m_status, 2, 0, 1, 5);
    layout->addWidget(m_silent, 2, 5, 1, 2, Qt::AlignRight);

    connect(m_pause, &QToolButton::clicked, this, &DownloadRow::pauseClicked);
    connect(m_cancel, &QToolButton::clicked, this, &DownloadRow::cancelClicked);
    connect(m_open, &QToolButton::clicked, this, [this] {
        if (m_path.isEmpty())
            return;
        QProcess::startDetached(u"explorer.exe"_s, { u"/select,"_s, QDir::toNativeSeparators(m_path) });
    });
    connect(m_run, &QToolButton::clicked, this, [this] {
        if (m_path.isEmpty())
            return;
        if (m_silent->isChecked()) {
            emit silentInstallRequested(m_path);
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_path));
    });
    connect(m_silent, &QCheckBox::toggled, this, [this](bool checked) {
        const QString text = checked ? tr("Sessiz kurulumu başlat") : tr("Dosyayı çalıştır");
        m_run->setToolTip(text);
        m_run->setAccessibleName(text);
    });
}

void DownloadRow::setProgress(int percent, bool animate)
{
    if (m_done)
        return;
    percent = qBound(0, percent, 100);
    if (animate) {
        if (!m_valueAnimation) {
            m_valueAnimation = new QPropertyAnimation(m_bar, "value", this);
            m_valueAnimation->setEasingCurve(QEasingCurve::OutCubic);
        }
        m_valueAnimation->stop();
        m_valueAnimation->setDuration(140);
        m_valueAnimation->setStartValue(m_bar->value());
        m_valueAnimation->setEndValue(percent);
        m_valueAnimation->start();
    } else {
        if (m_valueAnimation)
            m_valueAnimation->stop();
        m_bar->setValue(percent);
    }
    m_percent->setText(QString::number(percent) + u"%"_s);
}

void DownloadRow::setPaused(bool paused)
{
    if (m_done)
        return;
    m_pause->setIcon(themedIcon(paused ? u"play"_s : u"pause"_s));
    m_pause->setToolTip(paused ? tr("Sürdür") : tr("Duraklat"));
    m_pause->setAccessibleName(paused ? tr("İndirmeyi sürdür") : tr("İndirmeyi duraklat"));
    m_status->setText(paused ? tr("Duraklatıldı") : tr("İndiriliyor"));
    m_bar->setProperty("state", paused ? u"paused"_s : QString());
    repolish(m_bar);
}

void DownloadRow::setStatusText(const QString &text)
{
    m_status->setText(text);
}

void DownloadRow::setFailed(const QString &message)
{
    m_status->setText(message);
    m_bar->setProperty("state", u"failed"_s);
    repolish(m_bar);
    m_pause->setEnabled(false);
}

void DownloadRow::setLocalFile(const QString &path)
{
    m_path = path;
    m_open->show();
    m_run->show();
    const bool installer = path.endsWith(u".exe"_s, Qt::CaseInsensitive)
        || path.endsWith(u".msi"_s, Qt::CaseInsensitive);
    m_silent->setVisible(m_silentAllowed && installer);
}

void DownloadRow::setSilentInstallEnabled(bool enabled)
{
    m_silentAllowed = enabled;
    if (!enabled)
        m_silent->hide();
}

void DownloadRow::setDone()
{
    if (m_done)
        return;
    m_done = true;
    if (m_valueAnimation)
        m_valueAnimation->stop();
    m_bar->setValue(100);
    m_percent->setText(u"%100"_s);
    m_status->setText(tr("Tamamlandı"));
    m_bar->setProperty("state", u"done"_s);
    repolish(m_bar);
    m_pause->setIcon(themedIcon(u"check"_s));
    m_pause->setEnabled(false);
    m_pause->setToolTip(tr("Tamamlandı"));
    m_pause->setAccessibleName(tr("İndirme tamamlandı"));
    m_cancel->setIcon(themedIcon(u"trash"_s));
    m_cancel->setToolTip(tr("Listeden kaldır"));
    m_cancel->setAccessibleName(tr("İndirme kaydını listeden kaldır"));
}
