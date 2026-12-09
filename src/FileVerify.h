#pragma once

#include <QString>

// Lowercase hex SHA-256 of a file, empty when it cannot be read.
QString fileSha256(const QString &path);

// True when the file carries a valid Authenticode signature and the signer is
// Microsoft. On failure `error` receives a human readable reason.
bool hasMicrosoftSignature(const QString &path, QString *error = nullptr);
