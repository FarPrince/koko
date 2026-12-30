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

    Koko.GalleryFavoritesModel {
        id: favorites
    }

    PictureBrowser {
        id: browser
        anchors.fill: parent
        sourceModel: favorites
        mainWindow: page.mainWindow
        navigationActions: page.navigationActions
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: browser.count === 0
        icon.name: "starred-symbolic"
        text: i18nc("@info:placeholder", "No favorites yet")
        explanation: i18nc("@info:placeholder", "Pictures you mark as favorite will appear here")
    }
}
