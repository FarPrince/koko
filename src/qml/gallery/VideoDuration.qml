/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtMultimedia

import org.kde.koko as Koko

// Reads a video's length for the tile badge. Loaded only for video tiles.
Item {
    id: root

    property url source

    readonly property string text: {
        const total = Math.round((length.milliseconds || (player.item?.duration ?? 0)) / 1000);
        if (total <= 0) {
            return "";
        }
        const h = Math.floor(total / 3600);
        const m = Math.floor(total / 60) % 60;
        const s = String(total % 60).padStart(2, "0");
        return h > 0 ? h + ":" + String(m).padStart(2, "0") + ":" + s : m + ":" + s;
    }

    Koko.VideoLength {
        id: length
        source: root.source
    }

    // For the kinds of file the above does not know
    Loader {
        id: player
        active: length.unknown
        sourceComponent: MediaPlayer {
            source: root.source
        }
    }
}
