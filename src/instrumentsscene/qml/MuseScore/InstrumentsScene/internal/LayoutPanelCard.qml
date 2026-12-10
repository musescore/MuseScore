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

pragma ComponentBehavior: Bound

import QtQuick

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

FocusableControl {
    id: root

    required property AbstractLayoutPanelTreeItem item
    required property int depth
    required property bool isExpanded
    required property bool isStaveSharingEnabled

    property bool isPooled: false
    property bool isHovered: false
    property bool isPressed: root.mouseArea.pressed

    // A group header's background is drawn by its group, except when dragged
    property bool hasGroupBackground: true

    property bool isInCombinedGroup: false
    property bool isInGroup: false

    property bool isSettingsOpened: false

    readonly property int type: item ? item.type : LayoutPanelItemType.UNDEFINED
    readonly property bool isSelectable: item && item.isSelectable

    property int contentPadding: 0
    property int cardRadius: 0

    readonly property bool isPopupOpened: Boolean(contentLoader.item?.isPopupOpened)

    signal clicked(var mouse)
    signal doubleClicked(var mouse)
    signal removeSelectionRequested()

    signal changeVisibilityOfSelectedRowsRequested(bool visible)
    signal changeVisibilityRequested(bool visible)
    signal selectedGroupsCombinedRequested(bool combined)
    signal combinedRequested(bool combined)

    signal expandRequested(bool expand)
    signal ungroupRequested()
    signal settingsRequested(FlatButton button)
    signal contextMenuRequested(real x, real y)

    signal mousePressed()
    signal mouseReleased()

    QtObject {
        id: prv

        readonly property bool isSelected: Boolean(root.item?.isSelected)

        // A group header's state is drawn on the whole group's background
        readonly property bool usesRowHighlight: root.type !== LayoutPanelItemType.SHARED_PART && root.isSelectable

        readonly property bool isExpandedPart: root.isExpanded && root.type === LayoutPanelItemType.PART

        readonly property bool isCardTop: root.depth === 0
        readonly property bool isCardBottom: root.depth === 0 && !prv.isExpandedPart

        readonly property bool isInExpandedCard: root.depth > 0 || prv.isExpandedPart

        readonly property bool showSettingsButton: root.isHovered || prv.isSelected || root.isPressed || root.navigation.highlight

        function requestVisibility(visible) {
            if (prv.isSelected) {
                root.changeVisibilityOfSelectedRowsRequested(visible)
            } else {
                root.changeVisibilityRequested(visible)
            }
        }

        function requestCombined(combined) {
            if (prv.isSelected) {
                root.selectedGroupsCombinedRequested(combined)
            } else {
                root.combinedRequested(combined)
            }
        }
    }

    implicitHeight: 30
    implicitWidth: 248

    navigation.name: "LayoutPanelCard"
    navigation.column: 0

    navigation.accessible.role: MUAccessible.ListItem
    navigation.accessible.name: root.item?.accessibleTitle ?? ""

    onNavigationTriggered: { root.clicked(null) }

    mouseArea.propagateComposedEvents: true

    mouseArea.acceptedButtons: root.isSelectable ? Qt.LeftButton | Qt.RightButton : Qt.NoButton
    mouseArea.onClicked: function(mouse) {
        if (mouse.button === Qt.RightButton) {
            const pos = root.mouseArea.mapToItem(root, mouse.x, mouse.y)
            root.contextMenuRequested(pos.x, pos.y)
            return
        }

        root.clicked(mouse)
    }
    mouseArea.onDoubleClicked: function(mouse) {
        if (mouse.button === Qt.LeftButton) {
            root.doubleClicked(mouse)
        }
    }
    mouseArea.onPressed: { root.mousePressed() }
    mouseArea.onReleased: { root.mouseReleased() }
    mouseArea.onCanceled: { root.mouseReleased() }

    background.topLeftRadius: prv.isCardTop ? root.cardRadius : 0
    background.topRightRadius: prv.isCardTop ? root.cardRadius : 0
    background.bottomLeftRadius: prv.isCardBottom ? root.cardRadius : 0
    background.bottomRightRadius: prv.isCardBottom ? root.cardRadius : 0

    Keys.onShortcutOverride: function(event) {
        switch (event.key) {
        case Qt.Key_Backspace:
        case Qt.Key_Delete:
            event.accepted = true
            root.removeSelectionRequested()
            break
        default:
            break
        }
    }

    Loader {
        id: contentLoader

        anchors.fill: parent
        anchors.margins: root.contentPadding

        sourceComponent: {
            switch (root.type) {
            case LayoutPanelItemType.PART: return partContentComp
            case LayoutPanelItemType.STAFF: return staffContentComp
            case LayoutPanelItemType.SHARED_PART: return groupHeaderContentComp
            case LayoutPanelItemType.SYSTEM_OBJECTS_LAYER: return systemObjectsContentComp
            }

            return null
        }
    }

    Component {
        id: partContentComp

        LayoutPanelPartContent {
            title: root.item?.title ?? ""
            isItemVisible: Boolean(root.item?.isVisible)
            isExpanded: root.isExpanded
            isInCombinedGroup: root.isInCombinedGroup
            showSettingsButton: prv.showSettingsButton
            settingsEnabled: Boolean(root.item?.settingsEnabled)
            isSettingsOpened: root.isSettingsOpened

            navigationPanel: root.navigation.panel
            navigationRow: root.navigation.row

            onVisibilityToggled: function(visible) {
                prv.requestVisibility(visible)
            }

            onExpandToggled: function(expand) {
                root.expandRequested(expand)
            }

            onSettingsRequested: function(button) {
                root.settingsRequested(button)
            }
        }
    }

    Component {
        id: staffContentComp

        LayoutPanelStaffContent {
            title: root.item?.title ?? ""
            isItemVisible: root.isInCombinedGroup ? Boolean(root.item?.parentItem?.isVisible) : Boolean(root.item?.isVisible)
            linkLines: (root.item as StaffTreeItem)?.linkLines ?? ({})
            linkDescription: (root.item as StaffTreeItem)?.linkDescription ?? ""
            isInCombinedGroup: root.isInCombinedGroup
            showSettingsButton: prv.showSettingsButton
            isSettingsOpened: root.isSettingsOpened

            navigationPanel: root.navigation.panel
            navigationRow: root.navigation.row

            onVisibilityToggled: function(visible) {
                prv.requestVisibility(visible)
            }

            onSettingsRequested: function(button) {
                root.settingsRequested(button)
            }
        }
    }

    Component {
        id: groupHeaderContentComp

        LayoutPanelGroupHeaderContent {
            title: root.item?.title ?? ""
            isItemVisible: Boolean(root.item?.isVisible)
            isCombined: Boolean((root.item as SharedPartTreeItem)?.isCombined)
            settingsEnabled: Boolean(root.item?.settingsEnabled)
            isExpanded: root.isExpanded
            isStaveSharingEnabled: root.isStaveSharingEnabled
            isPooled: root.isPooled
            showSettingsButton: prv.showSettingsButton

            navigationPanel: root.navigation.panel
            navigationRow: root.navigation.row

            onVisibilityToggled: function(visible) {
                prv.requestVisibility(visible)
            }

            onExpandToggled: function(expand) {
                root.expandRequested(expand)
            }

            onCombinedToggled: function(combined) {
                prv.requestCombined(combined)
            }

            onUngroupRequested: {
                root.ungroupRequested()
            }
        }
    }

    Component {
        id: systemObjectsContentComp

        LayoutPanelSystemObjectsContent {
            title: root.item?.title ?? ""
            isLastChild: Boolean(root.item?.isLastChild)
            showSettingsButton: prv.showSettingsButton
            isSettingsOpened: root.isSettingsOpened

            navigationPanel: root.navigation.panel
            navigationRow: root.navigation.row

            onSettingsRequested: function(button) {
                root.settingsRequested(button)
            }
        }
    }

    focusBorder.drawOutsideParent: false

    background.states: [
        State {
            name: "HOVERED"
            when: prv.usesRowHighlight && root.isHovered && !root.isPressed && !prv.isSelected

            PropertyChanges {
                target: root.background
                color: ui.theme.buttonColor
                opacity: ui.theme.buttonOpacityHover
            }
        },

        State {
            name: "PRESSED"
            when: prv.usesRowHighlight && root.mouseArea.pressed && !prv.isSelected

            PropertyChanges {
                target: root.background
                color: ui.theme.buttonColor
                opacity: ui.theme.buttonOpacityHit
            }
        },

        State {
            name: "SELECTED"
            when: prv.usesRowHighlight && prv.isSelected && !root.isHovered && !root.isPressed

            PropertyChanges {
                target: root.background
                color: ui.theme.accentColor
                opacity: ui.theme.accentOpacityNormal
            }
        },

        State {
            name: "SELECTED_HOVERED"
            when: prv.usesRowHighlight && prv.isSelected && root.isHovered && !root.isPressed

            PropertyChanges {
                target: root.background
                color: ui.theme.accentColor
                opacity: ui.theme.accentOpacityHover
            }
        },

        State {
            name: "SELECTED_PRESSED"
            when: prv.usesRowHighlight && prv.isSelected && root.isPressed

            PropertyChanges {
                target: root.background
                color: ui.theme.accentColor
                opacity: ui.theme.accentOpacityHit
            }
        },

        State {
            name: "GROUP_HEADER"
            when: root.type === LayoutPanelItemType.SHARED_PART && root.hasGroupBackground

            PropertyChanges {
                target: root.background
                color: "transparent"
            }
        },

        State {
            name: "IN_EXPANDED_CARD"
            when: prv.isInExpandedCard && !prv.isSelected

            PropertyChanges {
                target: root.background
                color: ui.theme.textFieldColor
                opacity: 1
            }
        },

        State {
            name: "IN_GROUP"
            when: root.isInGroup && !prv.isSelected

            PropertyChanges {
                target: root.background
                color: ui.theme.backgroundPrimaryColor
                opacity: 1
            }
        }
    ]
}
