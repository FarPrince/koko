/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * A date-grouped PictureGrid on top of any gallery model, newest first. Opens the media viewer
 * when a tile is activated. Shared by the Folders, Locations and Favorites pages.
 */
Item {
    id: root

    /// Any Koko.AbstractGalleryModel
    property var sourceModel: null
    property var mainWindow: null
    property var navigationActions: null

    readonly property alias grid: pictureGrid
    readonly property int count: pictureGrid.count

    function openMediaViewPage(url: url): void {
        if (!root.mainWindow) {
            return;
        }
        root.mainWindow.pageStack.layers.push(Qt.resolvedUrl("mediaview/MediaViewPage.qml"), {
            navigationActions: root.navigationActions,
            mainWindow: root.mainWindow,
            gallerySortFilterProxyModel: proxyModel,
            url: url
        });
    }

    Koko.GallerySortFilterProxyModel {
        id: proxyModel
        sourceModel: root.sourceModel
        sortBehavior: Koko.Config.sortBehavior
        sortMode: Koko.GallerySortFilterProxyModel.Modified
        sortReversed: true
        filterString: ""
    }

    PictureGrid {
        id: pictureGrid
        anchors.fill: parent
        model: proxyModel
        onActivated: (url, row) => root.openMediaViewPage(url)
    }
}
