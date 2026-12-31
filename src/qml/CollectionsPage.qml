/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * The "Collections" destination: cards for People, Locations, Favorites and Videos. The number
 * of columns follows the window width (Material 3 window size classes).
 */
Kirigami.Page {
    id: page

    property var navigationActions: null
    property var mainWindow: null

    // Material 3 window size classes: compact < 600dp, medium < 840dp, expanded otherwise
    readonly property int columns: width < Kirigami.Units.gridUnit * 30 ? 1 : (width < Kirigami.Units.gridUnit * 47 ? 2 : (width < Kirigami.Units.gridUnit * 70 ? 3 : 4))

    property int favoriteCount: 0

    title: i18nc("@title", "Collections")
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    function openPage(name: string, pageTitle: string): void {
        if (!page.mainWindow) {
            return;
        }
        const component = Qt.createComponent("org.kde.koko", name);
        if (component.status === Component.Error) {
            console.error(component.errorString());
            return;
        }
        const created = component.createObject(page.mainWindow, {title: pageTitle});
        if (!created) {
            return;
        }
        // Optional properties, only assigned when the page declares them
        if ("navigationActions" in created) {
            created.navigationActions = page.navigationActions;
        }
        if ("mainWindow" in created) {
            created.mainWindow = page.mainWindow;
        }
        page.mainWindow.pageStack.layers.push(created);
    }

    function openVideos(): void {
        if (page.navigationActions) {
            page.navigationActions.navigate(Koko.NavigationActions.FolderModel, Qt.url("file://" + Koko.DirModelUtils.videos));
        }
    }

    function openTrash(): void {
        if (page.navigationActions) {
            page.navigationActions.navigate(Koko.NavigationActions.FolderModel, Qt.url("trash:/"));
        }
    }

    Koko.GalleryFavoritesModel {
        id: favorites
        onModelReset: page.favoriteCount = rowCount()
        onRowsInserted: page.favoriteCount = rowCount()
        onRowsRemoved: page.favoriteCount = rowCount()
        Component.onCompleted: page.favoriteCount = rowCount()
    }

    Koko.GalleryPlacesModel {
        id: places
        grouping: Koko.GalleryPlacesModel.Places
    }

    component CollectionCard: Controls.ItemDelegate {
        id: card

        property string iconName
        property string heading
        property string subtitle
        property color accent: Kirigami.Theme.highlightColor

        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.gridUnit * 10
        Layout.preferredWidth: 1
        // The margins are inside the content item: the desktop style ignored the delegate's padding
        padding: 0

        background: Rectangle {
            color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, card.accent, 0.14)
            radius: Kirigami.Units.gridUnit

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: Kirigami.Theme.highlightColor
                opacity: card.hovered ? 0.08 : 0
            }
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: "transparent"
                border.width: card.visualFocus ? 2 : 0
                border.color: Kirigami.Theme.highlightColor
            }
        }

        contentItem: Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Kirigami.Units.gridUnit
                spacing: Kirigami.Units.smallSpacing

                Rectangle {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 3
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 3
                    radius: width / 2
                    color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, card.accent, 0.35)

                    Kirigami.Icon {
                        anchors.centerIn: parent
                        width: Kirigami.Units.iconSizes.medium
                        height: width
                        source: card.iconName
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                Kirigami.Heading {
                    Layout.fillWidth: true
                    level: 2
                    text: card.heading
                    elide: Text.ElideRight
                }
                Controls.Label {
                    Layout.fillWidth: true
                    text: card.subtitle
                    color: Kirigami.Theme.disabledTextColor
                    elide: Text.ElideRight
                    visible: text.length > 0
                }
            }
        }
    }

    GridLayout {
        id: grid
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
        }
        columns: page.columns
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        CollectionCard {
            iconName: "im-user"
            heading: i18nc("@title", "People")
            subtitle: i18nc("@info", "Faces grouped by person")
            accent: Kirigami.Theme.positiveTextColor
            onClicked: page.openPage("PeoplePage", i18nc("@title", "People"))
        }

        CollectionCard {
            iconName: "mark-location-symbolic"
            heading: i18nc("@title", "Locations")
            subtitle: places.photoCount > 0 ? i18np("%1 picture on the map", "%1 pictures on the map", places.photoCount) : i18nc("@info", "Pictures on a map")
            accent: Kirigami.Theme.neutralTextColor
            onClicked: page.openPage("LocationsPage", i18nc("@title", "Locations"))
        }

        CollectionCard {
            iconName: "starred-symbolic"
            heading: i18nc("@title", "Favorites")
            subtitle: i18np("%1 picture", "%1 pictures", page.favoriteCount)
            accent: Kirigami.Theme.negativeTextColor
            onClicked: page.openPage("FavoritesPage", i18nc("@title", "Favorites"))
        }

        CollectionCard {
            iconName: "folder-videos-symbolic"
            heading: i18nc("@title", "Videos")
            subtitle: i18nc("@info", "Your videos folder")
            visible: Koko.Config.mediaTypes === Koko.Config.ImagesAndVideos
            accent: Kirigami.Theme.linkColor
            onClicked: page.openVideos()
        }

        CollectionCard {
            iconName: "user-trash-symbolic"
            heading: i18nc("@title", "Trash")
            subtitle: i18nc("@info", "Deleted pictures you can restore")
            accent: Kirigami.Theme.neutralTextColor
            onClicked: page.openTrash()
        }
    }
}
