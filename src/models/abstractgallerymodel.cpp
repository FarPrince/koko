/*
 *  SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
 *  SPDX-FileCopyrightText: 2025 Oliver Beard <olib141@outlook.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "abstractgallerymodel.h"
#include "imagestorage.h"

AbstractGalleryModel::AbstractGalleryModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

AbstractGalleryModel::Status AbstractGalleryModel::status() const
{
    return Loaded;
}

bool AbstractGalleryModel::showingCollections() const
{
    return false;
}

QHash<int, QByteArray> AbstractGalleryModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractListModel::roleNames();
    roles[NameRole] = "name";
    roles[FileItemRole] = "fileItem";
    roles[ItemTypeRole] = "itemType";
    roles[MimeTypeRole] = "mimeType";
    roles[UrlRole] = "url";
    roles[FileCountRole] = "fileCount";
    roles[SizeRole] = "size";
    roles[ModifiedRole] = "modified";
    roles[CreatedRole] = "created";
    roles[AccessedRole] = "accessed";
    roles[AspectRole] = "aspect";
    return roles;
}

QVariant AbstractGalleryModel::dataFromFileItem(const KFileItem &fileItem, int role) const
{
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return fileItem.name();
    case FileItemRole:
        return fileItem;
    case ItemTypeRole:
        return fileItem.isDir() ? ItemType::Folder : ItemType::Media;
    case MimeTypeRole:
        return fileItem.mimetype();
    case UrlRole:
        return fileItem.url();
    case FileCountRole:
        return 0;
    case SizeRole:
        return fileItem.size();
    case ModifiedRole: {
        // The date the picture was taken, so every view groups and orders by the same one
        const QDateTime taken = ImageStorage::instance()->captureDate(fileItem.localPath());
        return taken.isValid() ? taken : fileItem.time(KFileItem::FileTimes::ModificationTime);
    }
    case CreatedRole:
        return fileItem.time(KFileItem::FileTimes::CreationTime);
    case AspectRole:
        return ImageStorage::instance()->aspectRatio(fileItem.localPath());
    case AccessedRole:
        return fileItem.time(KFileItem::FileTimes::AccessTime);
    default:
        return {};
    }
}
