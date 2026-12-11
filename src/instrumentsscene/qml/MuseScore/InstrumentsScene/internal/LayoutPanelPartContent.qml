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
    property alias isExpanded: visibilityControls.isExpanded
    property alias settingsEnabled: settingsButton.enabled
    property alias isSettingsOpened: settingsButton.isPopupOpened

    required property bool isInCombinedGroup
    required property bool showSettingsButton

    required property NavigationPanel navigationPanel
    required property int navigationRow

    signal visibilityToggled(bool visible)
    signal expandToggled(bool expand)
    signal settingsRequested(FlatButton button)

    spacing: 2

    LayoutPanelVisibilityControls {
        id: visibilityControls

        Layout.fillWidth: true
        Layout.fillHeight: true
        // Keeps the title in line with the group's while the eye is hidden
        Layout.leftMargin: root.isInCombinedGroup ? ui.theme.defaultButtonSize + root.spacing + ui.theme.defaultButtonSize / 2 : 0

        navigationPanel: root.navigationPanel
        navigationRow: root.navigationRow

        spacing: root.spacing

        isRootControl: !root.isInCombinedGroup
        useVisibilityButton: !root.isInCombinedGroup
        canChangeVisibility: !root.isInCombinedGroup

        onVisibilityToggled: function(visible) {
            root.visibilityToggled(visible)
        }

        onExpandButtonClicked: function(expand) {
            root.expandToggled(expand)
        }
    }

    LayoutPanelSettingsButton {
        id: settingsButton

        opacity: root.showSettingsButton || settingsButton.isActive ? 1 : 0

        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow

        onClicked: {
            root.settingsRequested(settingsButton)
        }
    }
}
