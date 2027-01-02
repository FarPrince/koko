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
        const double radians = std::clamp(pos.latitude, -85.05112878, 85.05112878) * M_PI / 180;
        photo.x = (pos.longitude + 180) / 360;
        photo.y = (1 - std::asinh(std::tan(radians)) / M_PI) / 2;
        photo.place = m_placeNames.value(path);
        m_photos << photo;
    }
    Q_EMIT changed();
}

// GalleryPlacesModel

GalleryPlacesModel::GalleryPlacesModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(GeoPhotoIndex::instance(), &GeoPhotoIndex::changed, this, [this] {
        rebuild();
        Q_EMIT photoCountChanged();
    });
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

void GalleryPlacesModel::setView(double zoom, double centerX, double centerY, double width, double height)
{
    if (!(width > 0) || !(height > 0)) {
        return;
    }
    const double worldSize = 256 * std::exp2(zoom);
    m_view = QRectF(centerX - width / 2 / worldSize, centerY - height / 2 / worldSize, width / worldSize, height / worldSize);

    const int level = int(std::floor(zoom));
    if (level != m_zoom) {
        m_zoom = level;
        if (m_grouping == Clusters) {
            buildClusters();
            showClustersInView();
        }
    } else if (m_grouping == Clusters && !m_covered.contains(m_view)) {
        showClustersInView();
    }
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
        return int(entry.photos.size());
    case PreviewRole:
        return QVariant::fromValue(KFileItem(QUrl::fromLocalFile(entry.firstPath)));
    default:
        return {};
    }
}

QList<QUrl> GalleryPlacesModel::urls(int row) const
{
    QList<QUrl> urls;
    if (row < 0 || row >= m_entries.size()) {
        return urls;
    }
    const auto &photos = GeoPhotoIndex::instance()->photos();
    urls.reserve(m_entries.at(row).photos.size());
    for (const int photo : m_entries.at(row).photos) {
        urls << QUrl::fromLocalFile(photos.at(photo).path);
    }
    return urls;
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
        wanted.insert(entries.at(i).firstPath, i);
    }
    for (int row = m_entries.size() - 1; row >= 0; --row) {
        const auto it = wanted.constFind(m_entries.at(row).firstPath);
        if (it == wanted.constEnd()) {
            beginRemoveRows({}, row, row);
            m_entries.removeAt(row);
            endRemoveRows();
            continue;
        }
        const Entry &entry = entries.at(it.value());
        if (!(m_entries.at(row) == entry)) {
            m_entries[row] = entry;
            Q_EMIT dataChanged(index(row), index(row), {NameRole, LatitudeRole, LongitudeRole, CountRole});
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
    if (m_grouping == Clusters) {
        buildClusters();
        showClustersInView();
        return;
    }

    const auto &photos = GeoPhotoIndex::instance()->photos();
    QHash<QString, QList<int>> groups;
    for (int i = 0; i < photos.size(); ++i) {
        const auto &photo = photos.at(i);
        groups[!photo.place.isEmpty() ? photo.place
                                      : i18nc("@item:inlistbox Place name from rounded coordinates, %1 latitude %2 longitude",
                                              "%1°, %2°",
                                              QString::number(photo.latitude, 'f', 1),
                                              QString::number(photo.longitude, 'f', 1))]
            << i;
    }

    QList<Entry> entries;
    entries.reserve(groups.size());
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        Entry entry;
        entry.name = it.key();
        entry.photos = it.value();
        entry.firstPath = photos.at(entry.photos.first()).path;
        for (const int photo : std::as_const(entry.photos)) {
            entry.latitude += photos.at(photo).latitude / entry.photos.size();
            entry.longitude += photos.at(photo).longitude / entry.photos.size();
        }
        entries << entry;
    }
    sortEntries(entries);
    update(entries);
}

void GalleryPlacesModel::buildClusters()
{
    m_clusters.clear();
    const auto &photos = GeoPhotoIndex::instance()->photos();

    // Squares of about 96 device independent pixels
    const double cells = std::exp2(m_zoom) * 256.0 / 96.0;
    QHash<std::pair<int, int>, int> clusterAt;
    for (int i = 0; i < photos.size(); ++i) {
        const auto &photo = photos.at(i);
        const std::pair cell(int(photo.x * cells), int(photo.y * cells));
        auto it = clusterAt.constFind(cell);
        if (it == clusterAt.cend()) {
            it = clusterAt.insert(cell, int(m_clusters.size()));
            m_clusters << Cluster();
        }
        Cluster &cluster = m_clusters[it.value()];
        cluster.x += photo.x;
        cluster.y += photo.y;
        cluster.photos << i;
    }
    for (Cluster &cluster : m_clusters) {
        cluster.x /= cluster.photos.size();
        cluster.y /= cluster.photos.size();
    }
}

void GalleryPlacesModel::showClustersInView()
{
    // Half a screen more on each side, so that a short drag finds the pins there
    m_covered = m_view.adjusted(-m_view.width() / 2, -m_view.height() / 2, m_view.width() / 2, m_view.height() / 2);

    const auto &photos = GeoPhotoIndex::instance()->photos();
    QList<Entry> entries;
    for (const Cluster &cluster : std::as_const(m_clusters)) {
        // The world repeats sideways
        const double x = cluster.x - std::floor(cluster.x - m_covered.left());
        if (x > m_covered.right() || cluster.y < m_covered.top() || cluster.y > m_covered.bottom()) {
            continue;
        }
        Entry entry;
        entry.photos = cluster.photos;
        entry.firstPath = photos.at(cluster.photos.first()).path;
        entry.latitude = std::atan(std::sinh(M_PI * (1 - 2 * cluster.y))) * 180 / M_PI;
        entry.longitude = cluster.x * 360 - 180;

        QHash<QString, int> names;
        int best = 0;
        for (const int photo : cluster.photos) {
            const QString &place = photos.at(photo).place;
            if (!place.isEmpty() && ++names[place] > best) {
                best = names.value(place);
                entry.name = place;
            }
        }
        entries << entry;
    }
    sortEntries(entries);
    update(entries);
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
            return a.photos.size() > b.photos.size();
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
