/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick

import org.kde.kirigami as Kirigami
import org.kde.photos.thumbnails as KokoThumbnails

/**
 * 2x2 preview mosaic of up to four pictures, square corners.
 */
Rectangle {
    id: root

    /// List of KFileItem, up to four
    property var previews: []
    property real size: Kirigami.Units.gridUnit * 4

    implicitWidth: size
    implicitHeight: size
    color: Kirigami.Theme.alternateBackgroundColor
    clip: true

    Grid {
        anchors.fill: parent
        columns: 2
        spacing: 1

        Repeater {
            model: root.previews.length > 0 ? 4 : 0

            delegate: Item {
                id: cell

                required property int index
                // With fewer than four pictures repeat the first ones to keep the mosaic full
                readonly property var item: root.previews[index % root.previews.length]

                width: (root.width - 1) / 2
                height: (root.height - 1) / 2

                KokoThumbnails.ThumbnailItem {
                    anchors.fill: parent
                    fileItem: cell.item
                    priority: 0
                    onThumbnailArrived: arrival.restart()

                    NumberAnimation on opacity {
                        id: arrival
                        running: false
                        from: 0
                        to: 1
                        duration: Kirigami.Units.longDuration
                    }
                }
            }
        }
    }

    Kirigami.Icon {
        anchors.centerIn: parent
        width: root.width / 2
        height: width
        visible: root.previews.length === 0
        source: "folder-symbolic"
    }
}
