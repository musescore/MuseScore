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

LayoutPanelGroupedRowDelegate {
    id: root

    isClickable: true
    bottomRadius: root.rowContext.contentRadius

    onClicked: {
        root.item.appendNewItem()
    }

    FlatButton {
        // Past the row's eye and expand buttons
        Layout.leftMargin: 2 * ui.theme.defaultButtonSize + 6 + (root.isInCombinedGroup ? ui.theme.defaultButtonSize / 2 : 0)
        Layout.preferredHeight: 24

        icon: IconCode.PLUS
        text: root.item?.title ?? ""
        orientation: Qt.Horizontal

        onClicked: {
            root.item.appendNewItem()
        }
    }
}
