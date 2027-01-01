/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Effects

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

Kirigami.ScrollablePage {
    id: root

    property var navigationActions: null
    property var mainWindow: null

    function openPerson(personId: int, personName: string): void {
        const component = Qt.createComponent("org.kde.koko", "PersonPage");
        if (component.status === Component.Error) {
            console.error(component.errorString());
            return;
        }
        const created = component.createObject(root.mainWindow, {
            personId: personId,
            personName: personName,
            mainWindow: root.mainWindow,
            navigationActions: root.navigationActions
        });
        if (created) {
            root.mainWindow.pageStack.layers.push(created);
        }
    }

    title: i18nc("@title", "People")

    // Responsive column sizing: avatars stay between 110 and 160 px wide.
    readonly property int minCellWidth: Kirigami.Units.gridUnit * 7
    readonly property int columns: Math.max(2, Math.floor(grid.width / minCellWidth))

    actions: [
        Kirigami.Action {
            icon.name: "view-refresh-symbolic"
            text: i18nc("@action:button", "Scan for Faces")
            enabled: Koko.FaceIndexer.available && !Koko.FaceIndexer.running
            onTriggered: Koko.FaceIndexer.start()
        }
    ]

    Koko.PeopleModel {
        id: peopleModel
    }

    header: Kirigami.InlineMessage {
        visible: !Koko.FaceIndexer.available || Koko.FaceIndexer.running
        type: Koko.FaceIndexer.available ? Kirigami.MessageType.Information : Kirigami.MessageType.Warning
        position: Kirigami.InlineMessage.Position.Header
        text: Koko.FaceIndexer.available
            ? i18nc("@info", "Scanning for faces: %1 of %2", Koko.FaceIndexer.processed, Koko.FaceIndexer.total)
            : (Koko.FaceIndexer.downloadError || Koko.FaceIndexer.statusMessage)
        actions: [
            Kirigami.Action {
                visible: Koko.FaceIndexer.canDownloadModels && !Koko.FaceIndexer.available && !Koko.FaceIndexer.downloading
                text: i18nc("@action:button", "Download face models…")
                icon.name: "download-symbolic"
                onTriggered: downloadDialog.open()
            }
        ]
    }

    Kirigami.PromptDialog {
        id: downloadDialog
        title: i18nc("@title:window", "Download face models?")
        subtitle: i18nc("@info", "Gallery will download two small face recognition models (about 40 MB in total) from the OpenCV Zoo on GitHub into %1. Photos never leave your computer.", Koko.FaceIndexer.modelDirectory)
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                text: i18nc("@action:button", "Download")
                icon.name: "download-symbolic"
                onTriggered: {
                    Koko.FaceIndexer.downloadModels();
                    downloadDialog.close();
                }
            }
        ]
    }

    Kirigami.InlineMessage {
        parent: root.overlay
        visible: Koko.FaceIndexer.downloading
        type: Kirigami.MessageType.Information
        position: Kirigami.InlineMessage.Position.Header
        text: i18nc("@info", "Downloading face models: %1%", Math.round(Koko.FaceIndexer.downloadProgress * 100))
    }

    GridView {
        id: grid

        cellWidth: Math.floor(width / root.columns)
        cellHeight: cellWidth + Kirigami.Units.gridUnit * 2.5
        clip: true
        model: peopleModel

        delegate: Controls.ItemDelegate {
            id: delegate

            required property int personId
            required property string name
            required property int photoCount
            required property url avatar

            width: grid.cellWidth
            height: grid.cellHeight

            onClicked: root.openPerson(personId, name)
            onPressAndHold: {
                contextMenu.personId = delegate.personId;
                contextMenu.personName = delegate.name;
                contextMenu.popup();
            }

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing

                Item {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.min(delegate.width - Kirigami.Units.largeSpacing * 2, Kirigami.Units.gridUnit * 9)
                    Layout.preferredHeight: Layout.preferredWidth

                    CircleImage {
                        anchors.fill: parent
                        source: delegate.avatar
                    }
                }

                Controls.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: delegate.name.length > 0 ? delegate.name : i18nc("@label unnamed person", "Add name")
                    font.italic: delegate.name.length === 0
                    color: delegate.name.length === 0 ? Kirigami.Theme.disabledTextColor : Kirigami.Theme.textColor
                    elide: Text.ElideRight
                    font.underline: nameArea.containsMouse

                    // The name, or "Add name", is where to type it. The picture opens the person.
                    MouseArea {
                        id: nameArea
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(parent.width, parent.contentWidth + Kirigami.Units.largeSpacing * 2)
                        height: parent.height
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.openRename(delegate.personId, delegate.name)
                    }
                }
                Controls.Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: i18ncp("@info number of photos", "%1 photo", "%1 photos", delegate.photoCount)
                    font: Kirigami.Theme.smallFont
                    opacity: 0.7
                }
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    contextMenu.personId = delegate.personId;
                    contextMenu.personName = delegate.name;
                    contextMenu.popup();
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: grid.count === 0
            icon.name: "user-identity"
            text: Koko.FaceIndexer.available
                ? i18nc("@info", "No people found yet")
                : i18nc("@info", "Face recognition is not set up")
            explanation: Koko.FaceIndexer.available
                ? i18nc("@info", "Faces are detected on this device. Nothing is uploaded.")
                : Koko.FaceIndexer.statusMessage
        }
    }

    Controls.Menu {
        id: contextMenu
        property int personId: 0
        property string personName: ""

        Controls.MenuItem {
            icon.name: "edit-rename-symbolic"
            text: i18nc("@action:inmenu", "Rename…")
            onTriggered: root.openRename(contextMenu.personId, contextMenu.personName)
        }
        Controls.MenuItem {
            icon.name: "merge"
            text: i18nc("@action:inmenu", "Merge with…")
            onTriggered: root.openMerge(contextMenu.personId)
        }
    }

    function openRename(personId: int, currentName: string): void {
        renameDialog.personId = personId;
        renameDialog.open();
        nameField.prepare(currentName);
    }

    function openMerge(sourceId: int): void {
        mergeDialog.sourceId = sourceId;
        mergeDialog.open();
    }

    Kirigami.Dialog {
        id: renameDialog
        property int personId: 0
        title: i18nc("@title:window", "Name this person")
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        padding: Kirigami.Units.largeSpacing
        onAccepted: peopleModel.rename(personId, nameField.text)

        NameField {
            id: nameField
            onAccepted: renameDialog.accept()
        }
    }

    Kirigami.Dialog {
        id: mergeDialog
        property int sourceId: 0
        title: i18nc("@title:window", "Merge with which person?")
        standardButtons: Kirigami.Dialog.Cancel
        preferredWidth: Kirigami.Units.gridUnit * 20
        preferredHeight: Kirigami.Units.gridUnit * 24

        ListView {
            implicitHeight: Kirigami.Units.gridUnit * 20
            model: peopleModel
            clip: true
            delegate: Controls.ItemDelegate {
                id: mergeDelegate
                required property int personId
                required property string name
                required property int photoCount
                required property url avatar
                width: ListView.view.width
                visible: personId !== mergeDialog.sourceId
                height: visible ? implicitHeight : 0
                text: name.length > 0 ? name : i18nc("@label unnamed person", "Unnamed")
                icon.source: avatar
                icon.width: Kirigami.Units.iconSizes.large
                icon.height: Kirigami.Units.iconSizes.large
                icon.color: "transparent"
                onClicked: {
                    peopleModel.merge(mergeDialog.sourceId, personId);
                    mergeDialog.close();
                }
            }
        }
    }

    // Circular avatar: image masked by a rounded rectangle.
    component CircleImage: Item {
        id: circle
        property url source

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Kirigami.Theme.alternateBackgroundColor

            Kirigami.Icon {
                anchors.centerIn: parent
                width: parent.width / 2
                height: width
                source: "user-symbolic"
                visible: img.status !== Image.Ready
            }
        }
        Image {
            id: img
            anchors.fill: parent
            source: circle.source
            sourceSize: Qt.size(width * 2, height * 2)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            visible: false
        }
        Rectangle {
            id: maskShape
            anchors.fill: parent
            radius: width / 2
            visible: false
            layer.enabled: true
        }
        MultiEffect {
            anchors.fill: parent
            source: img
            maskEnabled: true
            maskSource: maskShape
            visible: img.status === Image.Ready
        }
    }
}
