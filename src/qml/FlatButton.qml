/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
 */

import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

// An icon on a flat circle, for controls that float over a photo or a map.
// The style's RoundButton draws a gradient, a rim and a shadow.
T.RoundButton {
    id: control

    implicitWidth: Kirigami.Units.gridUnit * 2
    implicitHeight: implicitWidth

    display: T.AbstractButton.IconOnly
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5

    Accessible.name: text

    contentItem: Item {
        Kirigami.Icon {
            anchors.centerIn: parent
            width: Kirigami.Units.iconSizes.smallMedium
            height: width
            source: control.icon.name
        }
    }

    background: Rectangle {
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false

        radius: height / 2
        color: control.down || control.hovered || control.visualFocus
            ? Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, control.down ? 0.5 : 0.25)
            : Qt.alpha(Kirigami.Theme.backgroundColor, 0.75)
    }
}
