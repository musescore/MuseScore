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
    required property int depth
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

    readonly property PartTreeItem groupHeader: prv.groupPart?.sharedGroupHeader ?? null
    readonly property bool isGroupCollapsed: Boolean(root.groupHeader) && !root.groupHeader.isExpanded

    signal groupHoverChanged(bool hovered)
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
        readonly property int systemMarkingsSpacing: 2 // attached to the item below
        readonly property int expandedPartSpacing: 1

        readonly property bool isDragged: Boolean(root.draggedItem) && root.item === root.draggedItem
        readonly property bool isGroupHeader: root.item?.type === LayoutPanelItemType.SHARED_PART
        readonly property bool isDraggedGroup: prv.isDragged && prv.isGroupHeader
        readonly property bool isDropTarget: Boolean(root.groupHeader) && root.groupHeader === root.treeModel.dropTarget

        readonly property bool isExpanded: Boolean(root.item?.isExpandable) && root.item.isExpanded
        //! NOTE A group header has no child rows: its instruments are separate cards
        readonly property bool isCardBottom: root.depth === 0 ? !prv.isExpanded || prv.isGroupHeader : Boolean(root.item?.isLastChild)

        // Staves and "Add staff" rows are in their part's group
        readonly property PartTreeItem groupPart: (root.depth > 0 ? root.item?.parentItem : root.item) as PartTreeItem

        readonly property int groupRole: prv.groupPart?.sharedGroupRole ?? LayoutPanelItemType.NOT_IN_GROUP

        readonly property bool isInGroup: prv.groupRole !== LayoutPanelItemType.NOT_IN_GROUP
        readonly property bool isInCombinedGroup: !prv.isGroupHeader
                                                  && Boolean((root.groupHeader as SharedPartTreeItem)?.isCombined)
        readonly property bool isGroupTop: root.depth === 0 && prv.groupRole === LayoutPanelItemType.GROUP_HEADER
        readonly property bool isCollapsedGroupHeader: prv.isGroupHeader && root.isGroupCollapsed
        readonly property bool isGroupBottom: {
            if (!prv.isCardBottom) {
                return false
            }

            // A collapsed group ends at its header
            return prv.groupRole === LayoutPanelItemType.GROUP_LAST_MEMBER || prv.isCollapsedGroupHeader
        }

        readonly property bool isSystemMarkingsAbove: root.item?.type === LayoutPanelItemType.SYSTEM_OBJECTS_LAYER
                                                      && !root.item.isLastChild
    }

    implicitHeight: {
        let height = content.anchors.topMargin + root.cardHeight
        if (!prv.isCardBottom) {
            return height + (root.depth === 0 ? prv.expandedPartSpacing : 0)
        }

        if (!prv.isInGroup) {
            return height + (prv.isSystemMarkingsAbove ? prv.systemMarkingsSpacing : prv.itemSpacing)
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

        onIsOverGroupChanged: {
            root.groupHoverChanged(groupHover.isOverGroup)
        }
    }

    // The group's background behind this row
    Rectangle {
        id: groupBackground

        readonly property bool isHovered: Boolean(root.groupHeader) && root.hoveredGroupHeader === root.groupHeader
        readonly property bool isPressed: Boolean(root.groupHeader) && root.pressedGroupHeader === root.groupHeader
        readonly property bool isSelected: Boolean(root.groupHeader?.isSelected)

        readonly property bool isAccent: groupBackground.isSelected || prv.isDropTarget

        anchors.fill: parent
        anchors.leftMargin: root.sideMargin - root.groupPadding
        anchors.rightMargin: root.sideMargin - root.groupPadding
        anchors.bottomMargin: prv.isGroupBottom ? prv.itemSpacing : 0

        visible: prv.isInGroup && !prv.isDraggedGroup

        topLeftRadius: prv.isGroupTop ? root.groupRadius : 0
        topRightRadius: prv.isGroupTop ? root.groupRadius : 0
        bottomLeftRadius: prv.isGroupBottom ? root.groupRadius : 0
        bottomRightRadius: prv.isGroupBottom ? root.groupRadius : 0

        color: {
            if (groupBackground.isAccent) {
                return ui.theme.accentColor
            }

            return groupBackground.isPressed || groupBackground.isHovered ? ui.theme.buttonColor : ui.theme.backgroundSecondaryColor
        }
        opacity: {
            if (groupBackground.isPressed) {
                return groupBackground.isAccent ? 0.7 : ui.theme.buttonOpacityHit
            }

            if (groupBackground.isHovered) {
                return groupBackground.isAccent ? 0.4 : ui.theme.buttonOpacityHover
            }

            return groupBackground.isAccent ? 0.5 : 1
        }
    }

    Loader {
        anchors.fill: groupBackground

        clip: true

        sourceComponent: {
            if (prv.isDraggedGroup) {
                return draggedGroupOutlineComponent
            }

            if (prv.isInGroup && ui.theme.borderWidth > 0) {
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
        anchors.topMargin: prv.isGroupTop ? root.groupPadding : 0
        anchors.leftMargin: root.sideMargin
        anchors.rightMargin: root.sideMargin

        height: root.cardHeight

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
            depth: root.depth
            isExpanded: prv.isExpanded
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

            onClicked: {
                if (card.isSelectable) {
                    root.treeModel.selectRow(root.modelIndex())
                }
            }

            onDoubleClicked: {
                if (card.isExpandable) {
                    root.expandRequested(card, !card.isExpanded)
                }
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

    // High contrast group stroke
    Component {
        id: groupStrokeComponent

        Item {
            id: groupStroke

            // Extends past inner row edges so the rows' strokes join up
            Rectangle {
                id: groupStrokeRect

                readonly property int overflow: -(root.groupRadius + ui.theme.borderWidth)

                anchors.fill: groupStroke
                anchors.topMargin: prv.isGroupTop ? 0 : groupStrokeRect.overflow
                anchors.bottomMargin: prv.isGroupBottom ? 0 : groupStrokeRect.overflow

                radius: root.groupRadius
                color: "transparent"
                border.width: ui.theme.borderWidth
                border.color: ui.theme.strokeColor
            }
        }
    }

    function modelIndex() {
        return root.treeView.index(root.row, root.column)
    }

    // The gap under the group
    function dropPosition(drag) {
        return drag.y >= groupBackground.height ? LayoutPanelItemType.BELOW_ITEM : LayoutPanelItemType.ON_ITEM
    }

    onEntered: function(drag) {
        root.dragMoved(root.dropPosition(drag))
    }

    onPositionChanged: function(drag) {
        if (prv.isGroupBottom) {
            root.dragMoved(root.dropPosition(drag))
        }
    }

    onExited: {
        root.dragLeft()
    }
}
