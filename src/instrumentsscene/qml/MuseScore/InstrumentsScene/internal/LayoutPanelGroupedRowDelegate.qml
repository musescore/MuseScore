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

// Row drawn as a slice of its shared group's box
LayoutPanelRowDelegate {
    id: root

    property bool isInCombinedGroup: Boolean((prv.groupHeader as SharedPartTreeItem)?.isCombined)

    function groupHeaderAt(position) {
        if (!prv.isInGroup) {
            return null
        }

        const insideX = position.x >= prv.groupBoxSideMargin && position.x <= root.width - prv.groupBoxSideMargin
        const insideY = position.y >= 0 && position.y <= root.height - prv.groupBoxBottomMargin
        return insideX && insideY ? prv.groupHeader : null
    }

    topRadius: prv.joinsAbove ? 0 : root.rowContext.contentRadius
    bottomRadius: prv.joinsBelow ? 0 : root.rowContext.contentRadius
    contentBackgroundColor: prv.joinsBelow ? ui.theme.textFieldColor : ui.theme.backgroundPrimaryColor

    bottomInset: prv.isCardBottom ? prv.groupBottomInset : 0
    dropTargetHeight: root.height - prv.groupBoxBottomMargin

    QtObject {
        id: prv

        // Part rows are their own part, the rows below them are its children
        readonly property PartTreeItem part: (root.item as PartTreeItem) ?? (root.item?.parentItem as PartTreeItem)

        // Square corners where the part meets its staves
        readonly property bool joinsAbove: root.item !== prv.part
        readonly property bool joinsBelow: prv.joinsAbove || root.expanded
        readonly property bool isCardBottom: !root.expanded && (root.item === prv.part || Boolean(root.item?.isLastChild))

        // A dragged header leaves its group, a dragged part keeps it
        readonly property AbstractLayoutPanelTreeItem groupHeader: {
            const header = prv.part?.sharedGroupHeader ?? null
            return root.isDragged && header === root.item ? null : header
        }

        readonly property bool isInGroup: Boolean(prv.groupHeader)
        readonly property bool isGroupTop: prv.isInGroup && root.item === prv.groupHeader
        readonly property bool isGroupBottom: prv.isCardBottom && (prv.isGroupTop || Boolean(prv.part?.isLastChild))

        readonly property real groupBottomInset: prv.isInGroup ? root.rowContext.groupPadding + prv.groupBoxBottomMargin : root.rowContext.itemSpacing
        readonly property real groupBoxSideMargin: root.rowContext.sideMargin - root.rowContext.groupPadding
        readonly property real groupBoxBottomMargin: prv.isGroupBottom ? root.rowContext.itemSpacing : 0

        readonly property bool isHovered: prv.isInGroup && root.rowContext.hoveredGroupHeader === prv.groupHeader
        readonly property bool isPressed: prv.isInGroup && root.rowContext.pressedItem === prv.groupHeader
        readonly property bool isSelected: Boolean(prv.groupHeader?.isSelected)
        readonly property bool isDropTarget: prv.isInGroup && root.rowContext.dropTarget === prv.groupHeader
    }

    background: prv.isInGroup ? groupBoxComp : null

    Component {
        id: groupBoxComp

        Rectangle {
            id: groupBox

            anchors.fill: parent
            anchors.leftMargin: prv.groupBoxSideMargin
            anchors.rightMargin: prv.groupBoxSideMargin
            anchors.bottomMargin: prv.groupBoxBottomMargin

            topLeftRadius: prv.isGroupTop ? root.rowContext.groupRadius : 0
            topRightRadius: prv.isGroupTop ? root.rowContext.groupRadius : 0
            bottomLeftRadius: prv.isGroupBottom ? root.rowContext.groupRadius : 0
            bottomRightRadius: prv.isGroupBottom ? root.rowContext.groupRadius : 0

            // Alpha, not opacity, so the stroke stays opaque
            color: Utils.colorWithAlpha(ui.theme.buttonColor, 0.5)

            states: [
                State {
                    name: "HOVERED"
                    when: prv.isHovered && !prv.isPressed && !prv.isSelected

                    PropertyChanges {
                        target: groupBox
                        color: Utils.colorWithAlpha(ui.theme.buttonColor, 0.3)
                    }
                },

                State {
                    name: "PRESSED"
                    when: prv.isPressed && !prv.isSelected

                    PropertyChanges {
                        target: groupBox
                        color: Utils.colorWithAlpha(ui.theme.buttonColor, 0.7)
                    }
                },

                State {
                    name: "SELECTED"
                    when: prv.isSelected && !prv.isHovered && !prv.isPressed

                    PropertyChanges {
                        target: groupBox
                        color: Utils.colorWithAlpha(ui.theme.accentColor, 0.5)
                    }
                },

                State {
                    name: "SELECTED_HOVERED"
                    when: prv.isSelected && prv.isHovered && !prv.isPressed

                    PropertyChanges {
                        target: groupBox
                        color: Utils.colorWithAlpha(ui.theme.accentColor, 0.4)
                    }
                },

                State {
                    name: "SELECTED_PRESSED"
                    when: prv.isSelected && prv.isPressed

                    PropertyChanges {
                        target: groupBox
                        color: Utils.colorWithAlpha(ui.theme.accentColor, 0.7)
                    }
                }
            ]

            // High contrast group stroke, or the drop target outline
            Loader {
                anchors.fill: parent

                clip: true

                active: prv.isDropTarget || ui.theme.borderWidth > 0

                sourceComponent: Item {
                    id: groupStroke

                    // Extends past inner row edges so the rows' strokes join up
                    Rectangle {
                        id: groupStrokeRect

                        readonly property real strokeWidth: prv.isDropTarget ? root.rowContext.dropOutlineWidth : ui.theme.borderWidth
                        readonly property real overflow: -(root.rowContext.groupRadius + groupStrokeRect.strokeWidth)

                        anchors.fill: groupStroke
                        anchors.topMargin: prv.isGroupTop ? 0 : groupStrokeRect.overflow
                        anchors.bottomMargin: prv.isGroupBottom ? 0 : groupStrokeRect.overflow

                        radius: root.rowContext.groupRadius
                        color: "transparent"
                        border.width: groupStrokeRect.strokeWidth
                        border.color: prv.isDropTarget ? ui.theme.accentColor : ui.theme.strokeColor
                    }
                }
            }
        }
    }
}
