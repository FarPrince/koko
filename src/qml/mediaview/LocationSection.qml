// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Place name, coordinates and a small OpenStreetMap map. Only instantiated when GPS data exists.
ColumnLayout {
    id: root

    property double latitude
    property double longitude

    readonly property string osmUrl: "https://www.openstreetmap.org/?mlat=" + latitude + "&mlon=" + longitude
        + "#map=15/" + latitude + "/" + longitude
    property string placeName

    // The small map was clicked: show this spot among all pictures
    signal mapRequested()

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Heading {
        level: 4
        text: i18nc("@title:group", "Location")
    }

    QQC2.Label {
        Layout.fillWidth: true
        visible: root.placeName.length > 0
        text: root.placeName
        wrapMode: Text.Wrap
    }

    QQC2.Label {
        Layout.fillWidth: true
        text: root.latitude.toFixed(5) + ", " + root.longitude.toFixed(5)
        opacity: 0.7
        font: Kirigami.Theme.smallFont
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 10
        color: Kirigami.Theme.backgroundColor
        clip: true

        GalleryMap {
            id: map
            anchors.fill: parent
            // Static preview: don't steal wheel/drag from the scrolling pane
            interactive: false

            function showPlace(): void {
                show(root.latitude, root.longitude, 14);
            }

            Component.onCompleted: showPlace()
            onWidthChanged: showPlace()
            onHeightChanged: showPlace()

            Connections {
                target: root
                function onLatitudeChanged(): void {
                    map.showPlace();
                }
                function onLongitudeChanged(): void {
                    map.showPlace();
                }
            }

            // The tip of the pin is on the spot, in the middle of the map
            Kirigami.Icon {
                x: Math.round((parent.width - width) / 2)
                y: Math.round(parent.height / 2 - height)
                source: "mark-location"
                width: Kirigami.Units.iconSizes.medium
                height: width
                color: Kirigami.Theme.negativeTextColor
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            hoverEnabled: true
            onClicked: root.mapRequested()

            QQC2.ToolTip.text: i18nc("@info:tooltip", "Show on the map with your other pictures")
            QQC2.ToolTip.visible: containsMouse
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        QQC2.Label {
            anchors { right: parent.right; bottom: parent.bottom; margins: 2 }
            text: "© OpenStreetMap contributors"
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            color: "black"
            background: Rectangle { color: "#b3ffffff" }
        }
    }

    QQC2.Button {
        flat: true
        Layout.alignment: Qt.AlignLeft
        icon.name: "internet-services-symbolic"
        text: i18nc("@action:button", "Open in OpenStreetMap")
        onClicked: Qt.openUrlExternally(root.osmUrl)
    }
}
