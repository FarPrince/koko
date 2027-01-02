/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "tilemap.h"

#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <QSGTexture>

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
constexpr double s_tileSide = 256;
constexpr double s_minimumZoom = 1;
constexpr double s_maximumZoom = 19;
// The installed map's detail ends long before this
constexpr int s_maximumLocalZoom = 12;
// An OpenStreetMap tile stands in for those this many levels further in, but no blurrier
constexpr int s_standInLevels = 3;
// A frame that hands over more than this takes too long
constexpr int s_uploadsPerFrame = 6;
constexpr qsizetype s_textureBytes = 128 * 1024 * 1024;
constexpr qint64 s_retryAfter = 15000;

struct Texture {
    std::unique_ptr<QSGTexture> texture;
    quint64 usedIn = 0; // frame
};

// Lives on the render thread and owns what the graphics card holds
class MapNode : public QSGNode
{
public:
    QHash<MapTile, std::shared_ptr<Texture>> textures;
    QSGSimpleRectNode background;
    QList<QSGSimpleTextureNode *> squares;
    quint64 frame = 0;

    MapNode()
    {
        background.setFlag(QSGNode::OwnedByParent, false);
        appendChildNode(&background);
    }

    ~MapNode() override
    {
        removeAllChildNodes();
        qDeleteAll(squares);
    }
};
}

TileMap::TileMap(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setClip(true);
    m_clock.start();

    m_requestTimer.setSingleShot(true);
    connect(&m_requestTimer, &QTimer::timeout, this, &TileMap::updateRequests);
    m_retryTimer.setSingleShot(true);
    m_retryTimer.setInterval(s_retryAfter + 1000);
    connect(&m_retryTimer, &QTimer::timeout, this, &TileMap::updateRequests);
    connect(MapTileSource::instance(), &MapTileSource::finished, this, &TileMap::tileFinished);
}

TileMap::~TileMap()
{
    for (auto it = m_tiles.cbegin(); it != m_tiles.cend(); ++it) {
        if (it->state == State::Loading) {
            MapTileSource::instance()->cancel(it.key());
        }
    }
}

double TileMap::zoomLevel() const
{
    return m_zoom;
}

void TileMap::setZoomLevel(double zoomLevel)
{
    setCamera(zoomLevel, m_x, m_y);
}

double TileMap::minimumZoomLevel() const
{
    // No further out than the world fills the height
    return std::max(s_minimumZoom, height() > 0 ? std::log2(height() / s_tileSide) : 0.0);
}

double TileMap::maximumZoomLevel() const
{
    return s_maximumZoom;
}

double TileMap::centerX() const
{
    return m_x;
}

double TileMap::centerY() const
{
    return m_y;
}

double TileMap::worldSize() const
{
    return s_tileSide * std::exp2(m_zoom);
}

QPointF TileMap::toWorld(double latitude, double longitude)
{
    // Web Mercator, which ends at this latitude
    const double radians = std::clamp(latitude, -85.05112878, 85.05112878) * M_PI / 180;
    return {(longitude + 180) / 360, (1 - std::asinh(std::tan(radians)) / M_PI) / 2};
}

double TileMap::centerLatitude() const
{
    return std::atan(std::sinh(M_PI * (1 - 2 * m_y))) * 180 / M_PI;
}

double TileMap::centerLongitude() const
{
    return m_x * 360 - 180;
}

void TileMap::centerOn(double latitude, double longitude)
{
    const QPointF world = toWorld(latitude, longitude);
    setCamera(m_zoom, world.x(), world.y());
}

void TileMap::pan(double dx, double dy)
{
    setCamera(m_zoom, m_x + dx / worldSize(), m_y + dy / worldSize());
}

void TileMap::zoomAround(double zoomLevel, double x, double y)
{
    const double zoom = std::clamp(zoomLevel, minimumZoomLevel(), s_maximumZoom);
    const double before = worldSize();
    const double after = s_tileSide * std::exp2(zoom);
    const double dx = x - width() / 2;
    const double dy = y - height() / 2;
    setCamera(zoom, m_x + dx / before - dx / after, m_y + dy / before - dy / after);
}

void TileMap::setCamera(double zoomLevel, double x, double y)
{
    if (!std::isfinite(zoomLevel) || !std::isfinite(x) || !std::isfinite(y)) {
        return;
    }
    zoomLevel = std::clamp(zoomLevel, minimumZoomLevel(), s_maximumZoom);
    // Not past the top or bottom of the world; sideways it goes round
    const double half = std::min(0.5, height() / 2 / (s_tileSide * std::exp2(zoomLevel)));
    y = std::clamp(y, half, 1 - half);
    x -= std::floor(x);

    if (zoomLevel == m_zoom && x == m_x && y == m_y) {
        return;
    }
    m_zoom = zoomLevel;
    m_x = x;
    m_y = y;
    scheduleRequests();
    update();
    Q_EMIT cameraChanged();
}

void TileMap::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() == oldGeometry.size()) {
        return;
    }
    Q_EMIT minimumZoomLevelChanged();
    setCamera(m_zoom, m_x, m_y);
    scheduleRequests();
    update();
}

void TileMap::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemVisibleHasChanged && value.boolValue) {
        scheduleRequests();
    }
    QQuickItem::itemChange(change, value);
}

int TileMap::tileZoom() const
{
    // Tiles are shown at 0.84 to 1.68 times their size, where their text can be read
    return std::clamp(int(std::floor(m_zoom + 0.25)), 0, int(s_maximumZoom));
}

QRect TileMap::tilesInView(int z) const
{
    const double side = worldSize() / (1 << z);
    const double left = m_x * worldSize() - width() / 2;
    const double top = m_y * worldSize() - height() / 2;
    const int last = (1 << z) - 1;
    const QPoint first(int(std::floor(left / side)), std::clamp(int(std::floor(top / side)), 0, last));
    return QRect(first, QPoint(int(std::ceil((left + width()) / side)) - 1, std::clamp(int(std::ceil((top + height()) / side)) - 1, 0, last)));
}

MapTile TileMap::wrapped(bool local, int z, int column, int row)
{
    const int across = 1 << z;
    return {local, z, ((column % across) + across) % across, row};
}

bool TileMap::has(const MapTile &tile) const
{
    const auto it = m_tiles.constFind(tile);
    return it != m_tiles.cend() && (it->state == State::Arrived || it->state == State::Shown);
}

void TileMap::scheduleRequests()
{
    // On the way through several zoom levels, ask only for those where the view stays a moment
    if (m_scheduledZoom != tileZoom()) {
        m_scheduledZoom = tileZoom();
        m_requestTimer.start(80);
    } else if (!m_requestTimer.isActive()) {
        m_requestTimer.start(16);
    }
}

void TileMap::updateRequests()
{
    if (width() <= 0 || height() <= 0 || !isVisible()) {
        return;
    }
    const int zoom = tileZoom();
    const int localZoom = std::min(zoom, s_maximumLocalZoom);
    const QRect view = tilesInView(zoom);

    QList<QPoint> spots;
    for (int row = view.top(); row <= view.bottom(); ++row) {
        for (int column = view.left(); column <= view.right(); ++column) {
            spots << QPoint(column, row);
        }
    }
    // From the middle outwards
    const QPointF middle(m_x * (1 << zoom) - 0.5, m_y * (1 << zoom) - 0.5);
    std::sort(spots.begin(), spots.end(), [&middle](const QPoint &a, const QPoint &b) {
        const QPointF toA = a - middle;
        const QPointF toB = b - middle;
        return QPointF::dotProduct(toA, toA) < QPointF::dotProduct(toB, toB);
    });

    QList<MapTile> needed;
    QSet<MapTile> seen;
    const auto need = [&](const MapTile &tile) {
        if (!seen.contains(tile)) {
            seen.insert(tile);
            needed << tile;
        }
    };
    for (const QPoint &spot : std::as_const(spots)) {
        const MapTile online = wrapped(false, zoom, spot.x(), spot.y());
        bool covered = has(online);
        for (int up = 1; !covered && !m_offline && up <= std::min(s_standInLevels, zoom); ++up) {
            covered = has({false, zoom - up, online.x >> up, online.y >> up});
        }
        // The installed map is there sooner than anything from the network
        if (!covered) {
            need({true, localZoom, online.x >> (zoom - localZoom), online.y >> (zoom - localZoom)});
        }
        need(online);
    }

    for (auto it = m_tiles.begin(); it != m_tiles.end();) {
        if (it->state == State::Loading && !seen.contains(it.key())) {
            MapTileSource::instance()->cancel(it.key());
            it = m_tiles.erase(it);
        } else {
            ++it;
        }
    }
    const qint64 now = m_clock.elapsed();
    for (const MapTile &tile : std::as_const(needed)) {
        const auto it = m_tiles.constFind(tile);
        if (it == m_tiles.cend() || (it->state == State::Failed && now - it->failedAt >= s_retryAfter)) {
            m_tiles.insert(tile, Loaded());
            MapTileSource::instance()->request(tile);
        }
    }
}

void TileMap::tileFinished(const MapTile &tile, const QImage &image, bool offline)
{
    const auto it = m_tiles.find(tile);
    if (it == m_tiles.end() || it->state != State::Loading) {
        return; // another map's
    }
    if (!tile.local && m_offline != offline) {
        m_offline = offline;
        scheduleRequests();
        update();
    }
    if (image.isNull()) {
        it->state = State::Failed;
        it->failedAt = m_clock.elapsed();
        m_retryTimer.start();
        return;
    }
    it->state = State::Arrived;
    it->image = image;
    update();
}

QSGNode *TileMap::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    if (width() <= 0 || height() <= 0) {
        delete oldNode;
        oldNode = nullptr;
    }
    auto node = static_cast<MapNode *>(oldNode);
    if (!node) {
        // What the last node had on the graphics card is gone
        m_tiles.removeIf([](const auto &entry) {
            return entry->state == State::Shown;
        });
        QMetaObject::invokeMethod(this, &TileMap::scheduleRequests, Qt::QueuedConnection);
        if (width() <= 0 || height() <= 0) {
            return nullptr;
        }
        node = new MapNode;
        node->background.setColor(QColor(0x31353f)); // the sea of the installed map
    }
    node->background.setRect(boundingRect());
    ++node->frame;

    int uploads = 0;
    bool more = false;
    const auto textureFor = [&](const MapTile &tile) -> QSGTexture * {
        if (const auto texture = node->textures.value(tile)) {
            texture->usedIn = node->frame;
            return texture->texture.get();
        }
        const auto it = m_tiles.find(tile);
        if (it == m_tiles.end() || it->state != State::Arrived) {
            return nullptr;
        }
        if (uploads >= s_uploadsPerFrame) {
            more = true;
            return nullptr;
        }
        ++uploads;
        auto texture = std::make_shared<Texture>();
        texture->texture.reset(window()->createTextureFromImage(it->image, QQuickWindow::TextureIsOpaque));
        texture->usedIn = node->frame;
        node->textures.insert(tile, texture);
        it->state = State::Shown;
        it->image = QImage();
        return texture->texture.get();
    };

    struct Square {
        QSGTexture *texture;
        QRectF rect;
    };
    // Rounded to a pixel, so that tiles at their own size stay sharp
    const double ratio = window()->effectiveDevicePixelRatio();
    const double left = std::round((m_x * worldSize() - width() / 2) * ratio) / ratio;
    const double top = std::round((m_y * worldSize() - height() / 2) * ratio) / ratio;
    // Adds what there is of a zoom level, and says if that is all of it
    const auto addLevel = [&](QList<Square> &squares, bool local, int z) {
        const double side = worldSize() / (1 << z);
        const QRect view = tilesInView(z);
        bool complete = true;
        for (int row = view.top(); row <= view.bottom(); ++row) {
            for (int column = view.left(); column <= view.right(); ++column) {
                if (QSGTexture *texture = textureFor(wrapped(local, z, column, row))) {
                    const QPointF from(column * side - left, row * side - top);
                    const QPointF to((column + 1) * side - left, (row + 1) * side - top);
                    squares << Square{texture, QRectF(from, to)};
                } else {
                    complete = false;
                }
            }
        }
        return complete;
    };
    // From the top down, until nothing below can show
    QList<QList<Square>> layers;
    const auto addKind = [&](bool local, int zoom, int levelsUp) {
        bool complete = addLevel(layers.emplace_back(), local, zoom);
        // Tiles of the levels further in, left from before zooming out
        for (int z = zoom + 1; !complete && z <= zoom + 2; ++z) {
            complete = addLevel(layers.emplace_back(), local, z);
        }
        for (int z = zoom - 1; !complete && z >= std::max(0, zoom - levelsUp); --z) {
            complete = addLevel(layers.emplace_back(), local, z);
        }
        return complete;
    };
    const int zoom = tileZoom();
    bool complete = false;
    if (m_offline) {
        // The installed map at the right zoom is better than an old tile enlarged
        complete = addLevel(layers.emplace_back(), false, zoom);
    } else {
        complete = addKind(false, zoom, s_standInLevels);
    }
    if (!complete) {
        addKind(true, std::min(zoom, s_maximumLocalZoom), s_maximumLocalZoom);
    }

    qsizetype used = 0;
    for (auto layer = layers.crbegin(); layer != layers.crend(); ++layer) {
        for (const Square &square : *layer) {
            if (used == node->squares.size()) {
                auto fresh = new QSGSimpleTextureNode;
                fresh->setFlag(QSGNode::OwnedByParent, false);
                fresh->setFiltering(QSGTexture::Linear);
                node->squares << fresh;
            }
            QSGSimpleTextureNode *child = node->squares.at(used++);
            if (child->texture() != square.texture) {
                child->setTexture(square.texture);
            }
            child->setRect(square.rect);
            if (!child->parent()) {
                node->appendChildNode(child);
            }
        }
    }
    while (node->squares.size() > used) {
        delete node->squares.takeLast(); // leaves its parent by itself
    }

    // Let go of what has not been seen for longest
    qsizetype bytes = 0;
    for (const auto &texture : std::as_const(node->textures)) {
        bytes += qsizetype(texture->texture->textureSize().width()) * texture->texture->textureSize().height() * 4;
    }
    if (bytes > s_textureBytes) {
        QList<std::pair<quint64, MapTile>> old;
        for (auto it = node->textures.cbegin(); it != node->textures.cend(); ++it) {
            if (it.value()->usedIn != node->frame) {
                old << std::pair(it.value()->usedIn, it.key());
            }
        }
        std::sort(old.begin(), old.end(), [](const auto &a, const auto &b) {
            return a.first < b.first;
        });
        for (const auto &[usedIn, tile] : std::as_const(old)) {
            if (bytes <= s_textureBytes * 3 / 4) {
                break;
            }
            const QSize size = node->textures.value(tile)->texture->textureSize();
            bytes -= qsizetype(size.width()) * size.height() * 4;
            node->textures.remove(tile);
            m_tiles.remove(tile);
        }
    }
    // Images that arrived after the view had moved on
    if (!more) {
        m_tiles.removeIf([](const auto &entry) {
            return entry->state == State::Arrived;
        });
    } else {
        QMetaObject::invokeMethod(this, &QQuickItem::update, Qt::QueuedConnection);
    }
    return node;
}

#include "moc_tilemap.cpp"
