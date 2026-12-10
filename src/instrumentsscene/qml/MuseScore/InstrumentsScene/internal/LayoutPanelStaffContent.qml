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

    required property StaffTreeItem item
    required property bool isInCombinedGroup
    required property bool showSettingsButton
    required property AbstractLayoutPanelTreeItem settingsItem

    required property NavigationPanel navigationPanel
    required property int navigationRow

    signal visibilityToggled(bool visible)
    signal settingsRequested(FlatButton button)

    spacing: 2

    LayoutPanelStaffControls {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: root.isInCombinedGroup ? ui.theme.defaultButtonSize / 2 : 0

        title: root.item?.title ?? ""
        isItemVisible: root.isInCombinedGroup ? Boolean(root.item?.parentItem?.isVisible) : Boolean(root.item?.isVisible)
        linkLines: root.item?.linkLines ?? ({})
        linkDescription: root.item?.linkDescription ?? ""
        canChangeVisibility: !root.isInCombinedGroup

        navigationPanel: root.navigationPanel
        navigationRow: root.navigationRow

        onVisibilityToggled: function(visible) {
            root.visibilityToggled(visible)
        }
    }

    LayoutPanelItemSettingsButton {
        id: settingsButton

        item: root.item
        settingsItem: root.settingsItem
        opacity: root.showSettingsButton || settingsButton.isActive ? 1 : 0

        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow

        onSettingsRequested: function(button) {
            root.settingsRequested(button)
        }
    }
}
