/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * Every video in the gallery, wherever it is, in the same date-grouped grid as Pictures.
 */
Kirigami.Page {
    id: page

    property var navigationActions: null
    property var mainWindow: null

    title: i18nc("@title", "Videos")
    padding: 0
    // The same background as the other pages, so that it does not change between them
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    Koko.GalleryAllImagesModel {
        id: videos
        videosOnly: true
    }

    PictureBrowser {
        id: browser
        anchors.fill: parent
        sourceModel: videos
        mainWindow: page.mainWindow
        navigationActions: page.navigationActions
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: browser.count === 0
        icon.name: "video-x-generic-symbolic"
        text: i18nc("@info:placeholder", "No videos yet")
    }
}
