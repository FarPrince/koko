/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QCache>
#include <QFile>
#include <QImage>
#include <QList>
#include <QMutex>
#include <QPainterPath>
#include <QString>

/*!
 * Draws map tiles from a PMTiles archive of Protomaps basemap vector tiles (Mapbox Vector Tile
 * format). Only what a country level map needs: land, water, borders, main roads and place names.
 * Safe to call from several threads.
 */
class VectorMap
{
public:
    explicit VectorMap(const QString &file);

    bool isValid() const;

    //! The tile at zoom z, column x, row y, as a square of the given size. Zooms beyond what the
    //! archive holds are drawn from its deepest tiles. Empty if the archive cannot be read.
    QImage render(int z, int x, int y, int size);

    //! One line of an archive's directory: tiles id to id + run - 1 share these bytes, or for a
    //! run of 0 they are listed in a further directory
    struct Entry {
        quint64 id;
        quint64 offset;
        quint32 length;
        quint32 run;
    };

    //! What the first 127 bytes of an archive say
    struct Header {
        quint64 rootOffset = 0;
        quint64 rootLength = 0;
        quint64 leafOffset = 0;
        quint64 dataOffset = 0;
        bool gzipDirectories = false;
        char tileCompression = 0;
        char tileType = 0;
        int maxZoom = 0;
    };
    static bool readHeader(const QByteArray &bytes, Header &header);
    static QList<Entry> directory(const QByteArray &bytes, bool gzipped);

    //! How many tiles there are from zoom 0 to this one, which is also the first id beyond it
    static quint64 tilesUpTo(int zoom);

    //! The start of an archive holding these tiles, ready for their data to be appended
    static QByteArray archiveStart(const Header &source, const QList<Entry> &entries, int maxZoom, quint64 dataLength);

private:
    struct Label {
        QPointF at; // in tile units, 0 to 1
        QString text;
        QString kind;
        int rank = 0;
    };
    struct Shape {
        enum Kind {
            Land,
            Green,
            Water,
            River,
            Border,
            RegionBorder,
            Highway,
            Road,
        };
        Kind kind;
        QPainterPath path; // in tile units, 0 to 1
    };
    struct Tile {
        QList<Shape> shapes;
        QList<Label> labels;
    };

    QByteArray read(quint64 offset, quint64 length);
    QByteArray tileData(int z, int x, int y);
    const Tile *tile(int z, int x, int y);
    static Tile decode(const QByteArray &data);

    QMutex m_mutex;
    QFile m_file;
    QList<Entry> m_root;
    QCache<quint64, Tile> m_tiles{128};
    quint64 m_leafOffset = 0;
    quint64 m_dataOffset = 0;
    int m_maxZoom = 0;
    bool m_gzipDirectories = false;
    bool m_gzipTiles = false;
    bool m_valid = false;
};
