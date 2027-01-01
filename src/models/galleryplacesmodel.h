/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QThread>
#include <QUrl>
#include <qqmlregistration.h>

/*!
 * Index of GPS positions of all pictures known to ImageStorage. Positions are
 * read from EXIF in a background thread and cached for the application lifetime.
 * Shared by every GalleryPlacesModel.
 */
class GeoPhotoIndex : public QObject
{
    Q_OBJECT

public:
    struct Photo {
        QString path;
        double latitude = 0;
        double longitude = 0;
        QString place;
    };

    static GeoPhotoIndex *instance();
    ~GeoPhotoIndex() override;

    const QList<Photo> &photos() const;
    bool busy() const;
    void refresh();

Q_SIGNALS:
    void changed();
    void busyChanged();

private:
    explicit GeoPhotoIndex(QObject *parent = nullptr);

    struct Position {
        bool valid = false;
        double latitude = 0;
        double longitude = 0;
    };

    void rebuildPhotos();

    QHash<QString, Position> m_positions; // cache by local path
    QHash<QString, QString> m_placeNames; // path -> "City, Country"
    QStringList m_known; // all picture paths
    QList<Photo> m_photos;
    QThread *m_thread = nullptr;
    bool m_rescanQueued = false;
};

/*!
 * Photos with a GPS position, either clustered on a grid that follows the map zoom
 * level (one row per map pin) or grouped by place name (one row per entry of a
 * places list).
 */
class GalleryPlacesModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(Grouping grouping READ grouping WRITE setGrouping NOTIFY groupingChanged)
    Q_PROPERTY(double clusterZoom READ clusterZoom WRITE setClusterZoom NOTIFY clusterZoomChanged)
    Q_PROPERTY(int photoCount READ photoCount NOTIFY photoCountChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    enum Grouping {
        Clusters, //!< Grid cells depending on clusterZoom
        Places, //!< One entry per place name
    };
    Q_ENUM(Grouping)

    enum Roles {
        NameRole = Qt::UserRole + 1,
        LatitudeRole,
        LongitudeRole,
        CountRole,
        PreviewRole, // KFileItem
        UrlsRole, // QList<QUrl>
    };
    Q_ENUM(Roles)

    explicit GalleryPlacesModel(QObject *parent = nullptr);

    Grouping grouping() const;
    void setGrouping(Grouping grouping);

    double clusterZoom() const;
    void setClusterZoom(double zoom);

    int photoCount() const;
    bool busy() const;

    //! Bounding box of all geotagged photos: minLatitude, maxLatitude, minLongitude, maxLongitude, valid
    Q_INVOKABLE QVariantMap bounds() const;

    //! Lists places nearest to this spot first
    Q_INVOKABLE void sortFrom(double latitude, double longitude);

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex &parent = {}) const override;

Q_SIGNALS:
    void groupingChanged();
    void clusterZoomChanged();
    void photoCountChanged();
    void busyChanged();

private:
    struct Entry {
        QString name;
        double latitude = 0;
        double longitude = 0;
        QStringList paths;
        bool operator==(const Entry &) const = default;
    };

    void rebuild();
    void update(const QList<Entry> &entries);
    void sortEntries(QList<Entry> &entries) const;

    bool m_hasOrigin = false;
    double m_originLatitude = 0;
    double m_originLongitude = 0;
    Grouping m_grouping = Clusters;
    double m_zoom = 2;
    QList<Entry> m_entries;
};
