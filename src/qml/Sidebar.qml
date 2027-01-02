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
    // collapsed by the user: icons without labels
    property bool iconOnly: false

    edge: Application.layoutDirection == Qt.RightToLeft ? Qt.RightEdge : Qt.LeftEdge
    modal: false
    drawerOpen: true
    handleVisible: false
    collapsible: false
    // Without this the drawer keeps the style's minimum width, wider than a strip of icons
    implicitWidth: sidebarWidth
    width: sidebarWidth
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0

    readonly property var destinations: [
        { icon: "image-x-generic-symbolic", label: i18nc("@action:button Navigation destination", "Pictures") },
        { icon: "folder-symbolic", label: i18nc("@action:button Navigation destination", "Folders") },
        { icon: "view-list-icons-symbolic", label: i18nc("@action:button Navigation destination", "Collections") }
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
                        onTriggered: root.mainWindow.configurationView.open()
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

                QQC2.ItemDelegate {
                    id: delegate

                    required property int index
                    required property var modelData
                    readonly property color foreground: highlighted || down ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor

                    Layout.fillWidth: true
                    Layout.preferredHeight: root.expanded || root.iconOnly ? Kirigami.Units.gridUnit * 2.5 : Kirigami.Units.gridUnit * 3.5
                    padding: Kirigami.Units.smallSpacing

                    highlighted: root.mainWindow.currentDestination === index
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.label
                    Keys.onReturnPressed: clicked()

                    onClicked: root.mainWindow.openDestination(index)

                    QQC2.ToolTip.text: modelData.label
                    QQC2.ToolTip.visible: root.iconOnly && hovered
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

                    contentItem: GridLayout {
                        flow: root.expanded ? GridLayout.LeftToRight : GridLayout.TopToBottom
                        columnSpacing: Kirigami.Units.largeSpacing
                        rowSpacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            source: delegate.modelData.icon
                            Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                            Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                            Layout.alignment: root.expanded ? Qt.AlignVCenter : Qt.AlignHCenter
                            Layout.leftMargin: root.expanded ? Kirigami.Units.largeSpacing : 0
                            color: delegate.foreground
                            isMask: true
                        }

                        QQC2.Label {
                            visible: !root.iconOnly
                            Layout.fillWidth: true
                            text: delegate.modelData.label
                            elide: Text.ElideRight
                            color: delegate.foreground
                            font: root.expanded ? Kirigami.Theme.defaultFont : Kirigami.Theme.smallFont
                            horizontalAlignment: root.expanded ? Text.AlignLeft : Text.AlignHCenter
                        }
                    }
                }
            }

            Item {
                Layout.fillHeight: true
            }

            // What the crawl is doing, only while it runs
            ColumnLayout {
                id: crawlProgress

                readonly property bool reading: kokoProcessor.total > kokoProcessor.done
                readonly property bool findingFaces: Koko.FaceIndexer.running
                readonly property int done: reading ? kokoProcessor.done : findingFaces ? Koko.FaceIndexer.processed : 0
                readonly property int total: reading ? kokoProcessor.total : findingFaces ? Koko.FaceIndexer.total : 0
                readonly property string title: reading ? i18nc("@info:progress", "Reading pictures")
                    : findingFaces ? i18nc("@info:progress", "Finding faces")
                    : i18nc("@info:progress", "Looking for pictures")
                readonly property string count: total > 0 ? i18nc("@info:progress", "%1 of %2", done.toLocaleString(Qt.locale(), "f", 0), total.toLocaleString(Qt.locale(), "f", 0)) : ""

                visible: reading || findingFaces || kokoProcessor.scanning
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                    visible: !root.iconOnly
                    Layout.fillWidth: true
                    text: crawlProgress.title
                    wrapMode: Text.Wrap
                    font: Kirigami.Theme.smallFont
                    horizontalAlignment: root.expanded ? Text.AlignLeft : Text.AlignHCenter
                }

                QQC2.ProgressBar {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    from: 0
                    to: Math.max(1, crawlProgress.total)
                    value: crawlProgress.done
                    indeterminate: crawlProgress.total === 0
                    Accessible.name: crawlProgress.title
                }

                QQC2.Label {
                    visible: root.expanded && !root.iconOnly && text.length > 0
                    Layout.fillWidth: true
                    text: crawlProgress.count
                    font: Kirigami.Theme.smallFont
                    opacity: 0.7
                }

                HoverHandler {
                    id: progressHover
                }
                QQC2.ToolTip.text: crawlProgress.count.length > 0 ? crawlProgress.title + ": " + crawlProgress.count : crawlProgress.title
                QQC2.ToolTip.visible: progressHover.hovered && (root.iconOnly || !root.expanded)
            }

            QQC2.ToolButton {
                // Narrower windows always show the icon rail
                visible: root.mainWindow.isExpanded
                Layout.alignment: root.expanded ? Qt.AlignLeft : Qt.AlignHCenter
                icon.name: root.iconOnly ? "sidebar-expand-left-symbolic" : "sidebar-collapse-left-symbolic"
                text: root.iconOnly ? i18nc("@action:button", "Expand Sidebar") : i18nc("@action:button", "Collapse Sidebar")
                display: root.iconOnly ? QQC2.AbstractButton.IconOnly : QQC2.AbstractButton.TextBesideIcon
                QQC2.ToolTip.text: text
                QQC2.ToolTip.visible: root.iconOnly && hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                onClicked: {
                    Koko.Config.sidebarCollapsed = !Koko.Config.sidebarCollapsed;
                    Koko.Config.save();
                }
            }
        }
    }
}
