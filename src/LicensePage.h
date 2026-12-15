#pragma once

#include <QPointer>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QVBoxLayout;
class OfficeSetup;

// Reads the Office products and licences installed on this machine (registry
// and OSPP), tests KMS reachability and can repair the installed Office or
// change its update channel through the Office Deployment Tool. It never
// activates, changes or removes licences.
class LicensePage : public QWidget
{
    Q_OBJECT
public:
    explicit LicensePage(QWidget *parent = nullptr);
    ~LicensePage() override;

signals:
    void statusMessage(const QString &message);

private:
    void refresh();
    void queryOspp();
    void parseOspp(const QString &output);
    void testKms();
    void startOfficeSetup(bool changeChannel);
    QString officeConfiguration(bool changeChannel) const;
    void appendRepairLog(const QString &text);
    void setRepairRunning(bool running);
    void addProductCard(const QString &name, const QString &version);
    void addLicenseCard(const QString &name, const QString &description,
                        const QString &status, const QString &key);
    void clearLayout(QVBoxLayout *layout);

    QVBoxLayout *m_productLayout = nullptr;
    QVBoxLayout *m_licenseLayout = nullptr;
    QLabel *m_osppStatus = nullptr;
    QLabel *m_kmsResult = nullptr;
    QLineEdit *m_kmsHost = nullptr;
    QPushButton *m_refresh = nullptr;
    QComboBox *m_channel = nullptr;
    QPushButton *m_repair = nullptr;
    QPushButton *m_changeChannel = nullptr;
    QPushButton *m_cancelRepair = nullptr;
    QLabel *m_repairStatus = nullptr;
    QPlainTextEdit *m_repairLog = nullptr;
    OfficeSetup *m_office = nullptr;
    QPointer<QProcess> m_osppProcess;   // the running ospp.vbs query, if any
};
