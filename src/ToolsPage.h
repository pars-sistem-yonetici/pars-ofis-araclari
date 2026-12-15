#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

// Maintenance and verification tools: file hashing, appearance, folders and
// links to Microsoft's official Office tools.
class ToolsPage : public QWidget
{
    Q_OBJECT
public:
    explicit ToolsPage(QWidget *parent = nullptr);
    ~ToolsPage() override;

signals:
    void statusMessage(const QString &message);

private:
    void browseForFile();
    void computeHash();
    void chooseDocuments();
    void chooseOutputDirectory();
    void convertDocuments();

    QLineEdit *m_filePath = nullptr;
    QPushButton *m_hashButton = nullptr;
    QPushButton *m_copyHash = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_hashResult = nullptr;
    QString m_lastHash;
    QStringList m_documents;
    QString m_outputDir;
    QLabel *m_documentSummary = nullptr;
    QPlainTextEdit *m_convertLog = nullptr;
    QPushButton *m_convertButton = nullptr;
};
