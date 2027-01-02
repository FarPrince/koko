/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include <QSignalSpy>
#include <QTest>

#include <cmath>

#include "tilemap.h"

class TileMapTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void world()
    {
        QCOMPARE(TileMap::toWorld(0, 0), QPointF(0.5, 0.5));
        QCOMPARE(TileMap::toWorld(0, -180).x(), 0.0);
        QVERIFY(std::abs(TileMap::toWorld(90, 0).y()) < 1e-9); // the poles are cut off

        TileMap map;
        map.setSize({1000, 800});
        map.setZoomLevel(10);
        map.centerOn(48.1, 11.5);
        QVERIFY(std::abs(map.centerLatitude() - 48.1) < 1e-9);
        QVERIFY(std::abs(map.centerLongitude() - 11.5) < 1e-9);
    }

    void zoomKeepsSpot()
    {
        TileMap map;
        map.setSize({1000, 800});
        map.setZoomLevel(6);
        map.centerOn(48.1, 11.5);
        const auto at = [&map](double x, double y) {
            return QPointF(map.centerX() + (x - 500) / map.worldSize(), map.centerY() + (y - 400) / map.worldSize());
        };
        const QPointF before = at(200, 650);
        QSignalSpy moved(&map, &TileMap::cameraChanged);
        map.zoomAround(11.3, 200, 650);
        QCOMPARE(moved.count(), 1); // zoom and centre together
        QCOMPARE(map.zoomLevel(), 11.3);
        const QPointF after = at(200, 650);
        QVERIFY(std::abs(before.x() - after.x()) < 1e-9);
        QVERIFY(std::abs(before.y() - after.y()) < 1e-9);
    }

    void limits()
    {
        TileMap map;
        map.setSize({1000, 800});
        // The world always fills the height
        map.setZoomLevel(0);
        QVERIFY(map.worldSize() >= 800 - 1e-6);
        QVERIFY(std::abs(map.centerY() - 0.5) < 1e-9);
        map.setZoomLevel(30);
        QCOMPARE(map.zoomLevel(), map.maximumZoomLevel());

        map.setZoomLevel(4);
        map.centerOn(89, 0);
        QVERIFY(map.centerY() * map.worldSize() >= 400 - 1e-6);
        // Sideways it goes round
        map.centerOn(0, 179);
        map.pan(map.worldSize() * 0.1, 0);
        QVERIFY(map.centerX() > 0 && map.centerX() < 0.2);
        map.setZoomLevel(std::nan(""));
        QCOMPARE(map.zoomLevel(), 4.0);
    }
};

QTEST_MAIN(TileMapTest)

#include "tilemaptest.moc"
