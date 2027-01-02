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
            if (QNetworkReply *reply = m_replies.take(tile)) {
                reply->abort();
            }
        });
    }
}

bool MapTileSource::wanted(const MapTile &tile) const
{
    QMutexLocker lock(&m_mutex);
    return m_wanted.contains(tile);
}

void MapTileSource::finish(const MapTile &tile, const QImage &image, bool offline)
{
    {
        QMutexLocker lock(&m_mutex);
        if (!m_wanted.remove(tile)) {
            return;
        }
    }
    Q_EMIT finished(tile, image, offline);
}

void MapTileSource::draw(const MapTile &tile)
{
    if (wanted(tile)) {
        finish(tile, worldMap().render(tile.z, tile.x, tile.y, s_localTileSide), false);
    }
}

void MapTileSource::decode(const MapTile &tile, const QByteArray &data)
{
    if (wanted(tile)) {
        QImage image = QImage::fromData(data);
        image.convertTo(QImage::Format_RGB32); // what the graphics card is given
        finish(tile, image, false);
    }
}

void MapTileSource::fetch(const MapTile &tile)
{
    if (m_replies.contains(tile) || !wanted(tile)) {
        return;
    }
    if (!m_manager) {
        m_manager = new QNetworkAccessManager(m_network);
        auto cache = new QNetworkDiskCache(m_manager);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/maptiles"_s);
        cache->setMaximumCacheSize(s_diskCacheBytes);
        m_manager->setCache(cache);
    }

    QNetworkRequest request(QUrl(u"https://tile.openstreetmap.org/%1/%2/%3.png"_s.arg(tile.z).arg(tile.x).arg(tile.y)));
    // OpenStreetMap asks each program to say what it is, and to keep the tiles it has had
    request.setHeader(QNetworkRequest::UserAgentHeader, u"KokoGallery/%1"_s.arg(QStringLiteral(KOKO_VERSION_STRING)));
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    request.setTransferTimeout(20000);

    QNetworkReply *reply = m_manager->get(request);
    m_replies.insert(tile, reply);
    connect(reply, &QNetworkReply::finished, m_network, [this, tile, reply] {
        reply->deleteLater();
        if (m_replies.value(tile) != reply) {
            return; // cancelled
        }
        m_replies.remove(tile);
        if (reply->error() != QNetworkReply::NoError) {
            const bool answered = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
            finish(tile, {}, !answered);
            return;
        }
        m_pool.start([this, tile, data = reply->readAll()] {
            decode(tile, data);
        });
    });
}

#include "moc_maptiles.cpp"
