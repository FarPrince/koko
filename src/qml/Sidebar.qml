/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.kirigami as Kirigami
import org.kde.kirigami.actioncollection as AC

import org.kde.koko as Koko

// Adaptive navigation: an 80px navigation rail (medium window size class) or a
// 232px navigation drawer (expanded). Both use a pill shaped active indicator.
Kirigami.OverlayDrawer {
    id: root

    required property Kirigami.ApplicationWindow mainWindow
    required property Koko.NavigationActions navigationActions
    required property int sidebarWidth
    // true: navigation drawer with icon + label, false: navigation rail
    property bool expanded: false

    edge: Application.layoutDirection == Qt.RightToLeft ? Qt.RightEdge : Qt.LeftEdge
    modal: false
    drawerOpen: true
    handleVisible: false
    collapsible: false
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0

    readonly property var destinations: [
        { icon: "image-x-generic-symbolic", label: i18nc("@action:button Navigation destination", "Pictures") },
        { icon: "folder-symbolic", label: i18nc("@action:button Navigation destination", "Folders") },
        { icon: "view-grid-symbolic", label: i18nc("@action:button Navigation destination", "Collections") }
    ]

    contentItem: Item {
        implicitWidth: root.sidebarWidth

        Rectangle {
            anchors.fill: parent
            color: Kirigami.Theme.backgroundColor
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            anchors.topMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing

            QQC2.ToolButton {
                id: menuButton
                Layout.alignment: root.expanded ? Qt.AlignLeft : Qt.AlignHCenter
                Layout.bottomMargin: Kirigami.Units.largeSpacing

                icon.name: "application-menu"
                QQC2.ToolTip.text: i18nc("@info:tooltip", "Show menu")
                QQC2.ToolTip.visible: hovered && !mainMenu.visible
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

                onPressed: mainMenu.open()
                down: pressed || mainMenu.visible

                QQC2.Menu {
                    id: mainMenu
                    y: menuButton.height

                    Kirigami.Action {
                        AC.ActionCollection.action: "Preferences"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                        onTriggered: root.mainWindow.pageStack.pushDialogLayer(root.mainWindow.configurationView)
                    }
                    Kirigami.Action {
                        AC.ActionCollection.action: "FindAction"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                    }
                    QQC2.MenuSeparator {}
                    Kirigami.Action {
                        AC.ActionCollection.action: "AboutApp"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                    }
                    Kirigami.Action {
                        AC.ActionCollection.action: "AboutKDE"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                    }
                    Kirigami.Action {
                        AC.ActionCollection.action: "Donate"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                    }
                    Kirigami.Action {
                        AC.ActionCollection.action: "ReportBug"
                        AC.ActionCollection.collection: "org.kde.globalactions"
                    }
                }
            }

            Repeater {
                model: root.destinations

                QQC2.AbstractButton {
                    id: delegate

                    required property int index
                    required property var modelData
                    readonly property bool current: root.mainWindow.currentDestination === index

                    Layout.fillWidth: true
                    Layout.preferredHeight: root.expanded ? Kirigami.Units.gridUnit * 3 : Kirigami.Units.gridUnit * 4
                    Layout.bottomMargin: root.expanded ? 0 : Kirigami.Units.smallSpacing

                    checkable: false
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.label
                    Keys.onReturnPressed: clicked()

                    onClicked: root.mainWindow.openDestination(index)

                    // No default background: the pill is drawn in contentItem
                    background: null

                    contentItem: Item {
                        // Pill indicator
                        Rectangle {
                            id: pill
                            readonly property real pillHeight: root.expanded ? parent.height : Kirigami.Units.gridUnit * 2
                            width: root.expanded ? parent.width : Kirigami.Units.gridUnit * 3.5
                            height: pillHeight
                            radius: height / 2
                            x: (parent.width - width) / 2
                            y: root.expanded ? 0 : Kirigami.Units.smallSpacing
                            color: delegate.current ? Kirigami.Theme.highlightColor
                                 : (delegate.hovered || delegate.activeFocus) ? Qt.alpha(Kirigami.Theme.textColor, 0.08)
                                 : "transparent"
                            opacity: delegate.current ? 0.25 : 1
                            Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
                        }

                        Kirigami.Icon {
                            id: icon
                            source: delegate.modelData.icon
                            width: Kirigami.Units.iconSizes.smallMedium
                            height: width
                            color: delegate.current ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                            x: root.expanded ? Kirigami.Units.gridUnit : (parent.width - width) / 2
                            y: pill.y + (pill.height - height) / 2
                        }

                        QQC2.Label {
                            text: delegate.modelData.label
                            elide: Text.ElideRight
                            font.weight: delegate.current ? Font.DemiBold : Font.Normal
                            color: delegate.current ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                            font.pointSize: root.expanded ? Kirigami.Theme.defaultFont.pointSize
                                                          : Kirigami.Theme.smallFont.pointSize
                            horizontalAlignment: root.expanded ? Text.AlignLeft : Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            x: root.expanded ? icon.x + icon.width + Kirigami.Units.largeSpacing : 0
                            y: root.expanded ? 0 : pill.y + pill.height + Kirigami.Units.smallSpacing
                            width: root.expanded ? parent.width - x - Kirigami.Units.largeSpacing : parent.width
                            height: root.expanded ? parent.height : Kirigami.Units.gridUnit
                        }
                    }
                }
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }
}
