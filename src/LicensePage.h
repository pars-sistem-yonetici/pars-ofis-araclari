#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

// Reads the Office products and licences installed on this machine (registry
// and OSPP) and tests KMS reachability. It only reads: it never activates,
// changes or removes anything.
class LicensePage : public QWidget
{
    Q_OBJECT
public:
    explicit LicensePage(QWidget *parent = nullptr);

signals:
    void statusMessage(const QString &message);

private:
    void refresh();
    void queryOspp();
    void parseOspp(const QString &output);
    void testKms();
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
};
