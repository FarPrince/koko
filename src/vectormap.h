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

private:
    struct Entry {
        quint64 id;
        quint64 offset;
        quint32 length;
        quint32 run;
    };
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
    QList<Entry> directory(const QByteArray &packed) const;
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
