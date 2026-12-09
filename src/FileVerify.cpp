#include "FileVerify.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <softpub.h>
#  include <wintrust.h>
#endif

namespace {

#ifdef Q_OS_WIN

bool verifyTrust(const QString &path, QString *error)
{
    const std::wstring file = QFileInfo(path).canonicalFilePath().toStdWString();
    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = file.c_str();

    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &fileInfo;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;

    GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const LONG status = WinVerifyTrust(nullptr, &policy, &data);

    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &policy, &data);

    if (status != ERROR_SUCCESS) {
        if (error) {
            *error = status == TRUST_E_NOSIGNATURE
                ? QCoreApplication::translate("FileVerify", "Dosya imzasız.")
                : QCoreApplication::translate("FileVerify", "İmza geçersiz (kod 0x%1).").arg(QString::number(ulong(status), 16));
        }
        return false;
    }
    return true;
}

QString signerName(const QString &path)
{
    const std::wstring file = QFileInfo(path).canonicalFilePath().toStdWString();
    HCERTSTORE store = nullptr;
    HCRYPTMSG message = nullptr;
    DWORD encoding = 0;
    DWORD content = 0;
    DWORD format = 0;
    if (!CryptQueryObject(CERT_QUERY_OBJECT_FILE, file.c_str(),
                          CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,
                          CERT_QUERY_FORMAT_FLAG_BINARY, 0, &encoding, &content, &format,
                          &store, &message, nullptr)) {
        return {};
    }

    QString name;
    DWORD size = 0;
    if (CryptMsgGetParam(message, CMSG_SIGNER_INFO_PARAM, 0, nullptr, &size) && size > 0) {
        QByteArray buffer(int(size), 0);
        if (CryptMsgGetParam(message, CMSG_SIGNER_INFO_PARAM, 0, buffer.data(), &size)) {
            auto *signer = reinterpret_cast<CMSG_SIGNER_INFO *>(buffer.data());
            CERT_INFO info{};
            info.Issuer = signer->Issuer;
            info.SerialNumber = signer->SerialNumber;
            PCCERT_CONTEXT certificate = CertFindCertificateInStore(
                store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_SUBJECT_CERT, &info, nullptr);
            if (certificate) {
                const DWORD length = CertGetNameString(certificate, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, nullptr, 0);
                if (length > 1) {
                    std::wstring subject(length, L'\0');
                    CertGetNameString(certificate, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, subject.data(), length);
                    name = QString::fromWCharArray(subject.c_str());
                }
                CertFreeCertificateContext(certificate);
            }
        }
    }
    if (message)
        CryptMsgClose(message);
    if (store)
        CertCloseStore(store, 0);
    return name;
}

#endif

} // namespace

QString fileSha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

bool hasMicrosoftSignature(const QString &path, QString *error)
{
    if (!QFileInfo::exists(path)) {
        if (error)
            *error = QCoreApplication::translate("FileVerify", "Dosya bulunamadı: %1").arg(path);
        return false;
    }
#ifdef Q_OS_WIN
    QString trustError;
    if (!verifyTrust(path, &trustError)) {
        if (error)
            *error = trustError;
        return false;
    }
    const QString signer = signerName(path);
    if (!signer.contains(QStringLiteral("Microsoft"), Qt::CaseInsensitive)) {
        if (error)
            *error = QCoreApplication::translate("FileVerify", "İmza sahibi Microsoft değil: %1").arg(signer.isEmpty() ? QCoreApplication::translate("FileVerify", "bilinmiyor") : signer);
        return false;
    }
    return true;
#else
    Q_UNUSED(path)
    if (error)
        *error = QCoreApplication::translate("FileVerify", "Yalnızca Windows'ta desteklenir.");
    return false;
#endif
}
