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

import Muse.UiComponents

import MuseScore.InstrumentsScene

LayoutPanelGroupedRowDelegate {
    id: root

    property bool isStaveSharingEnabled: false

    signal combinedRequested(bool combined)
    signal ungroupRequested()
    signal menuOpenedChanged(bool opened)

    topInset: root.rowContext.groupPadding
    bottomInset: root.rowContext.groupPadding + (root.expanded ? 0 : root.rowContext.itemSpacing)

    // Where the dragged group will land, the size of the collapsed group
    dragPlaceholder: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -root.rowContext.groupPadding

            radius: root.rowContext.groupRadius
            color: "transparent"
            border.width: root.rowContext.dropOutlineWidth
            border.color: ui.theme.accentColor
        }
    }

    // The group's background shows the header's state
    hasContentBackground: false

    QtObject {
        id: prv

        readonly property bool isCombined: Boolean((root.item as SharedPartTreeItem)?.isCombined)
    }

    LayoutPanelVisibilityControls {
        Layout.fillWidth: true
        Layout.fillHeight: true
        // Keeps the title in line while the eye is hidden
        Layout.leftMargin: prv.isCombined ? 0 : ui.theme.defaultButtonSize + root.contentSpacing

        title: root.item?.title ?? ""
        isVisible: Boolean(root.item?.isVisible)

        // An uncombined group can't collapse: its chevron is disabled
        isEnabled: prv.isCombined
        isExpanded: root.expanded && prv.isCombined

        navigationPanel: root.navigationPanel
        navigationRow: root.row

        spacing: root.contentSpacing

        isRootControl: prv.isCombined
        useVisibilityButton: prv.isCombined
        opacity: prv.isCombined ? 1 : 0.7

        onVisibilityToggled: function(visible) {
            root.rowContext.visibilityRequested(root, visible)
        }

        onExpandButtonClicked: function(expand) {
            root.rowContext.expandRequested(root, expand)
        }
    }

    LayoutPanelSettingsButton {
        id: settingsButton

        enabled: Boolean(root.item?.settingsEnabled)
        opacity: root.isActive || combineToggle.navigation.highlight || settingsButton.isActive ? 1 : 0
        isPopupOpened: groupMenu.isMenuOpened

        navigation.panel: root.navigationPanel
        navigation.row: root.row

        onClicked: {
            groupMenu.toggleOpened([
                { id: "ungroup-instruments", title: qsTrc("layoutpanel", "Ungroup instruments") }
            ])
        }

        StyledMenuLoader {
            id: groupMenu

            menuAnchorItem: root.Window.window ? root.Window.window.contentItem : null
            placementPolicies: PopupView.PreferRight

            onIsMenuOpenedChanged: {
                root.menuOpenedChanged(groupMenu.isMenuOpened)
            }

            onHandleMenuItem: function(itemId) {
                if (itemId === "ungroup-instruments") {
                    root.ungroupRequested()
                }
            }
        }
    }

    ToggleButton {
        id: combineToggle

        Layout.rightMargin: 5

        visible: root.isStaveSharingEnabled
        checked: prv.isCombined
        // A recycled row gets its new state while pooled
        animationEnabled: !root.isPooled

        navigation.panel: root.navigationPanel
        navigation.row: root.row
        navigation.column: 4
        navigation.accessible.name: combineToggle.toolTipTitle
        toolTipTitle: qsTrc("layoutpanel", "Combine onto shared staves")

        onToggled: function() {
            root.combinedRequested(!combineToggle.checked)
        }
    }
}
