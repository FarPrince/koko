/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.koko as Koko

/**
 * A field for a person's name, with the matching names from the address books listed below.
 * Nothing is filled in unless the user picks it.
 */
ColumnLayout {
    id: root

    property alias text: field.text
    signal accepted()

    // Names with a word starting with what was typed
    readonly property var matches: {
        const typed = field.text.trim().toLowerCase();
        if (typed.length === 0) {
            return [];
        }
        return Koko.ContactNames.names.filter(name => {
            const lower = name.toLowerCase();
            return lower !== typed && (lower.startsWith(typed) || lower.includes(" " + typed));
        }).slice(0, 5);
    }

    function prepare(name: string): void {
        field.text = name;
        Koko.ContactNames.load();
        field.forceActiveFocus();
    }

    function pick(name: string): void {
        field.text = name;
        field.forceActiveFocus();
    }

    spacing: 0

    Controls.TextField {
        id: field
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 18
        placeholderText: i18nc("@info:placeholder", "Name")

        onTextChanged: list.currentIndex = -1
        Keys.onDownPressed: list.currentIndex = Math.min(list.currentIndex + 1, list.count - 1)
        Keys.onUpPressed: list.currentIndex = Math.max(list.currentIndex - 1, -1)
        onAccepted: {
            if (list.currentIndex >= 0) {
                text = root.matches[list.currentIndex];
            }
            root.accepted();
        }
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.preferredHeight: contentHeight
        interactive: false
        model: root.matches
        currentIndex: -1

        delegate: Controls.ItemDelegate {
            required property string modelData
            required property int index

            width: ListView.view.width
            icon.name: "user-identity"
            text: modelData
            highlighted: ListView.isCurrentItem
            onClicked: root.pick(modelData)
        }
    }
}
