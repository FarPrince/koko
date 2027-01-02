/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "vectormap.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QtEndian>

#include <zlib.h>

#include <algorithm>
#include <cstring>

using namespace Qt::StringLiterals;

namespace
{
QByteArray gunzip(const QByteArray &packed)
{
    z_stream stream = {};
    if (inflateInit2(&stream, 15 + 32) != Z_OK) {
        return {};
    }
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(packed.constData()));
    stream.avail_in = packed.size();

    QByteArray out;
    char buffer[65536];
    int status = Z_OK;
    while (status == Z_OK && out.size() < 64 * 1024 * 1024) {
        stream.next_out = reinterpret_cast<Bytef *>(buffer);
        stream.avail_out = sizeof(buffer);
        status = inflate(&stream, Z_NO_FLUSH);
        out.append(buffer, sizeof(buffer) - stream.avail_out);
    }
    inflateEnd(&stream);
    return status == Z_STREAM_END ? out : QByteArray();
}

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

// Position of a tile along the Hilbert curve the archive is ordered by
quint64 tileId(int z, quint64 x, quint64 y)
{
    quint64 id = 0;
    for (int i = 0; i < z; ++i) {
        id += quint64(1) << (2 * i);
    }
    for (quint64 s = (quint64(1) << z) / 2; s > 0; s /= 2) {
        const quint64 rx = (x & s) ? 1 : 0;
        const quint64 ry = (y & s) ? 1 : 0;
        id += s * s * ((3 * rx) ^ ry);
        if (ry == 0) {
            if (rx == 1) {
                x = s - 1 - x;
                y = s - 1 - y;
            }
            std::swap(x, y);
        }
    }
    return id;
}
}

VectorMap::VectorMap(const QString &file)
    : m_file(file)
{
    if (!m_file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray header = m_file.read(127);
    if (header.size() < 127 || !header.startsWith("PMTiles") || header.at(7) != 3) {
        return;
    }
    const auto number = [&header](int at) {
        return qFromLittleEndian<quint64>(header.constData() + at);
    };
    m_leafOffset = number(40);
    m_dataOffset = number(56);
    m_gzipDirectories = header.at(97) == 2;
    m_gzipTiles = header.at(98) == 2;
    m_maxZoom = std::min<int>(uchar(header.at(101)), 14);
    m_root = directory(read(number(8), number(16)));
    m_valid = !m_root.isEmpty() && uchar(header.at(97)) <= 2 && uchar(header.at(98)) <= 2;
}

bool VectorMap::isValid() const
{
    return m_valid;
}

QByteArray VectorMap::read(quint64 offset, quint64 length)
{
    if (length > 16 * 1024 * 1024 || !m_file.seek(qint64(offset))) {
        return {};
    }
    return m_file.read(qint64(length));
}

QList<VectorMap::Entry> VectorMap::directory(const QByteArray &packed) const
{
    const QByteArray data = m_gzipDirectories ? gunzip(packed) : packed;
    Reader in{QByteArrayView(data)};
    const quint64 count = in.varint();
    // Each entry takes at least four bytes
    if (count > quint64(data.size()) / 4) {
        return {};
    }
    QList<Entry> entries(qsizetype(count), Entry{});
    quint64 id = 0;
    for (Entry &entry : entries) {
        id += in.varint();
        entry.id = id;
    }
    for (Entry &entry : entries) {
        entry.run = quint32(in.varint());
    }
    for (Entry &entry : entries) {
        entry.length = quint32(in.varint());
    }
    for (qsizetype i = 0; i < entries.size(); ++i) {
        const quint64 value = in.varint();
        entries[i].offset = value == 0 && i > 0 ? entries.at(i - 1).offset + entries.at(i - 1).length : value - 1;
    }
    return entries;
}

QByteArray VectorMap::tileData(int z, int x, int y)
{
    const quint64 id = tileId(z, x, y);
    QList<Entry> entries = m_root;
    for (int depth = 0; depth < 4; ++depth) {
        const auto after = std::upper_bound(entries.cbegin(), entries.cend(), id, [](quint64 value, const Entry &entry) {
            return value < entry.id;
        });
        if (after == entries.cbegin()) {
            return {};
        }
        const Entry entry = *(after - 1);
        if (entry.run == 0) { // a further directory
            entries = directory(read(m_leafOffset + entry.offset, entry.length));
            continue;
        }
        if (id >= entry.id + entry.run) {
            return {};
        }
        const QByteArray data = read(m_dataOffset + entry.offset, entry.length);
        return m_gzipTiles ? gunzip(data) : data;
    }
    return {};
}

VectorMap::Tile VectorMap::decode(const QByteArray &data)
{
    Tile tile;
    Reader file{QByteArrayView(data)};
    while (!file.done()) {
        const quint64 field = file.varint();
        if (field != ((3 << 3) | 2)) {
            file.skip(field & 7);
            continue;
        }
        Reader layer(file.bytes());
        QByteArray name;
        QList<QByteArray> keys;
        QStringList values;
        QList<QByteArrayView> features;
        double extent = 4096;
        while (!layer.done()) {
            const quint64 key = layer.varint();
            switch (key >> 3) {
            case 1:
                name = layer.bytes().toByteArray();
                break;
            case 2:
                features << layer.bytes();
                break;
            case 3:
                keys << layer.bytes().toByteArray();
                break;
            case 4: {
                Reader value(layer.bytes());
                QString text;
                while (!value.done()) {
                    const quint64 type = value.varint();
                    if ((type >> 3) == 1) {
                        text = QString::fromUtf8(value.bytes());
                    } else if ((type >> 3) >= 4 && (type >> 3) <= 5) {
                        text = QString::number(value.varint());
                    } else {
                        value.skip(type & 7);
                    }
                }
                values << text;
                break;
            }
            case 5:
                extent = std::max<quint64>(1, layer.varint());
                break;
            default:
                layer.skip(key & 7);
            }
        }

        if (name != "earth" && name != "water" && name != "boundaries" && name != "roads" && name != "places" && name != "landuse") {
            continue;
        }
        for (const QByteArrayView &bytes : std::as_const(features)) {
            Reader in(bytes);
            Feature feature;
            while (!in.done()) {
                const quint64 key = in.varint();
                if ((key >> 3) == 3) {
                    feature.type = int(in.varint());
                } else if ((key >> 3) == 2 || (key >> 3) == 4) {
                    Reader packed(in.bytes());
                    auto &list = (key >> 3) == 2 ? feature.tags : feature.geometry;
                    while (!packed.done()) {
                        list << quint32(packed.varint());
                    }
                } else {
                    in.skip(key & 7);
                }
            }
            const auto property = [&](const char *wanted) {
                for (qsizetype i = 0; i + 1 < feature.tags.size(); i += 2) {
                    if (feature.tags.at(i) < keys.size() && keys.at(feature.tags.at(i)) == wanted && feature.tags.at(i + 1) < values.size()) {
                        return values.at(feature.tags.at(i + 1));
                    }
                }
                return QString();
            };
            const QString kind = property("kind");

            if (name == "places") {
                if (feature.type != 1 || feature.geometry.size() < 3) {
                    continue;
                }
                const auto at = toLines<Shape::Line>(feature, extent);
                if (at.isEmpty()) {
                    continue;
                }
                QString text = property("name:en");
                if (text.isEmpty()) {
                    text = property("name");
                }
                const QPointF point = at.first().points.first();
                // A point in a tile's margin belongs to the tile next to it
                if (!text.isEmpty() && point.x() >= 0 && point.x() < 1 && point.y() >= 0 && point.y() < 1) {
                    tile.labels << Label{point, text, kind, property("population_rank").toInt()};
                }
                continue;
            }

            Shape::Kind shape;
            if (feature.type == 3 && name == "earth") {
                shape = Shape::Land;
            } else if (feature.type == 3 && name == "landuse" && (kind == "park"_L1 || kind == "forest"_L1 || kind == "national_park"_L1 || kind == "nature_reserve"_L1)) {
                shape = Shape::Green;
            } else if (feature.type == 3 && name == "water") {
                shape = Shape::Water;
            } else if (feature.type == 2 && name == "water") {
                shape = Shape::River;
            } else if (feature.type == 2 && name == "boundaries") {
                shape = kind == "country"_L1 ? Shape::Border : Shape::RegionBorder;
            } else if (feature.type == 2 && name == "roads" && (kind == "highway"_L1 || kind == "major_road"_L1)) {
                shape = kind == "highway"_L1 ? Shape::Highway : Shape::Road;
            } else {
                continue;
            }
            Shape entry{shape, toLines<Shape::Line>(feature, extent), {}};
            QPointF low(1e9, 1e9);
            QPointF high(-1e9, -1e9);
            for (const Shape::Line &line : std::as_const(entry.lines)) {
                for (const QPointF &point : line.points) {
                    low = QPointF(std::min(low.x(), point.x()), std::min(low.y(), point.y()));
                    high = QPointF(std::max(high.x(), point.x()), std::max(high.y(), point.y()));
                }
            }
            entry.bounds = QRectF(low, high);
            tile.shapes << entry;
        }
    }
    std::stable_sort(tile.shapes.begin(), tile.shapes.end(), [](const Shape &a, const Shape &b) {
        return a.kind < b.kind;
    });
    return tile;
}

std::shared_ptr<const VectorMap::Tile> VectorMap::tile(int z, int x, int y)
{
    const quint64 id = tileId(z, x, y);
    QByteArray data;
    {
        QMutexLocker lock(&m_mutex);
        if (const auto *cached = m_tiles.object(id)) {
            return *cached;
        }
        data = tileData(z, x, y);
    }
    if (data.isEmpty()) {
        return nullptr;
    }
    // Two threads may decode the same tile at once, which is harmless and rare
    const auto decoded = std::make_shared<const Tile>(decode(data));
    QMutexLocker lock(&m_mutex);
    m_tiles.insert(id, new std::shared_ptr<const Tile>(decoded));
    return decoded;
}

QImage VectorMap::render(int z, int x, int y, int size)
{
    if (!m_valid || z < 0 || z > 20 || x < 0 || y < 0 || x >= (1 << z) || y >= (1 << z) || size <= 0) {
        return {};
    }
    // Which tile of the archive covers this one, and what part of it this one is
    const int depth = std::min(z, m_maxZoom);
    const int parts = 1 << (z - depth);
    const int dx = x / parts;
    const int dy = y / parts;
    const std::shared_ptr<const Tile> data = tile(depth, dx, dy);
    if (!data) {
        return {};
    }

    QImage image(size, size, QImage::Format_RGB32);
    image.fill(QColor(0x31353f)); // sea, in the colours of the Protomaps dark style
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);

    const double scale = double(size) * parts;
    const QPointF origin(-(x % parts) * double(size), -(y % parts) * double(size));
    // What can be seen, with room for the width of a line
    const QRectF seen = QRectF(image.rect()).adjusted(-4, -4, 4, 4);
    const auto onImage = [&](const QPointF &point) {
        return origin + point * scale;
    };
    for (const Shape &shape : data->shapes) {
        const QRectF bounds(onImage(shape.bounds.topLeft()), onImage(shape.bounds.bottomRight()));
        // Not intersects(): that finds nothing in a straight line, which has no area
        if (bounds.right() < seen.left() || bounds.left() > seen.right() || bounds.bottom() < seen.top() || bounds.top() > seen.bottom()) {
            continue;
        }
        // A speck, too small to see
        if (shape.kind != Shape::Land && bounds.width() < 1 && bounds.height() < 1) {
            continue;
        }

        // The archive has about eight points to a pixel, which cost time and cannot be seen
        QPainterPath path;
        path.setFillRule(Qt::OddEvenFill);
        // Every road of a tile can be one shape. Drawing lines a few at a time is much faster, as
        // the time to draw a path grows faster than its length.
        QList<QPainterPath> pieces;
        for (const Shape::Line &line : shape.lines) {
            if (shape.kind >= Shape::River && path.elementCount() > 40) {
                pieces << path;
                path = QPainterPath();
            }
            QPointF last;
            for (qsizetype i = 0; i < line.points.size(); ++i) {
                const QPointF point = onImage(line.points.at(i));
                if (i == 0) {
                    path.moveTo(point);
                } else if (std::abs(point.x() - last.x()) + std::abs(point.y() - last.y()) < 0.7 && i + 1 < line.points.size()) {
                    continue;
                } else {
                    path.lineTo(point);
                }
                last = point;
            }
            if (line.closed) {
                path.closeSubpath();
            }
        }
        pieces << path;

        // Plain joins: at two pixels wide round ones look the same and take longer
        const auto line = [&](QRgb colour, double width, Qt::PenStyle style = Qt::SolidLine) {
            const QPen pen(QColor(colour), width, style, style == Qt::SolidLine ? Qt::SquareCap : Qt::FlatCap, Qt::BevelJoin);
            for (const QPainterPath &piece : std::as_const(pieces)) {
                painter.strokePath(piece, pen);
            }
        };
        switch (shape.kind) {
        case Shape::Land:
            painter.fillPath(path, QColor(0x1f1f1f));
            // Hides the hairline between neighbouring polygons
            line(0x1f1f1f, 1);
            break;
        case Shape::Green:
            painter.fillPath(path, QColor(0x1c2421));
            break;
        case Shape::Water:
            painter.fillPath(path, QColor(0x31353f));
            break;
        case Shape::River:
            line(0x31353f, 1.5);
            break;
        case Shape::Border:
            line(0x5b6374, 2);
            break;
        case Shape::RegionBorder:
            line(0x454b59, 1, Qt::DashLine);
            break;
        case Shape::Highway:
            line(0x474747, 2.5);
            break;
        case Shape::Road:
            line(0x3d3d3d, 1.5);
            break;
        }
    }

    // Names from this tile and those around it, so that one crossing the edge is drawn on both sides
    struct Placed {
        QPointF at;
        const Label *label;
    };
    QList<Placed> labels;
    const int across = 1 << depth;
    QList<std::shared_ptr<const Tile>> around; // held while their labels are in use
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (dy + oy < 0 || dy + oy >= across) {
                continue;
            }
            const auto next = tile(depth, (dx + ox + across) % across, dy + oy);
            if (!next) {
                continue;
            }
            around << next;
            for (const Label &label : next->labels) {
                labels << Placed{origin + QPointF((label.at.x() + ox) * scale, (label.at.y() + oy) * scale), &label};
            }
        }
    }
    // Countries first, then the largest places. Every tile sorts alike, so neighbours agree.
    std::sort(labels.begin(), labels.end(), [](const Placed &a, const Placed &b) {
        const bool first = a.label->kind == "country"_L1;
        const bool second = b.label->kind == "country"_L1;
        if (first != second) {
            return first;
        }
        if (a.label->rank != b.label->rank) {
            return a.label->rank > b.label->rank;
        }
        return a.label->text < b.label->text;
    });

    QList<QRectF> taken;
    for (const Placed &placed : std::as_const(labels)) {
        const bool country = placed.label->kind == "country"_L1;
        QFont font;
        font.setPixelSize(std::max(11, size / (country ? 26 : 30)));
        font.setBold(country);
        const QFontMetricsF metrics(font);
        QRectF box = metrics.boundingRect(placed.label->text);
        box.moveCenter(placed.at);
        if (std::any_of(taken.cbegin(), taken.cend(), [&box](const QRectF &other) {
                return other.intersects(box);
            })) {
            continue;
        }
        taken << box.adjusted(-4, -2, 4, 2);
        if (!box.intersects(QRectF(image.rect()))) {
            continue;
        }
        QPainterPath text;
        text.addText(QPointF(box.left(), box.top() + metrics.ascent()), font, placed.label->text);
        painter.strokePath(text, QPen(QColor(0x212121), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.fillPath(text, QColor(country ? 0x8a8f9c : 0x7a7a7a));
    }
    return image;
}
