/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
 
import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

Column {
    id: root

    property alias isMovingUpAvailable: moveUpButton.enabled
    property alias isMovingDownAvailable: moveDownButton.enabled
    property alias isRemovingAvailable: removeButton.enabled
    property bool isAddingAvailable: false
    property alias isAddingSystemMarkingsAvailable: addButton.addSystemMarkingsAvailable
    property alias isHideEmptyStavesEnabled: hideEmptyStavesToggle.checked
    property alias isStaveSharingEnabled: staveSharingToggle.checked
    property alias isStaveSharingAvailable: staveSharingToggle.visible

    property int selectedItemsType: LayoutPanelItemType.UNDEFINED

    property alias navigation: keynavSub

    signal addInstrumentRequested()
    signal addSystemMarkingsRequested()
    signal moveUpRequested()
    signal moveDownRequested()
    signal removingRequested()
    signal hideEmptyStavesToggled(bool on)
    signal staveSharingToggled(bool on)

    spacing: 8

    focus: true

    Keys.onShortcutOverride: function(event) {
        if (event.key === Qt.Key_Delete) {
            root.removingRequested()
        }
    }

    NavigationPanel {
        id: keynavSub
        name: "InstrumentsHeader"
        enabled: root.enabled && root.visible
    }

    RowLayout {
        width: root.width

        spacing: 6

        LayoutPanelAddButton {
            id: addButton

            Layout.fillWidth: true

            navigation.panel: keynavSub
            navigation.order: 1

            enabled: root.isAddingAvailable

            onAddInstrumentRequested: {
                root.addInstrumentRequested()
            }

            onAddSystemMarkingsRequested: {
                root.addSystemMarkingsRequested()
            }
        }

        FlatButton {
            id: moveUpButton

            Layout.preferredWidth: width

            navigation.name: "Up"
            navigation.panel: keynavSub
            navigation.order: 2

            toolTipTitle: {
                switch(root.selectedItemsType) {
                case LayoutPanelItemType.PART: return qsTrc("layoutpanel", "Move selected instruments up")
                case LayoutPanelItemType.STAFF: return qsTrc("layoutpanel", "Move selected staves up")
                case LayoutPanelItemType.SYSTEM_OBJECTS_LAYER: return qsTrc("layoutpanel", "Move selected system markings up")
                default: return ""
                }
            }

            icon: IconCode.ARROW_UP

            onClicked: {
                root.moveUpRequested()
            }
        }

        FlatButton {
            id: moveDownButton

            Layout.preferredWidth: width

            navigation.name: "Down"
            navigation.panel: keynavSub
            navigation.order: 3

            toolTipTitle: {
                switch(root.selectedItemsType) {
                case LayoutPanelItemType.PART: return qsTrc("layoutpanel", "Move selected instruments down")
                case LayoutPanelItemType.STAFF: return qsTrc("layoutpanel", "Move selected staves down")
                case LayoutPanelItemType.SYSTEM_OBJECTS_LAYER: return qsTrc("layoutpanel", "Move selected system markings down")
                default: return ""
                }
            }

            icon: IconCode.ARROW_DOWN

            onClicked: {
                root.moveDownRequested()
            }
        }

        FlatButton {
            id: removeButton

            Layout.preferredWidth: width

            navigation.name: "Remove"
            navigation.panel: keynavSub
            navigation.order: 4

            toolTipTitle: {
                switch(root.selectedItemsType) {
                case LayoutPanelItemType.PART: return qsTrc("layoutpanel", "Remove selected instruments")
                case LayoutPanelItemType.STAFF: return qsTrc("layoutpanel", "Remove selected staves")
                case LayoutPanelItemType.SYSTEM_OBJECTS_LAYER: return qsTrc("layoutpanel", "Remove selected system markings")
                default: return ""
                }
            }

            icon: IconCode.DELETE_TANK

            onClicked: {
                root.removingRequested()
            }
        }
    }

    ToggleButton {
        id: hideEmptyStavesToggle

        navigation.panel: keynavSub
        navigation.order: 5

        enabled: root.isAddingAvailable

        text: qsTrc("layoutpanel", "Automatically hide all empty staves")
        onToggled: root.hideEmptyStavesToggled(!hideEmptyStavesToggle.checked)
    }

    ToggleButton {
        id: staveSharingToggle

        navigation.panel: keynavSub
        navigation.order: 6

        text: qsTrc("layoutpanel", "Combine instruments onto shared staves")
        onToggled: root.staveSharingToggled(!staveSharingToggle.checked)
    }
}
