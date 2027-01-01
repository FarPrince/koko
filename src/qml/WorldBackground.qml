/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick

/**
 * The installed world map (Protomaps, from OpenStreetMap data), drawn under a see-through Map: it
 * is there at once and without a connection, and each OpenStreetMap tile covers it as it loads.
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
        color: "#31353f" // sea
    }

    // In tiles at the map's own zoom
    readonly property int tileZoom: Math.max(0, Math.min(12, Math.floor(map.zoomLevel)))
    readonly property int across: 1 << tileZoom
    readonly property real tileSide: worldSize / across
    readonly property int firstColumn: Math.floor(-originX / tileSide)
    readonly property int firstRow: Math.max(0, Math.floor(-originY / tileSide))
    readonly property int columns: Math.max(0, Math.ceil((width - originX) / tileSide) - firstColumn)
    readonly property int rows: Math.max(0, Math.min(across, Math.ceil((height - originY) / tileSide)) - firstRow)

    Repeater {
        model: root.columns * root.rows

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
