// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtLocation
import QtPositioning
import org.kde.kirigami as Kirigami

// Place name, coordinates and a small OpenStreetMap map. Only instantiated when GPS data exists.
ColumnLayout {
    id: root

    property double latitude
    property double longitude

    readonly property var coord: QtPositioning.coordinate(latitude, longitude)
    readonly property string osmUrl: "https://www.openstreetmap.org/?mlat=" + latitude + "&mlon=" + longitude
        + "#map=15/" + latitude + "/" + longitude
    property string placeName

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

    Plugin {
        id: osmPlugin
        name: "osm"
        PluginParameter {
            name: "osm.useragent"
            value: "Koko"
        }
    }

    GeocodeModel {
        id: geocoder
        plugin: osmPlugin
        query: root.coord
        autoUpdate: true
        onCountChanged: updateName()
        onStatusChanged: updateName()

        function updateName() {
            if (status !== GeocodeModel.Ready || count < 1) {
                root.placeName = "";
                return;
            }
            const a = get(0).address;
            const parts = [a.city, a.state, a.country].filter(s => s && s.length > 0);
            root.placeName = parts.length > 0 ? parts.join(", ") : a.text;
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 10
        color: Kirigami.Theme.backgroundColor
        clip: true

        Map {
            id: map
            anchors.fill: parent
            plugin: osmPlugin
            center: root.coord
            zoomLevel: 14
            // Static preview: don't steal wheel/drag from the scrolling pane
            enabled: false

            MapQuickItem {
                coordinate: root.coord
                anchorPoint.x: pin.width / 2
                anchorPoint.y: pin.height
                sourceItem: Kirigami.Icon {
                    id: pin
                    source: "mark-location"
                    width: Kirigami.Units.iconSizes.medium
                    height: width
                    color: Kirigami.Theme.negativeTextColor
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: Qt.openUrlExternally(root.osmUrl)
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
