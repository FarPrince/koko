/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QByteArrayView>
#include <QList>
#include <QPointF>

#include <algorithm>

// Reading Mapbox Vector Tiles, shared by the two maps
namespace Mvt
{
// Just enough of Protocol Buffers to walk a message, never past its end
struct Reader {
    const uchar *at;
    const uchar *end;

    explicit Reader(QByteArrayView bytes)
        : at(reinterpret_cast<const uchar *>(bytes.data()))
        , end(at + bytes.size())
    {
    }

    bool done() const
    {
        return at >= end;
    }

    quint64 varint()
    {
        quint64 value = 0;
        for (int shift = 0; at < end && shift < 64; shift += 7) {
            const uchar byte = *at++;
            value |= quint64(byte & 0x7f) << shift;
            if (!(byte & 0x80)) {
                break;
            }
        }
        return value;
    }

    QByteArrayView bytes()
    {
        const quint64 length = std::min<quint64>(varint(), end - at);
        const QByteArrayView view(reinterpret_cast<const char *>(at), qsizetype(length));
        at += length;
        return view;
    }

    void skip(int wireType)
    {
        if (wireType == 0) {
            varint();
        } else if (wireType == 2) {
            bytes();
        } else {
            at += std::min<qsizetype>(wireType == 1 ? 8 : 4, end - at);
        }
    }
};

struct Feature {
    QList<quint32> tags;
    QList<quint32> geometry;
    int type = 0;
};

// The points of a feature, in tile units. A point feature gives one line with one point.
template<typename Line>
QList<Line> toLines(const Feature &feature, double extent)
{
    QList<Line> lines;
    int x = 0;
    int y = 0;
    const auto &g = feature.geometry;
    for (qsizetype i = 0; i < g.size();) {
        const quint32 command = g.at(i) & 7;
        const quint32 count = g.at(i) >> 3;
        ++i;
        if (command == 7) {
            if (!lines.isEmpty()) {
                lines.last().closed = true;
            }
            continue;
        }
        for (quint32 n = 0; n < count && i + 1 < g.size(); ++n, i += 2) {
            x += int(g.at(i) >> 1) ^ -int(g.at(i) & 1);
            y += int(g.at(i + 1) >> 1) ^ -int(g.at(i + 1) & 1);
            if (command == 1 || lines.isEmpty()) {
                lines << Line();
            }
            lines.last().points << QPointF(x / extent, y / extent);
        }
    }
    return lines;
}
}
