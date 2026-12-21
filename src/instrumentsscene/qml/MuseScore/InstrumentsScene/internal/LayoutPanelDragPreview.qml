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

Item {
    id: root

    required property AbstractLayoutPanelTreeItem item
    required property LayoutPanelRowContext rowContext
    // function(type): the row delegate component for the item type
    required property var delegateFor

    readonly property int padding: prv.isGroup ? root.rowContext.groupPadding : 0

    opacity: 0.9
    visible: Boolean(prv.delegateItem)

    onItemChanged: {
        prv.reload()
    }

    QtObject {
        id: prv

        readonly property bool isGroup: root.item?.type === LayoutPanelItemType.SHARED_PART

        property LayoutPanelRowDelegate delegateItem: null

        function reload() {
            prv.delegateItem?.destroy()
            prv.delegateItem = root.delegateFor(root.item?.type)?.createObject(root, {
                "anchors.fill": root,
                row: -1,
                expanded: false,
                hasChildren: false,
                isDragged: true,
                isDragPlaceholder: false,
                item: root.item,
                isInteractive: false,
                isInCombinedGroup: false,
                background: null,
                topInset: 0,
                bottomInset: 0,
                sideInset: 0,
                topRadius: root.rowContext.contentRadius,
                bottomRadius: root.rowContext.contentRadius,
                contentPadding: root.padding
            }) ?? null
        }
    }

    StyledRectangularShadow {
        anchors.fill: parent
    }

    Rectangle {
        anchors.fill: parent

        visible: prv.isGroup

        radius: root.rowContext.groupRadius
        color: ui.blendColors(ui.theme.backgroundPrimaryColor, ui.theme.buttonColor, 0.5)
    }
}
