// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

// Circular face avatars with names for the people found in the current image.
ColumnLayout {
    id: root

    property url imageUrl
    readonly property int count: repeater.count

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Heading {
        level: 4
        text: i18nc("@title:group", "People")
    }

    Flow {
        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing

        Repeater {
            id: repeater
            model: Koko.FacesForImageModel {
                url: root.imageUrl
            }
            delegate: ColumnLayout {
                id: face
                required property string name
                required property url avatar

                spacing: Kirigami.Units.smallSpacing

                Kirigami.Avatar {
                    Layout.alignment: Qt.AlignHCenter
                    implicitWidth: Kirigami.Units.gridUnit * 3
                    implicitHeight: Kirigami.Units.gridUnit * 3
                    source: face.avatar
                    name: face.name
                    imageMode: Kirigami.Avatar.AlwaysShowImage
                }
                QQC2.Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.maximumWidth: Kirigami.Units.gridUnit * 4
                    text: face.name.length > 0 ? face.name : i18nc("@label unnamed person", "Unknown")
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignHCenter
                    font: Kirigami.Theme.smallFont
                }
            }
        }
    }
}
