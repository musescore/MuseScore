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

LayoutPanelRowDelegate {
    id: root

    StyledIconLabel {
        Layout.preferredWidth: ui.theme.defaultButtonSize // same as the eye, so the titles line up

        // Below the bottom staff, otherwise above the next one
        iconCode: root.item?.isLastChild ? IconCode.ARROW_TURN_UP : IconCode.ARROW_TURN_DOWN
    }

    StyledTextLabel {
        Layout.fillWidth: true
        Layout.leftMargin: ui.theme.defaultButtonSize + 4 // past the expand button's place, like other titles
        Layout.rightMargin: 8

        text: root.item?.title ?? ""
        horizontalAlignment: Text.AlignLeft
    }

    // Always enabled: without markings, it opens their help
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
