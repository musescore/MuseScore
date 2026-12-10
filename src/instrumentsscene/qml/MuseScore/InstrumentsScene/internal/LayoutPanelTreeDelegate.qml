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

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

DropArea {
    id: root

    required property int row
    required property bool expanded
    required property AbstractLayoutPanelTreeItem item

    required property LayoutPanelRowContext rowContext

    readonly property int cardDepth: root.rowContext.cardDepth(root.item)

    readonly property PartTreeItem groupHeader: prv.groupPart?.sharedGroupHeader ?? null

    QtObject {
        id: prv

        // Pooled delegates are only skipped when drawing: they stay visible and keep hover and navigation
        property bool isPooled: false

        readonly property real dropOutlineWidth: 1.5

        readonly property bool isDragged: Boolean(root.rowContext.draggedItem) && root.item === root.rowContext.draggedItem
        readonly property bool isGroupHeader: root.item?.type === LayoutPanelItemType.SHARED_PART
        readonly property bool isDraggedGroup: prv.isDragged && prv.isGroupHeader
        readonly property bool isDropTarget: prv.isInGroup && root.groupHeader === root.rowContext.dropTarget

        //! NOTE A group header's rows are separate cards
        readonly property bool isCardBottom: root.cardDepth === 0 ? !root.expanded || prv.isGroupHeader : Boolean(root.item?.isLastChild)

        // Staves and "Add staff" rows are in their part's group
        readonly property PartTreeItem groupPart: (root.cardDepth > 0 ? root.item?.parentItem : root.item) as PartTreeItem

        readonly property bool isInGroup: Boolean(root.groupHeader)
        readonly property bool isInCombinedGroup: Boolean((root.groupHeader as SharedPartTreeItem)?.isCombined)
        // A collapsed group ends at its header
        readonly property bool isGroupBottom: prv.isCardBottom
                                              && (prv.isGroupHeader ? !root.expanded : Boolean(prv.groupPart?.isLastChild))

        // The gap under the group
        function dropPosition(drag) {
            if (drag.y >= groupBackground.height) {
                return LayoutPanelItemType.BELOW_ITEM
            }

            return drag.y < groupBackground.height / 2 ? LayoutPanelItemType.ON_ITEM_TOP_HALF : LayoutPanelItemType.ON_ITEM_BOTTOM_HALF
        }
    }

    implicitHeight: {
        let height = content.anchors.topMargin + root.rowContext.cardHeight
        if (!prv.isCardBottom) {
            return height
        }

        if (!prv.isInGroup) {
            return height + root.rowContext.itemSpacing
        }

        return height + root.rowContext.groupPadding + (prv.isGroupBottom ? root.rowContext.itemSpacing : 0)
    }

    // The gaps between cards; clicks on the cards are handled by the cards
    MouseArea {
        anchors.fill: parent
        onClicked: root.rowContext.clearSelectionRequested()
    }

    // The group's background behind this row
    Rectangle {
        id: groupBackground

        readonly property bool isHovered: prv.isInGroup && root.rowContext.hoveredGroupHeader === root.groupHeader
        readonly property bool isPressed: prv.isInGroup && root.rowContext.pressedItem === root.groupHeader
        readonly property bool isSelected: Boolean(root.groupHeader?.isSelected)

        anchors.fill: parent
        anchors.leftMargin: root.rowContext.sideMargin - root.rowContext.groupPadding
        anchors.rightMargin: root.rowContext.sideMargin - root.rowContext.groupPadding
        anchors.bottomMargin: prv.isGroupBottom ? root.rowContext.itemSpacing : 0

        visible: prv.isInGroup && !prv.isDraggedGroup

        topLeftRadius: prv.isGroupHeader ? root.rowContext.groupRadius : 0
        topRightRadius: prv.isGroupHeader ? root.rowContext.groupRadius : 0
        bottomLeftRadius: prv.isGroupBottom ? root.rowContext.groupRadius : 0
        bottomRightRadius: prv.isGroupBottom ? root.rowContext.groupRadius : 0

        color: groupBackground.isSelected ? ui.theme.accentColor : ui.theme.buttonColor
        opacity: {
            if (groupBackground.isPressed) {
                return 0.7
            }

            if (groupBackground.isHovered) {
                return groupBackground.isSelected ? 0.4 : 0.3
            }

            return 0.5
        }
    }

    Loader {
        anchors.fill: groupBackground

        clip: true

        sourceComponent: {
            if (prv.isDraggedGroup) {
                return draggedGroupOutlineComponent
            }

            if (prv.isInGroup && (prv.isDropTarget || ui.theme.borderWidth > 0)) {
                return groupStrokeComponent
            }

            return null
        }
    }

    Item {
        id: content

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: prv.isGroupHeader ? root.rowContext.groupPadding : 0
        anchors.leftMargin: root.rowContext.sideMargin
        anchors.rightMargin: root.rowContext.sideMargin

        height: root.rowContext.cardHeight

        visible: !prv.isPooled

        // Where the dragged row will land; its slot follows the drag, as rows are moved live
        Loader {
            anchors.fill: parent

            active: prv.isDragged && !prv.isDraggedGroup && !root.rowContext.dropTarget

            sourceComponent: Rectangle {
                radius: root.rowContext.cardRadius
                color: Qt.rgba(ui.theme.accentColor.r, ui.theme.accentColor.g, ui.theme.accentColor.b, 0.15)
                border.width: prv.dropOutlineWidth
                border.color: ui.theme.accentColor
            }
        }

        Loader {
            anchors.fill: parent

            opacity: prv.isDragged ? 0 : 1

            sourceComponent: root.item?.type === LayoutPanelItemType.CONTROL_ADD_STAFF
                             ? addStaffButtonComponent : cardComponent
        }
    }

    Component {
        id: cardComponent

        LayoutPanelCard {
            id: card

            item: root.item
            isExpanded: root.expanded
            isPooled: prv.isPooled
            isHovered: Boolean(root.item) && root.item === root.rowContext.hoveredItem
            depth: root.cardDepth
            isInCombinedGroup: prv.isInCombinedGroup
            isInGroup: prv.isInGroup && !prv.isGroupHeader
            isStaveSharingEnabled: root.rowContext.isStaveSharingEnabled
            isSettingsOpened: Boolean(root.item) && root.item === root.rowContext.settingsItem

            cardRadius: root.rowContext.cardRadius

            navigation.name: card.item?.title || "LayoutPanelCard"
            navigation.panel: root.rowContext.navigationPanel
            navigation.row: root.row
            navigation.onActiveChanged: {
                if (card.navigation.active) {
                    root.rowContext.navigationActivated(root.row, card.navigation.name)
                }
            }

            onClicked: function(mouse) {
                if (card.isSelectable) {
                    root.rowContext.selectRequested(root.row, Boolean(mouse) && mouse.modifiers === Qt.ShiftModifier)
                }
            }

            onDoubleClicked: {
                root.rowContext.expandRequested(root.row, !card.isExpanded)
            }

            onExpandRequested: function(expand) {
                root.rowContext.expandRequested(root.row, expand)
            }

            onRemoveSelectionRequested: {
                root.rowContext.removeSelectedRowsRequested()
            }

            onChangeVisibilityOfSelectedRowsRequested: function(visible) {
                root.rowContext.selectedRowsVisibilityRequested(visible)
            }

            onChangeVisibilityRequested: function(visible) {
                root.rowContext.changeVisibilityRequested(root.row, visible)
            }

            onSelectedGroupsCombinedRequested: function(combined) {
                root.rowContext.selectedGroupsCombinedRequested(combined)
            }

            onCombinedRequested: function(combined) {
                root.rowContext.combinedRequested(root.row, combined)
            }

            onUngroupRequested: {
                root.rowContext.ungroupRequested(card.item.id)
            }

            onContextMenuRequested: function(x, y) {
                root.rowContext.contextMenuRequested(root.row, card, x, y)
            }

            onMousePressed: {
                root.rowContext.cardPressed(card)
            }

            onMouseReleased: {
                root.rowContext.cardReleased()
            }

            onIsPopupOpenedChanged: {
                root.rowContext.popupOpenedChanged(card.isPopupOpened)
            }

            onSettingsRequested: function(button) {
                root.rowContext.settingsRequested(root.item, button)
            }
        }
    }

    Component {
        id: addStaffButtonComponent

        LayoutPanelAddStaffButton {
            text: root.item?.title || ""
            isInCombinedGroup: prv.isInCombinedGroup
            isSelected: Boolean(root.item?.isSelected)

            navigation.panel: root.rowContext.navigationPanel
            navigation.row: root.row

            cardRadius: root.rowContext.cardRadius

            onClicked: {
                root.item.appendNewItem()
            }
        }
    }

    // Where the dragged group will land, the size of the collapsed group
    Component {
        id: draggedGroupOutlineComponent

        Rectangle {
            radius: root.rowContext.groupRadius
            color: "transparent"
            border.width: prv.dropOutlineWidth
            border.color: ui.theme.accentColor
        }
    }

    // High contrast group stroke, or the drop target outline
    Component {
        id: groupStrokeComponent

        Item {
            id: groupStroke

            // Extends past inner row edges so the rows' strokes join up
            Rectangle {
                id: groupStrokeRect

                readonly property real strokeWidth: prv.isDropTarget ? prv.dropOutlineWidth : ui.theme.borderWidth
                readonly property real overflow: -(root.rowContext.groupRadius + groupStrokeRect.strokeWidth)

                anchors.fill: groupStroke
                anchors.topMargin: prv.isGroupHeader ? 0 : groupStrokeRect.overflow
                anchors.bottomMargin: prv.isGroupBottom ? 0 : groupStrokeRect.overflow

                radius: root.rowContext.groupRadius
                color: "transparent"
                border.width: groupStrokeRect.strokeWidth
                border.color: prv.isDropTarget ? ui.theme.accentColor : ui.theme.strokeColor
            }
        }
    }

    function containsCard(position) {
        return content.contains(content.mapFromItem(root, position))
    }

    function containsGroup(position) {
        return prv.isInGroup && groupBackground.contains(groupBackground.mapFromItem(root, position))
    }

    TableView.onPooled: {
        prv.isPooled = true
    }

    TableView.onReused: {
        prv.isPooled = false
    }

    onEntered: function(drag) {
        root.rowContext.dragMoved(root.row, prv.dropPosition(drag))
    }

    onPositionChanged: function(drag) {
        root.rowContext.dragMoved(root.row, prv.dropPosition(drag))
    }

    onExited: {
        root.rowContext.dragLeft(root.row)
    }
}
