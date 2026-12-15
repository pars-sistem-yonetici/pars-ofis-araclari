#pragma once

#include "Program.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSortFilterProxyModel>
#include <QString>

class ProgramModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        VendorRole,
        DescriptionRole,
        LongDescriptionRole,
        CategoryRole,
        LicenseRole,
        VersionRole,
        SizeRole,
        PlatformsRole,
        PopularityRole,
        SiteRole,
        RequirementsRole,
        UpdatedRole,
        MonogramRole,
        IconRole,
        InstalledRole,
        UpdateAvailableRole
    };

    explicit ProgramModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    const Program &programAt(int row) const;
    const Program *programById(const QString &id) const;
    int countInCategory(Program::Category category) const;
    void addProgram(const Program &program);
    // Re-reads the installed programs from the system (after an install).
    void refreshInstalled();
    // Marks a program as installed even when its uninstall entry is not
    // recognised by name.
    void markInstalled(const QString &id);

private:
    // True when the installed build is older than the catalog version.
    bool hasUpdate(const Program &program) const;

    QList<Program> m_programs;
    QHash<QString, QString> m_installed;
};

// Filters by category and by a Turkish-tolerant search string, and sorts by
// whichever role the sort combo asks for.
class ProgramFilterProxy : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    explicit ProgramFilterProxy(QObject *parent = nullptr);

    void setCategory(int category);   // -1 shows every category
    void setInstalledOnly(bool installedOnly);
    void setQuery(const QString &query);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    int m_category = -1;
    bool m_installedOnly = false;
    QString m_query;
};
