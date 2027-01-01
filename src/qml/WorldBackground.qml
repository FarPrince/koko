/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick

import org.kde.koko as Koko

/**
 * A small world map (Natural Earth, public domain) that sits under a see-through Map, so there is
 * always land and sea to look at while the OpenStreetMap tiles load over it. Once the offline map
 * has been downloaded, its sharper tiles with borders and names cover that picture.
 */
Item {
    id: root

    /// The Map to line up with
    required property var map

    // Web Mercator, as the map tiles: the world is a square of 256 * 2^zoom pixels
    readonly property real worldSize: 256 * Math.pow(2, map.zoomLevel)
    readonly property real latitude: map.center.latitude * Math.PI / 180
    readonly property real originX: width / 2 - (map.center.longitude + 180) / 360 * worldSize
    readonly property real originY: height / 2 - (1 - Math.log(Math.tan(latitude) + 1 / Math.cos(latitude)) / Math.PI) / 2 * worldSize

    clip: true

    Rectangle {
        anchors.fill: parent
        color: "#7fa9cc" // sea
    }

    // The world and a copy on each side, for views across the date line
    Repeater {
        model: 3

        Image {
            required property int index

            x: root.originX + (index - 1) * root.worldSize
            y: root.originY
            width: root.worldSize
            height: root.worldSize
            visible: x < root.width && x + width > 0
            source: Qt.resolvedUrl("worldmap.jpg")
            asynchronous: true
        }
    }

    // The offline map, in tiles at the map's own zoom
    readonly property int tileZoom: Math.max(0, Math.min(12, Math.floor(map.zoomLevel)))
    readonly property int across: 1 << tileZoom
    readonly property real tileSide: worldSize / across
    readonly property int firstColumn: Math.floor(-originX / tileSide)
    readonly property int firstRow: Math.max(0, Math.floor(-originY / tileSide))
    readonly property int columns: Math.max(0, Math.ceil((width - originX) / tileSide) - firstColumn)
    readonly property int rows: Math.max(0, Math.min(across, Math.ceil((height - originY) / tileSide)) - firstRow)

    Repeater {
        model: Koko.LocalMap.available ? root.columns * root.rows : 0

        Image {
            required property int index

            readonly property int column: root.firstColumn + index % root.columns
            readonly property int row: root.firstRow + Math.floor(index / root.columns)

            x: root.originX + column * root.tileSide
            y: root.originY + row * root.tileSide
            width: root.tileSide + 1
            height: root.tileSide + 1
            sourceSize: Qt.size(512, 512)
            // Columns wrap round the date line
            source: "image://localmap/" + root.tileZoom + "/" + (((column % root.across) + root.across) % root.across) + "/" + row
            asynchronous: true
        }
    }
}
