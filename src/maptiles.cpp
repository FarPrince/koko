/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "maptiles.h"
#include "vectormap.h"
#include "version.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace
{
constexpr qint64 s_diskCacheBytes = 500 * 1024 * 1024;
constexpr int s_localTileSide = 512;

VectorMap &worldMap()
{
    static VectorMap map(QStringLiteral(KOKO_WORLD_MAP));
    return map;
}
}

MapTileSource *MapTileSource::instance()
{
    static MapTileSource *instance = new MapTileSource(QCoreApplication::instance());
    return instance;
}

MapTileSource::MapTileSource(QObject *parent)
    : QObject(parent)
{
    // Leaves room for the interface, and for thumbnails being made at the same time
    m_pool.setMaxThreadCount(qBound(2, QThread::idealThreadCount() / 2, 8));
    m_pool.setThreadPriority(QThread::LowPriority);

    m_network = new QObject;
    m_network->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_network, &QObject::deleteLater);
    m_thread.setObjectName(u"MapTiles"_s);
    m_thread.start();
}

MapTileSource::~MapTileSource()
{
    {
        QMutexLocker lock(&m_mutex);
        m_wanted.clear();
    }
    m_thread.quit();
    m_thread.wait();
    m_pool.clear();
    m_pool.waitForDone();
}

void MapTileSource::request(const MapTile &tile)
{
    {
        QMutexLocker lock(&m_mutex);
        if (m_wanted[tile]++ > 0) {
            return; // on its way already
        }
    }
    if (tile.local) {
        m_pool.start([this, tile] {
            draw(tile);
        });
    } else {
        QMetaObject::invokeMethod(m_network, [this, tile] {
            fetch(tile);
        });
    }
}

void MapTileSource::cancel(const MapTile &tile)
{
    {
        QMutexLocker lock(&m_mutex);
        const auto it = m_wanted.find(tile);
        if (it == m_wanted.end() || --it.value() > 0) {
            return;
        }
        m_wanted.erase(it);
    }
    if (!tile.local) {
        QMetaObject::invokeMethod(m_network, [this, tile] {
            // Asked for again in the meantime: let it finish
            if (wanted(tile)) {
                return;
            }
            const MapTile source = dataTile(tile);
            const auto waiting = m_waiting.find(source);
            if (waiting == m_waiting.end()) {
                return;
            }
            waiting->removeAll(tile);
            if (waiting->isEmpty() && !m_decoding.contains(source)) {
                m_waiting.erase(waiting);
                if (QNetworkReply *reply = m_replies.take(source)) {
                    reply->abort();
                }
            }
        });
    }
}

bool MapTileSource::wanted(const MapTile &tile) const
{
    QMutexLocker lock(&m_mutex);
    return m_wanted.contains(tile);
}

void MapTileSource::finish(const MapTile &tile, const QImage &image, bool offline, const QList<MapLabel> &labels)
{
    {
        QMutexLocker lock(&m_mutex);
        if (!m_wanted.remove(tile)) {
            return;
        }
    }
    Q_EMIT finished(tile, image, labels, offline);
}

void MapTileSource::draw(const MapTile &tile)
{
    if (wanted(tile)) {
        finish(tile, worldMap().render(tile.z, tile.x, tile.y, s_localTileSide), false);
    }
}

MapTile MapTileSource::dataTile(const MapTile &tile)
{
    const int up = qMax(0, tile.z - StreetMap::maximumDataZoom);
    return {false, tile.z - up, tile.x >> up, tile.y >> up, 0};
}

void MapTileSource::drawStreets(const MapTile &tile, const std::shared_ptr<const StreetMap::Data> &data)
{
    if (wanted(tile)) {
        const StreetMap::Drawn drawn = StreetMap::draw(*data, tile.z, tile.x, tile.y, tile.ratio / 100.0);
        finish(tile, drawn.image, false, drawn.labels);
    }
}

void MapTileSource::fetch(const MapTile &tile)
{
    if (!wanted(tile)) {
        return;
    }
    const MapTile source = dataTile(tile);
    if (const auto *known = m_data.object(source)) {
        m_pool.start([this, tile, data = *known] {
            drawStreets(tile, data);
        });
        return;
    }
    QList<MapTile> &waiting = m_waiting[source];
    if (!waiting.contains(tile)) {
        waiting << tile;
    }
    if (m_replies.contains(source) || m_decoding.contains(source)) {
        return; // on its way already
    }
    if (!m_manager) {
        m_manager = new QNetworkAccessManager(m_network);
        auto cache = new QNetworkDiskCache(m_manager);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/vectortiles"_s);
        cache->setMaximumCacheSize(s_diskCacheBytes);
        m_manager->setCache(cache);
    }

    QNetworkRequest request(QUrl(u"https://vector.openstreetmap.org/shortbread_v1/%1/%2/%3.mvt"_s.arg(source.z).arg(source.x).arg(source.y)));
    // OpenStreetMap asks each program to say what it is, and to keep the tiles it has had
    request.setHeader(QNetworkRequest::UserAgentHeader, u"KokoGallery/%1"_s.arg(QStringLiteral(KOKO_VERSION_STRING)));
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    request.setTransferTimeout(20000);

    QNetworkReply *reply = m_manager->get(request);
    m_replies.insert(source, reply);
    connect(reply, &QNetworkReply::finished, m_network, [this, source, reply] {
        reply->deleteLater();
        if (m_replies.value(source) != reply) {
            return; // cancelled
        }
        m_replies.remove(source);
        if (reply->error() != QNetworkReply::NoError) {
            const bool answered = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
            for (const MapTile &tile : m_waiting.take(source)) {
                finish(tile, {}, !answered);
            }
            return;
        }
        // A tile with nothing in it comes as no bytes at all
        QByteArray body = reply->readAll();
        body.squeeze(); // unpacking leaves it with far more room than it needs
        m_decoding.insert(source);
        m_pool.start([this, source, bytes = std::move(body)] {
            // Closer in than the vector tiles go, small detail is enlarged and must be kept
            const auto data = StreetMap::decode(bytes, source.z < StreetMap::maximumDataZoom);
            QMetaObject::invokeMethod(m_network, [this, source, data] {
                decoded(source, data);
            });
        });
    });
}

void MapTileSource::decoded(const MapTile &source, const std::shared_ptr<const StreetMap::Data> &data)
{
    m_decoding.remove(source);
    // Not under m_mutex, which the main thread takes: making room frees a lot, which takes a while
    m_data.insert(source, new std::shared_ptr<const StreetMap::Data>(data), StreetMap::size(*data) + 1024);
    // Those asked for while it was being read are among them
    for (const MapTile &tile : m_waiting.take(source)) {
        m_pool.start([this, tile, data] {
            drawStreets(tile, data);
        });
    }
}

#include "moc_maptiles.cpp"
