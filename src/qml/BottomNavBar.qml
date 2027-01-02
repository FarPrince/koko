/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

// Bottom navigation bar, only shown in the compact window size class (< 600px)
Loader {
    id: root

    required property Kirigami.ApplicationWindow mainWindow

    height: active ? implicitHeight : 0
    active: mainWindow.isCompact && mainWindow.pageStack.layers.depth < 2
    sourceComponent: bottomNavBar

    Component {
        id: bottomNavBar

        Kirigami.NavigationTabBar {
            position: Kirigami.NavigationTabBar.Footer
            actions: [
                Kirigami.Action {
                    icon.name: "image-x-generic-symbolic"
                    text: i18nc("@action:button Navigation destination", "Pictures")
                    checked: root.mainWindow.currentDestination === 0
                    onTriggered: root.mainWindow.openDestination(0)
                },
                Kirigami.Action {
                    icon.name: "folder-symbolic"
                    text: i18nc("@action:button Navigation destination", "Folders")
                    checked: root.mainWindow.currentDestination === 1
                    onTriggered: root.mainWindow.openDestination(1)
                },
                Kirigami.Action {
                    icon.name: "view-list-icons-symbolic"
                    text: i18nc("@action:button Navigation destination", "Collections")
                    checked: root.mainWindow.currentDestination === 2
                    onTriggered: root.mainWindow.openDestination(2)
                }
            ]
        }
    }
}
