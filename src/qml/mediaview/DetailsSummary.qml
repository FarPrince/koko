// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

// Samsung-Gallery-style summary shown at the top of the Details pane.
ColumnLayout {
    id: root

    required property Koko.Exiv2Extractor extractor

    signal mapRequested(real latitude, real longitude)

    readonly property bool isVideo: extractor.mimeType.startsWith("video/")

    spacing: Kirigami.Units.largeSpacing

    component InfoRow: RowLayout {
        id: row
        property alias icon: ic.source
        property string text
        property string subText
        visible: text.length > 0
        spacing: Kirigami.Units.largeSpacing
        Layout.fillWidth: true

        Kirigami.Icon {
            id: ic
            Layout.alignment: Qt.AlignTop
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: Kirigami.Units.iconSizes.smallMedium
        }
        ColumnLayout {
            spacing: 0
            Layout.fillWidth: true
            QQC2.Label {
                Layout.fillWidth: true
                text: row.text
                wrapMode: Text.WrapAnywhere
            }
            QQC2.Label {
                Layout.fillWidth: true
                visible: row.subText.length > 0
                text: row.subText
                wrapMode: Text.Wrap
                opacity: 0.7
                font: Kirigami.Theme.smallFont
            }
        }
    }

    Kirigami.Heading {
        Layout.fillWidth: true
        level: 2
        text: i18nc("@title", "Details")
    }

    // Date and time on one line
    InfoRow {
        icon: "view-calendar-symbolic"
        text: root.extractor.dateTimeText
    }

    // Full file path (no separate file name line)
    InfoRow {
        icon: "folder-symbolic"
        text: root.extractor.localPath
        subText: [root.extractor.resolutionText, root.extractor.fileSizeText].filter(s => s.length > 0).join("  ·  ")
    }

    // Camera and exposure
    InfoRow {
        icon: "camera-photo-symbolic"
        text: root.extractor.cameraModel
        subText: root.extractor.exposureSummary
    }

    // Video-only details (QtMultimedia probe), degrades to nothing on failure
    Loader {
        Layout.fillWidth: true
        active: root.isVideo
        visible: active && status === Loader.Ready
        source: "VideoDetails.qml"
        onLoaded: item.fileUrl = Qt.binding(() => root.extractor.filePath)
    }

    // People
    Loader {
        Layout.fillWidth: true
        active: true
        visible: status === Loader.Ready && item && item.count > 0
        source: "PeopleRow.qml"
        onLoaded: item.imageUrl = Qt.binding(() => root.extractor.filePath)
    }

    // Location (only with GPS data)
    Loader {
        Layout.fillWidth: true
        active: root.extractor.hasLocation
        visible: active && status === Loader.Ready
        source: "LocationSection.qml"
        onLoaded: {
            item.latitude = Qt.binding(() => root.extractor.latitude);
            item.longitude = Qt.binding(() => root.extractor.longitude);
            item.placeName = Qt.binding(() => root.extractor.placeName);
            item.mapRequested.connect(() => root.mapRequested(root.extractor.latitude, root.extractor.longitude));
        }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }
}
