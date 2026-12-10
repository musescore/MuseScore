/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

RowLayout {
    id: root

    required property AbstractLayoutPanelTreeItem item
    required property int depth
    required property bool isExpanded
    required property bool isInCombinedGroup
    required property bool isStaveSharingEnabled
    required property bool isHovered
    required property bool isHighlighted
    property bool isPooled: false

    required property NavigationPanel navigationPanel
    required property int navigationRow

    readonly property string title: root.item ? root.item.title : ""
    readonly property bool isPopupOpened: settingsPopup.isOpened || groupMenu.isMenuOpened
    readonly property bool isStaffHovered: staffHover.hovered

    signal visibilityToggled(bool visible)
    signal expandToggled(bool expand)
    signal combinedToggled(bool combined)
    signal ungroupRequested()

    QtObject {
        id: prv

        readonly property int type: root.item ? root.item.type : LayoutPanelItemType.UNDEFINED
        readonly property bool isItemVisible: Boolean(root.item) && root.item.isVisible
        readonly property bool isSharedPart: prv.type === LayoutPanelItemType.SHARED_PART
        readonly property bool isCombined: Boolean((root.item as SharedPartTreeItem)?.isCombined)

        readonly property bool isUncombinedGroup: prv.isSharedPart && !prv.isCombined
        readonly property bool isEyeHidden: prv.isUncombinedGroup || (prv.type === LayoutPanelItemType.PART && root.isInCombinedGroup)
    }

    spacing: 2

    // Also over the row's buttons, unlike isHovered
    HoverHandler {
        id: staffHover

        property PartTreeItem hoveredPart: null
        property string hoveredStaffId: ""

        enabled: prv.type === LayoutPanelItemType.STAFF

        function setStaffHovered(hovered) {
            if (hovered) {
                const part = root.item?.parentItem as PartTreeItem
                if (!part) {
                    return
                }
                staffHover.hoveredPart = part
                staffHover.hoveredStaffId = root.item.id
                part.hoveredStaffId = root.item.id
                return
            }

            if (staffHover.hoveredPart?.hoveredStaffId === staffHover.hoveredStaffId) {
                staffHover.hoveredPart.hoveredStaffId = ""
            }
            staffHover.hoveredPart = null
            staffHover.hoveredStaffId = ""
        }

        onHoveredChanged: {
            staffHover.setStaffHovered(staffHover.hovered)
        }

        // No hoveredChanged when destroyed while hovered
        Component.onDestruction: {
            staffHover.setStaffHovered(false)
        }
    }

    Loader {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: {
            // Keeps the title in line while the eye is hidden
            let margin = prv.isEyeHidden ? ui.theme.defaultButtonSize + root.spacing : 0

            if (root.isInCombinedGroup) {
                margin += ui.theme.defaultButtonSize / 2
            }

            return margin
        }

        sourceComponent: {
            if (prv.type === LayoutPanelItemType.SYSTEM_OBJECTS_LAYER) {
                return systemObjectsLayerTitleComp
            }

            return prv.type === LayoutPanelItemType.STAFF ? staffControlsComp : visibilityControlsComp
        }
    }

    FlatButton {
        id: settingsButton

        visible: Boolean(root.item) && root.item.settingsAvailable
        enabled: root.visible && Boolean(root.item) && (root.item.settingsEnabled || settingsPopup.showsSystemObjectsHelp)

        // Transparent rather than hidden, to stay keyboard-accessible
        opacity: root.isHovered || root.isHighlighted || root.isPopupOpened || settingsButton.mouseArea.containsMouse
                 || settingsButton.navigation.highlight || sharedPartToggle.navigation.highlight ? 1 : 0

        transparent: !root.isPopupOpened
        accentButton: root.isPopupOpened

        objectName: "SettingsBtn"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 3
        navigation.accessible.name: qsTrc("layoutpanel", "Settings")

        icon: IconCode.SETTINGS_COG

        onClicked: {
            if (prv.isSharedPart) {
                groupMenu.toggleOpened([
                    { id: "ungroup-instruments", title: qsTrc("layoutpanel", "Ungroup instruments") }
                ])
                return
            }

            settingsPopup.toggle(settingsButton)
        }

        LayoutPanelItemSettingsPopup {
            id: settingsPopup

            item: root.item
        }

        StyledMenuLoader {
            id: groupMenu

            menuAnchorItem: root.Window.window ? root.Window.window.contentItem : null
            placementPolicies: PopupView.PreferRight

            onHandleMenuItem: function(itemId) {
                if (itemId === "ungroup-instruments") {
                    root.ungroupRequested()
                }
            }
        }
    }

    ToggleButton {
        id: sharedPartToggle

        Layout.rightMargin: 5

        visible: prv.isSharedPart && root.isStaveSharingEnabled
        checked: prv.isCombined
        // A recycled row gets its new state while pooled
        animationEnabled: !root.isPooled

        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 4
        navigation.accessible.name: sharedPartToggle.toolTipTitle
        toolTipTitle: qsTrc("layoutpanel", "Combine onto shared staves")

        onToggled: function() {
            root.combinedToggled(!sharedPartToggle.checked)
        }
    }

    Component {
        id: visibilityControlsComp

        VisibilityControls {
            navigationPanel: root.navigationPanel
            navigationRow: root.navigationRow

            spacing: root.spacing

            title: root.title
            isRootControl: (prv.type === LayoutPanelItemType.PART || prv.isSharedPart) && !prv.isEyeHidden && !root.isInCombinedGroup

            useVisibilityButton: !prv.isEyeHidden
            canChangeVisibility: !root.isInCombinedGroup
            opacity: prv.isUncombinedGroup ? 0.7 : 1

            isVisible: prv.isItemVisible
            onVisibilityButtonClicked: function(isVisible) {
                root.visibilityToggled(!isVisible)
            }

            // A row that can't collapse shows a disabled chevron
            isExpandable: true
            isEnabled: !root.item?.isAlwaysExpanded
            makeRoomForExpandButton: true
            isExpanded: root.isExpanded && !root.item?.isAlwaysExpanded
            expandableDepth: root.depth
            onExpandButtonClicked: function(expand) {
                root.expandToggled(expand)
            }
        }
    }

    Component {
        id: staffControlsComp

        LayoutPanelStaffControls {
            id: staffControls

            readonly property StaffTreeItem staffItem: root.item as StaffTreeItem

            title: root.title
            isItemVisible: root.isInCombinedGroup ? Boolean(root.item?.parentItem?.isVisible) : prv.isItemVisible
            linkLines: staffControls.staffItem?.linkLines ?? ({})
            linkDescription: staffControls.staffItem?.linkDescription ?? ""
            canChangeVisibility: !root.isInCombinedGroup

            navigationPanel: root.navigationPanel
            navigationRow: root.navigationRow

            onVisibilityToggled: function(visible) {
                root.visibilityToggled(visible)
            }
        }
    }

    Component {
        id: systemObjectsLayerTitleComp

        RowLayout {
            spacing: root.spacing

            StyledIconLabel {
                Layout.preferredWidth: ui.theme.defaultButtonSize // same as the eye, so the titles line up

                // Below the bottom staff, otherwise above the next one
                iconCode: Boolean(root.item?.isLastChild) ? IconCode.ARROW_TURN_UP : IconCode.ARROW_TURN_DOWN
            }

            StyledTextLabel {
                Layout.fillWidth: true
                Layout.leftMargin: ui.theme.defaultButtonSize + 4 // past the expand button's place, like other titles
                Layout.rightMargin: 8

                text: root.title
                horizontalAlignment: Text.AlignLeft
            }
        }
    }
}
