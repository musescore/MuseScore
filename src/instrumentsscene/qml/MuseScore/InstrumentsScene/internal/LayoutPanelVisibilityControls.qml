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

import Muse.UiComponents

import MuseScore.InstrumentsScene

VisibilityControls {
    id: root

    required property PartTreeItem item
    required property bool isItemExpanded

    signal visibilityToggled(bool visible)

    title: root.item?.title ?? ""

    isVisible: Boolean(root.item?.isVisible)
    onVisibilityButtonClicked: function(isVisible) {
        root.visibilityToggled(!isVisible)
    }

    // A row that can't collapse shows a disabled chevron
    isExpandable: true
    isEnabled: !root.item?.isAlwaysExpanded
    makeRoomForExpandButton: true
    isExpanded: root.isItemExpanded && !root.item?.isAlwaysExpanded
}
