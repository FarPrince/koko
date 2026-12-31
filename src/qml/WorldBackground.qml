/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick

/**
 * A small world map (Natural Earth, public domain) that sits under a see-through Map, so there is
 * always land and sea to look at while the OpenStreetMap tiles load over it.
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
}
