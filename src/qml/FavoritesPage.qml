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
 * Favorite pictures in a date-grouped grid.
 */
Kirigami.Page {
    id: page

    property var navigationActions: null
    property var mainWindow: null

    title: i18nc("@title", "Favorites")
    padding: 0
    // The same background as the other pages, so that it does not change between them
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    Koko.GalleryFavoritesModel {
        id: favorites
    }

    // Folders the user bookmarked (Koko.Config.savedFolders), shown above the favorite pictures
    readonly property var bookmarkedFolders: Koko.Config.savedFolders

    // Takes the place of this page
    function openFolder(url: string): void {
        page.mainWindow.navigate(Koko.NavigationActions.FolderModel, url);
    }

    Flow {
        id: bookmarks
        visible: page.bookmarkedFolders.length > 0
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            margins: visible ? Kirigami.Units.largeSpacing : 0
        }
        spacing: Kirigami.Units.smallSpacing

        Repeater {
            model: page.bookmarkedFolders
            Controls.Button {
                required property string modelData
                icon.name: "bookmark-new-symbolic"
                text: decodeURIComponent(modelData).split("/").filter(part => part.length > 0).pop() ?? modelData
                onClicked: page.openFolder(modelData.replace("file:/", "file:///"))
            }
        }
    }

    PictureBrowser {
        id: browser
        anchors {
            top: bookmarks.visible ? bookmarks.bottom : parent.top
            topMargin: bookmarks.visible ? Kirigami.Units.smallSpacing : 0
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        sourceModel: favorites
        mainWindow: page.mainWindow
        navigationActions: page.navigationActions
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: browser.count === 0 && !bookmarks.visible
        icon.name: "starred-symbolic"
        text: i18nc("@info:placeholder", "No favorites yet")
        explanation: i18nc("@info:placeholder", "Pictures you mark as favorite, and folders you bookmark, will appear here")
    }
}
