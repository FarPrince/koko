/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick

import org.kde.kirigami as Kirigami
import org.kde.photos.thumbnails as KokoThumbnails

/**
 * Lets everything in `target` appear at once: it stays hidden until the thumbnails in view are
 * there, then fades in. Thumbnails that take longer than a moment are not waited for.
 */
QtObject {
    id: root

    required property Item target
    /// Anything else the contents wait for, such as a layout
    property bool ready: true
    /// Longest wait, in milliseconds
    property int patience: 160

    property real waitingSince: 0
    property bool waiting: false

    /// Call when other contents take the place of the ones shown
    function start(): void {
        fade.stop();
        root.target.opacity = 0;
        root.waitingSince = Date.now();
        root.waiting = true;
    }

    Component.onCompleted: start()

    // Every frame, as the thumbnails are only asked for once the contents have been laid out
    readonly property FrameAnimation watch: FrameAnimation {
        running: root.waiting
        onTriggered: {
            const late = Date.now() - root.waitingSince >= root.patience;
            if (late || (currentFrame > 1 && root.ready && !KokoThumbnails.ThumbnailManager.busy)) {
                root.waiting = false;
                fade.start();
            }
        }
    }

    readonly property NumberAnimation fade: NumberAnimation {
        target: root.target
        property: "opacity"
        from: 0
        to: 1
        duration: Kirigami.Units.longDuration
        easing.type: Easing.OutCubic
    }
}
