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

    required property TreeView treeView
    required property int row
    required property int column
    required property bool expanded
    required property AbstractLayoutPanelTreeItem item

    required property LayoutPanelTreeModel treeModel
    required property NavigationPanel navigationPanel

    // Shared by all rows, owned by the tree
    required property AbstractLayoutPanelTreeItem draggedItem
    required property PartTreeItem hoveredGroupHeader
    required property PartTreeItem pressedGroupHeader

    property int sideMargin: 0
    property int cardRadius: 0
    property int cardHeight: 30
    property int groupPadding: 0
    property int groupRadius: 0

    // A staff or "Add staff" row
    readonly property int cardDepth: root.item?.parentItem?.type === LayoutPanelItemType.PART ? 1 : 0

    readonly property PartTreeItem groupHeader: prv.groupPart?.sharedGroupHeader ?? null

    signal groupHoverChanged(PartTreeItem groupHeader, bool hovered)
    signal groupPressChanged(bool pressed)

    signal cardPressed(LayoutPanelCard card)
    signal cardReleased()
    signal expandRequested(LayoutPanelCard card, bool expand)
    signal popupOpenedChanged(bool opened)
    signal navigationActivated(string name)
    signal dragMoved(int position)
    signal dragLeft()
    signal contextMenuRequested(LayoutPanelCard card, real x, real y)

    QtObject {
        id: prv

        readonly property int itemSpacing: 8

        // Pooled delegates are only skipped when drawing: they stay visible and keep hover and navigation
        property bool isPooled: false

        property PartTreeItem hoveredGroupHeader: null

        readonly property bool isDragged: Boolean(root.draggedItem) && root.item === root.draggedItem
        readonly property bool isGroupHeader: root.item?.type === LayoutPanelItemType.SHARED_PART
        readonly property bool isDraggedGroup: prv.isDragged && prv.isGroupHeader
        readonly property bool isDropTarget: Boolean(root.groupHeader) && root.groupHeader === root.treeModel.dropTarget

        //! NOTE A group header's rows are separate cards
        readonly property bool isCardBottom: root.cardDepth === 0 ? !root.expanded || prv.isGroupHeader : Boolean(root.item?.isLastChild)

        // Staves and "Add staff" rows are in their part's group
        readonly property PartTreeItem groupPart: (root.cardDepth > 0 ? root.item?.parentItem : root.item) as PartTreeItem

        readonly property bool isInGroup: Boolean(root.groupHeader)
        readonly property bool isInCombinedGroup: !prv.isGroupHeader
                                                  && Boolean((root.groupHeader as SharedPartTreeItem)?.isCombined)
        // A collapsed group ends at its header
        readonly property bool isGroupBottom: prv.isCardBottom
                                              && (prv.isGroupHeader ? !root.expanded : Boolean(prv.groupPart?.isLastChild))
    }

    implicitHeight: {
        let height = content.anchors.topMargin + root.cardHeight
        if (!prv.isCardBottom) {
            return height
        }

        if (!prv.isInGroup) {
            return height + prv.itemSpacing
        }

        return height + root.groupPadding + (prv.isGroupBottom ? prv.itemSpacing : 0)
    }

    // The gaps between cards; clicks on the cards are handled by the cards
    MouseArea {
        anchors.fill: parent
        onClicked: root.treeModel.clearSelection()
    }

    HoverHandler {
        id: groupHover

        // Not over the gap below the group
        readonly property bool isOverGroup: groupHover.hovered && groupHover.point.position.y < groupBackground.height

        enabled: prv.isInGroup

        // The row may show another group by the time hover ends
        onIsOverGroupChanged: {
            if (groupHover.isOverGroup) {
                prv.hoveredGroupHeader = root.groupHeader
                root.groupHoverChanged(prv.hoveredGroupHeader, true)
                return
            }

            root.groupHoverChanged(prv.hoveredGroupHeader, false)
            prv.hoveredGroupHeader = null
        }
    }

    // The group's background behind this row
    Rectangle {
        id: groupBackground

        readonly property bool isHovered: Boolean(root.groupHeader) && root.hoveredGroupHeader === root.groupHeader
        readonly property bool isPressed: Boolean(root.groupHeader) && root.pressedGroupHeader === root.groupHeader
        readonly property bool isSelected: Boolean(root.groupHeader?.isSelected)

        anchors.fill: parent
        anchors.leftMargin: root.sideMargin - root.groupPadding
        anchors.rightMargin: root.sideMargin - root.groupPadding
        anchors.bottomMargin: prv.isGroupBottom ? prv.itemSpacing : 0

        visible: prv.isInGroup && !prv.isDraggedGroup

        topLeftRadius: prv.isGroupHeader ? root.groupRadius : 0
        topRightRadius: prv.isGroupHeader ? root.groupRadius : 0
        bottomLeftRadius: prv.isGroupBottom ? root.groupRadius : 0
        bottomRightRadius: prv.isGroupBottom ? root.groupRadius : 0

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
        anchors.topMargin: prv.isGroupHeader ? root.groupPadding : 0
        anchors.leftMargin: root.sideMargin
        anchors.rightMargin: root.sideMargin

        height: root.cardHeight

        visible: !prv.isPooled

        // Where the dragged row will land; its slot follows the drag, as rows are moved live
        Rectangle {
            anchors.fill: parent

            visible: prv.isDragged && !prv.isDraggedGroup && !root.treeModel.dropTarget

            radius: root.cardRadius
            color: Qt.rgba(ui.theme.accentColor.r, ui.theme.accentColor.g, ui.theme.accentColor.b, 0.15)
            border.width: 1.5
            border.color: ui.theme.accentColor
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

            readonly property bool isGroupPressed: prv.isGroupHeader && card.mouseArea.pressed

            onIsGroupPressedChanged: {
                root.groupPressChanged(card.isGroupPressed)
            }

            treeView: root.treeView
            item: root.item
            row: root.row
            isExpanded: root.expanded
            isPooled: prv.isPooled
            depth: root.cardDepth
            isInCombinedGroup: prv.isInCombinedGroup
            isInGroup: prv.isInGroup && !prv.isGroupHeader

            cardRadius: root.cardRadius

            navigation.name: card.item?.title || "LayoutPanelCard"
            navigation.panel: root.navigationPanel
            navigation.row: root.row
            navigation.onActiveChanged: {
                if (card.navigation.active) {
                    root.navigationActivated(card.navigation.name)
                    root.treeView.positionViewAtRow(root.row, TableView.Contain)
                }
            }

            onClicked: function(mouse) {
                if (card.isSelectable) {
                    root.treeModel.selectRow(root.modelIndex(), Boolean(mouse) && mouse.modifiers === Qt.ShiftModifier)
                }
            }

            onDoubleClicked: {
                root.expandRequested(card, !card.isExpanded)
            }

            onExpandRequested: function(expand) {
                root.expandRequested(card, expand)
            }

            onRemoveSelectionRequested: {
                root.treeModel.removeSelectedRows()
            }

            onChangeVisibilityOfSelectedRowsRequested: function(visible) {
                root.treeModel.changeVisibilityOfSelectedRows(visible)
            }

            onChangeVisibilityRequested: function(modelIndex, visible) {
                root.treeModel.changeVisibility(modelIndex, visible)
            }

            onSelectedGroupsCombinedRequested: function(combined) {
                root.treeModel.setSelectedSharedGroupsCombined(combined)
            }

            onCombinedRequested: function(modelIndex, combined) {
                root.treeModel.setSharedGroupCombined(modelIndex, combined)
            }

            onUngroupRequested: {
                Qt.callLater(root.treeModel.ungroupSharedGroup, card.item.id)
            }

            onContextMenuRequested: function(x, y) {
                if (card.isSelectable && !card.item.isSelected) {
                    root.treeModel.selectRow(root.modelIndex())
                }

                root.contextMenuRequested(card, x, y)
            }

            onMousePressed: {
                root.cardPressed(card)
            }

            onMouseReleased: {
                root.cardReleased()
            }

            onIsPopupOpenedChanged: {
                root.popupOpenedChanged(card.isPopupOpened)
            }
        }
    }

    Component {
        id: addStaffButtonComponent

        LayoutPanelAddStaffButton {
            title: root.item?.title || ""
            isInCombinedGroup: prv.isInCombinedGroup
            isSelected: Boolean(root.item?.isSelected)

            navigation.panel: root.navigationPanel
            navigation.row: root.row

            cardRadius: root.cardRadius

            onClicked: {
                root.item.appendNewItem()
            }
        }
    }

    // Where the dragged group will land, the size of the collapsed group
    Component {
        id: draggedGroupOutlineComponent

        Rectangle {
            radius: root.groupRadius
            color: "transparent"
            border.width: 1.5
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

                readonly property real strokeWidth: prv.isDropTarget ? 1.5 : ui.theme.borderWidth
                readonly property real overflow: -(root.groupRadius + groupStrokeRect.strokeWidth)

                anchors.fill: groupStroke
                anchors.topMargin: prv.isGroupHeader ? 0 : groupStrokeRect.overflow
                anchors.bottomMargin: prv.isGroupBottom ? 0 : groupStrokeRect.overflow

                radius: root.groupRadius
                color: "transparent"
                border.width: groupStrokeRect.strokeWidth
                border.color: prv.isDropTarget ? ui.theme.accentColor : ui.theme.strokeColor
            }
        }
    }

    function modelIndex() {
        return root.treeView.index(root.row, root.column)
    }

    // The gap under the group
    function dropPosition(drag) {
        if (drag.y >= groupBackground.height) {
            return LayoutPanelItemType.BELOW_ITEM
        }

        return drag.y < groupBackground.height / 2 ? LayoutPanelItemType.ON_ITEM_TOP_HALF : LayoutPanelItemType.ON_ITEM_BOTTOM_HALF
    }

    TableView.onPooled: {
        prv.isPooled = true
    }

    TableView.onReused: {
        prv.isPooled = false
    }

    onEntered: function(drag) {
        root.dragMoved(root.dropPosition(drag))
    }

    onPositionChanged: function(drag) {
        root.dragMoved(root.dropPosition(drag))
    }

    onExited: {
        root.dragLeft()
    }
}
