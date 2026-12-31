/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko
import org.kde.photos.thumbnails as KokoThumbnails

/**
 * Reusable date-grouped grid of mixed-size (normal / wide / tall) square-cornered tiles.
 *
 * `model` is any gallery model (ideally a Koko.GallerySortFilterProxyModel, sorted newest first,
 * on top of Koko.GalleryAllImagesModel). Rows are grouped by the "modified" role's day. Optional
 * roles "place", "favorite", "isVideo" and "durationText" enrich the tiles.
 */
Item {
    id: root

    property var model: null

    /// Target tile edge in pixels; the column count follows from the width. Bound to the zoom slider.
    property real tileSize: 180
    readonly property real minTileSize: 96
    readonly property real maxTileSize: 360
    readonly property int columns: Math.max(2, Math.round(grid.width / root.tileSize))
    readonly property real cellSize: Math.floor((grid.width - root.margin * 2 + root.spacing) / root.columns)

    property bool showZoomControl: true
    property bool showDateHeaders: true
    property int spacing: 2
    property int margin: Kirigami.Units.smallSpacing

    /// URLs of the selected tiles. Ctrl+click or long press toggles selection.
    property var selectedUrls: []
    readonly property bool selectionMode: selectedUrls.length > 0
    readonly property int count: grouper.groups.reduce((sum, group) => sum + group.count, 0)
    readonly property Item view: grid

    /// Emitted when a tile is opened. `row` is the row in `model`.
    signal activated(url url, int row)
    signal contextRequested(url url, int row, point globalPos)

    function clearSelection() {
        selectedUrls = [];
    }

    function toggleSelected(url) {
        const s = selectedUrls.slice();
        const i = s.indexOf(url.toString());
        if (i >= 0) {
            s.splice(i, 1);
        } else {
            s.push(url.toString());
        }
        selectedUrls = s;
    }

    function scrollToRow(row) {
        for (let g = 0; g < grouper.groups.length; ++g) {
            const group = grouper.groups[g];
            if (row >= group.first && row < group.first + group.count) {
                grid.positionViewAtIndex(g, ListView.Beginning);
                return;
            }
        }
    }

    // First-fit dense packing of 1x1 / 2x1 / 1x2 tiles. Returns {tiles: [{col,row,w,h}], rows}.
    function pack(shapes, cols) {
        const occupied = [];
        const tiles = [];
        let rowsUsed = 0;
        let firstFree = 0;
        const isFree = (r, c) => !(occupied[r] && occupied[r][c]);
        const mark = (r, c) => {
            if (!occupied[r]) {
                occupied[r] = [];
            }
            occupied[r][c] = true;
        };
        for (let i = 0; i < shapes.length; ++i) {
            let w = 1, h = 1;
            if (shapes[i] === 1 && cols >= 2) {
                w = 2;
            } else if (shapes[i] === 2) {
                h = 2;
            }
            let placed = false;
            for (let r = firstFree; !placed; ++r) {
                for (let c = 0; c + w <= cols; ++c) {
                    let ok = true;
                    for (let dr = 0; dr < h && ok; ++dr) {
                        for (let dc = 0; dc < w && ok; ++dc) {
                            ok = isFree(r + dr, c + dc);
                        }
                    }
                    if (ok) {
                        for (let dr = 0; dr < h; ++dr) {
                            for (let dc = 0; dc < w; ++dc) {
                                mark(r + dr, c + dc);
                            }
                        }
                        tiles.push({col: c, row: r, w: w, h: h});
                        rowsUsed = Math.max(rowsUsed, r + h);
                        placed = true;
                        break;
                    }
                }
            }
            while (firstFree < rowsUsed) {
                let full = true;
                for (let c = 0; c < cols; ++c) {
                    if (isFree(firstFree, c)) {
                        full = false;
                        break;
                    }
                }
                if (!full) {
                    break;
                }
                ++firstFree;
            }
        }
        return {tiles: tiles, rows: rowsUsed};
    }

    Koko.PictureGrouper {
        id: grouper
        model: root.model
        onGroupsChanged: root.reload()
    }

    Component.onCompleted: reload()

    // Replacing the groups sends a ListView back to the top, so return to the day in view
    function reload() {
        let day = "";
        let offset = 0;
        const first = grid.atYBeginning ? -1 : grid.indexAt(1, grid.contentY + 1);
        if (first >= 0 && grid.itemAtIndex(first)) {
            day = grid.model[first].title;
            offset = grid.contentY - grid.itemAtIndex(first).y;
        }
        grid.model = grouper.groups;
        const index = day ? grouper.groups.findIndex(group => group.title === day) : -1;
        if (index >= 0) {
            grid.forceLayout();
            grid.positionViewAtIndex(index, ListView.Beginning);
            grid.contentY += offset;
            grid.returnToBounds();
        }
    }

    ListView {
        id: grid
        anchors.fill: parent
        clip: true
        cacheBuffer: Math.max(0, height)
        reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        // Set by reload(), which keeps the scroll position
        model: []

        Controls.ScrollBar.vertical: Controls.ScrollBar {}

        delegate: Item {
            id: groupItem

            required property var modelData
            required property int index

            readonly property var placement: root.pack(grouper.shapes(modelData.first, modelData.count), root.columns)
            readonly property real headerHeight: root.showDateHeaders ? Kirigami.Units.gridUnit * 2 + Kirigami.Units.smallSpacing : 0

            width: grid.width
            height: headerHeight + placement.rows * root.cellSize + Kirigami.Units.largeSpacing

            RowLayout {
                id: header
                visible: root.showDateHeaders
                x: root.margin + Kirigami.Units.smallSpacing
                y: Kirigami.Units.smallSpacing
                height: Kirigami.Units.gridUnit * 2
                width: parent.width - x * 2
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Heading {
                    level: 3
                    text: groupItem.modelData.title
                    type: Kirigami.Heading.Type.Primary
                }
                Controls.Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: groupItem.modelData.place
                    color: Kirigami.Theme.disabledTextColor
                    elide: Text.ElideRight
                }
                Item {
                    Layout.fillWidth: true
                    visible: groupItem.modelData.place.length === 0
                }
            }

            Repeater {
                model: groupItem.modelData.count

                delegate: Item {
                    id: tile

                    required property int index

                    readonly property int row: groupItem.modelData.first + index
                    readonly property var info: grouper.itemData(row)
                    readonly property var place: groupItem.placement.tiles[index]
                    readonly property bool selected: root.selectedUrls.indexOf(String(info.url)) >= 0

                    x: root.margin + (place ? place.col : 0) * root.cellSize
                    y: groupItem.headerHeight + (place ? place.row : 0) * root.cellSize
                    width: (place ? place.w : 1) * root.cellSize - root.spacing
                    height: (place ? place.h : 1) * root.cellSize - root.spacing
                    visible: !!place

                    Rectangle { // square corners, no radius
                        anchors.fill: parent
                        color: Kirigami.Theme.alternateBackgroundColor
                    }

                    // Pictures fill their tile; the thumbnail stays underneath for videos and for
                    // formats Image cannot read
                    KokoThumbnails.ThumbnailItem {
                        anchors.fill: parent
                        visible: picture.status !== Image.Ready
                        fileItem: tile.info.fileItem
                        priority: tile.row
                        opacity: tile.selected ? 0.65 : 1
                    }

                    Image {
                        id: picture
                        anchors.fill: parent
                        source: (tile.info.isVideo ?? false) ? "" : (tile.info.url ?? "")
                        sourceSize.width: 512
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        autoTransform: true
                        opacity: tile.selected ? 0.65 : 1
                    }

                    Kirigami.Icon {
                        visible: tile.info.isVideo ?? false
                        anchors.centerIn: parent
                        width: Kirigami.Units.iconSizes.large
                        height: width
                        source: "media-playback-start-symbolic"
                        color: "white"
                    }

                    Loader {
                        id: durationLoader
                        active: (tile.info.isVideo ?? false) && !tile.info.durationText
                        sourceComponent: VideoDuration {
                            source: tile.info.url
                        }
                    }

                    // Video duration badge
                    Rectangle {
                        visible: (tile.info.isVideo ?? false)
                        anchors { left: parent.left; bottom: parent.bottom; margins: Kirigami.Units.smallSpacing }
                        color: "#99000000"
                        width: durationRow.implicitWidth + Kirigami.Units.smallSpacing * 2
                        height: durationRow.implicitHeight + Kirigami.Units.smallSpacing
                        Row {
                            id: durationRow
                            anchors.centerIn: parent
                            spacing: Kirigami.Units.smallSpacing
                            Kirigami.Icon {
                                width: Kirigami.Units.iconSizes.small
                                height: width
                                source: "video-x-generic-symbolic"
                                color: "white"
                            }
                            Controls.Label {
                                visible: text.length > 0
                                text: tile.info.durationText || (durationLoader.item?.text ?? "")
                                color: "white"
                                font: Kirigami.Theme.smallFont
                            }
                        }
                    }

                    // Favorite heart overlay
                    Kirigami.Icon {
                        visible: tile.info.favorite ?? false
                        anchors { right: parent.right; bottom: parent.bottom; margins: Kirigami.Units.smallSpacing }
                        width: Kirigami.Units.iconSizes.smallMedium
                        height: width
                        source: "emblem-favorite"
                        color: "white"
                    }

                    // Selection check
                    Kirigami.Icon {
                        visible: tile.selected
                        anchors { left: parent.left; top: parent.top; margins: Kirigami.Units.smallSpacing }
                        width: Kirigami.Units.iconSizes.smallMedium
                        height: width
                        source: "checkbox"
                    }

                    Rectangle {
                        anchors.fill: parent
                        color: "transparent"
                        border.width: tile.selected ? 3 : 0
                        border.color: Kirigami.Theme.highlightColor
                    }

                    Rectangle {
                        anchors.fill: parent
                        color: Kirigami.Theme.highlightColor
                        opacity: hover.hovered ? 0.12 : 0
                    }

                    HoverHandler {
                        id: hover
                    }

                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        onTapped: (point, button) => {
                            const url = tile.info.url;
                            if (root.selectionMode || (point.modifiers & Qt.ControlModifier)) {
                                root.toggleSelected(url);
                            } else {
                                root.activated(url, tile.row);
                            }
                        }
                        onLongPressed: root.toggleSelected(tile.info.url)
                    }

                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: (point, button) => root.contextRequested(tile.info.url, tile.row, point.globalPosition)
                    }
                }
            }
        }
    }

    // Ctrl + wheel zoom
    WheelHandler {
        acceptedModifiers: Qt.ControlModifier
        onWheel: event => {
            root.tileSize = Math.max(root.minTileSize, Math.min(root.maxTileSize, root.tileSize - event.angleDelta.y / 8));
        }
    }

    // Size / zoom control
    Rectangle {
        id: zoomControl
        visible: root.showZoomControl
        anchors { right: parent.right; bottom: parent.bottom; margins: Kirigami.Units.largeSpacing }
        radius: height / 2
        color: Kirigami.Theme.backgroundColor
        border.color: Kirigami.ColorUtils.linearInterpolation(Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor, 0.2)
        implicitWidth: zoomRow.implicitWidth + Kirigami.Units.largeSpacing * 2
        implicitHeight: zoomRow.implicitHeight + Kirigami.Units.smallSpacing * 2
        width: implicitWidth
        height: implicitHeight
        opacity: 0.95

        RowLayout {
            id: zoomRow
            anchors.centerIn: parent
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                source: "zoom-out"
                implicitWidth: Kirigami.Units.iconSizes.small
                implicitHeight: implicitWidth
            }
            Controls.Slider {
                id: zoomSlider
                Layout.preferredWidth: Kirigami.Units.gridUnit * 8
                from: root.minTileSize
                to: root.maxTileSize
                stepSize: 8
                // Larger value = bigger tiles = fewer columns
                value: root.tileSize
                onMoved: root.tileSize = value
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
    }
}
