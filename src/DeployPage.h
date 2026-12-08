#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;

// Microsoft Office deployment configuration, in the spirit of the Office
// Deployment Tool: pick a product, apps and options, see the XML live, save it
// or add the packages to the download queue.
class DeployPage : public QWidget
{
    Q_OBJECT
public:
    explicit DeployPage(QWidget *parent = nullptr);

signals:
    void downloadRequested(const QString &name, int sizeMB);
    void statusMessage(const QString &message);

private:
    QWidget *buildProductCard();
    QWidget *buildInstallCard();
    QWidget *buildConfigCard();
    QString buildXml() const;
    void refreshChannels();
    void updatePreview();
    void copyXml();
    void saveXml();
    void loadXmlFile();
    bool applyXml(const QString &xml, QString *errorMessage);
    void refreshProfiles(const QString &select = {});
    void prepareIsoFolder();
    void enqueueInstall();

    QComboBox *m_product = nullptr;
    QComboBox *m_channel = nullptr;
    QComboBox *m_language = nullptr;
    QRadioButton *m_64 = nullptr;
    QRadioButton *m_32 = nullptr;
    QCheckBox *m_removePrevious = nullptr;
    QCheckBox *m_sharedComputer = nullptr;
    QCheckBox *m_disableUpdates = nullptr;
    QList<QPair<QString, QCheckBox *>> m_apps;
    QPlainTextEdit *m_xml = nullptr;
    QComboBox *m_profiles = nullptr;
    QLabel *m_summary = nullptr;
    QPushButton *m_install = nullptr;
};
