/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * The "Folders" destination. Lists every picture folder, including nested subfolders, with a
 * 2x2 preview mosaic, picture count and subfolder count. Opening a folder shows its subfolders
 * and the pictures it contains (subfolders included).
 */
Kirigami.Page {
    id: page

    property var navigationActions: null
    property var mainWindow: null

    /// Folder currently opened, empty for the overview of all folders
    property url currentFolder
    readonly property bool inFolder: currentFolder.toString().length > 0
    readonly property var crumbs: {
        refreshTick;
        return inFolder ? allFolders.breadcrumbs(currentFolder) : [];
    }
    // Material 3 window size classes: expanded layouts start at 840dp
    readonly property bool expanded: width >= Kirigami.Units.gridUnit * 47
    property int refreshTick: 0

    title: i18nc("@title", "Folders")
    padding: Kirigami.Units.largeSpacing
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    actions: [
        Kirigami.Action {
            visible: !page.inFolder
            icon.name: "folder-add-symbolic"
            text: i18nc("@action:button", "Add Folder…")
            onTriggered: {
                // Loading KDE's file dialog takes longer than the rest of this page
                folderDialog.active = true;
                folderDialog.item.open();
            }
        },
        Kirigami.Action {
            visible: page.inFolder
            icon.name: "list-remove-symbolic"
            text: i18nc("@action:button", "Remove from Gallery")
            onTriggered: page.removeFolder(page.currentFolder)
        },
        Kirigami.Action {
            visible: page.inFolder
            icon.name: "go-up-symbolic"
            text: i18nc("@action:button", "Up")
            onTriggered: page.goUp()
        }
    ]

    function removeFolder(url: url): void {
        Koko.DirModelUtils.removeLibraryFolder(url);
        page.currentFolder = Qt.url("");
    }

    Loader {
        id: folderDialog
        active: false
        sourceComponent: FolderDialog {
            title: i18nc("@title:window", "Add Folder to Gallery")
            onAccepted: Koko.DirModelUtils.addLibraryFolder(selectedFolder)
        }
    }

    onCurrentFolderChanged: {
        if (page.inFolder) {
            browser.grid.showFromTop();
            browser.reveal();
        } else {
            overviewReveal.start();
        }
    }

    Controls.Menu {
        id: folderMenu
        property url folder
        Controls.MenuItem {
            icon.name: "list-remove-symbolic"
            text: i18nc("@action:inmenu", "Remove from Gallery")
            onTriggered: page.removeFolder(folderMenu.folder)
        }
    }

    function openFolder(url: url): void {
        page.currentFolder = url;
    }

    function goUp(): void {
        const crumbs = allFolders.breadcrumbs(page.currentFolder);
        page.currentFolder = crumbs.length > 1 ? crumbs[crumbs.length - 2].url : Qt.url("");
    }

    Keys.onEscapePressed: if (page.inFolder) page.goUp()

    // All folders in tree order
    Koko.GalleryFolderTreeModel {
        id: allFolders
        // A reload would otherwise jump back to the top
        onModelAboutToBeReset: page.keptScroll = folderList.contentY - folderList.originY
        onModelReset: {
            page.refreshTick++;
            Qt.callLater(page.restoreScroll);
        }
    }

    property real keptScroll: 0

    function restoreScroll(): void {
        folderList.forceLayout();
        const top = folderList.originY - folderList.topMargin;
        const bottom = folderList.originY + folderList.contentHeight - folderList.height;
        folderList.contentY = Math.max(top, Math.min(bottom, folderList.originY + page.keptScroll));
    }

    // Direct subfolders of the open folder
    Koko.GalleryFolderTreeModel {
        id: subFolders
        parentFolder: page.currentFolder
    }

    Koko.GalleryUrlListModel {
        id: folderPictures
        heading: page.crumbs.length > 0 ? page.crumbs[page.crumbs.length - 1].name : ""
        urls: {
            page.refreshTick;
            return page.inFolder ? allFolders.imagesInFolder(page.currentFolder, true) : [];
        }
    }

    // Overview of all folders
    ListView {
        id: folderList
        anchors.fill: parent
        visible: !page.inFolder
        clip: true
        model: allFolders
        boundsBehavior: Flickable.StopAtBounds
        topMargin: Kirigami.Units.smallSpacing

        Controls.ScrollBar.vertical: Controls.ScrollBar {}

        header: Controls.Label {
            x: Kirigami.Units.largeSpacing
            width: folderList.width - Kirigami.Units.largeSpacing * 2
            height: implicitHeight + Kirigami.Units.largeSpacing
            text: i18nc("@info", "All folders and subfolders. Select one to open it.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.Wrap
        }

        delegate: Controls.ItemDelegate {
            id: delegate

            required property string name
            required property url url
            required property int depth
            required property int totalCount
            required property int subfolderCount
            required property var previews

            width: ListView.view.width
            leftPadding: Kirigami.Units.largeSpacing + depth * Kirigami.Units.gridUnit * 1.5
            topPadding: Kirigami.Units.smallSpacing
            bottomPadding: Kirigami.Units.smallSpacing

            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing

                FolderMosaic {
                    previews: delegate.previews
                    size: Kirigami.Units.gridUnit * 4
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Kirigami.Heading {
                        Layout.fillWidth: true
                        level: 4
                        text: delegate.name
                        elide: Text.ElideRight
                    }
                    Controls.Label {
                        Layout.fillWidth: true
                        color: Kirigami.Theme.disabledTextColor
                        elide: Text.ElideRight
                        text: delegate.subfolderCount > 0
                            ? i18nc("@info %1 picture count, %2 subfolder count", "%1 · %2", i18np("%1 item", "%1 items", delegate.totalCount), i18np("%1 subfolder", "%1 subfolders", delegate.subfolderCount))
                            : i18np("%1 item", "%1 items", delegate.totalCount)
                    }
                }

                Kirigami.Icon {
                    source: "go-next-symbolic"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.small
                    Layout.preferredHeight: Kirigami.Units.iconSizes.small
                }
            }

            onClicked: page.openFolder(delegate.url)

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    folderMenu.folder = delegate.url;
                    folderMenu.popup();
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: folderList.count === 0
            icon.name: "folder-pictures-symbolic"
            text: i18nc("@info:placeholder", "No picture folders yet")
            explanation: i18nc("@info:placeholder", "Folders that contain pictures will appear here")
        }
    }

    Koko.Reveal {
        id: overviewReveal
        target: folderList
    }

    // Inside a folder
    ColumnLayout {
        id: folderContents
        anchors.fill: parent
        visible: page.inFolder
        spacing: 0

        // Breadcrumb
        Flow {
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            spacing: 0

            Controls.ToolButton {
                text: i18nc("@action:button breadcrumb root", "Folders")
                onClicked: page.currentFolder = Qt.url("")
            }

            Repeater {
                model: page.crumbs

                delegate: Row {
                    id: crumb

                    required property var modelData
                    required property int index

                    Kirigami.Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Kirigami.Units.iconSizes.small
                        height: width
                        source: "go-next-symbolic"
                    }
                    Controls.ToolButton {
                        text: crumb.modelData.name
                        font.bold: crumb.modelData.url.toString() === page.currentFolder.toString()
                        onClicked: page.currentFolder = crumb.modelData.url
                    }
                }
            }
        }

        // Subfolders
        ListView {
            id: subfolderStrip
            Layout.fillWidth: true
            Layout.preferredHeight: count > 0 ? Kirigami.Units.gridUnit * 6 : 0
            visible: count > 0
            orientation: ListView.Horizontal
            clip: true
            spacing: Kirigami.Units.largeSpacing
            leftMargin: Kirigami.Units.largeSpacing
            rightMargin: Kirigami.Units.largeSpacing
            model: subFolders
            boundsBehavior: Flickable.StopAtBounds

            delegate: Controls.ItemDelegate {
                id: sub

                required property string name
                required property url url
                required property int totalCount
                required property var previews

                width: Kirigami.Units.gridUnit * 14
                height: subfolderStrip.height - Kirigami.Units.smallSpacing

                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing

                    FolderMosaic {
                        previews: sub.previews
                        size: Kirigami.Units.gridUnit * 4
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Controls.Label {
                            Layout.fillWidth: true
                            text: sub.name
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: i18np("%1 item", "%1 items", sub.totalCount)
                            color: Kirigami.Theme.disabledTextColor
                            elide: Text.ElideRight
                        }
                    }
                }

                onClicked: page.openFolder(sub.url)
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
            visible: subfolderStrip.visible
        }

        PictureBrowser {
            id: browser
            revealed: folderContents
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceModel: folderPictures
            mainWindow: page.mainWindow
            navigationActions: page.navigationActions
        }
    }
}
