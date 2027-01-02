/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QThread>
#include <QThreadPool>

class QNetworkAccessManager;
class QNetworkReply;

/// One square of the map, in the numbering OpenStreetMap uses
struct MapTile {
    bool local = false; ///< drawn from the installed world map, not fetched
    int z = 0;
    int x = 0;
    int y = 0;

    bool operator==(const MapTile &) const = default;
};

inline size_t qHash(const MapTile &tile, size_t seed = 0)
{
    return qHashMulti(seed, tile.local, tile.z, tile.x, tile.y);
}

/*!
 * Gets map tiles ready in the background: OpenStreetMap's are fetched, or read from the disk cache,
 * and the installed world map's are drawn. Nothing but the finished image reaches the main thread.
 * Shared by every map. Use it from the main thread.
 */
class MapTileSource : public QObject
{
    Q_OBJECT

public:
    static MapTileSource *instance();
    ~MapTileSource() override;

    /// Every request ends in one finished() for the tile, unless it is cancelled
    void request(const MapTile &tile);
    void cancel(const MapTile &tile);

Q_SIGNALS:
    /// The image is null if the tile could not be had. `offline` says the server was not reached.
    void finished(const MapTile &tile, const QImage &image, bool offline);

private:
    explicit MapTileSource(QObject *parent);

    void fetch(const MapTile &tile);
    void decode(const MapTile &tile, const QByteArray &data);
    void draw(const MapTile &tile);
    bool wanted(const MapTile &tile) const;
    void finish(const MapTile &tile, const QImage &image, bool offline);

    mutable QMutex m_mutex;
    QHash<MapTile, int> m_wanted; ///< how many maps wait for each tile

    QThread m_thread;
    QObject *m_network = nullptr; ///< lives in m_thread, as does all below
    QNetworkAccessManager *m_manager = nullptr;
    QHash<MapTile, QNetworkReply *> m_replies;

    QThreadPool m_pool;
};
