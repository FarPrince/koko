/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "galleryplacesmodel.h"

#include <algorithm>
#include <cmath>

#include <QDebug>
#include <QFile>
#include <QPointer>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUrl>
#include <QVariantMap>

#include <exiv2/exiv2.hpp>

#include <KFileItem>
#include <KLocalizedString>

#include "imagestorage.h"

using namespace Qt::StringLiterals;

namespace
{
double gpsCoordinate(const Exiv2::ExifData &data, const char *name)
{
    auto it = data.findKey(Exiv2::ExifKey(name));
    if (it == data.end() || it->count() != 3) {
        return 0.0;
    }

    double result = 0.0;
    const double divisors[3] = {1.0, 60.0, 3600.0};
    for (int i = 0; i < 3; ++i) {
        const auto rational = it->toRational(i);
        if (rational.second == 0) {
            return i == 0 ? 0.0 : result;
        }
        result += (double(rational.first) / double(rational.second)) / divisors[i];
    }
    return result;
}

QString gpsRef(const Exiv2::ExifData &data, const char *name)
{
    auto it = data.findKey(Exiv2::ExifKey(name));
    if (it == data.end()) {
        return {};
    }
    return QString::fromStdString(it->toString());
}

bool readPosition(const QString &path, double &latitude, double &longitude)
{
    try {
        const QByteArray encoded = QFile::encodeName(path);
        auto image = Exiv2::ImageFactory::open(std::string(encoded.constData(), encoded.size()));
        if (!image) {
            return false;
        }
        image->readMetadata();
        const Exiv2::ExifData &data = image->exifData();
        if (data.empty()) {
            return false;
        }

        latitude = gpsCoordinate(data, "Exif.GPSInfo.GPSLatitude");
        longitude = gpsCoordinate(data, "Exif.GPSInfo.GPSLongitude");
        if (gpsRef(data, "Exif.GPSInfo.GPSLatitudeRef").startsWith(u'S')) {
            latitude = -latitude;
        }
        if (gpsRef(data, "Exif.GPSInfo.GPSLongitudeRef").startsWith(u'W')) {
            longitude = -longitude;
        }
        return latitude != 0.0 || longitude != 0.0;
    } catch (...) {
        return false;
    }
}
}

// GeoPhotoIndex

GeoPhotoIndex *GeoPhotoIndex::instance()
{
    static GeoPhotoIndex index;
    return &index;
}

GeoPhotoIndex::GeoPhotoIndex(QObject *parent)
    : QObject(parent)
{
    connect(ImageStorage::instance(), &ImageStorage::storageModified, this, &GeoPhotoIndex::refresh);
    connect(ImageStorage::instance(), &ImageStorage::positionDropped, this, [this](const QString &path) {
        m_positions.remove(path);
    });

    QSqlQuery query;
    if (query.exec(u"SELECT url, latitude, longitude, valid FROM positions"_s)) {
        while (query.next()) {
            m_positions.insert(query.value(0).toString(), Position{query.value(3).toBool(), query.value(1).toDouble(), query.value(2).toDouble()});
        }
    }
    refresh();
}

GeoPhotoIndex::~GeoPhotoIndex()
{
    if (m_thread) {
        m_thread->wait();
    }
}

const QList<GeoPhotoIndex::Photo> &GeoPhotoIndex::photos() const
{
    return m_photos;
}

bool GeoPhotoIndex::busy() const
{
    return m_thread != nullptr;
}

void GeoPhotoIndex::refresh()
{
    if (m_thread) {
        m_rescanQueued = true;
        return;
    }

    // Everything touching the database happens here, on the main thread
    m_known.clear();
    m_known = ImageStorage::instance()->allImages();

    m_placeNames.clear();
    QSqlQuery query;
    query.prepare(u"SELECT files.url, locations.city, locations.state, locations.country FROM files, locations WHERE files.location = locations.id"_s);
    if (query.exec()) {
        while (query.next()) {
            const QString city = query.value(1).toString();
            const QString state = query.value(2).toString();
            const QString country = query.value(3).toString();
            QString name = city.isEmpty() ? state : city;
            if (!country.isEmpty()) {
                name = name.isEmpty() ? country : name + u", "_s + country;
            }
            m_placeNames.insert(query.value(0).toString(), name);
        }
    }

    QStringList todo;
    for (const QString &path : std::as_const(m_known)) {
        if (!m_positions.contains(path)) {
            todo << path;
        }
    }

    if (todo.isEmpty()) {
        rebuildPhotos();
        return;
    }

    m_thread = QThread::create([this, todo]() {
        Exiv2::LogMsg::setLevel(Exiv2::LogMsg::mute);
        QHash<QString, Position> found;
        for (const QString &path : todo) {
            Position pos;
            pos.valid = readPosition(path, pos.latitude, pos.longitude);
            found.insert(path, pos);
        }
        QMetaObject::invokeMethod(
            this,
            [this, found]() {
                QSqlDatabase db = QSqlDatabase::database();
                db.transaction();
                QSqlQuery save;
                save.prepare(u"INSERT OR REPLACE INTO positions (url, latitude, longitude, valid) VALUES (?, ?, ?, ?)"_s);
                for (auto it = found.constBegin(); it != found.constEnd(); ++it) {
                    m_positions.insert(it.key(), it.value());
                    save.addBindValue(it.key());
                    save.addBindValue(it.value().latitude);
                    save.addBindValue(it.value().longitude);
                    save.addBindValue(int(it.value().valid));
                    save.exec();
                }
                db.commit();
                QThread *thread = m_thread;
                m_thread = nullptr;
                if (thread) {
                    thread->wait();
                    thread->deleteLater();
                }
                Q_EMIT busyChanged();
                rebuildPhotos();
                if (m_rescanQueued) {
                    m_rescanQueued = false;
                    refresh();
                }
            },
            Qt::QueuedConnection);
    });
    m_thread->start();
    Q_EMIT busyChanged();
}

void GeoPhotoIndex::rebuildPhotos()
{
    m_photos.clear();
    for (const QString &path : std::as_const(m_known)) {
        const Position pos = m_positions.value(path);
        if (!pos.valid) {
            continue;
        }
        Photo photo;
        photo.path = path;
        photo.latitude = pos.latitude;
        photo.longitude = pos.longitude;
        photo.place = m_placeNames.value(path);
        m_photos << photo;
    }
    Q_EMIT changed();
}

// GalleryPlacesModel

GalleryPlacesModel::GalleryPlacesModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(GeoPhotoIndex::instance(), &GeoPhotoIndex::changed, this, &GalleryPlacesModel::rebuild);
    connect(GeoPhotoIndex::instance(), &GeoPhotoIndex::busyChanged, this, &GalleryPlacesModel::busyChanged);
    rebuild();
}

GalleryPlacesModel::Grouping GalleryPlacesModel::grouping() const
{
    return m_grouping;
}

void GalleryPlacesModel::setGrouping(Grouping grouping)
{
    if (m_grouping == grouping) {
        return;
    }
    m_grouping = grouping;
    rebuild();
    Q_EMIT groupingChanged();
}

double GalleryPlacesModel::clusterZoom() const
{
    return m_zoom;
}

void GalleryPlacesModel::setClusterZoom(double zoom)
{
    // Rebuild only when crossing to another whole zoom level
    const bool needsRebuild = std::floor(zoom) != std::floor(m_zoom);
    if (qFuzzyCompare(1.0 + zoom, 1.0 + m_zoom)) {
        return;
    }
    m_zoom = zoom;
    if (needsRebuild && m_grouping == Clusters) {
        rebuild();
    }
    Q_EMIT clusterZoomChanged();
}

int GalleryPlacesModel::photoCount() const
{
    return GeoPhotoIndex::instance()->photos().size();
}

bool GalleryPlacesModel::busy() const
{
    return GeoPhotoIndex::instance()->busy();
}

QVariantMap GalleryPlacesModel::bounds() const
{
    QVariantMap result;
    const auto &photos = GeoPhotoIndex::instance()->photos();
    if (photos.isEmpty()) {
        result.insert(u"valid"_s, false);
        return result;
    }
    double minLat = 90, maxLat = -90, minLon = 180, maxLon = -180;
    for (const auto &photo : photos) {
        minLat = std::min(minLat, photo.latitude);
        maxLat = std::max(maxLat, photo.latitude);
        minLon = std::min(minLon, photo.longitude);
        maxLon = std::max(maxLon, photo.longitude);
    }
    result.insert(u"valid"_s, true);
    result.insert(u"minLatitude"_s, minLat);
    result.insert(u"maxLatitude"_s, maxLat);
    result.insert(u"minLongitude"_s, minLon);
    result.insert(u"maxLongitude"_s, maxLon);
    return result;
}

QHash<int, QByteArray> GalleryPlacesModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractListModel::roleNames();
    roles[NameRole] = "name";
    roles[LatitudeRole] = "latitude";
    roles[LongitudeRole] = "longitude";
    roles[CountRole] = "count";
    roles[PreviewRole] = "previewItem";
    roles[UrlsRole] = "urls";
    return roles;
}

QVariant GalleryPlacesModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::ParentIsInvalid | CheckIndexOption::IndexIsValid)) {
        return {};
    }

    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return entry.name;
    case LatitudeRole:
        return entry.latitude;
    case LongitudeRole:
        return entry.longitude;
    case CountRole:
        return entry.paths.size();
    case PreviewRole:
        return QVariant::fromValue(KFileItem(QUrl::fromLocalFile(entry.paths.first())));
    case UrlsRole: {
        QList<QUrl> urls;
        urls.reserve(entry.paths.size());
        for (const QString &path : entry.paths) {
            urls << QUrl::fromLocalFile(path);
        }
        return QVariant::fromValue(urls);
    }
    default:
        return {};
    }
}

int GalleryPlacesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

// A reset would throw every pin off the map and make it again, thumbnails and all. Pins that
// are still there stay, and only the difference is drawn.
void GalleryPlacesModel::update(const QList<Entry> &entries)
{
    if (m_grouping == Places) {
        const bool same = std::equal(m_entries.cbegin(), m_entries.cend(), entries.cbegin(), entries.cend());
        if (!same) {
            beginResetModel();
            m_entries = entries;
            endResetModel();
        }
        return;
    }

    // A pin is known by the picture it shows
    QHash<QString, qsizetype> wanted;
    for (qsizetype i = 0; i < entries.size(); ++i) {
        wanted.insert(entries.at(i).paths.first(), i);
    }
    for (int row = m_entries.size() - 1; row >= 0; --row) {
        const auto it = wanted.constFind(m_entries.at(row).paths.first());
        if (it == wanted.constEnd()) {
            beginRemoveRows({}, row, row);
            m_entries.removeAt(row);
            endRemoveRows();
            continue;
        }
        const Entry &entry = entries.at(it.value());
        if (!(m_entries.at(row) == entry)) {
            m_entries[row] = entry;
            Q_EMIT dataChanged(index(row), index(row), {NameRole, LatitudeRole, LongitudeRole, CountRole, UrlsRole});
        }
        wanted.erase(it);
    }
    if (wanted.isEmpty()) {
        return;
    }
    QList<qsizetype> added = wanted.values();
    std::sort(added.begin(), added.end());
    beginInsertRows({}, m_entries.size(), m_entries.size() + added.size() - 1);
    for (const qsizetype i : std::as_const(added)) {
        m_entries << entries.at(i);
    }
    endInsertRows();
}

void GalleryPlacesModel::rebuild()
{
    struct Accum {
        double latSum = 0;
        double lonSum = 0;
        QStringList paths;
        QHash<QString, int> names;
    };

    const auto &photos = GeoPhotoIndex::instance()->photos();
    QHash<QString, Accum> groups;

    // Grid cell size in degrees: about 96 device independent pixels on a 256 pixel tile map
    const double cell = 360.0 / std::pow(2.0, std::floor(m_zoom)) * (96.0 / 256.0);

    for (const auto &photo : photos) {
        QString key;
        if (m_grouping == Clusters) {
            key = QString::number(std::floor(photo.latitude / cell)) + u':' + QString::number(std::floor(photo.longitude / cell));
        } else if (!photo.place.isEmpty()) {
            key = photo.place;
        } else {
            key = i18nc("@item:inlistbox Place name from rounded coordinates, %1 latitude %2 longitude", "%1°, %2°", QString::number(photo.latitude, 'f', 1), QString::number(photo.longitude, 'f', 1));
        }

        Accum &acc = groups[key];
        acc.latSum += photo.latitude;
        acc.lonSum += photo.longitude;
        acc.paths << photo.path;
        if (!photo.place.isEmpty()) {
            acc.names[photo.place]++;
        }
    }

    QList<Entry> entries;
    entries.reserve(groups.size());
    for (auto it = groups.constBegin(); it != groups.constEnd(); ++it) {
        Entry entry;
        entry.paths = it->paths;
        entry.latitude = it->latSum / it->paths.size();
        entry.longitude = it->lonSum / it->paths.size();

        if (m_grouping == Places) {
            entry.name = it.key();
        } else {
            int best = 0;
            for (auto n = it->names.constBegin(); n != it->names.constEnd(); ++n) {
                if (n.value() > best) {
                    best = n.value();
                    entry.name = n.key();
                }
            }
        }
        entries << entry;
    }

    sortEntries(entries);
    update(entries);
    Q_EMIT photoCountChanged();
}

void GalleryPlacesModel::sortEntries(QList<Entry> &entries) const
{
    // Haversine of the angle between a place and the origin, which grows with the distance
    const auto distance = [this](const Entry &entry) {
        const auto radians = [](double degrees) {
            return degrees * M_PI / 180.0;
        };
        const double latitude = std::sin(radians(entry.latitude - m_originLatitude) / 2);
        const double longitude = std::sin(radians(entry.longitude - m_originLongitude) / 2);
        return latitude * latitude + std::cos(radians(entry.latitude)) * std::cos(radians(m_originLatitude)) * longitude * longitude;
    };
    std::sort(entries.begin(), entries.end(), [this, &distance](const Entry &a, const Entry &b) {
        if (m_grouping == Clusters) {
            return a.paths.size() > b.paths.size();
        }
        if (m_hasOrigin) {
            return distance(a) < distance(b);
        }
        return a.name.localeAwareCompare(b.name) < 0;
    });
}

void GalleryPlacesModel::sortFrom(double latitude, double longitude)
{
    m_hasOrigin = true;
    m_originLatitude = latitude;
    m_originLongitude = longitude;

    QList<Entry> entries = m_entries;
    sortEntries(entries);
    const bool same = std::equal(entries.cbegin(), entries.cend(), m_entries.cbegin(), [](const Entry &a, const Entry &b) {
        return a.name == b.name;
    });
    if (!same) {
        beginResetModel();
        m_entries = entries;
        endResetModel();
    }
}
