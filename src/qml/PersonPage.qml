/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

Kirigami.Page {
    id: root

    required property int personId
    property string personName: ""
    property var navigationActions: null
    property var mainWindow: null

    readonly property alias imagesModel: imagesModel

    title: imagesModel.personName.length > 0 ? imagesModel.personName : (personName.length > 0 ? personName : i18nc("@title", "Unnamed person"))

    padding: 0

    actions: [
        Kirigami.Action {
            icon.name: "edit-rename-symbolic"
            text: i18nc("@action:button", "Rename")
            onTriggered: {
                nameField.text = imagesModel.personName;
                renameDialog.open();
                nameField.forceActiveFocus();
            }
        }
    ]

    Koko.PersonImagesModel {
        id: imagesModel
        personId: root.personId
    }

    Koko.PeopleModel {
        id: peopleModel // used for rename()
    }

    property list<url> imageUrls: []

    function refreshUrls(): void {
        const urls = [];
        for (let row = 0; row < imagesModel.count; row++) {
            urls.push(imagesModel.data(imagesModel.index(row, 0), Qt.UserRole + 1)); // UrlRole
        }
        root.imageUrls = urls;
    }

    Connections {
        target: imagesModel
        function onCountChanged(): void {
            root.refreshUrls();
        }
    }
    Component.onCompleted: refreshUrls()

    Koko.GalleryUrlListModel {
        id: pictures
        urls: root.imageUrls
    }

    // The same grid and viewer as the rest of the gallery
    PictureBrowser {
        anchors.fill: parent
        sourceModel: pictures
        mainWindow: root.mainWindow
        navigationActions: root.navigationActions
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        visible: imagesModel.count === 0
        text: i18nc("@info", "No photos of this person")
    }

    Kirigami.Dialog {
        id: renameDialog
        title: i18nc("@title:window", "Name this person")
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        padding: Kirigami.Units.largeSpacing
        onAccepted: peopleModel.rename(root.personId, nameField.text)

        Controls.TextField {
            id: nameField
            implicitWidth: Kirigami.Units.gridUnit * 18
            placeholderText: i18nc("@info:placeholder", "Name")
            onAccepted: renameDialog.accept()
        }
    }
}
