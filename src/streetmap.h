/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

#include <memory>

/// A name to show over the map. It is kept apart from the tile's picture, so that it stays sharp at
/// every zoom level, and can give way to a more important one.
struct MapLabel {
    QPointF at; ///< in tile units, 0 to 1
    QString text;
    QImage image; ///< at the screen's resolution
    QPointF anchor; ///< where `at` is in the picture, in logical pixels from its top left
    QList<QRectF> boxes; ///< what no other name may cover, in logical pixels from `at`
    qint64 priority = 0;
};

/*!
 * OpenStreetMap's vector tiles, in the Shortbread schema, drawn in the colours of its standard map.
 * Names are the English ones where OpenStreetMap has them, and the local ones otherwise.
 * Safe to call from several threads.
 */
namespace StreetMap
{
/// The vector tiles end here; closer zoom levels are drawn from parts of these
constexpr int maximumDataZoom = 14;

struct Data;

//! `coarse` drops detail too fine to see when the tile is not shown much enlarged.
std::shared_ptr<const Data> decode(const QByteArray &bytes, bool coarse);

//! About how much memory the data takes
qsizetype size(const Data &data);

struct Drawn {
    QImage image;
    QList<MapLabel> labels;
};

/// The tile at zoom z, column x, row y, from the data of the tile that covers it. `ratio` is the
/// screen's device pixel ratio.
Drawn draw(const Data &data, int z, int x, int y, double ratio);
}
