#pragma once

#include <QString>

namespace OfficeUtils {

// Writes configuration.xml and OKUBENI.txt into a folder that is ready for
// the Microsoft Office Deployment Tool (download, then ISO with oscdimg).
// Returns false and fills errorMessage when the XML cannot be written.
bool writeIsoPreparation(const QString &directory, const QString &xml, QString *errorMessage = nullptr);

} // namespace OfficeUtils
