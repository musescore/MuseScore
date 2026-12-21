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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

DropArea {
    id: root

    required property int row
    required property bool expanded
    required property bool hasChildren
    required property AbstractLayoutPanelTreeItem item
    required property LayoutPanelRowContext rowContext

    default property alias contentData: contentRow.data

    property real topRadius: root.rowContext.contentRadius
    property real bottomRadius: root.rowContext.contentRadius

    property real topInset: 0
    property real bottomInset: root.rowContext.itemSpacing
    property real sideInset: root.rowContext.sideMargin

    property real contentPadding: 0
    property alias contentSpacing: contentRow.spacing

    // Takes drops and navigation
    property bool isInteractive: true
    property bool isClickable: root.isSelectable

    property bool hasContentBackground: true
    property color contentBackgroundColor: ui.theme.backgroundPrimaryColor
    property alias background: backgroundLoader.sourceComponent

    // Rows can swap it for their own control
    property alias content: contentLoader.sourceComponent

    // Drops below it go below the item
    property real dropTargetHeight: root.height

    // Shown in the row's place while it is dragged
    property Component dragPlaceholder: Rectangle {
        radius: root.rowContext.contentRadius
        color: Utils.colorWithAlpha(ui.theme.accentColor, 0.15)
        border.width: root.rowContext.dropOutlineWidth
        border.color: ui.theme.accentColor
    }
    property real dragPlaceholderMargins: 0

    readonly property alias isPooled: prv.isPooled
    readonly property bool isSelectable: Boolean(root.item?.isSelectable)
    readonly property bool isSelected: Boolean(root.item?.isSelected)
    readonly property bool isDragged: root.isInteractive && Boolean(root.item) && root.item === root.rowContext.draggedItem
    readonly property bool isSettingsOpened: root.isInteractive && Boolean(root.item) && root.item === root.rowContext.settingsItem

    // Shows the row's settings button
    readonly property bool isActive: prv.isHovered || root.isSelected || prv.isPressed || Boolean(contentLoader.item?.navigation.highlight)

    readonly property NavigationPanel navigationPanel: root.isInteractive ? root.rowContext.navigationPanel : null

    signal clicked()

    function contentContains(position) {
        return contentRow.contains(contentRow.mapFromItem(root, position))
    }

    implicitHeight: root.topInset + root.rowContext.contentHeight + root.bottomInset

    // Not enabled: false, it would grey out the drag preview's controls
    keys: root.isInteractive ? [] : ["none"]

    Keys.onShortcutOverride: function(event) {
        switch (event.key) {
        case Qt.Key_Backspace:
        case Qt.Key_Delete:
            event.accepted = true
            root.rowContext.removeSelectedRowsRequested()
            break
        default:
            break
        }
    }

    QtObject {
        id: prv

        // Pooled delegates are only skipped when drawing: they stay visible and keep hover and navigation
        property bool isPooled: false

        readonly property bool isPressed: Boolean(contentLoader.item?.mouseArea.pressed)
        readonly property bool isHovered: root.isInteractive && Boolean(root.item) && root.item === root.rowContext.hoveredItem

        readonly property bool usesRowHighlight: root.hasContentBackground && root.isClickable

        function dropPosition(drag) {
            if (drag.y >= root.dropTargetHeight) {
                return LayoutPanelItemType.BELOW_ITEM
            }

            return drag.y < root.dropTargetHeight / 2 ? LayoutPanelItemType.ON_ITEM_TOP_HALF : LayoutPanelItemType.ON_ITEM_BOTTOM_HALF
        }
    }

    // The gaps around the content
    MouseArea {
        anchors.fill: parent
        onClicked: root.rowContext.clearSelectionRequested()
    }

    Loader {
        id: backgroundLoader

        anchors.fill: parent
    }

    // Rows are moved live, so the placeholder follows the drag
    Loader {
        anchors.fill: contentRow
        anchors.margins: root.dragPlaceholderMargins - root.contentPadding

        active: root.isDragged && !root.rowContext.dropTarget
        visible: !prv.isPooled

        sourceComponent: root.dragPlaceholder
    }

    Loader {
        id: contentLoader

        anchors.fill: contentRow
        anchors.margins: -root.contentPadding

        opacity: contentRow.opacity
        visible: contentRow.visible

        sourceComponent: FocusableControl {
            id: control

            navigation.name: root.item?.title || "LayoutPanelRow"
            navigation.panel: root.navigationPanel
            navigation.row: root.row
            navigation.column: 0
            navigation.enabled: control.enabled && control.visible && control.completed

            navigation.accessible.role: MUAccessible.ListItem
            navigation.accessible.name: root.item?.accessibleTitle ?? ""

            navigation.onActiveChanged: {
                if (control.navigation.active) {
                    root.rowContext.navigationActivated(root, control.navigation.name)
                }
            }

            onNavigationTriggered: {
                if (root.isSelectable) {
                    root.rowContext.selectRequested(root, false)
                }

                root.clicked()
            }

            mouseArea.propagateComposedEvents: true

            mouseArea.acceptedButtons: root.isSelectable ? Qt.LeftButton | Qt.RightButton
                                                         : root.isClickable ? Qt.LeftButton : Qt.NoButton
            mouseArea.onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton) {
                    const pos = control.mouseArea.mapToItem(root, mouse.x, mouse.y)
                    root.rowContext.contextMenuRequested(root, pos.x, pos.y)
                    return
                }

                if (root.isSelectable) {
                    root.rowContext.selectRequested(root, mouse.modifiers === Qt.ShiftModifier)
                }

                root.clicked()
            }
            mouseArea.onDoubleClicked: function(mouse) {
                if (mouse.button === Qt.LeftButton && root.hasChildren) {
                    root.rowContext.expandRequested(root, !root.expanded)
                }
            }
            mouseArea.onPressed: { root.rowContext.rowPressed(root) }
            mouseArea.onReleased: { root.rowContext.rowReleased() }
            mouseArea.onCanceled: { root.rowContext.rowReleased() }

            background.color: root.contentBackgroundColor
            background.topLeftRadius: root.topRadius
            background.topRightRadius: root.topRadius
            background.bottomLeftRadius: root.bottomRadius
            background.bottomRightRadius: root.bottomRadius

            focusBorder.drawOutsideParent: false

            background.states: [
                State {
                    name: "HOVERED"
                    when: prv.usesRowHighlight && prv.isHovered && !prv.isPressed && !root.isSelected

                    PropertyChanges {
                        target: control.background
                        color: ui.theme.buttonColor
                        opacity: ui.theme.buttonOpacityHover
                    }
                },

                State {
                    name: "PRESSED"
                    when: prv.usesRowHighlight && prv.isPressed && !root.isSelected

                    PropertyChanges {
                        target: control.background
                        color: ui.theme.buttonColor
                        opacity: ui.theme.buttonOpacityHit
                    }
                },

                State {
                    name: "SELECTED"
                    when: prv.usesRowHighlight && root.isSelected && !prv.isHovered && !prv.isPressed

                    PropertyChanges {
                        target: control.background
                        color: ui.theme.accentColor
                        opacity: ui.theme.accentOpacityNormal
                    }
                },

                State {
                    name: "SELECTED_HOVERED"
                    when: prv.usesRowHighlight && root.isSelected && prv.isHovered && !prv.isPressed

                    PropertyChanges {
                        target: control.background
                        color: ui.theme.accentColor
                        opacity: ui.theme.accentOpacityHover
                    }
                },

                State {
                    name: "SELECTED_PRESSED"
                    when: prv.usesRowHighlight && root.isSelected && prv.isPressed

                    PropertyChanges {
                        target: control.background
                        color: ui.theme.accentColor
                        opacity: ui.theme.accentOpacityHit
                    }
                },

                State {
                    name: "NO_BACKGROUND"
                    when: !root.hasContentBackground

                    PropertyChanges {
                        target: control.background
                        color: "transparent"
                    }
                }
            ]
        }
    }

    RowLayout {
        id: contentRow

        x: root.sideInset + root.contentPadding
        y: root.topInset + root.contentPadding
        width: root.width - 2 * (root.sideInset + root.contentPadding)
        height: root.height - root.topInset - root.bottomInset - 2 * root.contentPadding

        opacity: root.isDragged ? 0 : 1
        visible: !prv.isPooled

        spacing: 2
    }

    onEntered: function(drag) {
        root.rowContext.dragMoved(root, prv.dropPosition(drag))
    }

    onPositionChanged: function(drag) {
        root.rowContext.dragMoved(root, prv.dropPosition(drag))
    }

    onExited: {
        root.rowContext.dragLeft(root)
    }

    TableView.onPooled: {
        prv.isPooled = true
    }

    TableView.onReused: {
        prv.isPooled = false
    }
}
