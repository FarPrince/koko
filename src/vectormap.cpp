/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "vectormap.h"

#include <QFont>
#include <QPainter>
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

QPainterPath toPath(const Feature &feature, double extent)
{
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    int x = 0;
    int y = 0;
    const auto &g = feature.geometry;
    for (qsizetype i = 0; i < g.size();) {
        const quint32 command = g.at(i) & 7;
        const quint32 count = g.at(i) >> 3;
        ++i;
        if (command == 7) {
            path.closeSubpath();
            continue;
        }
        for (quint32 n = 0; n < count && i + 1 < g.size(); ++n, i += 2) {
            x += int(g.at(i) >> 1) ^ -int(g.at(i) & 1);
            y += int(g.at(i + 1) >> 1) ^ -int(g.at(i + 1) & 1);
            const QPointF point(x / extent, y / extent);
            command == 1 ? path.moveTo(point) : path.lineTo(point);
        }
    }
    return path;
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
    Header header;
    if (!readHeader(m_file.read(127), header)) {
        return;
    }
    m_leafOffset = header.leafOffset;
    m_dataOffset = header.dataOffset;
    m_gzipDirectories = header.gzipDirectories;
    m_gzipTiles = header.tileCompression == 2;
    m_maxZoom = header.maxZoom;
    m_root = directory(read(header.rootOffset, header.rootLength), m_gzipDirectories);
    m_valid = !m_root.isEmpty();
}

bool VectorMap::readHeader(const QByteArray &bytes, Header &header)
{
    // Version 3, with directories and tiles either plain or gzipped
    if (bytes.size() < 127 || !bytes.startsWith("PMTiles") || bytes.at(7) != 3 || uchar(bytes.at(97)) > 2 || uchar(bytes.at(98)) > 2) {
        return false;
    }
    const auto number = [&bytes](int at) {
        return qFromLittleEndian<quint64>(bytes.constData() + at);
    };
    header.rootOffset = number(8);
    header.rootLength = number(16);
    header.leafOffset = number(40);
    header.dataOffset = number(56);
    header.gzipDirectories = bytes.at(97) == 2;
    header.tileCompression = bytes.at(98);
    header.tileType = bytes.at(99);
    header.maxZoom = std::min<int>(uchar(bytes.at(101)), 14);
    return true;
}

quint64 VectorMap::tilesUpTo(int zoom)
{
    quint64 count = 0;
    for (int z = 0; z <= zoom; ++z) {
        count += quint64(1) << (2 * z);
    }
    return count;
}

QByteArray VectorMap::archiveStart(const Header &source, const QList<Entry> &entries, int maxZoom, quint64 dataLength)
{
    QByteArray root;
    const auto varint = [&root](quint64 value) {
        while (value >= 0x80) {
            root += char(value | 0x80);
            value >>= 7;
        }
        root += char(value);
    };
    varint(entries.size());
    quint64 id = 0;
    for (const Entry &entry : entries) {
        varint(entry.id - id);
        id = entry.id;
    }
    for (const Entry &entry : entries) {
        varint(entry.run);
    }
    for (const Entry &entry : entries) {
        varint(entry.length);
    }
    for (const Entry &entry : entries) {
        varint(entry.offset + 1);
    }

    QByteArray header(127, '\0');
    std::memcpy(header.data(), "PMTiles", 7);
    header[7] = 3;
    const auto number = [&header](int at, quint64 value) {
        qToLittleEndian<quint64>(value, header.data() + at);
    };
    const quint64 dataOffset = 127 + root.size();
    number(8, 127);
    number(16, root.size());
    number(24, dataOffset); // no metadata
    number(40, dataOffset); // no further directories
    number(56, dataOffset);
    number(64, dataLength);
    header[97] = 1;
    header[98] = source.tileCompression;
    header[99] = source.tileType;
    header[101] = char(maxZoom);
    return header + root;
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

QList<VectorMap::Entry> VectorMap::directory(const QByteArray &bytes, bool gzipped)
{
    const QByteArray data = gzipped ? gunzip(bytes) : bytes;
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
            entries = directory(read(m_leafOffset + entry.offset, entry.length), m_gzipDirectories);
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
                const QPainterPath at = toPath(feature, extent);
                QString text = property("name:en");
                if (text.isEmpty()) {
                    text = property("name");
                }
                const QPointF point(at.elementAt(0).x, at.elementAt(0).y);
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
            tile.shapes << Shape{shape, toPath(feature, extent)};
        }
    }
    std::stable_sort(tile.shapes.begin(), tile.shapes.end(), [](const Shape &a, const Shape &b) {
        return a.kind < b.kind;
    });
    return tile;
}

const VectorMap::Tile *VectorMap::tile(int z, int x, int y)
{
    const quint64 id = tileId(z, x, y);
    if (Tile *cached = m_tiles.object(id)) {
        return cached;
    }
    const QByteArray data = tileData(z, x, y);
    if (data.isEmpty()) {
        return nullptr;
    }
    Tile *decoded = new Tile(decode(data));
    m_tiles.insert(id, decoded);
    return m_tiles.object(id);
}

QImage VectorMap::render(int z, int x, int y, int size)
{
    QMutexLocker lock(&m_mutex);
    if (!m_valid || z < 0 || z > 20 || x < 0 || y < 0 || x >= (1 << z) || y >= (1 << z) || size <= 0) {
        return {};
    }
    // Which tile of the archive covers this one, and what part of it this one is
    const int depth = std::min(z, m_maxZoom);
    const int parts = 1 << (z - depth);
    const int dx = x / parts;
    const int dy = y / parts;
    const Tile *data = tile(depth, dx, dy);
    if (!data) {
        return {};
    }

    QImage image(size, size, QImage::Format_RGB32);
    image.fill(QColor(0xaad3df)); // sea
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);

    const double scale = double(size) * parts;
    const QPointF origin(-(x % parts) * double(size), -(y % parts) * double(size));
    painter.save();
    painter.translate(origin);
    painter.scale(scale, scale);
    for (const Shape &shape : data->shapes) {
        const auto line = [&](QRgb colour, double width, Qt::PenStyle style = Qt::SolidLine) {
            QPen pen(QColor(colour), width, style, Qt::RoundCap, Qt::RoundJoin);
            pen.setCosmetic(true);
            painter.strokePath(shape.path, pen);
        };
        switch (shape.kind) {
        case Shape::Land:
            painter.fillPath(shape.path, QColor(0xf2efe9));
            // Hides the hairline between neighbouring polygons
            line(0xf2efe9, 1);
            break;
        case Shape::Green:
            painter.fillPath(shape.path, QColor(0xd3e8c3));
            break;
        case Shape::Water:
            painter.fillPath(shape.path, QColor(0xaad3df));
            break;
        case Shape::River:
            line(0xaad3df, 1.5);
            break;
        case Shape::Border:
            line(0x8d7f9e, 2);
            break;
        case Shape::RegionBorder:
            line(0xbdb3c8, 1, Qt::DashLine);
            break;
        case Shape::Highway:
            line(0xe8958f, 2.5);
            break;
        case Shape::Road:
            line(0xf0c078, 1.5);
            break;
        }
    }
    painter.restore();

    // Names from this tile and those around it, so that one crossing the edge is drawn on both sides
    struct Placed {
        QPointF at;
        const Label *label;
    };
    QList<Placed> labels;
    const int across = 1 << depth;
    QList<Tile> around; // copies: reading one tile may push another out of the cache
    around.reserve(9);
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (dy + oy < 0 || dy + oy >= across) {
                continue;
            }
            const Tile *next = tile(depth, (dx + ox + across) % across, dy + oy);
            if (!next) {
                continue;
            }
            around << *next;
            for (const Label &label : std::as_const(around.last().labels)) {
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
        font.setPixelSize(std::max(9, size / (country ? 34 : 40)));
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
        painter.strokePath(text, QPen(Qt::white, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.fillPath(text, QColor(country ? 0x4a3f5c : 0x333333));
    }
    return image;
}
