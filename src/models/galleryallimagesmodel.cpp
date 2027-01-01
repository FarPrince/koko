/*
 *  SPDX-FileCopyrightText: (C) 2021 Mikel Johnson <mikel5764@gmail.com>
 *  SPDX-FileCopyrightText: 2025 Oliver Beard <olib141@outlook.com>
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include <QMimeDatabase>
#include <QSqlQuery>

#include <KLocalizedString>

#include "imagestorage.h"

#include "galleryallimagesmodel.h"

GalleryAllImagesModel::GalleryAllImagesModel(QObject *parent)
    : AbstractGalleryModel(parent)
{
    connect(ImageStorage::instance(), &ImageStorage::storageModified, this, &GalleryAllImagesModel::populate);
    populate();
}

void GalleryAllImagesModel::setVideosOnly(bool videosOnly)
{
    if (m_videosOnly == videosOnly) {
        return;
    }
    m_videosOnly = videosOnly;
    populate();
    Q_EMIT videosOnlyChanged();
}

QString GalleryAllImagesModel::title() const
{
    return i18nc("@title", "Pictures");
}

QHash<int, QByteArray> GalleryAllImagesModel::roleNames() const
{
    QHash<int, QByteArray> roles = AbstractGalleryModel::roleNames();
    roles[PlaceRole] = "place";
    roles[FavoriteRole] = "favorite";
    roles[IsVideoRole] = "isVideo";
    roles[DurationTextRole] = "durationText";
    return roles;
}

QVariant GalleryAllImagesModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, CheckIndexOption::ParentIsInvalid | CheckIndexOption::IndexIsValid));

    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case ModifiedRole:
    case CreatedRole:
        if (entry.dateTime.isValid()) {
            return entry.dateTime;
        }
        break;
    case PlaceRole:
        return entry.place;
    case FavoriteRole:
        return entry.favorite;
    case ItemTypeRole:
        // Every one is a picture or a video. Asking the file item would look at the disk, once
        // for each of them when the list is sorted.
        return ItemType::Media;
    case IsVideoRole:
        return entry.fileItem.mimetype().startsWith(QLatin1String("video/"));
    case DurationTextRole:
        // Duration is not stored in the database; left empty until a provider exists
        return QString();
    default:
        break;
    }
    return dataFromFileItem(entry.fileItem, role);
}

int GalleryAllImagesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

void GalleryAllImagesModel::populate()
{
    QList<Entry> entries;

    QSqlQuery query;
    query.prepare(QStringLiteral("SELECT files.url, files.dateTime, files.favorite, locations.city, locations.state, locations.country "
                                 "FROM files LEFT JOIN locations ON files.location = locations.id "
                                 "ORDER BY files.dateTime DESC"));
    if (query.exec()) {
        const QMimeDatabase mimeTypes;
        while (query.next()) {
            // By name only: opening every file to sniff it would be slow
            if (m_videosOnly && !mimeTypes.mimeTypeForFile(query.value(0).toString(), QMimeDatabase::MatchExtension).name().startsWith(QLatin1String("video/"))) {
                continue;
            }
            Entry entry;
            entry.fileItem = KFileItem(QUrl(QStringLiteral("file://") + query.value(0).toString()));
            entry.dateTime = QDateTime::fromString(query.value(1).toString(), Qt::ISODate);
            entry.favorite = query.value(2).toInt() != 0;

            const QString city = query.value(3).toString();
            const QString state = query.value(4).toString();
            const QString country = query.value(5).toString();
            const QString area = !city.isEmpty() ? city : state;
            if (!area.isEmpty() && !country.isEmpty()) {
                entry.place = area + QStringLiteral(", ") + country;
            } else {
                entry.place = !area.isEmpty() ? area : country;
            }
            entries << entry;
        }
    }

    beginResetModel();
    m_entries = entries;
    endResetModel();
}
