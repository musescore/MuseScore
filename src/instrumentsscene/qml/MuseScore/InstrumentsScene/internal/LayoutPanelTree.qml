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

    Keys.onShortcutOverride: function(event) {
        switch (event.key) {
        case Qt.Key_Escape:
            event.accepted = root.model.cancelActiveDrag()
            break
        case Qt.Key_Backspace:
        case Qt.Key_Delete:
            event.accepted = true
            root.model.removeSelectedRows()
            break
        default:
            break
        }
    }

    QtObject {
        id: prv

        property string currentItemNavigationName: ""
        property bool isPopupOpened: false

        property LayoutPanelRowDelegate pressedDelegate: null
        property real dragStartY: 0

        function updateHoveredItem() {
            if (!treeHover.hovered) {
                prv.setHoveredItem(null)
                sharedRowCtx.hoveredGroupHeader = null
                return
            }

            const position = treeHover.point.position
            const cell = layoutPanelTreeView.cellAtPosition(position, true)
            const delegate = layoutPanelTreeView.itemAtCell(cell) as LayoutPanelRowDelegate
            const delegatePosition = delegate?.mapFromItem(layoutPanelTreeView.contentItem, position)
            prv.setHoveredItem(delegate?.contentContains(delegatePosition) ? delegate.item : null)

            const groupedDelegate = delegate as LayoutPanelGroupedRowDelegate
            sharedRowCtx.hoveredGroupHeader = groupedDelegate?.groupHeaderAt(delegatePosition) ?? null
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

        function updateDropTarget(position) {
            const cell = layoutPanelTreeView.cellAtPosition(position, true)
            const delegate = layoutPanelTreeView.itemAtCell(cell) as LayoutPanelRowDelegate
            const index = delegate ? prv.modelIndex(delegate.row) : layoutPanelTreeView.index(-1, 0)
            const y = delegate ? delegate.mapFromItem(layoutPanelTreeView.contentItem, position).y : 0
            root.model.dragMove(index, y, delegate?.dropTargetHeight ?? 0)
        }

        function startDrag() {
            // Esc must reach Keys.onShortcutOverride
            if (!root.activeFocus) {
                root.forceActiveFocus()
            }

            if (prv.pressedDelegate) {
                prv.dragStartY = prv.pressedDelegate.mapToItem(layoutPanelTreeView.contentItem, 0, prv.pressedDelegate.topInset).y
                root.model.startActiveDrag(prv.modelIndex(prv.pressedDelegate.row))
            }
        }

        function modelIndex(row) {
            return layoutPanelTreeView.index(row, 0)
        }

        function delegateFor(type) {
            switch (type) {
            case LayoutPanelItemType.SYSTEM_OBJECTS_LAYER: return systemObjectsDelegateComp
            case LayoutPanelItemType.SHARED_PART: return sharedGroupDelegateComp
            case LayoutPanelItemType.PART: return partDelegateComp
            case LayoutPanelItemType.STAFF: return staffDelegateComp
            case LayoutPanelItemType.CONTROL_ADD_STAFF: return addStaffDelegateComp
            }

            return null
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
        yAxis.enabled: Boolean(prv.pressedDelegate?.isSelectable)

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

        menuAnchorItem: root.Window.window?.contentItem ?? null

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

        // Taps not taken by a row: gaps and blank space
        TapHandler {
            onTapped: root.model.clearSelection()
        }

        DropArea {
            anchors.fill: parent

            onEntered: function(drag) { prv.updateDropTarget(Qt.point(drag.x, drag.y)) }
            onPositionChanged: function(drag) { prv.updateDropTarget(Qt.point(drag.x, drag.y)) }
            onExited: { root.model.dragLeave() }
        }

        columnWidthProvider: function(column) {
            return layoutPanelTreeView.width
        }

        LayoutPanelDragPreview {
            id: dragPreview

            readonly property int inset: root.sideMargin - dragPreview.padding

            rowContext: sharedRowCtx
            delegateFor: prv.delegateFor

            x: dragPreview.inset
            width: layoutPanelTreeView.width - 2 * dragPreview.inset
            height: sharedRowCtx.contentHeight + 2 * dragPreview.padding
            y: prv.dragStartY - dragPreview.padding + rowDragHandler.centroid.position.y - rowDragHandler.centroid.pressPosition.y
            z: 2 // above the rows

            // Not rowDragHandler.active: rows must exit after endActiveDrag()
            Drag.active: Boolean(sharedRowCtx.draggedItem)
            Drag.source: dragPreview
            Drag.hotSpot.x: dragPreview.width / 2
            Drag.hotSpot.y: dragPreview.height / 2
        }

        // A pool per type, so recycled rows keep their content
        delegate: DelegateChooser {
            role: "itemType"

            DelegateChoice {
                roleValue: LayoutPanelItemType.SYSTEM_OBJECTS_LAYER
                delegate: systemObjectsDelegateComp
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.SHARED_PART
                delegate: sharedGroupDelegateComp
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.PART
                delegate: partDelegateComp
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.STAFF
                delegate: staffDelegateComp
            }

            DelegateChoice {
                roleValue: LayoutPanelItemType.CONTROL_ADD_STAFF
                delegate: addStaffDelegateComp
            }
        }
    }

    Component {
        id: systemObjectsDelegateComp
        LayoutPanelSystemObjectsDelegate { rowContext: sharedRowCtx }
    }

    Component {
        id: sharedGroupDelegateComp

        LayoutPanelSharedGroupDelegate {
            id: sharedGroupDelegate

            rowContext: sharedRowCtx
            isStaveSharingEnabled: root.model.isStaveSharingEnabled

            onCombinedRequested: function(combined) {
                if (sharedGroupDelegate.isSelected) {
                    root.model.setSelectedSharedGroupsCombined(combined)
                    return
                }

                root.model.setSharedGroupCombined(prv.modelIndex(sharedGroupDelegate.row), combined)
            }

            onUngroupRequested: {
                Qt.callLater(root.model.ungroupSharedGroup, sharedGroupDelegate.item.id)
            }

            onMenuOpenedChanged: function(opened) {
                prv.isPopupOpened = opened
            }
        }
    }

    Component {
        id: partDelegateComp
        LayoutPanelPartDelegate { rowContext: sharedRowCtx }
    }

    Component {
        id: staffDelegateComp
        LayoutPanelStaffDelegate { rowContext: sharedRowCtx }
    }

    Component {
        id: addStaffDelegateComp
        LayoutPanelAddStaffDelegate { rowContext: sharedRowCtx }
    }

    LayoutPanelRowContext {
        id: sharedRowCtx

        navigationPanel: treeNavigationPanel
        sideMargin: root.sideMargin

        draggedItem: root.model.draggedItem
        dropTarget: root.model.dropTarget
        pressedItem: prv.pressedDelegate?.item ?? null
        settingsItem: settingsPopup.openedItem

        onRowPressed: function(delegate) {
            prv.pressedDelegate = delegate
        }

        // Also on drag start; the drag clears pressedDelegate itself
        onRowReleased: {
            Qt.callLater(function() {
                if (!rowDragHandler.active) {
                    prv.pressedDelegate = null
                }
            })
        }

        onSelectRequested: function(delegate, extend) {
            root.model.selectRow(prv.modelIndex(delegate.row), extend)
        }

        onVisibilityRequested: function(delegate, visible) {
            if (delegate.isSelected) {
                root.model.changeVisibilityOfSelectedRows(visible)
                return
            }

            root.model.changeVisibility(prv.modelIndex(delegate.row), visible)
        }

        onExpandRequested: function(delegate, expand) {
            root.model.setExpanded(prv.modelIndex(delegate.row), expand)
        }

        onSettingsRequested: function(delegate, button) {
            settingsPopup.toggle(delegate.item, button)
        }

        onNavigationActivated: function(delegate, name) {
            prv.currentItemNavigationName = name
            layoutPanelTreeView.positionViewAtRow(delegate.row, TableView.Contain)
        }

        onContextMenuRequested: function(delegate, x, y) {
            if (delegate.isSelectable && !delegate.isSelected) {
                root.model.selectRow(prv.modelIndex(delegate.row))
            }

            const pos = delegate.mapToItem(root, x, y)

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
