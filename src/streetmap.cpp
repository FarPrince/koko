/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "streetmap.h"
#include "mvt.h"

#include <QCache>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHash>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <optional>

using namespace Qt::StringLiterals;

namespace
{
constexpr double s_tileSide = 256;
constexpr QRgb s_land = 0xf2efe9;
constexpr QRgb s_water = 0xaad3df;

struct Line {
    QList<QPointF> points; // in tile units, 0 to 1
    QRectF bounds;
    bool closed = false;
};

struct Area {
    QRgb colour = 0;
    int order = 0; // lower ones are drawn first
    QList<Line> lines;
};

enum class Road {
    // From the least to the most important, which is drawn on top
    Path,
    Track,
    Service,
    Rail,
    Minor,
    Tertiary,
    Secondary,
    Primary,
    Trunk,
    Motorway,
    Runway,
};

struct Way {
    Road road = Road::Minor;
    int level = 1; // 0 tunnel, 1 ground, 2 bridge
    QList<Line> lines;
};

struct Stroke {
    enum Kind {
        River,
        Border,
        RegionBorder,
        Ferry,
    };
    Kind kind;
    QList<Line> lines;
};

enum class Style {
    Country,
    State,
    City,
    Town,
    Village,
    Quarter,
    Water,
    Station,
    Street,
    Shop,
    Food,
    Health,
    Place,
};

struct Name {
    QString text;
    Style style = Style::Place;
    QPointF at;
    int from = 0; // zoom levels it is shown at
    int to = 99;
    double size = 0; // of a country or state, in metres across
    qint64 priority = 0;
};

struct Street {
    QString text;
    int from = 0;
    qint64 priority = 0;
    QList<QList<QPointF>> lines;
};
}

struct StreetMap::Data {
    QList<Area> areas;
    QList<Way> ways;
    QList<Stroke> strokes;
    QList<Name> names;
    QList<Street> streets;
    qsizetype points = 0;
    qsizetype lines = 0;
};

qsizetype StreetMap::size(const Data &data)
{
    return data.points * qsizetype(sizeof(QPointF)) + data.lines * 128 + data.names.size() * 128;
}

namespace
{
using Values = QList<QVariant>;

struct Properties {
    const QList<QByteArray> &keys;
    const Values &values;
    const QList<quint32> &tags;

    QVariant value(QByteArrayView wanted) const
    {
        for (qsizetype i = 0; i + 1 < tags.size(); i += 2) {
            if (tags.at(i) < keys.size() && keys.at(tags.at(i)) == wanted && tags.at(i + 1) < values.size()) {
                return values.at(tags.at(i + 1));
            }
        }
        return {};
    }
    QString text(QByteArrayView wanted) const
    {
        return value(wanted).toString();
    }
    // English where there is one
    QString name() const
    {
        const QString english = text("name_en");
        return english.isEmpty() ? text("name") : english;
    }
};

QVariant readValue(QByteArrayView bytes)
{
    Mvt::Reader in(bytes);
    QVariant result;
    while (!in.done()) {
        const quint64 key = in.varint();
        switch (key >> 3) {
        case 1:
            result = QString::fromUtf8(in.bytes());
            break;
        case 2: { // float
            const QByteArrayView raw(reinterpret_cast<const char *>(in.at), std::min<qsizetype>(4, in.end - in.at));
            float value = 0;
            if (raw.size() == 4) {
                memcpy(&value, raw.data(), 4);
            }
            result = double(value);
            in.skip(5);
            break;
        }
        case 3: { // double
            double value = 0;
            if (in.end - in.at >= 8) {
                memcpy(&value, in.at, 8);
            }
            result = value;
            in.skip(1);
            break;
        }
        case 4:
        case 5:
            result = double(in.varint());
            break;
        case 6: {
            const quint64 raw = in.varint();
            result = double(qint64(raw >> 1) ^ -qint64(raw & 1));
            break;
        }
        case 7:
            result = in.varint() != 0;
            break;
        default:
            in.skip(key & 7);
        }
    }
    return result;
}

QList<Line> readLines(const Mvt::Feature &feature, double extent, bool coarse = false)
{
    QList<Line> lines = Mvt::toLines<Line>(feature, extent);
    for (Line &line : lines) {
        if (coarse && line.points.size() > 2) {
            // Points less than half a pixel apart, the ends aside
            QList<QPointF> &points = line.points;
            qsizetype kept = 1;
            for (qsizetype i = 1; i + 1 < points.size(); ++i) {
                const QPointF step = points.at(i) - points.at(kept - 1);
                if (std::abs(step.x()) + std::abs(step.y()) >= 1.0 / 768) {
                    points[kept++] = points.at(i);
                }
            }
            points[kept++] = points.last();
            points.resize(kept);
        }
        QPointF low(1e9, 1e9);
        QPointF high(-1e9, -1e9);
        for (const QPointF &point : std::as_const(line.points)) {
            low = QPointF(std::min(low.x(), point.x()), std::min(low.y(), point.y()));
            high = QPointF(std::max(high.x(), point.x()), std::max(high.y(), point.y()));
        }
        line.bounds = QRectF(low, high);
        // Kept for a while, so without the room left over from adding one point at a time
        line.points.squeeze();
    }
    return lines;
}

bool inTile(const QPointF &point)
{
    // A point in a tile's margin belongs to the tile next to it
    return point.x() >= 0 && point.x() < 1 && point.y() >= 0 && point.y() < 1;
}

bool oneOf(const QString &kind, std::initializer_list<QLatin1StringView> these)
{
    return std::any_of(these.begin(), these.end(), [&kind](QLatin1StringView one) {
        return kind == one;
    });
}

std::optional<std::pair<QRgb, int>> landColour(const QString &kind)
{
    if (kind == "forest"_L1) {
        return std::pair(0xadd19eu, 2);
    }
    if (oneOf(kind, {"park"_L1, "garden"_L1, "playground"_L1, "village_green"_L1, "recreation_ground"_L1, "miniature_golf"_L1})) {
        return std::pair(0xc8faccu, 3);
    }
    if (oneOf(kind, {"grass"_L1, "meadow"_L1, "grassland"_L1, "golf_course"_L1})) {
        return std::pair(0xcdebb0u, 2);
    }
    if (oneOf(kind, {"scrub"_L1, "heath"_L1, "orchard"_L1, "vineyard"_L1, "allotments"_L1, "plant_nursery"_L1})) {
        return std::pair(0xc8d7abu, 2);
    }
    if (oneOf(kind, {"sand"_L1, "beach"_L1, "shingle"_L1, "scree"_L1, "bare_rock"_L1})) {
        return std::pair(0xf5e9c6u, 2);
    }
    if (oneOf(kind, {"swamp"_L1, "bog"_L1, "string_bog"_L1, "wet_meadow"_L1, "marsh"_L1})) {
        return std::pair(0xd6e6d0u, 2);
    }
    if (oneOf(kind, {"cemetery"_L1, "grave_yard"_L1})) {
        return std::pair(0xaacbafu, 2);
    }
    if (kind == "residential"_L1 || kind == "garages"_L1) {
        return std::pair(0xe0dfdfu, 0);
    }
    if (kind == "commercial"_L1) {
        return std::pair(0xf2dad9u, 1);
    }
    if (kind == "retail"_L1) {
        return std::pair(0xffd6d1u, 1);
    }
    if (oneOf(kind, {"industrial"_L1, "railway"_L1, "quarry"_L1, "landfill"_L1})) {
        return std::pair(0xebdbe8u, 1);
    }
    if (oneOf(kind, {"farmland"_L1, "farmyard"_L1, "greenhouse_horticulture"_L1})) {
        return std::pair(0xeef0d5u, 0);
    }
    if (oneOf(kind, {"brownfield"_L1, "greenfield"_L1})) {
        return std::pair(0xc7c7b4u, 1);
    }
    return std::nullopt;
}

std::optional<Road> roadKind(const QString &kind)
{
    if (kind.startsWith("motorway"_L1)) {
        return Road::Motorway;
    }
    if (kind.startsWith("trunk"_L1)) {
        return Road::Trunk;
    }
    if (kind.startsWith("primary"_L1)) {
        return Road::Primary;
    }
    if (kind.startsWith("secondary"_L1)) {
        return Road::Secondary;
    }
    if (kind.startsWith("tertiary"_L1)) {
        return Road::Tertiary;
    }
    if (oneOf(kind, {"residential"_L1, "unclassified"_L1, "living_street"_L1, "busway"_L1})) {
        return Road::Minor;
    }
    if (kind == "service"_L1 || kind == "bus_guideway"_L1) {
        return Road::Service;
    }
    if (kind == "track"_L1) {
        return Road::Track;
    }
    if (oneOf(kind, {"pedestrian"_L1, "footway"_L1, "steps"_L1, "path"_L1, "cycleway"_L1, "bridleway"_L1})) {
        return Road::Path;
    }
    if (oneOf(kind, {"rail"_L1, "narrow_gauge"_L1, "tram"_L1, "light_rail"_L1, "subway"_L1, "funicular"_L1, "monorail"_L1})) {
        return Road::Rail;
    }
    if (kind == "runway"_L1 || kind == "taxiway"_L1) {
        return Road::Runway;
    }
    return std::nullopt;
}

void addPlace(QList<Name> &names, const Properties &properties, const QString &text, const QPointF &at)
{
    const QString kind = properties.text("kind");
    const qint64 population = std::clamp<qint64>(properties.value("population").toLongLong(), 0, 99'999'999);
    Name name{text, Style::Quarter, at, 14, 99, 0, 0};
    int weight = 20;
    if (kind == "capital"_L1 || kind == "state_capital"_L1 || kind == "city"_L1) {
        name.style = Style::City;
        name.from = 4;
        name.to = 15;
        weight = kind == "capital"_L1 ? 90 : 80;
    } else if (kind == "town"_L1) {
        name.style = Style::Town;
        name.from = 7;
        name.to = 16;
        weight = 70;
    } else if (kind == "village"_L1 || kind == "suburb"_L1 || kind == "island"_L1) {
        name.style = Style::Village;
        name.from = 10;
        weight = 60;
    } else if (kind == "quarter"_L1 || kind == "neighbourhood"_L1 || kind == "hamlet"_L1) {
        name.from = 13;
        weight = 40;
    }
    name.priority = qint64(weight) * 100'000'000 + population;
    names << name;
}

void addPoi(QList<Name> &names, const Properties &properties, const QString &text, const QPointF &at)
{
    const QString amenity = properties.text("amenity");
    Name name{text, Style::Place, at, 17, 99, 0, qint64(15) * 100'000'000};
    if (!properties.text("shop").isEmpty()) {
        name.style = Style::Shop;
    } else if (oneOf(amenity, {"restaurant"_L1, "cafe"_L1, "fast_food"_L1, "bar"_L1, "pub"_L1, "ice_cream"_L1, "food_court"_L1})) {
        name.style = Style::Food;
    } else if (oneOf(amenity, {"pharmacy"_L1, "hospital"_L1, "clinic"_L1, "doctors"_L1, "dentist"_L1})) {
        name.style = Style::Health;
    } else if (!properties.text("tourism").isEmpty() || !properties.text("historic").isEmpty()) {
        name.priority += 100'000'000; // sights first: they are what photos are of
    }
    names << name;
}

// Pieces of one street, joined where they meet
void join(QList<QList<QPointF>> &lines)
{
    const auto meet = [](const QPointF &a, const QPointF &b) {
        return std::abs(a.x() - b.x()) + std::abs(a.y() - b.y()) < 1e-6;
    };
    for (qsizetype i = 0; i < lines.size(); ++i) {
        for (qsizetype j = i + 1; j < lines.size(); ++j) {
            QList<QPointF> &a = lines[i];
            QList<QPointF> b = lines.at(j);
            if (meet(a.last(), b.last()) || meet(a.first(), b.first())) {
                std::reverse(b.begin(), b.end());
            }
            if (meet(a.last(), b.first())) {
                a += b.mid(1);
            } else if (meet(b.last(), a.first())) {
                a = b + a.mid(1);
            } else {
                continue;
            }
            lines.removeAt(j);
            j = i; // the longer line may now meet one passed over
        }
    }
}
}

std::shared_ptr<const StreetMap::Data> StreetMap::decode(const QByteArray &bytes, bool coarse)
{
    auto data = std::make_shared<Data>();
    QHash<QString, qsizetype> streets;
    Mvt::Reader file{QByteArrayView(bytes)};
    while (!file.done()) {
        const quint64 field = file.varint();
        if (field != ((3 << 3) | 2)) {
            file.skip(field & 7);
            continue;
        }
        Mvt::Reader layer(file.bytes());
        QByteArray name;
        QList<QByteArray> keys;
        Values values;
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
            case 4:
                values << readValue(layer.bytes());
                break;
            case 5:
                extent = std::max<quint64>(1, layer.varint());
                break;
            default:
                layer.skip(key & 7);
            }
        }
        if (name == "addresses" || name == "street_labels_points" || name == "aerialways") {
            continue;
        }

        for (const QByteArrayView &packedFeature : std::as_const(features)) {
            Mvt::Reader in(packedFeature);
            Mvt::Feature feature;
            while (!in.done()) {
                const quint64 key = in.varint();
                if ((key >> 3) == 3) {
                    feature.type = int(in.varint());
                } else if ((key >> 3) == 2 || (key >> 3) == 4) {
                    Mvt::Reader packed(in.bytes());
                    auto &list = (key >> 3) == 2 ? feature.tags : feature.geometry;
                    while (!packed.done()) {
                        list << quint32(packed.varint());
                    }
                } else {
                    in.skip(key & 7);
                }
            }
            const Properties properties{keys, values, feature.tags};

            if (feature.type == 1) { // a point, which only has a name to show
                const QString text = properties.name();
                const QList<Line> at = readLines(feature, extent);
                if (text.isEmpty() || at.isEmpty() || !inTile(at.first().points.first())) {
                    continue;
                }
                const QPointF point = at.first().points.first();
                if (name == "place_labels") {
                    addPlace(data->names, properties, text, point);
                } else if (name == "pois") {
                    addPoi(data->names, properties, text, point);
                } else if (name == "boundary_labels") {
                    const int level = properties.value("admin_level").toInt();
                    const double across = std::sqrt(std::max(0.0, properties.value("way_area").toDouble()));
                    if (level == 2) {
                        data->names << Name{text, Style::Country, point, 2, 9, across, qint64(100) * 100'000'000 + qint64(across / 100)};
                    } else if (level == 4) {
                        data->names << Name{text, Style::State, point, 4, 10, across, qint64(75) * 100'000'000 + qint64(across / 100)};
                    }
                } else if (name == "water_polygons_labels") {
                    data->names << Name{text, Style::Water, point, 5, 99, 0, qint64(50) * 100'000'000};
                } else if (name == "public_transport") {
                    const bool stop = oneOf(properties.text("kind"), {"bus_stop"_L1, "tram_stop"_L1});
                    data->names << Name{text, Style::Station, point, stop ? 18 : 14, 99, 0, qint64(stop ? 12 : 48) * 100'000'000};
                } else if (name == "streets_polygons_labels") {
                    data->names << Name{text, Style::Street, point, 15, 99, 0, qint64(30) * 100'000'000};
                }
                continue;
            }

            const QString kind = properties.text("kind");
            if (name == "street_labels") {
                const QString text = properties.name();
                const std::optional<Road> road = roadKind(kind);
                if (feature.type != 2 || text.isEmpty() || !road || *road == Road::Rail) {
                    continue;
                }
                auto at = streets.constFind(text);
                if (at == streets.cend()) {
                    at = streets.insert(text, data->streets.size());
                    data->streets << Street{text, 99, 0, {}};
                }
                Street &street = data->streets[*at];
                const int from = *road >= Road::Primary ? 12 : *road == Road::Secondary ? 13 : *road == Road::Tertiary ? 14 : *road == Road::Minor ? 15 : 17;
                street.from = std::min(street.from, from);
                street.priority = std::max(street.priority, qint64(from < 15 ? 45 : 25) * 100'000'000 + qint64(*road));
                for (const Line &line : readLines(feature, extent)) {
                    if (line.points.size() > 1) {
                        street.lines << line.points;
                    }
                }
                continue;
            }

            if (feature.type == 3) {
                Area area;
                if (name == "ocean" || name == "water_polygons" || name == "dam_polygons") {
                    area = {kind == "glacier"_L1 ? QRgb(0xddecec) : s_water, 5, {}};
                } else if (name == "land") {
                    const auto colour = landColour(kind);
                    if (!colour) {
                        continue;
                    }
                    area = {colour->first, colour->second, {}};
                } else if (name == "sites") {
                    area = {kind == "parking"_L1 || kind == "bicycle_parking"_L1 ? QRgb(0xeeeeee) : QRgb(0xffffe5), 4, {}};
                } else if (name == "pier_polygons") {
                    area = {s_land, 6, {}};
                } else if (name == "street_polygons") {
                    area = {0xdddde8, 7, {}};
                } else if (name == "bridges") {
                    area = {0xb8b8b8, 8, {}};
                } else if (name == "buildings") {
                    area = {0xd9d0c9, 9, {}};
                } else {
                    continue;
                }
                area.lines = readLines(feature, extent, coarse);
                data->areas << area;
            } else if (feature.type == 2) {
                if (name == "streets") {
                    const std::optional<Road> road = properties.value("rail").toBool() ? std::optional(Road::Rail) : roadKind(kind);
                    if (!road) {
                        continue;
                    }
                    const int level = properties.value("tunnel").toBool() ? 0 : properties.value("bridge").toBool() ? 2 : 1;
                    data->ways << Way{*road, level, readLines(feature, extent, coarse)};
                } else if (name == "water_lines" || name == "dam_lines" || name == "pier_lines") {
                    data->strokes << Stroke{Stroke::River, readLines(feature, extent, coarse)};
                } else if (name == "boundaries") {
                    if (!properties.value("maritime").toBool()) {
                        const bool country = properties.value("admin_level").toInt() <= 2;
                        data->strokes << Stroke{country ? Stroke::Border : Stroke::RegionBorder, readLines(feature, extent, coarse)};
                    }
                } else if (name == "ferries") {
                    data->strokes << Stroke{Stroke::Ferry, readLines(feature, extent, coarse)};
                }
            }
        }
    }
    std::stable_sort(data->areas.begin(), data->areas.end(), [](const Area &a, const Area &b) {
        return a.order < b.order;
    });
    std::stable_sort(data->ways.begin(), data->ways.end(), [](const Way &a, const Way &b) {
        return a.level != b.level ? a.level < b.level : a.road < b.road;
    });
    for (Street &street : data->streets) {
        join(street.lines);
        for (const QList<QPointF> &line : std::as_const(street.lines)) {
            data->points += line.size();
            ++data->lines;
        }
    }
    const auto count = [&data](const QList<Line> &lines) {
        for (const Line &line : lines) {
            data->points += line.points.size();
            ++data->lines;
        }
    };
    for (const Area &area : std::as_const(data->areas)) {
        count(area.lines);
    }
    for (const Way &way : std::as_const(data->ways)) {
        count(way.lines);
    }
    for (const Stroke &line : std::as_const(data->strokes)) {
        count(line.lines);
    }
    return data;
}

namespace
{
// Width in logical pixels of a road at a zoom level, and 0 if it is too small to show
double roadWidth(Road road, int zoom)
{
    // At zoom levels 12 and below, then 13 to 19
    static constexpr double major[] = {3, 4, 5, 7, 10, 14, 18, 22};
    static constexpr double middle[] = {2, 3, 4, 6, 9, 13, 17, 21};
    static constexpr double minor[] = {1, 2, 3, 5, 7, 11, 14, 18};
    static constexpr double service[] = {0, 1, 1.5, 2.5, 3.5, 6, 8, 10};
    const int at = std::clamp(zoom - 12, 0, 7);
    // Further out the main roads thin to hair lines
    const double far = zoom >= 12 ? 1.0 : std::max(0.3, 1.0 - 0.14 * (12 - zoom));
    switch (road) {
    case Road::Motorway:
    case Road::Trunk:
        return major[at] * far;
    case Road::Primary:
        return major[at] * far * 0.9;
    case Road::Secondary:
        return middle[at] * far;
    case Road::Tertiary:
        return middle[at] * far * 0.9;
    case Road::Minor:
        return minor[at] * far;
    case Road::Service:
        return service[at];
    case Road::Track:
    case Road::Path:
        return zoom < 14 ? 0.7 : 1.2;
    case Road::Rail:
        return zoom < 13 ? 0.8 : 1.5;
    case Road::Runway:
        return minor[at] * 1.5;
    }
    return 1;
}

std::pair<QRgb, QRgb> roadColours(Road road) // fill, edge
{
    switch (road) {
    case Road::Motorway:
        return {0xe892a2, 0xdc2a67};
    case Road::Trunk:
        return {0xf9b29c, 0xc84e2f};
    case Road::Primary:
        return {0xfcd6a4, 0xc59038};
    case Road::Secondary:
        return {0xf7fabf, 0x9a9b30};
    case Road::Tertiary:
        return {0xffffff, 0x9f9f9f};
    case Road::Track:
        return {0x996600, 0};
    case Road::Path:
        return {0xfa8072, 0};
    case Road::Rail:
        return {0x888888, 0};
    case Road::Runway:
        return {0xbbbbcc, 0};
    default:
        return {0xffffff, 0xbbbbbb};
    }
}

struct Look {
    double size;
    QRgb colour;
    bool bold = false;
    bool italic = false;
};

Look look(Style style)
{
    switch (style) {
    case Style::Country:
        return {14, 0x6b466b, true};
    case Style::State:
        return {11.5, 0x8d6c8d};
    case Style::City:
        return {14, 0x222222, true};
    case Style::Town:
        return {13, 0x222222};
    case Style::Village:
        return {12, 0x333333};
    case Style::Quarter:
        return {11, 0x666666};
    case Style::Water:
        return {11.5, 0x3f7a94, false, true};
    case Style::Station:
        return {11, 0x0066a4};
    case Style::Street:
        return {11, 0x333333};
    case Style::Shop:
        return {11, 0x93278f};
    case Style::Food:
        return {11, 0xa45f00};
    case Style::Health:
        return {11, 0xbf0000};
    case Style::Place:
        return {11, 0x555555};
    }
    return {11, 0x333333};
}

struct Rendered {
    QImage image;
    QPointF anchor;
    QList<QRectF> boxes;
};

// A name with a light halo round it. Points of interest get a dot, with the name below.
Rendered renderName(const QString &text, Style style, int angle, double ratio)
{
    static QMutex mutex;
    static QCache<QString, Rendered> cache(8 * 1024 * 1024); // bytes
    const QString key = u"%1|%2|%3|"_s.arg(int(style)).arg(angle).arg(ratio) + text;
    {
        QMutexLocker lock(&mutex);
        if (const Rendered *known = cache.object(key)) {
            return *known;
        }
    }

    const Look how = look(style);
    QFont font = QGuiApplication::font();
    font.setPixelSize(std::lround(how.size));
    font.setBold(how.bold);
    font.setItalic(how.italic);
    const QFontMetricsF metrics(font);
    const QString shown = metrics.elidedText(text, Qt::ElideRight, 220);
    const bool dot = style >= Style::Shop || style == Style::Station;
    const QSizeF size(metrics.horizontalAdvance(shown) + 6, metrics.height() + 2);

    QPainterPath path;
    path.addText(QPointF(-size.width() / 2 + 3, -size.height() / 2 + 1 + metrics.ascent()), font, shown);
    // The text's box, round the anchor: below it for a dot
    const double below = dot ? 3 + size.height() / 2 : 0;
    path.translate(0, below);

    QList<QRectF> boxes;
    const QTransform turn = QTransform().rotate(angle);
    if (angle == 0) {
        boxes << QRectF(-size.width() / 2, below - size.height() / 2, size.width(), size.height());
        if (dot) {
            boxes << QRectF(-3, -3, 6, 6);
        }
    } else {
        // Small boxes along the slanted line, which together cover far less than one round it
        const int count = std::max(1, int(std::ceil(size.width() / size.height())));
        for (int i = 0; i < count; ++i) {
            const double x = -size.width() / 2 + (i + 0.5) * size.width() / count;
            const QPointF middle = turn.map(QPointF(x, 0));
            boxes << QRectF(middle.x() - size.height() / 2, middle.y() - size.height() / 2, size.height(), size.height());
        }
    }
    QRectF all = turn.mapRect(QRectF(-size.width() / 2, below - size.height() / 2, size.width(), size.height()));
    if (dot) {
        all = all.united(QRectF(-4, -4, 8, 8));
    }
    // Whole device pixels, so that the text is shown exactly as drawn
    const QPointF anchor(std::ceil(-all.left() * ratio) / ratio, std::ceil(-all.top() * ratio) / ratio);
    const QSize pixels(int(std::ceil((anchor.x() + all.right()) * ratio)), int(std::ceil((anchor.y() + all.bottom()) * ratio)));

    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(ratio, ratio);
    painter.translate(anchor);
    if (dot) {
        painter.setPen(QPen(Qt::white, 1.5));
        painter.setBrush(QColor(how.colour));
        painter.drawEllipse(QPointF(0, 0), 3, 3);
    }
    painter.rotate(angle);
    painter.strokePath(path, QPen(QColor(255, 255, 255, 215), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.fillPath(path, QColor(how.colour));
    painter.end();

    // The copy leaves behind the paint engine, which holds on to many times the picture's size
    Rendered result{image.copy(), anchor, boxes};
    QMutexLocker lock(&mutex);
    cache.insert(key, new Rendered(result), image.sizeInBytes());
    return result;
}

// The point this far along a line
QPointF along(const QList<QPointF> &points, const QList<double> &lengths, double distance)
{
    const qsizetype i = std::clamp<qsizetype>(std::lower_bound(lengths.cbegin(), lengths.cend(), distance) - lengths.cbegin(), 1, points.size() - 1);
    const double length = lengths.at(i) - lengths.at(i - 1);
    const double part = length > 0 ? std::clamp((distance - lengths.at(i - 1)) / length, 0.0, 1.0) : 0;
    return points.at(i - 1) + (points.at(i) - points.at(i - 1)) * part;
}
}

StreetMap::Drawn StreetMap::draw(const Data &data, int z, int x, int y, double ratio)
{
    // A quarter more than the size it is first shown at, as it is enlarged before the next level
    const int side = std::clamp(int(std::lround(s_tileSide * ratio * 1.25)), 320, 640);
    const int parts = 1 << std::max(0, z - maximumDataZoom);
    const double scale = double(side) * parts;
    const QPointF origin(-(x % parts) * double(side), -(y % parts) * double(side));
    const double unit = side / s_tileSide; // one logical pixel

    Drawn result;
    result.image = QImage(side, side, QImage::Format_RGB32);
    result.image.fill(QColor(s_land));
    QPainter painter(&result.image);
    painter.setRenderHint(QPainter::Antialiasing);

    const double margin = 24 * unit;
    const QRectF seen = QRectF(result.image.rect()).adjusted(-margin, -margin, margin, margin);
    const auto onImage = [&](const QPointF &point) {
        return origin + point * scale;
    };
    // Adds what can be seen of a line to a path
    const auto trace = [&](QPainterPath &path, const Line &line) {
        const QRectF bounds(onImage(line.bounds.topLeft()), onImage(line.bounds.bottomRight()));
        if (bounds.right() < seen.left() || bounds.left() > seen.right() || bounds.bottom() < seen.top() || bounds.top() > seen.bottom()) {
            return;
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
    };
    // The time to draw a path grows faster than its length, so lines are stroked a few at a time
    const auto stroke = [&](const QList<Line> &lines, const QPen &pen) {
        QPainterPath path;
        for (const Line &line : lines) {
            trace(path, line);
            if (path.elementCount() > 40) {
                painter.strokePath(path, pen);
                path = QPainterPath();
            }
        }
        if (!path.isEmpty()) {
            painter.strokePath(path, pen);
        }
    };

    for (const Area &area : data.areas) {
        // Buildings further out than this are specks
        if (area.order == 9 && z < 14) {
            continue;
        }
        QPainterPath path;
        path.setFillRule(Qt::WindingFill);
        for (const Line &line : area.lines) {
            trace(path, line);
        }
        if (path.isEmpty()) {
            continue;
        }
        painter.fillPath(path, QColor(area.colour));
        // Hides the hairline between neighbouring pieces of sea
        if (area.colour == s_water) {
            painter.strokePath(path, QPen(QColor(s_water), 1));
        }
    }

    for (const Stroke &line : data.strokes) {
        switch (line.kind) {
        case Stroke::River:
            stroke(line.lines, QPen(QColor(s_water), (z < 12 ? 1 : z < 15 ? 1.5 : 3) * unit, Qt::SolidLine, Qt::RoundCap));
            break;
        case Stroke::Ferry:
            stroke(line.lines, QPen(QColor(0x6f9fb8), unit, Qt::DashLine, Qt::FlatCap));
            break;
        default:
            break;
        }
    }

    // Level by level, so that a bridge lies over what passes under it: first every edge, then
    // every fill, so that roads that meet run into each other
    for (qsizetype from = 0; from < data.ways.size();) {
        const int level = data.ways.at(from).level;
        qsizetype to = from;
        while (to < data.ways.size() && data.ways.at(to).level == level) {
            ++to;
        }
        for (const bool edge : {true, false}) {
            for (qsizetype i = from; i < to; ++i) {
                const Way &way = data.ways.at(i);
                const double width = roadWidth(way.road, z);
                if (width <= 0) {
                    continue;
                }
                auto [fill, border] = roadColours(way.road);
                const bool line = way.road == Road::Path || way.road == Road::Track || way.road == Road::Rail || way.road == Road::Runway;
                if (edge) {
                    // Only wide enough roads have edges
                    if (!line && width >= 2.5) {
                        const Qt::PenStyle style = level == 0 ? Qt::DashLine : Qt::SolidLine;
                        stroke(way.lines, QPen(QColor(level == 2 ? 0x777777u : border), (width + (level == 2 ? 2.5 : 1.4)) * unit, style, Qt::FlatCap, Qt::BevelJoin));
                    }
                    continue;
                }
                QColor colour(fill);
                if (level == 0) {
                    colour.setAlpha(140); // faint underground
                }
                const Qt::PenStyle style = way.road == Road::Path || way.road == Road::Track ? Qt::DashLine : Qt::SolidLine;
                stroke(way.lines, QPen(colour, width * unit, style, style == Qt::SolidLine ? Qt::RoundCap : Qt::FlatCap, Qt::BevelJoin));
                if (way.road == Road::Rail && z >= 13) {
                    QPen sleepers(Qt::white, width * unit * 0.6, Qt::CustomDashLine, Qt::FlatCap);
                    sleepers.setDashPattern({8, 8});
                    stroke(way.lines, sleepers);
                }
            }
        }
        from = to;
    }

    for (const Stroke &line : data.strokes) {
        if (line.kind == Stroke::Border) {
            stroke(line.lines, QPen(QColor(172, 70, 172, 150), (z < 5 ? 1.2 : 2) * unit, Qt::SolidLine, Qt::RoundCap));
        } else if (line.kind == Stroke::RegionBorder && z >= 5) {
            stroke(line.lines, QPen(QColor(172, 70, 172, 120), unit, Qt::DashLine, Qt::FlatCap));
        }
    }
    painter.end();
    // The copy leaves behind the paint engine and its buffers
    result.image = result.image.copy();

    // Names. Where a tile is a part of the data, each belongs to the part its anchor is in.
    const auto inPart = [&](const QPointF &point) {
        const QPointF at = (origin + point * scale) / side;
        return inTile(at);
    };
    struct Wanted {
        QPointF at; // of the data tile
        const QString *text;
        Style style;
        int angle;
        qint64 priority;
    };
    QList<Wanted> wanted;
    // Metres to a logical pixel, at the equator
    const double metres = 40'075'016.7 / (s_tileSide * std::exp2(z));
    for (const Name &name : data.names) {
        if (z < name.from || z > name.to || !inPart(name.at)) {
            continue;
        }
        // A country or state too small on screen for its name
        if (name.size > 0 && name.size / metres < (name.style == Style::Country ? 40 : 90)) {
            continue;
        }
        wanted << Wanted{name.at, &name.text, name.style, 0, name.priority};
    }

    // Logical pixels to one data tile
    const double across = s_tileSide * parts;
    for (const Street &street : data.streets) {
        if (z < street.from) {
            continue;
        }
        std::optional<double> width;
        for (const QList<QPointF> &points : street.lines) {
            QList<double> lengths{0};
            lengths.reserve(points.size());
            for (qsizetype i = 1; i < points.size(); ++i) {
                const QPointF step = (points.at(i) - points.at(i - 1)) * across;
                lengths << lengths.last() + std::hypot(step.x(), step.y());
            }
            if (lengths.last() < 24) {
                continue;
            }
            if (!width) {
                QFont font = QGuiApplication::font();
                font.setPixelSize(std::lround(look(Style::Street).size));
                width = std::min(220.0, QFontMetricsF(font).horizontalAdvance(street.text) + 6);
            }
            const double length = lengths.last();
            if (length < *width) {
                continue;
            }
            // Once in the middle of a short line, and every so often along a long one
            constexpr double every = 320;
            const int count = std::max(1, int(length / every));
            for (int i = 0; i < count; ++i) {
                const double middle = length * (i + 0.5) / count;
                const QPointF a = along(points, lengths, middle - *width / 2);
                const QPointF b = along(points, lengths, middle + *width / 2);
                const QPointF chord = (b - a) * across;
                const QPointF centre = along(points, lengths, middle);
                // Not across a sharp bend
                if (std::hypot(chord.x(), chord.y()) < *width * 0.93 || !inPart(centre)) {
                    continue;
                }
                double angle = std::atan2(chord.y(), chord.x()) * 180 / M_PI;
                if (angle > 90) {
                    angle -= 180;
                } else if (angle < -90) {
                    angle += 180;
                }
                wanted << Wanted{centre, &street.text, Style::Street, int(std::lround(angle)), street.priority};
            }
        }
    }

    std::stable_sort(wanted.begin(), wanted.end(), [](const Wanted &a, const Wanted &b) {
        return a.priority > b.priority;
    });
    // More than this cannot fit a tile anyway
    const qsizetype count = std::min<qsizetype>(wanted.size(), 60);
    result.labels.reserve(count);
    for (qsizetype i = 0; i < count; ++i) {
        const Wanted &one = wanted.at(i);
        const Rendered name = renderName(*one.text, one.style, one.angle, ratio);
        result.labels << MapLabel{(origin + one.at * scale) / side, *one.text, name.image, name.anchor, name.boxes, one.priority};
    }
    return result;
}
