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

    property alias title: visibilityControls.title
    property alias isItemVisible: visibilityControls.isVisible
    property alias settingsEnabled: settingsButton.enabled
    property alias isStaveSharingEnabled: combineToggle.visible

    required property bool isCombined
    required property bool isExpanded
    required property bool isPooled
    required property bool showSettingsButton

    required property NavigationPanel navigationPanel
    required property int navigationRow

    readonly property bool isPopupOpened: groupMenu.isMenuOpened

    signal visibilityToggled(bool visible)
    signal expandToggled(bool expand)
    signal combinedToggled(bool combined)
    signal ungroupRequested()

    spacing: 2

    LayoutPanelVisibilityControls {
        id: visibilityControls

        Layout.fillWidth: true
        Layout.fillHeight: true
        // Keeps the title in line while the eye is hidden
        Layout.leftMargin: root.isCombined ? 0 : ui.theme.defaultButtonSize + root.spacing

        // An uncombined group can't collapse: its chevron is disabled
        isEnabled: root.isCombined
        isExpanded: root.isExpanded && root.isCombined

        navigationPanel: root.navigationPanel
        navigationRow: root.navigationRow

        spacing: root.spacing

        isRootControl: root.isCombined
        useVisibilityButton: root.isCombined
        opacity: root.isCombined ? 1 : 0.7

        onVisibilityToggled: function(visible) {
            root.visibilityToggled(visible)
        }

        onExpandButtonClicked: function(expand) {
            root.expandToggled(expand)
        }
    }

    LayoutPanelSettingsButton {
        id: settingsButton

        opacity: root.showSettingsButton || combineToggle.navigation.highlight || settingsButton.isActive ? 1 : 0
        isPopupOpened: root.isPopupOpened

        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow

        onClicked: {
            groupMenu.toggleOpened([
                { id: "ungroup-instruments", title: qsTrc("layoutpanel", "Ungroup instruments") }
            ])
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
        id: combineToggle

        Layout.rightMargin: 5

        checked: root.isCombined
        // A recycled row gets its new state while pooled
        animationEnabled: !root.isPooled

        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 4
        navigation.accessible.name: combineToggle.toolTipTitle
        toolTipTitle: qsTrc("layoutpanel", "Combine onto shared staves")

        onToggled: function() {
            root.combinedToggled(!combineToggle.checked)
        }
    }
}
