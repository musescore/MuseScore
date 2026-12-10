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

Item {
    id: root

    required property LayoutPanelTreeModel model

    property NavigationSection navigationSection: null
    property int navigationOrder: 0

    property int sideMargin: 0

    readonly property alias contentHeight: layoutPanelTreeView.contentHeight

    QtObject {
        id: prv

        property string currentItemNavigationName: ""
        property bool isPopupOpened: false

        readonly property int cardRadius: 3
        readonly property int rowContentHeight: 30
        readonly property int groupPadding: 4
        readonly property int groupRadius: 6

        property LayoutPanelCard pressedDelegate: null
        property real dragStartY: 0
        property int draggedDepth: 0

        property PartTreeItem pressedGroupHeader: null

        // Not the rows' own hover: recycled rows only update it when the mouse moves
        property AbstractLayoutPanelTreeItem hoveredItem: null
        property PartTreeItem hoveredGroupHeader: null

        function updateHoveredItem() {
            if (!treeHover.hovered) {
                prv.setHoveredItem(null)
                prv.hoveredGroupHeader = null
                return
            }

            const position = treeHover.point.position
            const cell = layoutPanelTreeView.cellAtPosition(layoutPanelTreeView.contentItem.mapFromItem(layoutPanelTreeView, position), true)
            const delegate = layoutPanelTreeView.itemAtCell(cell) as LayoutPanelTreeDelegate
            const delegatePosition = delegate?.mapFromItem(layoutPanelTreeView, position)
            prv.setHoveredItem(delegate?.containsCard(delegatePosition) ? delegate.item : null)
            prv.hoveredGroupHeader = delegate?.containsGroup(delegatePosition) ? delegate.groupHeader : null
        }

        function setHoveredItem(item) {
            if (prv.hoveredItem === item) {
                return
            }

            const oldStaff = prv.hoveredItem as StaffTreeItem
            const oldPart = oldStaff?.parentItem as PartTreeItem
            if (oldPart && oldPart.hoveredStaffId === oldStaff.id) {
                oldPart.hoveredStaffId = ""
            }

            prv.hoveredItem = item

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
            prv.dragStartY = delegate.mapToItem(layoutPanelTreeView.contentItem, 0, 0).y - (isGroupHeader ? prv.groupPadding : 0)
            prv.draggedDepth = delegate.depth

            root.model.startActiveDrag(prv.modelIndex(delegate.row))
        }

        function modelIndex(row) {
            return layoutPanelTreeView.index(row, 0)
        }
    }

    NavigationPanel {
        id: treeNavigationPanel

        name: "LayoutPanelTree"
        section: root.navigationSection
        direction: NavigationPanel.Both
        enabled: root.enabled && root.visible
        order: root.navigationOrder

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

            Qt.callLater(layoutPanelTreeView.forceLayout)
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

            active: Boolean(root.model.draggedItem)

            readonly property bool isGroup: root.model.draggedItem?.type === LayoutPanelItemType.SHARED_PART
            readonly property int inset: root.sideMargin - (draggedItemLoader.isGroup ? prv.groupPadding : 0)

            x: draggedItemLoader.inset
            width: layoutPanelTreeView.width - 2 * draggedItemLoader.inset
            height: prv.rowContentHeight + (draggedItemLoader.isGroup ? 2 * prv.groupPadding : 0)
            y: prv.dragStartY + rowDragHandler.centroid.position.y - rowDragHandler.centroid.pressPosition.y
            z: 2 // above the rows

            // Not rowDragHandler.active: rows must exit after endActiveDrag()
            Drag.active: Boolean(root.model.draggedItem)
            Drag.source: draggedItemLoader
            Drag.hotSpot.x: draggedItemLoader.width / 2
            Drag.hotSpot.y: draggedItemLoader.height / 2

            sourceComponent: LayoutPanelDraggedCard {
                item: root.model.draggedItem
                depth: prv.draggedDepth
                isStaveSharingEnabled: root.model.isStaveSharingEnabled

                contentPadding: draggedItemLoader.isGroup ? prv.groupPadding : 0
                cardRadius: draggedItemLoader.isGroup ? prv.groupRadius : prv.cardRadius
            }
        }

        delegate: LayoutPanelTreeDelegate {
            id: treeDelegate

            treeModel: root.model
            navigationPanel: treeNavigationPanel

            draggedItem: root.model.draggedItem
            hoveredItem: prv.hoveredItem
            hoveredGroupHeader: prv.hoveredGroupHeader
            pressedGroupHeader: prv.pressedGroupHeader
            settingsItem: settingsPopup.openedItem

            sideMargin: root.sideMargin
            cardRadius: prv.cardRadius
            cardHeight: prv.rowContentHeight
            groupPadding: prv.groupPadding
            groupRadius: prv.groupRadius

            onGroupPressChanged: function(pressed) {
                prv.pressedGroupHeader = pressed ? treeDelegate.groupHeader : null
            }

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

            onSelectRequested: function(extend) {
                root.model.selectRow(prv.modelIndex(treeDelegate.row), extend)
            }

            onChangeVisibilityRequested: function(visible) {
                root.model.changeVisibility(prv.modelIndex(treeDelegate.row), visible)
            }

            onCombinedRequested: function(combined) {
                root.model.setSharedGroupCombined(prv.modelIndex(treeDelegate.row), combined)
            }

            onExpandRequested: function(expand) {
                root.model.setExpanded(prv.modelIndex(treeDelegate.row), expand)
            }

            onPopupOpenedChanged: function(opened) {
                prv.isPopupOpened = opened
            }

            onSettingsRequested: function(button) {
                settingsPopup.toggle(treeDelegate.item, button)
            }

            onNavigationActivated: function(name) {
                prv.currentItemNavigationName = name
                layoutPanelTreeView.positionViewAtRow(treeDelegate.row, TableView.Contain)
            }

            onDragMoved: function(position) {
                root.model.dragEnter(prv.modelIndex(treeDelegate.row), position)
            }

            onDragLeft: {
                root.model.dragLeave(prv.modelIndex(treeDelegate.row))
            }

            onContextMenuRequested: function(card, x, y) {
                if (card.isSelectable && !card.item.isSelected) {
                    root.model.selectRow(prv.modelIndex(treeDelegate.row))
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
}
