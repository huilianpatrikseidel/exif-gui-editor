#include "FileFilterProxy.h"

#include "ui/FileGridModel.h"

FileFilterProxy::FileFilterProxy(QObject* parent) : QSortFilterProxyModel(parent) {
    // The role is not one of the ones a data change normally reports, and the
    // filter is re-evaluated on dataChanged only for the role named here.
    setFilterRole(FileGridModel::FilteredOutRole);
    setDynamicSortFilter(true);
}

bool FileFilterProxy::filterAcceptsRow(int sourceRow,
                                       const QModelIndex& sourceParent) const {
    const QAbstractItemModel* source = sourceModel();
    if (!source) return true;
    const QModelIndex index = source->index(sourceRow, 0, sourceParent);
    return !index.data(FileGridModel::FilteredOutRole).toBool();
}
