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

import MuseScore.InstrumentsScene

LayoutPanelGroupedRowDelegate {
    id: root

    LayoutPanelStaffControls {
        id: staffControls

        readonly property StaffTreeItem staff: root.item as StaffTreeItem

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: root.isInCombinedGroup ? ui.theme.defaultButtonSize / 2 : 0

        title: root.item?.title ?? ""
        isItemVisible: root.isInCombinedGroup ? Boolean(root.item?.parentItem?.isVisible) : Boolean(root.item?.isVisible)
        linkDescription: staffControls.staff?.linkDescription ?? ""
        canChangeVisibility: !root.isInCombinedGroup

        navigationPanel: root.navigationPanel
        navigationRow: root.row

        linkIndicator: {
            const part = staffControls.staff?.parentItem as PartTreeItem
            const hoveredStaff = root.rowContext.hoveredItem as StaffTreeItem
            const hoveredGroupIndicators = part?.linkIndicators[hoveredStaff?.id]
            return hoveredGroupIndicators?.[staffControls.staff?.id] ?? staffControls.staff?.linkIndicator ?? {}
        }

        onVisibilityToggled: function(visible) {
            root.rowContext.visibilityRequested(root, visible)
        }
    }

    LayoutPanelSettingsButton {
        id: settingsButton

        isPopupOpened: root.isSettingsOpened
        opacity: root.isActive || settingsButton.isActive ? 1 : 0

        navigation.panel: root.navigationPanel
        navigation.row: root.row

        onClicked: {
            root.rowContext.settingsRequested(root, settingsButton)
        }
    }
}
