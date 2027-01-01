/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtLocation
import QtPositioning

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko
import org.kde.photos.thumbnails as KokoThumbnails

/**
 * Pictures on an OpenStreetMap map. Pins show a thumbnail of the pictures taken in that area,
 * clustered by zoom level. A list of places sits beside the map in wide windows and below it in
 * narrower ones. Selecting a pin or a place shows its pictures.
 */
Kirigami.Page {
    id: page

    property var navigationActions: null
    property var mainWindow: null

    // Set to open the map on one spot instead of fitting every picture in view
    property real startLatitude: NaN
    property real startLongitude: NaN
    readonly property bool hasStart: !isNaN(startLatitude) && !isNaN(startLongitude)

    // Material 3 window size classes: expanded layouts start at 840dp
    readonly property bool expanded: width >= Kirigami.Units.gridUnit * 47

    property var selectedUrls: []
    property string selectedName
    readonly property bool hasSelection: selectedUrls.length > 0

    title: i18nc("@title", "Locations")
    padding: 0

    actions: [
        Kirigami.Action {
            visible: !Koko.LocalMap.available && !Koko.LocalMap.downloading
            icon.name: "download-symbolic"
            text: i18nc("@action:button", "Download offline map")
            tooltip: i18nc("@info:tooltip", "A world map with borders, main roads and city names, drawn when there is no connection or while the online map loads")
            onTriggered: Koko.LocalMap.download()
        },
        Kirigami.Action {
            visible: Koko.LocalMap.downloading
            icon.name: "dialog-cancel"
            text: i18nc("@action:button %1 is a percentage", "Downloading map: %1% (cancel)", Math.round(Koko.LocalMap.progress * 100))
            onTriggered: Koko.LocalMap.cancel()
        },
        Kirigami.Action {
            visible: page.hasSelection
            icon.name: "go-previous-symbolic"
            text: i18nc("@action:button", "All places")
            onTriggered: page.clearSelection()
        }
    ]

    function select(name: string, urls: var, latitude: real, longitude: real, zoomTo: real): void {
        page.selectedName = name;
        page.selectedUrls = urls;
        if (zoomTo > 0) {
            map.center = QtPositioning.coordinate(latitude, longitude);
            map.zoomLevel = Math.max(map.zoomLevel, zoomTo);
        }
    }

    function clearSelection(): void {
        page.selectedUrls = [];
        page.selectedName = "";
    }

    // Zoom first: at a wide zoom the map limits how far north or south it can be centred
    function showStart(): void {
        if (page.hasStart) {
            map.zoomLevel = 13;
            map.center = QtPositioning.coordinate(page.startLatitude, page.startLongitude);
        } else {
            page.fitAll();
        }
    }

    // Fit once, when the pictures first arrive. The model reports again every time it regroups
    // for a new zoom level, and fitting then would undo the zoom.
    property bool fitted: false

    function fitOnLoad(): void {
        if (!page.hasStart && !page.fitted) {
            page.fitAll();
        }
    }

    function fitAll(): void {
        const b = pins.bounds();
        if (!map.mapReady || !b.valid) {
            return;
        }
        // The layout first hands the map a sliver, which says nothing about the room there will be
        if (map.width < Kirigami.Units.gridUnit * 12 || map.height < Kirigami.Units.gridUnit * 12) {
            return;
        }
        const lonSpan = Math.max((b.maxLongitude - b.minLongitude) * 1.4, 0.02);
        const latSpan = Math.max((b.maxLatitude - b.minLatitude) * 1.4, 0.02);
        page.fitted = true;
        const zoomLon = Math.log(360 * map.width / 256 / lonSpan) / Math.LN2;
        const zoomLat = Math.log(180 * map.height / 256 / latSpan) / Math.LN2;
        // Zoom first, as in showStart
        map.zoomLevel = Math.max(1, Math.min(14, Math.floor(Math.min(zoomLon, zoomLat))));
        map.center = QtPositioning.coordinate((b.minLatitude + b.maxLatitude) / 2, (b.minLongitude + b.maxLongitude) / 2);
    }

    // One row per pin, regrouped as the map zoom changes
    Koko.GalleryPlacesModel {
        id: pins
        grouping: Koko.GalleryPlacesModel.Clusters
        clusterZoom: map.zoomLevel
        onPhotoCountChanged: Qt.callLater(page.fitOnLoad)
    }

    // One row per named place
    Koko.GalleryPlacesModel {
        id: places
        grouping: Koko.GalleryPlacesModel.Places
    }

    Koko.GalleryUrlListModel {
        id: selectedPictures
        heading: page.selectedName
        urls: page.selectedUrls
    }

    Plugin {
        id: osmPlugin
        name: "osm"

        PluginParameter {
            name: "osm.useragent"
            value: "Koko"
        }
        PluginParameter {
            name: "osm.mapping.providersrepository.disabled"
            value: true
        }
        // Keep tiles already seen, on disk and in memory, so zooming back is instant
        PluginParameter {
            name: "osm.mapping.cache.disk.size"
            value: 524288000 // 500 MiB
        }
        PluginParameter {
            name: "osm.mapping.cache.memory.size"
            value: 67108864 // 64 MiB
        }
        PluginParameter {
            name: "osm.mapping.cache.texture.size"
            value: 67108864
        }
        // OpenStreetMap's tile policy does not allow fetching ahead, and it delays what is visible
        PluginParameter {
            name: "osm.mapping.prefetching_style"
            value: "NoPrefetching"
        }
    }

    GridLayout {
        anchors.fill: parent
        columns: page.expanded ? 3 : 1
        columnSpacing: 0
        rowSpacing: 0

        // Map
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: Kirigami.Units.gridUnit * 12

            WorldBackground {
                anchors.fill: parent
                map: map
            }

            Map {
                id: map
                anchors.fill: parent
                // Where tiles have not arrived, the world map underneath shows through
                color: "transparent"
                plugin: osmPlugin
                center: QtPositioning.coordinate(20, 0)
                zoomLevel: 2
                // The list follows the map, once it has stopped moving
                onCenterChanged: placeSorter.restart()
                onZoomLevelChanged: placeSorter.restart()

                Timer {
                    id: placeSorter
                    interval: 250
                    onTriggered: places.sortFrom(map.center.latitude, map.center.longitude)
                }
                minimumZoomLevel: 1
                maximumZoomLevel: 19
                Component.onCompleted: Qt.callLater(page.showStart)
                // The pictures can be there before the map is ready for them, or has a size. A zoom
                // set that early does not stick.
                onMapReadyChanged: Qt.callLater(page.showStart)
                onWidthChanged: Qt.callLater(page.fitOnLoad)
                onHeightChanged: Qt.callLater(page.fitOnLoad)

                DragHandler {
                    target: null
                    onTranslationChanged: delta => map.pan(-delta.x, -delta.y)
                }
                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    rotationScale: 1 / 120
                    property: "zoomLevel"
                }
                PinchHandler {
                    target: null
                    onScaleChanged: delta => map.zoomLevel += Math.log(delta) / Math.LN2
                }

                MapItemView {
                    model: pins

                    delegate: MapQuickItem {
                        id: pin

                        required property string name
                        required property real latitude
                        required property real longitude
                        required property int count
                        required property var previewItem
                        required property var urls

                        coordinate: QtPositioning.coordinate(latitude, longitude)
                        anchorPoint: Qt.point(Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 4.5)
                        zoomLevel: 0

                        sourceItem: Item {
                            width: Kirigami.Units.gridUnit * 4
                            height: Kirigami.Units.gridUnit * 4.5

                            // Pointer tip
                            Rectangle {
                                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
                                width: Kirigami.Units.gridUnit * 0.7
                                height: width
                                rotation: 45
                                color: Kirigami.Theme.highlightColor
                            }

                            Rectangle {
                                id: frame
                                width: Kirigami.Units.gridUnit * 4
                                height: width
                                color: Kirigami.Theme.highlightColor

                                // The saved thumbnail: decoding the full picture again for
                                // every zoom level made zooming slow and left markers grey
                                KokoThumbnails.ThumbnailItem {
                                    anchors { fill: parent; margins: 3 }
                                    fileItem: pin.previewItem
                                    priority: 0
                                }
                            }

                            // Count badge
                            Rectangle {
                                visible: pin.count > 1
                                anchors { right: frame.right; top: frame.top; margins: -Kirigami.Units.smallSpacing }
                                height: Kirigami.Units.gridUnit * 1.4
                                width: Math.max(height, badgeLabel.implicitWidth + Kirigami.Units.largeSpacing)
                                radius: height / 2
                                color: Kirigami.Theme.negativeBackgroundColor
                                border.color: Kirigami.Theme.backgroundColor

                                Controls.Label {
                                    id: badgeLabel
                                    anchors.centerIn: parent
                                    text: pin.count
                                    font.bold: true
                                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                                    color: Kirigami.Theme.negativeTextColor
                                }
                            }

                            TapHandler {
                                onTapped: page.select(pin.name, pin.urls, pin.latitude, pin.longitude, 0)
                            }
                        }
                    }
                }
            }

            // Required OpenStreetMap attribution
            Controls.Label {
                anchors { right: parent.right; bottom: parent.bottom }
                padding: Kirigami.Units.smallSpacing
                text: "© OpenStreetMap contributors"
                font: Kirigami.Theme.smallFont
                color: "black"
                background: Rectangle {
                    color: "#B3FFFFFF"
                }
            }

            // Map controls
            ColumnLayout {
                anchors { right: parent.right; top: parent.top; margins: Kirigami.Units.largeSpacing }

                Controls.RoundButton {
                    icon.name: "zoom-in-symbolic"
                    onClicked: map.zoomLevel += 1
                    Controls.ToolTip.text: i18nc("@info:tooltip", "Zoom in")
                    Controls.ToolTip.visible: hovered
                }
                Controls.RoundButton {
                    icon.name: "zoom-out-symbolic"
                    onClicked: map.zoomLevel -= 1
                    Controls.ToolTip.text: i18nc("@info:tooltip", "Zoom out")
                    Controls.ToolTip.visible: hovered
                }
                Controls.RoundButton {
                    icon.name: "zoom-fit-best-symbolic"
                    onClicked: page.fitAll()
                    Controls.ToolTip.text: i18nc("@info:tooltip", "Show all pictures")
                    Controls.ToolTip.visible: hovered
                }
            }

            Kirigami.InlineMessage {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Kirigami.Units.largeSpacing }
                visible: Koko.LocalMap.error.length > 0
                type: Kirigami.MessageType.Error
                text: Koko.LocalMap.error
            }

            Controls.BusyIndicator {
                anchors { left: parent.left; top: parent.top; margins: Kirigami.Units.largeSpacing }
                running: pins.busy
                visible: running
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: !page.expanded
            Layout.fillHeight: page.expanded
        }

        // Places list or the pictures of the selected place
        Item {
            Layout.fillHeight: true
            Layout.fillWidth: !page.expanded
            Layout.preferredWidth: page.expanded ? Math.min(Kirigami.Units.gridUnit * 24, page.width * 0.4) : -1
            Layout.preferredHeight: page.expanded ? -1 : page.height * 0.45

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing

                    Controls.ToolButton {
                        visible: page.hasSelection
                        icon.name: "go-previous-symbolic"
                        onClicked: page.clearSelection()
                        Controls.ToolTip.text: i18nc("@info:tooltip", "Back to all places")
                        Controls.ToolTip.visible: hovered
                    }
                    Kirigami.Heading {
                        Layout.fillWidth: true
                        Layout.leftMargin: page.hasSelection ? 0 : Kirigami.Units.smallSpacing
                        level: 3
                        elide: Text.ElideRight
                        text: page.hasSelection
                            ? page.selectedName.length > 0 ? page.selectedName : i18nc("@title", "Selected area")
                            : i18nc("@title", "Places")
                    }
                    Controls.Label {
                        color: Kirigami.Theme.disabledTextColor
                        text: page.hasSelection
                            ? i18np("%1 picture", "%1 pictures", page.selectedUrls.length)
                            : i18np("%1 place", "%1 places", placeList.count)
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: page.hasSelection ? 1 : 0

                    ListView {
                        id: placeList
                        clip: true
                        model: places
                        boundsBehavior: Flickable.StopAtBounds

                        Controls.ScrollBar.vertical: Controls.ScrollBar {}

                        delegate: Controls.ItemDelegate {
                            id: placeDelegate

                            required property string name
                            required property real latitude
                            required property real longitude
                            required property int count
                            required property var previewItem
                            required property var urls

                            width: ListView.view.width

                            contentItem: RowLayout {
                                spacing: Kirigami.Units.largeSpacing

                                Rectangle {
                                    Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                                    Layout.preferredHeight: Kirigami.Units.gridUnit * 3
                                    color: Kirigami.Theme.alternateBackgroundColor

                                    KokoThumbnails.ThumbnailItem {
                                        anchors.fill: parent
                                        fileItem: placeDelegate.previewItem
                                        priority: 0
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: placeDelegate.name
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: i18np("%1 picture", "%1 pictures", placeDelegate.count)
                                        color: Kirigami.Theme.disabledTextColor
                                    }
                                }
                            }

                            onClicked: page.select(name, urls, latitude, longitude, 10)
                        }

                        Kirigami.PlaceholderMessage {
                            anchors.centerIn: parent
                            width: parent.width - Kirigami.Units.gridUnit * 2
                            visible: placeList.count === 0 && !places.busy
                            icon.name: "mark-location-symbolic"
                            text: i18nc("@info:placeholder", "No pictures with a location")
                            explanation: i18nc("@info:placeholder", "Pictures that have GPS information will appear on the map")
                        }
                    }

                    PictureBrowser {
                        sourceModel: selectedPictures
                        mainWindow: page.mainWindow
                        navigationActions: page.navigationActions
                    }
                }
            }
        }
    }
}
