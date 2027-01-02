/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Window

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko
import org.kde.photos.thumbnails as KokoThumbnails

/**
 * Reusable date-grouped rows of square-cornered tiles, each the shape of its picture.
 *
 * `model` is any gallery model (ideally a Koko.GallerySortFilterProxyModel, sorted newest first,
 * on top of Koko.GalleryAllImagesModel). Rows are grouped by the "modified" role's day. Optional
 * roles "place", "favorite", "isVideo" and "durationText" enrich the tiles.
 */
Item {
    id: root

    property var model: null

    /// Target row height in pixels. Bound to the zoom slider.
    property real tileSize: 180
    readonly property real minTileSize: 96
    readonly property real maxTileSize: 360
    /// Width the rows fill
    readonly property real rowWidth: Math.floor(grid.width - root.margin * 2)

    property bool showZoomControl: true
    property bool showDateHeaders: true
    property int spacing: 2
    property int margin: Kirigami.Units.smallSpacing

    /// URLs of the selected tiles. Ctrl+click or long press toggles selection.
    property var selectedUrls: []
    readonly property bool selectionMode: selectedUrls.length > 0
    readonly property int count: grouper.groups.reduce((sum, group) => sum + group.count, 0)
    readonly property Item view: grid
    /// The tiles are where they will stay, and their pictures are there
    readonly property bool settled: !relayout.running && loading === 0 && (bands.length > 0 || count === 0)
    /// How many pictures are still being read
    property int loading: 0

    /// Emitted when a tile is opened. `row` is the row in `model`.
    signal activated(url url, int row)
    signal contextRequested(url url, int row, point globalPos)

    function clearSelection() {
        selectedUrls = [];
    }

    function zoomBy(angleDelta) {
        root.tileSize = Math.max(root.minTileSize, Math.min(root.maxTileSize, root.tileSize + angleDelta / 8));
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
        const index = root.bands.findIndex(band => band.tiles.some(tile => tile.row === row));
        if (index >= 0) {
            grid.positionViewAtIndex(index, ListView.Beginning);
        }
    }

    // Splits pictures, in order, into rows. A row takes pictures until, at the target height,
    // it would be full, then takes the height that makes them fill the width exactly. Nothing is
    // cropped. The last row of a day keeps the target height.
    function justify(aspects, width, height, spacing) {
        const rows = [];
        let start = 0;
        let sum = 0;
        for (let i = 0; i < aspects.length; ++i) {
            sum += aspects[i];
            const gaps = (i - start) * spacing;
            const full = sum * height + gaps >= width;
            if (full || i === aspects.length - 1) {
                const fitted = (width - gaps) / sum;
                const h = Math.max(1, Math.floor(full ? fitted : Math.min(height, fitted)));
                const tiles = [];
                let x = 0;
                for (let j = start; j <= i; ++j) {
                    const w = Math.round(aspects[j] * h);
                    tiles.push({x: x, w: w});
                    x += w + spacing;
                }
                rows.push({first: start, height: h, tiles: tiles});
                start = i + 1;
                sum = 0;
            }
        }
        return rows;
    }

    Koko.PictureGrouper {
        id: grouper
        model: root.model
        onGroupsChanged: root.reload()
        onShapesChanged: reshape.restart()
    }

    // Tiles take their real shape once shown, but not while the view is moving
    Timer {
        id: reshape
        interval: 700
        onTriggered: {
            if (grid.moving || scrollBar.pressed || wheel.active) {
                restart();
            } else {
                root.reload();
            }
        }
    }

    Component.onCompleted: reload()
    onRowWidthChanged: {
        if (root.bands.length === 0) {
            // Nothing on screen yet: no reason to wait
            Qt.callLater(root.relayoutIfNeeded);
        } else {
            relayout.restart();
        }
    }
    onTileSizeChanged: relayout.restart()
    // Later, as the sidebar's width only comes back after this
    onVisibleChanged: Qt.callLater(root.relayoutIfNeeded)

    // A page covers the whole window when it is open, which also takes the sidebar's width away
    // from whatever is underneath. Laying out again for that, and again on the way back, made the
    // pictures jump just as they came back into view.
    function relayoutIfNeeded(): void {
        if (root.visible && (root.rowWidth !== root.builtWidth || root.tileSize !== root.builtTileSize)) {
            root.reload();
        }
    }

    // Not on every pixel of a window or slider drag
    Timer {
        id: relayout
        interval: 60
        onTriggered: root.relayoutIfNeeded()
    }

    // What the rows on screen were laid out for
    property real builtWidth: -1
    property real builtTileSize: -1

    // How many rows of pictures one delegate holds. A day can have thousands of pictures, and only
    // the bands near the view are built.
    readonly property int bandRows: 3
    property var bands: []

    function buildBands() {
        const result = [];
        if (!(root.rowWidth > 0)) {
            return result;
        }
        for (const group of grouper.groups) {
            const rows = root.justify(grouper.aspects(group.first, group.count), root.rowWidth, root.tileSize, root.spacing);
            for (let start = 0, part = 0; start < rows.length; start += root.bandRows, ++part) {
                const tiles = [];
                let y = 0;
                for (const line of rows.slice(start, start + root.bandRows)) {
                    for (let i = 0; i < line.tiles.length; ++i) {
                        const tile = line.tiles[i];
                        tiles.push({row: group.first + line.first + i, x: tile.x, y: y, w: tile.w, h: line.height});
                    }
                    y += line.height + root.spacing;
                }
                result.push({
                    title: group.title,
                    date: group.date,
                    place: group.place,
                    part: part,
                    height: y,
                    last: start + root.bandRows >= rows.length,
                    tiles: tiles
                });
            }
        }
        return result;
    }

    /// Shows the first pictures, when the grid is given other ones
    function showFromTop(): void {
        grid.positionViewAtBeginning();
    }

    // Replacing the model sends a ListView back to the top, so return to the band in view
    function reload() {
        let day = "";
        let part = 0;
        let offset = 0;
        const first = grid.atYBeginning ? -1 : grid.indexAt(1, grid.contentY + 1);
        if (first >= 0 && root.bands[first] && grid.itemAtIndex(first)) {
            day = root.bands[first].title;
            part = root.bands[first].part;
            offset = grid.contentY - grid.itemAtIndex(first).y;
        }
        root.builtWidth = root.rowWidth;
        root.builtTileSize = root.tileSize;
        root.bands = buildBands();
        grid.model = root.bands.length;
        let index = -1;
        for (let i = 0; day && i < root.bands.length; ++i) {
            if (root.bands[i].title === day && root.bands[i].part <= part) {
                index = i;
            }
        }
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
        // The scroll bar has its own strip, so no picture goes under it
        anchors.rightMargin: scrollBar.width
        clip: true
        cacheBuffer: Math.max(0, height)
        reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        // Set by reload(), which keeps the scroll position
        model: 0

        Controls.ScrollBar.vertical: scrollBar

        // Wheel notches and touchpad movement as in other KDE programs, not a phone-like flick
        Kirigami.WheelHandler {
            id: wheel
            property bool active: false
            target: grid
            // Ctrl + wheel zooms, below
            pageScrollModifiers: Qt.ShiftModifier
            onWheel: event => {
                if (event.modifiers & Qt.ControlModifier) {
                    event.accepted = true;
                    root.zoomBy(event.angleDelta.y);
                } else {
                    dateBubbleTimer.restart();
                }
            }
        }

        // Anything that moves the view while the user is at it shows the date
        onMovingChanged: if (!moving) {
            dateBubbleTimer.restart();
        }

        delegate: Item {
            id: groupItem

            required property int index

            readonly property var band: root.bands[index] ?? {title: "", place: "", part: 0, height: 0, last: false, tiles: []}
            readonly property real headerHeight: root.showDateHeaders && band.part === 0 ? Kirigami.Units.gridUnit * 2 + Kirigami.Units.smallSpacing : 0

            width: grid.width
            height: headerHeight + band.height + (band.last ? Kirigami.Units.largeSpacing : 0)

            RowLayout {
                id: header
                visible: groupItem.headerHeight > 0
                x: root.margin + Kirigami.Units.smallSpacing
                y: Kirigami.Units.smallSpacing
                height: Kirigami.Units.gridUnit * 2
                width: parent.width - x * 2
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Heading {
                    level: 3
                    text: groupItem.band.title
                    type: Kirigami.Heading.Type.Primary
                }
                Controls.Label {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: groupItem.band.place
                    color: Kirigami.Theme.disabledTextColor
                    elide: Text.ElideRight
                }
                Item {
                    Layout.fillWidth: true
                    visible: groupItem.band.place.length === 0
                }
            }

            Repeater {
                model: groupItem.band.tiles.length

                delegate: Item {
                    id: tile

                    required property int index

                    readonly property var place: groupItem.band.tiles[index]
                    readonly property int row: place ? place.row : -1
                    readonly property var info: grouper.itemData(row)
                    readonly property bool selected: root.selectedUrls.indexOf(String(info.url)) >= 0

                    x: root.margin + (place ? place.x : 0)
                    y: groupItem.headerHeight + (place ? place.y : 0)
                    width: place ? place.w : 0
                    height: place ? place.h : 0
                    visible: !!place

                    Rectangle { // square corners, no radius
                        anchors.fill: parent
                        color: Kirigami.Theme.alternateBackgroundColor
                        // Only while there is nothing to show yet
                        visible: picture.status !== Image.Ready && !thumbnail.ready
                    }

                    // Only for what the picture below cannot show: videos, and formats Qt cannot read
                    Loader {
                        id: thumbnail
                        readonly property bool ready: item?.thumbnailReady ?? false
                        anchors.fill: parent
                        active: tile.info.fileItem !== undefined && (!tile.info.picture || picture.status === Image.Error)
                        opacity: tile.selected ? 0.65 : 1
                        sourceComponent: KokoThumbnails.ThumbnailItem {
                            fileItem: tile.info.fileItem
                            fit: true
                            priority: tile.row
                            onThumbnailArrived: arrival.play()
                            onPreviewSizeChanged: {
                                if (previewSize.width > 0) {
                                    grouper.learnShape(tile.info.url, previewSize.width, previewSize.height);
                                }
                            }
                        }
                    }

                    // Late pictures fade in instead of popping up. Most are there within a few
                    // frames, and fading those would make scrolling flicker.
                    NumberAnimation {
                        id: arrival

                        property real askedAt: 0
                        function play(): void {
                            if (Date.now() - askedAt > 120) {
                                restart();
                            }
                        }

                        target: tile
                        property: "opacity"
                        from: 0.2
                        to: 1
                        duration: Kirigami.Units.longDuration
                        easing.type: Easing.OutCubic
                    }

                    Image {
                        id: picture
                        anchors.fill: parent
                        source: tile.info.picture ?? ""
                        sourceSize.width: Math.min(1280, Math.round(tile.width * Screen.devicePixelRatio))
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        autoTransform: true
                        readonly property bool pending: status === Image.Loading
                        onPendingChanged: root.loading += pending ? 1 : -1
                        Component.onDestruction: if (pending) {
                            root.loading -= 1;
                        }
                        onSourceChanged: {
                            // The tile may be another picture's now
                            arrival.stop();
                            tile.opacity = 1;
                            arrival.askedAt = Date.now();
                        }
                        onStatusChanged: {
                            if (status === Image.Ready) {
                                arrival.play();
                                grouper.learnShape(tile.info.url, implicitWidth, implicitHeight);
                            }
                        }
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

    Controls.ScrollBar {
        id: scrollBar
        anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
        orientation: Qt.Vertical
        policy: Controls.ScrollBar.AlwaysOn
        // Stays big enough to grab with tens of thousands of pictures
        minimumSize: 0.06
        onPressedChanged: if (!pressed) {
            dateBubbleTimer.restart();
        }
    }

    Timer {
        id: dateBubbleTimer
        interval: 800
    }

    // The date of the pictures at the top of the view, next to the scroll handle
    Rectangle {
        id: dateBubble

        readonly property int bandIndex: grid.count > 0 ? grid.indexAt(1, grid.contentY + Kirigami.Units.gridUnit) : -1
        readonly property var date: root.bands[bandIndex]?.date
        property string text

        // Between two bands indexAt finds nothing, so keep the last date
        function update() {
            if (date && !isNaN(date.getTime())) {
                text = date.toLocaleDateString(Qt.locale(), "d MMM yyyy");
            }
        }
        onDateChanged: update()
        Component.onCompleted: update()

        visible: opacity > 0 && text.length > 0
        opacity: scrollBar.pressed || grid.moving || dateBubbleTimer.running ? 1 : 0
        Behavior on opacity {
            NumberAnimation {
                duration: Kirigami.Units.shortDuration
            }
        }

        anchors.right: scrollBar.left
        anchors.rightMargin: Kirigami.Units.smallSpacing
        y: Math.max(0, Math.min(root.height - height, (scrollBar.visualPosition + scrollBar.visualSize / 2) * root.height - height / 2))
        implicitWidth: dateLabel.implicitWidth + Kirigami.Units.largeSpacing * 2
        implicitHeight: dateLabel.implicitHeight + Kirigami.Units.largeSpacing
        radius: height / 2
        color: Kirigami.Theme.highlightColor

        Controls.Label {
            id: dateLabel
            anchors.centerIn: parent
            text: dateBubble.text
            font.bold: true
            color: Kirigami.Theme.highlightedTextColor
        }
    }

    // Ctrl + wheel zoom
    // Size / zoom control
    Rectangle {
        id: zoomControl
        visible: root.showZoomControl
        anchors { right: parent.right; bottom: parent.bottom; margins: Kirigami.Units.largeSpacing; rightMargin: Kirigami.Units.largeSpacing + scrollBar.width }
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
