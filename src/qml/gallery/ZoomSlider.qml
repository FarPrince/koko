/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

// The picture size slider of a PictureGrid
RowLayout {
    id: root

    required property var grid

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Icon {
        source: "zoom-out"
        implicitWidth: Kirigami.Units.iconSizes.small
        implicitHeight: implicitWidth
    }
    Controls.Slider {
        Layout.preferredWidth: Kirigami.Units.gridUnit * 8
        from: root.grid.minTileSize
        to: root.grid.maxTileSize
        stepSize: 8
        value: root.grid.tileSize
        onMoved: root.grid.tileSize = value
        Controls.ToolTip.text: i18nc("@info:tooltip", "Thumbnail size")
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    Kirigami.Icon {
        source: "zoom-in"
        implicitWidth: Kirigami.Units.iconSizes.small
        implicitHeight: implicitWidth
    }
}
