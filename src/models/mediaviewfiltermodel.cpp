/*
 *  SPDX-FileCopyrightText: 2025 Oliver Beard <olib141@outlook.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "abstractgallerymodel.h"

#include "mediaviewfiltermodel.h"

MediaViewFilterModel::MediaViewFilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

int MediaViewFilterModel::rowForUrl(const QUrl &url) const
{
    for (int row = 0; row < rowCount(); ++row) {
        if (index(row, 0).data(AbstractGalleryModel::UrlRole).toUrl() == url) {
            return row;
        }
    }
    return -1;
}

bool MediaViewFilterModel::filterAcceptsRow(int source_row, const QModelIndex &source_parent) const
{
    QModelIndex index = sourceModel()->index(source_row, 0, source_parent);
    auto itemType = static_cast<AbstractGalleryModel::ItemType>(sourceModel()->data(index, AbstractGalleryModel::ItemTypeRole).toInt());

    return itemType == AbstractGalleryModel::ItemType::Media;
}
