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

import QtQuick

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

// Shared by all rows; the tree handles their requests
QtObject {
    id: root

    required property NavigationPanel navigationPanel
    required property int sideMargin

    property AbstractLayoutPanelTreeItem draggedItem: null
    property AbstractLayoutPanelTreeItem dropTarget: null

    // Not the rows' own hover: recycled rows only update it when the mouse moves
    property AbstractLayoutPanelTreeItem hoveredItem: null
    property AbstractLayoutPanelTreeItem hoveredGroupHeader: null
    property AbstractLayoutPanelTreeItem pressedItem: null
    property AbstractLayoutPanelTreeItem settingsItem: null

    readonly property int contentRadius: 3
    readonly property int contentHeight: 30
    readonly property int groupPadding: 4
    readonly property int groupRadius: 6
    readonly property int itemSpacing: 8
    readonly property real dropOutlineWidth: 1.5

    signal rowPressed(LayoutPanelRowDelegate delegate)
    signal rowReleased()

    signal selectRequested(LayoutPanelRowDelegate delegate, bool extend)
    signal clearSelectionRequested()
    signal removeSelectedRowsRequested()

    signal visibilityRequested(LayoutPanelRowDelegate delegate, bool visible)
    signal expandRequested(LayoutPanelRowDelegate delegate, bool expand)

    signal settingsRequested(LayoutPanelRowDelegate delegate, FlatButton button)
    signal contextMenuRequested(LayoutPanelRowDelegate delegate, real x, real y)

    signal navigationActivated(LayoutPanelRowDelegate delegate, string name)

    signal dragMoved(LayoutPanelRowDelegate delegate, int position)
    signal dragLeft(LayoutPanelRowDelegate delegate)
}
