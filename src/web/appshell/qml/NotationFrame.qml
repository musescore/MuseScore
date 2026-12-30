/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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
import QtQuick.Controls
import QtQuick.Layouts

import Muse.Ui 1.0
import Muse.UiComponents

import MuseScore.AppShell 1.0
import MuseScore.NotationScene 1.0
import MuseScore.Palette 1.0
import MuseScore.InstrumentsScene 1.0
import MuseScore.Inspector

Item {

    Item {
        id: toolbars

        anchors.left: parent.left
        anchors.right: parent.right
        height: notToolBar.height

        NoteInputBar {
            id: notToolBar
        }
    }

    Item {
        id: leftPanel
        anchors.top: toolbars.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        // Local patch (web/android): scale the side panel frame with the UI font.
        width: Math.round(300 * ui.theme.uiScale)

        StyledTabBar {
            id: bar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: Math.round(16 * ui.theme.uiScale)

            StyledTabButton {
                text: qsTrc("appshell", "Palettes")
            }
            StyledTabButton {
                text: qsTrc("appshell", "Layout")
            }
            StyledTabButton {
                text:  qsTrc("appshell", "Properties")
            }
        }

        StackLayout {
            anchors.top: bar.bottom
            anchors.topMargin: Math.round(8 * ui.theme.uiScale)
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            currentIndex: bar.currentIndex

            PalettesPanel {

            }

            LayoutPanel {

            }

            InspectorForm {
                notationView: notationView.paintView
            }
        }
    }

    NotationView {
        id: notationView
        name: "MainNotationView"

        anchors.top: toolbars.bottom
        anchors.left: leftPanel.right
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        isNavigatorVisible: false
        isBraillePanelVisible: false
        isMainView: true
    }

    // Local patch (web/android): the desktop app puts the view-mode and zoom
    // controls in a status bar that the web shell does not have. Add a compact
    // floating strip with the same controls (MuseScore.NotationScene's
    // ViewModeControl plus zoom buttons, driven by the web appshell's
    // NotationStatusBarModel) in the bottom-right corner of the score area, so
    // zooming and switching page/continuous view work on a touch screen.
    Rectangle {
        id: statusStrip

        anchors.right: notationView.right
        anchors.bottom: notationView.bottom
        anchors.rightMargin: Math.round(12 * ui.theme.uiScale)
        anchors.bottomMargin: Math.round(12 * ui.theme.uiScale)

        width: statusRow.implicitWidth + Math.round(16 * ui.theme.uiScale)
        height: Math.round(34 * ui.theme.uiScale)
        radius: Math.round(6 * ui.theme.uiScale)
        color: ui.theme.backgroundPrimaryColor
        border.width: 1
        border.color: ui.theme.strokeColor
        opacity: 0.94
        z: 50

        NotationStatusBarModel {
            id: statusBarModel
        }

        Row {
            id: statusRow
            anchors.centerIn: parent
            spacing: Math.round(2 * ui.theme.uiScale)

            ViewModeControl {
                id: viewModeItem
                height: Math.round(28 * ui.theme.uiScale)
                currentViewMode: statusBarModel.currentViewMode
                // The wasm build is a development build, so devModeEnabled()
                // is true and the experimental "Floating" view mode would
                // otherwise be offered in the menu; hide it here.
                availableViewModeList: statusBarModel.availableViewModeList.filter(function(m) {
                    return m.id !== "view-mode-float"
                })
                onChangeCurrentViewModeRequested: function(newViewMode) {
                    statusBarModel.setCurrentViewMode(newViewMode)
                }
            }

            SeparatorLine {
                visible: viewModeItem.visible
            }

            // Zoom controls: - / current% (tap opens the preset menu, the same
            // list the desktop status bar offers) / +. Built from plain
            // buttons so the touch menu follows the same click-to-open path as
            // the view-mode button above.
            Row {
                id: zoomRow
                spacing: Math.round(2 * ui.theme.uiScale)
                enabled: statusBarModel.zoomEnabled

                FlatButton {
                    id: zoomOutButton
                    height: Math.round(28 * ui.theme.uiScale)
                    width: height
                    transparent: true
                    icon: IconCode.ZOOM_OUT
                    onClicked: statusBarModel.zoomOut()
                }

                FlatButton {
                    id: zoomPctButton
                    height: Math.round(28 * ui.theme.uiScale)
                    transparent: !zoomMenuLoader.isMenuOpened
                    accentButton: zoomMenuLoader.isMenuOpened
                    buttonType: FlatButton.Horizontal
                    isNarrow: true
                    margins: Math.round(6 * ui.theme.uiScale)
                    text: statusBarModel.currentZoomPercentage + "%"
                    icon: IconCode.SMALL_ARROW_DOWN
                    onClicked: zoomMenuLoader.toggleOpened(statusBarModel.availableZoomList)

                    StyledMenuLoader {
                        id: zoomMenuLoader
                        menuAnchorItem: ui.rootItem
                        onHandleMenuItem: function(itemId) {
                            Qt.callLater(statusBarModel.setCurrentZoom, itemId)
                        }
                    }
                }

                FlatButton {
                    id: zoomInButton
                    height: Math.round(28 * ui.theme.uiScale)
                    width: height
                    transparent: true
                    icon: IconCode.ZOOM_IN
                    onClicked: statusBarModel.zoomIn()
                }
            }
        }
    }

}
