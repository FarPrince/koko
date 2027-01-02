/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QCache>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QThread>
#include <QThreadPool>

#include <memory>

#include "streetmap.h"

class QNetworkAccessManager;
class QNetworkReply;

/// One square of the map, in the numbering OpenStreetMap uses
struct MapTile {
    bool local = false; ///< drawn from the installed world map, not fetched
    int z = 0;
    int x = 0;
    int y = 0;
    int ratio = 0; ///< the screen's device pixel ratio in percent, for OpenStreetMap's

    bool operator==(const MapTile &) const = default;
};

inline size_t qHash(const MapTile &tile, size_t seed = 0)
{
    return qHashMulti(seed, tile.local, tile.z, tile.x, tile.y, tile.ratio);
}

/*!
 * Gets map tiles ready in the background. OpenStreetMap's data is fetched, or read from the disk
 * cache, and drawn here, and so is the installed world map. Nothing but the finished image reaches the main thread.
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
    /// The installed map's names are part of its picture; others come beside it.
    void finished(const MapTile &tile, const QImage &image, const QList<MapLabel> &labels, bool offline);

private:
    explicit MapTileSource(QObject *parent);

    void fetch(const MapTile &tile);
    void decoded(const MapTile &source, const std::shared_ptr<const StreetMap::Data> &data);
    void drawStreets(const MapTile &tile, const std::shared_ptr<const StreetMap::Data> &data);
    void draw(const MapTile &tile);
    bool wanted(const MapTile &tile) const;
    void finish(const MapTile &tile, const QImage &image, bool offline, const QList<MapLabel> &labels = {});
    static MapTile dataTile(const MapTile &tile);

    mutable QMutex m_mutex;
    QHash<MapTile, int> m_wanted; ///< how many maps wait for each tile
    /// Data read lately, by the tile it covers: closer zoom levels are drawn from the same.
    /// Lives in m_thread, as all that fetches does
    QCache<MapTile, std::shared_ptr<const StreetMap::Data>> m_data{32 * 1024 * 1024};

    QThread m_thread;
    QObject *m_network = nullptr; ///< lives in m_thread, as does all below
    QNetworkAccessManager *m_manager = nullptr;
    QHash<MapTile, QNetworkReply *> m_replies; ///< by data tile
    QHash<MapTile, QList<MapTile>> m_waiting; ///< the tiles to draw from each reply
    QSet<MapTile> m_decoding; ///< data that has arrived and is being read

    QThreadPool m_pool;
};
