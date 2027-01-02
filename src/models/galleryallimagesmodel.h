/*
 *  SPDX-FileCopyrightText: (C) 2021 Mikel Johnson <mikel5764@gmail.com>
 *  SPDX-FileCopyrightText: 2025 Oliver Beard <olib141@outlook.com>
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QDateTime>
#include <QList>
#include <qqmlregistration.h>

#include <KDirModel>

#include "abstractgallerymodel.h"

/*!
 * Model for all media (the "Pictures" view).
 *
 * Items are provided newest first. In addition to the base roles it exposes
 * the capture date (through ModifiedRole and CreatedRole, so that
 * GallerySortFilterProxyModel's Modified/Created sort modes sort by capture
 * date), a reverse-geocoded place name, favorite state and video information.
 */
class GalleryAllImagesModel : public AbstractGalleryModel
{
    Q_OBJECT
    QML_ELEMENT

    // Leaves out everything but videos
    Q_PROPERTY(bool videosOnly READ videosOnly WRITE setVideosOnly NOTIFY videosOnlyChanged)

public:
    enum PictureRoles {
        PlaceRole = AspectRole + 1, // "place": "City, Country" or empty
        FavoriteRole, // "favorite": bool
        IsVideoRole, // "isVideo": bool
        DurationTextRole, // "durationText": e.g. "0:42", empty when unknown
    };
    Q_ENUM(PictureRoles)

    explicit GalleryAllImagesModel(QObject *parent = nullptr);

    bool videosOnly() const
    {
        return m_videosOnly;
    }
    void setVideosOnly(bool videosOnly);

    QString title() const override;

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex &parent = {}) const override;

Q_SIGNALS:
    void videosOnlyChanged();

private:
    struct Entry {
        KFileItem fileItem;
        QDateTime dateTime;
        QString place;
        bool favorite = false;
        bool video = false;
    };
    static const QList<Entry> &library();

    void populate();

    QList<Entry> m_entries;
    bool m_videosOnly = false;
};
