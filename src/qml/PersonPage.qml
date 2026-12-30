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

    // Reuse the Pictures grid so sizing/selection behave like the rest of the gallery.
    PictureGrid {
        anchors.fill: parent
        model: imagesModel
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
