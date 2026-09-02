#pragma once
#include <QSortFilterProxyModel>
#include "ui/AppLibExport.h"

// Hides the rows the Filters section excludes.
//
// A proxy rather than a filter inside FileGridModel on purpose. That model
// keeps four arrays aligned with its file list - plans, geo results, new names,
// places - and every one of them is indexed by row. Teaching it to hide rows
// would mean remapping indices in each of those places, and getting one wrong
// would show one file's data under another's name. The proxy leaves all of that
// untouched.
//
// It carries no filtering logic of its own: FileGridModel answers
// FilteredOutRole from the same FileFilter that buildBatch consults, so what is
// hidden and what is skipped cannot drift apart.
class APPLIB_EXPORT FileFilterProxy : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit FileFilterProxy(QObject* parent = nullptr);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;
};
