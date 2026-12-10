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

    property AbstractLayoutPanelTreeItem draggedItem: null
    property AbstractLayoutPanelTreeItem dropTarget: null

    // Not the rows' own hover: recycled rows only update it when the mouse moves
    property AbstractLayoutPanelTreeItem hoveredItem: null
    property AbstractLayoutPanelTreeItem hoveredGroupHeader: null
    property AbstractLayoutPanelTreeItem pressedItem: null
    property AbstractLayoutPanelTreeItem settingsItem: null

    property bool isStaveSharingEnabled: false
    property int sideMargin: 0

    readonly property int cardRadius: 3
    readonly property int cardHeight: 30
    readonly property int groupPadding: 4
    readonly property int groupRadius: 6
    readonly property int itemSpacing: 8

    signal cardPressed(LayoutPanelCard card)
    signal cardReleased()

    signal selectRequested(int row, bool extend)
    signal clearSelectionRequested()
    signal removeSelectedRowsRequested()

    signal changeVisibilityRequested(int row, bool visible)
    signal selectedRowsVisibilityRequested(bool visible)

    signal combinedRequested(int row, bool combined)
    signal selectedGroupsCombinedRequested(bool combined)
    signal ungroupRequested(string groupId)

    signal expandRequested(int row, bool expand)

    signal popupOpenedChanged(bool opened)
    signal settingsRequested(AbstractLayoutPanelTreeItem item, FlatButton button)
    signal contextMenuRequested(int row, LayoutPanelCard card, real x, real y)

    signal navigationActivated(int row, string name)

    signal dragMoved(int row, int position)
    signal dragLeft(int row)

    // A staff or "Add staff" row
    function cardDepth(item) {
        return item?.parentItem?.type === LayoutPanelItemType.PART ? 1 : 0
    }
}
