/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * The "Pictures" destination: all media grouped by date (newest first) with the place name
 * next to each date, mixed tile sizes and a zoom control. Selecting a tile opens MediaViewPage.
 *
 * Embed with navigationActions and mainWindow set, e.g.
 *   PicturesPage { navigationActions: ...; mainWindow: applicationWindow() }
 */
Kirigami.Page {
    id: page

    required property Koko.NavigationActions navigationActions
    required property Kirigami.ApplicationWindow mainWindow

    /// Tile edge target in pixels (zoom). Persist from the shell if desired.
    property alias tileSize: pictureGrid.tileSize
    readonly property alias grid: pictureGrid
    readonly property bool isEmpty: pictureGrid.count === 0
    /// URL of the picture last opened/selected
    property url currentUrl

    title: i18nc("@title", "Pictures")

    actions: Kirigami.Action {
        text: i18nc("@label", "Thumbnail size")
        displayHint: Kirigami.DisplayHint.KeepVisible
        displayComponent: ZoomSlider {
            grid: pictureGrid
        }
    }
    padding: Kirigami.Units.largeSpacing
    // The scroll bar sits against the window edge, where the pointer stops when pushed aside
    rightPadding: 0
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    property int pendingMediaViewIndex: -1

    function openMediaViewPage(url: url): void {
        const mediaViewPage = page.mainWindow.pageStack.layers.push(Qt.resolvedUrl("MediaViewPage.qml"), {
            navigationActions: page.navigationActions,
            mainWindow: page.mainWindow,
            gallerySortFilterProxyModel: proxyModel,
            url: url
        });
        page.currentUrl = url;

        mediaViewPage.currentIndexChanged.connect(index => {
            page.pendingMediaViewIndex = index;
        });
    }

    Koko.GalleryAllImagesModel {
        id: allImagesModel
    }

    Koko.GallerySortFilterProxyModel {
        id: proxyModel
        sourceModel: allImagesModel
        sortBehavior: Koko.Config.sortBehavior
        // The model reports the capture date as "modified": newest first
        sortMode: Koko.GallerySortFilterProxyModel.Modified
        sortReversed: true
        filterString: ""
    }

    /// Search text filter (optional, driven by the shell)
    property alias filterString: proxyModel.filterString

    PictureGrid {
        id: pictureGrid
        anchors.fill: parent
        model: proxyModel
        showZoomControl: false

        onActivated: (url, row) => page.openMediaViewPage(url)
    }

    Koko.Reveal {
        target: pictureGrid
        ready: pictureGrid.settled
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: page.isEmpty
        icon.name: "view-preview"
        text: i18nc("@info:placeholder", "No pictures yet")
        explanation: i18nc("@info:placeholder", "Pictures from your Pictures folder will appear here")
    }

    // Keep the viewed picture in view after dismissing the media view
    Connections {
        target: page.mainWindow.pageStack.layers
        function onDepthChanged() {
            if (page.mainWindow.pageStack.layers.depth <= 1 && page.pendingMediaViewIndex !== -1) {
                const row = page.pendingMediaViewIndex;
                page.pendingMediaViewIndex = -1;
                // MediaViewPage reports source rows; map to proxy rows
                const proxyRow = proxyModel.mapFromSource(allImagesModel.index(row, 0)).row;
                Qt.callLater(() => pictureGrid.scrollToRow(proxyRow));
            }
        }
    }
}
