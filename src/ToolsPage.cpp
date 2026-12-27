#include "ToolsPage.h"

#include "Icons.h"
#include "Theme.h"
#include "Ui.h"

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSharedPointer>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

using namespace Qt::StringLiterals;

namespace {

QString hashFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

// One PowerShell one-liner per document type, driving the installed Office
// through COM. Quotes in the paths are escaped for PowerShell.
QString conversionScript(const QString &input, const QString &output)
{
    const QString quotedInput = QString(input).replace(QString(u"'"_s), QString(u"''"_s));
    const QString quotedOutput = QString(output).replace(QString(u"'"_s), QString(u"''"_s));
    const QString suffix = QFileInfo(input).suffix().toLower();

    if (suffix == u"xls" || suffix == u"xlsx" || suffix == u"xlsm" || suffix == u"csv" || suffix == u"ods") {
        return QString(u"$app = New-Object -ComObject Excel.Application; "
                       "$app.Visible = $false; $app.DisplayAlerts = $false; "
                       "$wb = $app.Workbooks.Open('%1'); "
                       "$wb.ExportAsFixedFormat(0, '%2'); "
                       "$wb.Close($false); $app.Quit()"_s)
            .arg(quotedInput, quotedOutput);
    }
    if (suffix == u"ppt" || suffix == u"pptx" || suffix == u"pps" || suffix == u"ppsx" || suffix == u"odp") {
        return QString(u"$app = New-Object -ComObject PowerPoint.Application; "
                       "$pres = $app.Presentations.Open('%1', $true, $false, $false); "
                       "$pres.SaveAs('%2', 32); "
                       "$pres.Close(); $app.Quit()"_s)
            .arg(quotedInput, quotedOutput);
    }
    return QString(u"$app = New-Object -ComObject Word.Application; "
                   "$app.Visible = $false; $app.DisplayAlerts = 0; "
                   "$doc = $app.Documents.Open('%1', $false, $true); "
                   "$doc.SaveAs([ref]'%2', [ref]17); "
                   "$doc.Close(); $app.Quit()"_s)
        .arg(quotedInput, quotedOutput);
}

QString uniquePdfPath(const QString &directory, const QString &source)
{
    const QFileInfo info(source);
    const QString base = info.completeBaseName();
    QString candidate = QDir(directory).filePath(base + u".pdf"_s);
    for (int i = 1; QFileInfo::exists(candidate) && i < 1000; ++i)
        candidate = QDir(directory).filePath(QStringLiteral("%1 (%2).pdf").arg(base).arg(i));
    return candidate;
}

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

ToolsPage::~ToolsPage()
{
    // A running conversion emits from QProcess's destructor; disconnect first
    // so the handlers cannot touch half-destroyed widgets during teardown.
    for (QProcess *process : findChildren<QProcess *>()) {
        process->disconnect(this);
        process->kill();
    }
}

ToolsPage::ToolsPage(QWidget *parent)
    : QWidget(parent)
{    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
    outer->setSpacing(Metrics::SpaceLg);

    auto *title = uiLabel(tr("Araçlar"), "title");
    auto *subtitle = uiLabel(tr("Kurulum dosyalarını doğrula, görünümü ayarla ve resmi Office araçlarına ulaş."), "muted");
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

    /* ---- Hash verification ---- */
    auto *hashCard = card(tr("Dosya doğrulama"),
                          tr("Bir kurulum dosyasının SHA-256 özetini hesapla ve üreticinin yayımladığı değerle karşılaştır."),
                          u"check"_s);
    auto *hashLayout = static_cast<QVBoxLayout *>(hashCard->layout());

    m_filePath = new QLineEdit;
    m_filePath->setPlaceholderText(tr("Kurulum dosyasını seç…"));
    m_filePath->setAccessibleName(tr("Doğrulanacak dosya"));
    auto *browse = uiButton(tr("Gözat…"));
    connect(browse, &QPushButton::clicked, this, &ToolsPage::browseForFile);
    auto *fileRow = new QHBoxLayout;
    fileRow->setSpacing(Metrics::SpaceSm);
    fileRow->addWidget(m_filePath, 1);
    fileRow->addWidget(browse);
    hashLayout->addLayout(fileRow);

    m_hashButton = uiButton(tr("SHA-256 hesapla"), "primary");
    m_progress = new QProgressBar;
    m_progress->setRange(0, 0);              // indeterminate while the hash runs
    m_progress->setTextVisible(false);
    m_progress->setMaximumWidth(160);
    m_progress->hide();
    auto *hashRow = new QHBoxLayout;
    hashRow->setSpacing(Metrics::SpaceSm);
    hashRow->addWidget(m_hashButton);
    hashRow->addWidget(m_progress);
    hashRow->addStretch(1);
    hashLayout->addLayout(hashRow);
    connect(m_hashButton, &QPushButton::clicked, this, &ToolsPage::computeHash);

    m_hashResult = uiLabel(tr("Henüz hesaplanmadı."), "muted");
    m_hashResult->setWordWrap(true);
    m_hashResult->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_hashResult->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_copyHash = uiButton(tr("Kopyala"));
    m_copyHash->setEnabled(false);
    connect(m_copyHash, &QPushButton::clicked, this, [this] {
        if (m_lastHash.isEmpty())
            return;
        QApplication::clipboard()->setText(m_lastHash);
        emit statusMessage(tr("SHA-256 özeti panoya kopyalandı"));
    });
    auto *resultRow = new QHBoxLayout;
    resultRow->setSpacing(Metrics::SpaceSm);
    resultRow->addWidget(m_hashResult, 1);
    resultRow->addWidget(m_copyHash, 0, Qt::AlignTop);
    hashLayout->addLayout(resultRow);
    layout->addWidget(hashCard);

    /* ---- Document conversion ---- */
    auto *convertCard = card(tr("Belge dönüştürme"),
                             tr("Word, Excel ve PowerPoint dosyalarını PDF’e çevirir (kurulu Office gerekir)."),
                             u"file"_s);
    auto *convertLayout = static_cast<QVBoxLayout *>(convertCard->layout());
    m_outputDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    m_documentSummary = uiLabel(tr("Henüz dosya seçilmedi. Çıktı: %1").arg(QDir::toNativeSeparators(m_outputDir)), "meta");
    m_documentSummary->setWordWrap(true);
    auto *chooseFiles = uiButton(tr("Dosya seç…"));
    auto *chooseOutput = uiButton(tr("Çıktı klasörü…"));
    m_convertButton = uiButton(tr("PDF’e dönüştür"), "primary");
    m_convertButton->setEnabled(false);
    auto *convertActions = new QHBoxLayout;
    convertActions->setSpacing(Metrics::SpaceSm);
    convertActions->addWidget(chooseFiles);
    convertActions->addWidget(chooseOutput);
    convertActions->addWidget(m_convertButton);
    convertActions->addStretch(1);
    m_convertLog = new QPlainTextEdit;
    m_convertLog->setReadOnly(true);
    m_convertLog->setMaximumHeight(140);
    m_convertLog->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_convertLog->setPlaceholderText(tr("Dönüştürme günlüğü burada görünecek."));
    convertLayout->addWidget(m_documentSummary);
    convertLayout->addLayout(convertActions);
    convertLayout->addWidget(m_convertLog);
    connect(chooseFiles, &QPushButton::clicked, this, &ToolsPage::chooseDocuments);
    connect(chooseOutput, &QPushButton::clicked, this, &ToolsPage::chooseOutputDirectory);
    connect(m_convertButton, &QPushButton::clicked, this, &ToolsPage::convertDocuments);
    layout->addWidget(convertCard);

    /* ---- Official tools ---- */
    auto *officialCard = card(tr("Resmi araçlar"),
                              tr("Office dağıtımı ve sorun giderme için Microsoft’un kendi araçları."),
                              u"external"_s);
    auto *officialLayout = static_cast<QVBoxLayout *>(officialCard->layout());
    const auto addLink = [officialLayout](const QString &text, const QString &url) {
        auto *button = uiButton(text, "link");
        button->setIcon(themedIcon(u"external"_s));
        button->setIconSize({ 13, 13 });
        QObject::connect(button, &QPushButton::clicked, button, [url] {
            QDesktopServices::openUrl(QUrl(url));
        });
        officialLayout->addWidget(button, 0, Qt::AlignLeft);
    };
    addLink(tr("Office Deployment Tool"), u"https://www.microsoft.com/en-us/download/details.aspx?id=49117"_s);
    addLink(tr("Destek ve Kurtarma Yardımcısı (SaRA)"), u"https://aka.ms/SaRA-officeUninstallFromPC"_s);
    addLink(tr("Office etkinleştirme yardımı"), u"https://support.microsoft.com/office"_s);
    layout->addWidget(officialCard);

    layout->addStretch(1);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    outer->addWidget(scroll, 1);
}

void ToolsPage::browseForFile()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Kurulum dosyasını seç"), QString(),
                                                     tr("Tüm dosyalar (*.*)"));
    if (!path.isEmpty())
        m_filePath->setText(QDir::toNativeSeparators(path));
}

void ToolsPage::computeHash()
{
    const QString path = QDir::fromNativeSeparators(m_filePath->text().trimmed());
    const QFileInfo info(path);
    if (path.isEmpty() || !info.exists() || !info.isFile()) {
        QMessageBox::warning(this, tr("Dosya bulunamadı"),
                             tr("Önce var olan bir dosya seç."));
        return;
    }

    m_lastHash.clear();
    m_copyHash->setEnabled(false);
    m_hashButton->setEnabled(false);
    m_progress->show();
    m_hashResult->setText(tr("Hesaplanıyor…"));

    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        const QString hash = watcher->result();
        m_lastHash = hash;
        m_hashResult->setText(hash.isEmpty() ? tr("Dosya okunamadı.") : hash);
        m_copyHash->setEnabled(!hash.isEmpty());
        m_hashButton->setEnabled(true);
        m_progress->hide();
        watcher->deleteLater();
        if (!hash.isEmpty())
            emit statusMessage(tr("SHA-256 hesaplandı"));
    });
    watcher->setFuture(QtConcurrent::run(hashFile, path));
}

void ToolsPage::chooseDocuments()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("Dönüştürülecek dosyaları seç"), QString(),
        tr("Office belgeleri (*.doc *.docx *.rtf *.txt *.odt *.xls *.xlsx *.xlsm *.csv *.ods *.ppt *.pptx *.pps *.ppsx *.odp)"));
    if (files.isEmpty())
        return;
    m_documents = files;
    m_convertButton->setEnabled(true);
    m_documentSummary->setText(tr("%1 dosya seçildi. Çıktı: %2")
                                   .arg(files.size())
                                   .arg(QDir::toNativeSeparators(m_outputDir)));
}

void ToolsPage::chooseOutputDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(this, tr("Çıktı klasörünü seç"), m_outputDir);
    if (directory.isEmpty())
        return;
    m_outputDir = directory;
    m_documentSummary->setText(tr("%1 dosya seçildi. Çıktı: %2")
                                   .arg(m_documents.size())
                                   .arg(QDir::toNativeSeparators(m_outputDir)));
}

void ToolsPage::convertDocuments()
{
    if (m_documents.isEmpty() || m_outputDir.isEmpty())
        return;
    QDir().mkpath(m_outputDir);
    m_convertButton->setEnabled(false);
    m_convertLog->clear();

    auto remaining = QSharedPointer<QStringList>::create(m_documents);
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);

    const QString outputDir = m_outputDir;
    const auto startNext = [this, process, remaining, outputDir]() {
        if (remaining->isEmpty()) {
            m_convertLog->appendPlainText(tr("Dönüştürme tamamlandı."));
            m_convertButton->setEnabled(true);
            return;
        }
        const QString input = remaining->takeFirst();
        const QString output = uniquePdfPath(outputDir, input);
        m_convertLog->appendPlainText(tr("%1 → %2").arg(QFileInfo(input).fileName(),
                                                        QFileInfo(output).fileName()));
        process->start(u"powershell.exe"_s,
                       { u"-NoProfile"_s, u"-NonInteractive"_s, u"-WindowStyle"_s, u"Hidden"_s,
                         u"-Command"_s, conversionScript(input, output) });
    };

    connect(process, &QProcess::readyRead, this, [this, process] {
        const QString text = QString::fromLocal8Bit(process->readAll()).trimmed();
        if (!text.isEmpty())
            m_convertLog->appendPlainText(text);
    });
    connect(process, &QProcess::finished, this, [startNext](int, QProcess::ExitStatus) {
        startNext();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_convertLog->appendPlainText(tr("Dönüştürme başlatılamadı."));
        m_convertButton->setEnabled(true);
    });
    startNext();
}
