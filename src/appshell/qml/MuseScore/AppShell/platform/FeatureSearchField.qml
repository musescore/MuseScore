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

// Search field that finds features (menu actions) by name and runs the chosen one.
Item {
    id: root

    // Model providing searchItems(text, maxCount) and handleMenuItem(itemId)
    property var menuModel: null

    // Item in which the result list is shown as an overlay
    property Item overlayParent: ui.rootItem

    readonly property bool resultsVisible: resultsOverlay.visible

    implicitWidth: searchField.width
    implicitHeight: searchField.height

    function clearSearch() {
        searchField.clear()
        prv.opened = false
        prv.results = []
        prv.currentIndex = -1
    }

    function activate(index) {
        if (index < 0 || index >= prv.results.length) {
            return
        }

        var result = prv.results[index]
        if (!result.enabled || !root.menuModel) {
            return
        }

        var itemId = result.id
        root.clearSearch()
        searchField.focus = false

        Qt.callLater(root.menuModel.handleMenuItem, itemId)
    }

    QtObject {
        id: prv

        property var results: []
        property int currentIndex: -1
        property bool opened: false

        function updateResults(text) {
            if (!root.menuModel || text.length === 0) {
                results = []
                currentIndex = -1
                return
            }

            opened = true
            results = root.menuModel.searchItems(text, 50)
            currentIndex = firstEnabledIndex(0, 1)
        }

        function firstEnabledIndex(from, step) {
            for (var i = from; i >= 0 && i < results.length; i += step) {
                if (results[i].enabled) {
                    return i
                }
            }
            return -1
        }

        function moveCurrent(step) {
            if (results.length === 0) {
                return
            }

            var next = firstEnabledIndex(currentIndex + step, step)
            if (next !== -1) {
                currentIndex = next
                resultsView.positionViewAtIndex(next, ListView.Contain)
            }
        }
    }

    SearchField {
        id: searchField

        width: 220
        height: 26

        hint: qsTrc("appshell", "Search features")

        onSearchTextChanged: {
            prv.updateResults(searchText)
        }

        onAccepted: {
            root.activate(prv.currentIndex)
        }

        onEscaped: {
            root.clearSearch()
            searchField.focus = false
        }

        onActiveFocusChanged: {
            if (activeFocus && searchText.length > 0) {
                prv.updateResults(searchText)
            }
        }

        // Keep Up/Down for result navigation instead of triggering app shortcuts
        Keys.onShortcutOverride: function(event) {
            if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                event.accepted = true
            }
        }

        Keys.onDownPressed: function(event) {
            prv.moveCurrent(1)
            event.accepted = true
        }

        Keys.onUpPressed: function(event) {
            prv.moveCurrent(-1)
            event.accepted = true
        }
    }

    // Closes the result list when clicking anywhere outside of it
    MouseArea {
        id: outsideClickCatcher

        parent: root.overlayParent
        anchors.fill: parent ?? undefined
        z: 9998

        visible: resultsOverlay.visible
        enabled: visible

        onPressed: function(mouse) {
            root.clearSearch()
            searchField.focus = false
            mouse.accepted = false
        }
    }

    Rectangle {
        id: resultsOverlay

        parent: root.overlayParent
        z: 9999

        readonly property point fieldPos: {
            // Re-evaluate when the layout changes
            prv.results; root.x; root.y; root.width; root.height; root.overlayParent.width
            return root.mapToItem(root.overlayParent, 0, root.height)
        }

        visible: prv.opened && searchField.searchText.length > 0

        width: Math.min(460, root.overlayParent.width - 16)
        height: Math.min(resultsView.contentHeight, 400) + 2 * border.width + (prv.results.length === 0 ? noResultsLabel.implicitHeight + 16 : 0)

        x: Math.max(8, Math.min(fieldPos.x, root.overlayParent.width - width - 8))
        y: fieldPos.y + 4

        color: ui.theme.popupBackgroundColor
        border.color: ui.theme.strokeColor
        border.width: 1
        radius: 4

        StyledTextLabel {
            id: noResultsLabel

            anchors.centerIn: parent
            visible: prv.results.length === 0

            text: qsTrc("appshell", "No features found")
        }

        StyledListView {
            id: resultsView

            anchors.fill: parent
            anchors.margins: parent.border.width

            clip: true
            model: prv.results
            currentIndex: prv.currentIndex

            delegate: ListItemBlank {
                id: resultDelegate

                required property var modelData
                required property int index

                width: ListView.view.width
                height: 40

                enabled: modelData.enabled
                isSelected: index === prv.currentIndex

                navigation.accessible.name: modelData.title

                onClicked: {
                    root.activate(index)
                }

                onHovered: function(isHovered, mouseX, mouseY) {
                    if (isHovered && modelData.enabled) {
                        prv.currentIndex = index
                    }
                }

                Column {
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.right: shortcutLabel.left
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter

                    StyledTextLabel {
                        width: parent.width
                        horizontalAlignment: Text.AlignLeft
                        text: resultDelegate.modelData.checkable && resultDelegate.modelData.checked
                              ? "✓ " + resultDelegate.modelData.title
                              : resultDelegate.modelData.title
                    }

                    StyledTextLabel {
                        width: parent.width
                        horizontalAlignment: Text.AlignLeft
                        visible: text.length > 0
                        opacity: 0.7
                        font: ui.theme.tabFont
                        text: resultDelegate.modelData.path
                    }
                }

                StyledTextLabel {
                    id: shortcutLabel

                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter

                    opacity: 0.7
                    text: resultDelegate.modelData.shortcuts
                }
            }
        }
    }
}
