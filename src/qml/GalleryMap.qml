/*
 *  SPDX-FileCopyrightText: 2027 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * A map to drag, pinch and scroll. Scrolling and the zoom functions glide to the new zoom level, and
 * the spot under the pointer stays there.
 */
Koko.TileMap {
    id: root

    /// Off for a map that only shows something
    property bool interactive: true

    /// Where a glide will end
    readonly property real targetZoom: glide.running ? glide.target : zoomLevel

    /// Zooms by a number of levels around a point in the view, its middle if left out
    function zoomBy(levels: real, x: real, y: real): void {
        glide.target = Math.max(minimumZoomLevel, Math.min(maximumZoomLevel, targetZoom + levels));
        glide.spot = Qt.point(isNaN(x) ? width / 2 : x, isNaN(y) ? height / 2 : y);
        glide.start();
    }

    /// Goes straight to a spot and zoom level. Zooms first: at a wide zoom the map limits how far
    /// north or south it can be centred.
    function show(latitude: real, longitude: real, zoom: real): void {
        glide.stop();
        zoomLevel = zoom;
        centerOn(latitude, longitude);
    }

    // Moves at most once a frame, however many wheel events arrive in between
    FrameAnimation {
        id: glide

        property real target: 0
        property point spot

        onTriggered: {
            const left = target - root.zoomLevel;
            const step = Kirigami.Units.shortDuration > 1 ? 1 - Math.exp(-Math.min(frameTime, 0.05) / 0.06) : 1;
            const done = Math.abs(left) < 0.005;
            root.zoomAround(done ? target : root.zoomLevel + left * step, spot.x, spot.y);
            if (done) {
                stop();
            }
        }
    }

    DragHandler {
        enabled: root.interactive
        target: null
        onActiveChanged: if (active) {
            glide.stop();
        }
        onTranslationChanged: delta => root.pan(-delta.x, -delta.y)
    }

    WheelHandler {
        enabled: root.interactive
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        // Two notches of a wheel to a zoom level
        onWheel: event => root.zoomBy(event.angleDelta.y / 240, event.x, event.y)
    }

    PinchHandler {
        enabled: root.interactive
        target: null
        onActiveChanged: if (active) {
            glide.stop();
        }
        onScaleChanged: delta => root.zoomAround(root.zoomLevel + Math.log2(delta), centroid.position.x, centroid.position.y)
        onTranslationChanged: delta => root.pan(-delta.x, -delta.y)
    }
}
