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
import QtQml.Models

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

Item {
    id: root

    required property LayoutPanelTreeModel model

    property alias navigationSection: treeNavigationPanel.section
    property alias navigationOrder: treeNavigationPanel.order

    property int sideMargin: 0

    readonly property alias contentHeight: layoutPanelTreeView.contentHeight

    QtObject {
        id: prv

        property string currentItemNavigationName: ""
        property bool isPopupOpened: false

        property LayoutPanelCard pressedDelegate: null
        property real dragStartY: 0

        function updateHoveredItem() {
            if (!treeHover.hovered) {
                prv.setHoveredItem(null)
                sharedRowCtx.hoveredGroupHeader = null
                return
            }

            const position = treeHover.point.position
            const cell = layoutPanelTreeView.cellAtPosition(layoutPanelTreeView.contentItem.mapFromItem(layoutPanelTreeView, position), true)
            const delegate = layoutPanelTreeView.itemAtCell(cell) as LayoutPanelTreeDelegate
            const delegatePosition = delegate?.mapFromItem(layoutPanelTreeView, position)
            prv.setHoveredItem(delegate?.containsCard(delegatePosition) ? delegate.item : null)
            sharedRowCtx.hoveredGroupHeader = delegate?.containsGroup(delegatePosition) ? delegate.groupHeader : null
        }

        function setHoveredItem(item) {
            if (sharedRowCtx.hoveredItem === item) {
                return
            }

            const oldStaff = sharedRowCtx.hoveredItem as StaffTreeItem
            const oldPart = oldStaff?.parentItem as PartTreeItem
            if (oldPart && oldPart.hoveredStaffId === oldStaff.id) {
                oldPart.hoveredStaffId = ""
            }

            sharedRowCtx.hoveredItem = item

            const staff = item as StaffTreeItem
            const part = staff?.parentItem as PartTreeItem
            if (part) {
                part.hoveredStaffId = staff.id
            }
        }

        function startDrag() {
            const delegate = prv.pressedDelegate
            if (!delegate) {
                return
            }

            const isGroupHeader = delegate.type === LayoutPanelItemType.SHARED_PART
            prv.dragStartY = delegate.mapToItem(layoutPanelTreeView.contentItem, 0, 0).y - (isGroupHeader ? sharedRowCtx.groupPadding : 0)

            root.model.startActiveDrag(prv.modelIndex(delegate.navigation.row))
        }

        function modelIndex(row) {
            return layoutPanelTreeView.index(row, 0)
        }
    }

    NavigationPanel {
        id: treeNavigationPanel

        name: "LayoutPanelTree"
        direction: NavigationPanel.Both
        enabled: root.enabled && root.visible

        onNavigationEvent: function(event) {
            if (event.type === NavigationEvent.AboutActive) {
                event.setData("controlName", prv.currentItemNavigationName)
            }
        }
    }

    //! NOTE Outside the rows, so the drag survives row rebuilds
    DragHandler {
        id: rowDragHandler

        target: null
        xAxis.enabled: false
        yAxis.enabled: Boolean(prv.pressedDelegate)

        onActiveChanged: {
            if (rowDragHandler.active) {
                prv.startDrag()
            } else {
                prv.pressedDelegate = null
                root.model.endActiveDrag()
            }
        }
    }

    StyledMenuLoader {
        id: rowContextMenu

        menuAnchorItem: root.Window.window ? root.Window.window.contentItem : null

        onHandleMenuItem: function(itemId) {
            root.model.handleRowContextMenuItem(itemId)
        }
    }

    // Shared by all rows; moves onto the clicked cog
    LayoutPanelItemSettingsPopup {
        id: settingsPopup
    }

    Connections {
        target: root.model

        function onExpandedChanged(index, expanded) {
            const row = layoutPanelTreeView.rowAtIndex(index)
            if (expanded) {
                layoutPanelTreeView.expand(row)
            } else {
                layoutPanelTreeView.collapse(row)
            }
        }
    }

    StyledTreeView {
        id: layoutPanelTreeView

        anchors.fill: parent

        interactive: !prv.pressedDelegate && !rowDragHandler.active && !prv.isPopupOpened && !settingsPopup.isOpened

        model: root.model

        onLayoutChanged: {
            root.model.restoreNavigation()
            prv.updateHoveredItem()
        }

        HoverHandler {
            id: treeHover

            onPointChanged: prv.updateHoveredItem()
            onHoveredChanged: prv.updateHoveredItem()
        }

        columnWidthProvider: function(column) {
            return layoutPanelTreeView.width
        }

        // Blank space below the last row; sits behind the rows
        MouseArea {
            parent: layoutPanelTreeView
            anchors.fill: parent
            z: -0.5

            onClicked: root.model.clearSelection()
        }

        Loader {
            id: draggedItemLoader

            active: Boolean(sharedRowCtx.draggedItem)

            readonly property bool isGroup: sharedRowCtx.draggedItem?.type === LayoutPanelItemType.SHARED_PART
            readonly property int inset: root.sideMargin - (draggedItemLoader.isGroup ? sharedRowCtx.groupPadding : 0)

            x: draggedItemLoader.inset
            width: layoutPanelTreeView.width - 2 * draggedItemLoader.inset
            height: sharedRowCtx.cardHeight + (draggedItemLoader.isGroup ? 2 * sharedRowCtx.groupPadding : 0)
            y: prv.dragStartY + rowDragHandler.centroid.position.y - rowDragHandler.centroid.pressPosition.y
            z: 2 // above the rows

            // Not rowDragHandler.active: rows must exit after endActiveDrag()
            Drag.active: Boolean(sharedRowCtx.draggedItem)
            Drag.source: draggedItemLoader
            Drag.hotSpot.x: draggedItemLoader.width / 2
            Drag.hotSpot.y: draggedItemLoader.height / 2

            sourceComponent: LayoutPanelDraggedCard {
                item: sharedRowCtx.draggedItem
                depth: sharedRowCtx.cardDepth(sharedRowCtx.draggedItem)
                isStaveSharingEnabled: sharedRowCtx.isStaveSharingEnabled

                contentPadding: draggedItemLoader.isGroup ? sharedRowCtx.groupPadding : 0
                cardRadius: draggedItemLoader.isGroup ? sharedRowCtx.groupRadius : sharedRowCtx.cardRadius
            }
        }

        // A pool per type, so recycled rows keep their content
        delegate: DelegateChooser {
            role: "itemType"

            DelegateChoice {
                roleValue: LayoutPanelItemType.SHARED_PART
                LayoutPanelTreeDelegate { rowContext: sharedRowCtx }
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.PART
                LayoutPanelTreeDelegate { rowContext: sharedRowCtx }
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.STAFF
                LayoutPanelTreeDelegate { rowContext: sharedRowCtx }
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.SYSTEM_OBJECTS_LAYER
                LayoutPanelTreeDelegate { rowContext: sharedRowCtx }
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.CONTROL_ADD_STAFF
                LayoutPanelTreeDelegate { rowContext: sharedRowCtx }
            }
        }
    }

    LayoutPanelRowContext {
        id: sharedRowCtx

        navigationPanel: treeNavigationPanel

        draggedItem: root.model.draggedItem
        dropTarget: root.model.dropTarget
        pressedItem: prv.pressedDelegate?.item ?? null
        settingsItem: settingsPopup.openedItem
        isStaveSharingEnabled: root.model.isStaveSharingEnabled

        sideMargin: root.sideMargin

        onCardPressed: function(card) {
            prv.pressedDelegate = card
        }

        // Also on drag start; the drag clears pressedDelegate itself
        onCardReleased: {
            Qt.callLater(function() {
                if (!rowDragHandler.active) {
                    prv.pressedDelegate = null
                }
            })
        }

        onSelectRequested: function(row, extend) {
            root.model.selectRow(prv.modelIndex(row), extend)
        }

        onClearSelectionRequested: {
            root.model.clearSelection()
        }

        onRemoveSelectedRowsRequested: {
            root.model.removeSelectedRows()
        }

        onChangeVisibilityRequested: function(row, visible) {
            root.model.changeVisibility(prv.modelIndex(row), visible)
        }

        onSelectedRowsVisibilityRequested: function(visible) {
            root.model.changeVisibilityOfSelectedRows(visible)
        }

        onCombinedRequested: function(row, combined) {
            root.model.setSharedGroupCombined(prv.modelIndex(row), combined)
        }

        onSelectedGroupsCombinedRequested: function(combined) {
            root.model.setSelectedSharedGroupsCombined(combined)
        }

        onUngroupRequested: function(groupId) {
            Qt.callLater(root.model.ungroupSharedGroup, groupId)
        }

        onExpandRequested: function(row, expand) {
            root.model.setExpanded(prv.modelIndex(row), expand)
        }

        onPopupOpenedChanged: function(opened) {
            prv.isPopupOpened = opened
        }

        onSettingsRequested: function(item, button) {
            settingsPopup.toggle(item, button)
        }

        onNavigationActivated: function(row, name) {
            prv.currentItemNavigationName = name
            layoutPanelTreeView.positionViewAtRow(row, TableView.Contain)
        }

        onDragMoved: function(row, position) {
            root.model.dragEnter(prv.modelIndex(row), position)
        }

        onDragLeft: function(row) {
            root.model.dragLeave(prv.modelIndex(row))
        }

        onContextMenuRequested: function(row, card, x, y) {
            if (card.isSelectable && !card.item.isSelected) {
                root.model.selectRow(prv.modelIndex(row))
            }

            const pos = card.mapToItem(root, x, y)

            // Once the click is handled
            Qt.callLater(function() {
                const items = root.model.rowContextMenuItems()
                if (items.length > 0) {
                    rowContextMenu.open(items, pos.x, pos.y)
                }
            })
        }
    }
}
