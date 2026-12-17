#pragma once

#include <QString>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QRadioButton;
class OfficeSetup;

// The ISO page: pick a Microsoft Office build, see the ODT configuration it
// needs, add the (simulated) download to the queue, or write an ISO
// preparation folder with the XML and instructions.
class IsoPage : public QWidget
{
    Q_OBJECT
public:
    explicit IsoPage(QWidget *parent = nullptr);

    // Preselects a product/language/architecture, used when the catalog hands
    // a Microsoft Office entry over to this page.
    void configure(const QString &productId, const QString &languageId, bool x64);
    // Starts the ODT download and, after it, the Office installation.
    void startInstall();

signals:
    void downloadRequested(const QString &name, int sizeMB);
    void statusMessage(const QString &message);

private:
    QWidget *buildSourceCard();
    QWidget *buildSummaryCard();
    QWidget *buildSetupCard();
    QString buildXml() const;
    int estimatedSizeMB() const;
    void refreshChannels();
    void updateSummary();
    void enqueueIso();
    void prepareFolder();
    void openOdtPage();
    void beginSetup(bool install);
    void installAdk();
    void refreshIsoState();

    QComboBox *m_product = nullptr;
    QComboBox *m_channel = nullptr;
    QComboBox *m_language = nullptr;
    QRadioButton *m_64 = nullptr;
    QRadioButton *m_32 = nullptr;
    QLabel *m_summary = nullptr;
    QPlainTextEdit *m_xml = nullptr;
    OfficeSetup *m_setup = nullptr;
    QProgressBar *m_progress = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QPushButton *m_startSetup = nullptr;
    QPushButton *m_installSetup = nullptr;
    QPushButton *m_isoSetup = nullptr;
    QPushButton *m_cancelSetup = nullptr;
    QPushButton *m_makeIso = nullptr;
    QString m_pendingIsoPath;   // set when the download should end in an ISO
    QLabel *m_isoHint = nullptr;
    QLineEdit *m_isoFolder = nullptr;
    QPushButton *m_installAdk = nullptr;
    bool m_payloadReady = false;   // the ODT download in this session succeeded
    bool m_adkInstalling = false;
};
