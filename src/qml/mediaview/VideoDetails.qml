// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtMultimedia
import org.kde.kirigami as Kirigami

// Video length, codecs, frame rate and bitrate, probed with a headless MediaPlayer.
ColumnLayout {
    id: root

    property url fileUrl

    function formatDuration(ms: int): string {
        const total = Math.round(ms / 1000);
        const h = Math.floor(total / 3600);
        const m = Math.floor((total % 3600) / 60);
        const s = total % 60;
        const pad = n => (n < 10 ? "0" : "") + n;
        return (h > 0 ? h + ":" + pad(m) : m) + ":" + pad(s);
    }

    spacing: Kirigami.Units.smallSpacing

    MediaPlayer {
        id: probe
        source: root.fileUrl
    }

    readonly property var md: probe.metaData
    readonly property string videoCodec: md.stringValue(MediaMetaData.VideoCodec) ?? ""
    readonly property string audioCodec: md.stringValue(MediaMetaData.AudioCodec) ?? ""
    readonly property real frameRate: Number(md.value(MediaMetaData.VideoFrameRate) ?? 0)
    readonly property real bitRate: Number(md.value(MediaMetaData.VideoBitRate) ?? 0)

    component Line: QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        visible: text.length > 0
    }

    Line {
        text: probe.duration > 0 ? i18nc("@label video length", "Length: %1", root.formatDuration(probe.duration)) : ""
    }
    Line {
        text: root.videoCodec.length > 0 ? i18nc("@label", "Video codec: %1", root.videoCodec) : ""
    }
    Line {
        text: root.frameRate > 0 ? i18nc("@label", "Frame rate: %1 fps", root.frameRate.toFixed(2)) : ""
    }
    Line {
        text: root.bitRate > 0 ? i18nc("@label", "Bitrate: %1 Mbps", (root.bitRate / 1000000).toFixed(1)) : ""
    }
    Line {
        text: root.audioCodec.length > 0 ? i18nc("@label", "Audio codec: %1", root.audioCodec) : ""
    }
}
