/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
import QtQuick.Controls as Controls

import Muse.Ui
import Muse.UiComponents
import MuseScore.Playback

import "internal"

Item {
    id: root

    property alias floating: thePlaybackModel.isToolbarFloating
    property bool isCompactMode: false
    property var practiceModel: null
    readonly property int compactWidth: 260

    property NavigationPanel navigationPanel: NavigationPanel {
        id: navPanel
        name: "PlaybackToolBar"
        enabled: root.enabled && root.visible
        accessible.name: qsTrc("playback", "Playback toolbar")
    }

    property alias navigationPanelSection: navPanel.section
    property alias navigationPanelOrder: navPanel.order

    PlaybackToolBarModel {
        id: thePlaybackModel
    }

    implicitWidth: (root.isCompactMode ? Math.min(root.compactWidth, playbackActions.width) : playbackActions.width)
                   + (root.floating ? 12 : 0)
    width: implicitWidth
    height: content.height
    clip: true

    Component.onCompleted: {
        thePlaybackModel.load()
    }

    Column {
        id: content

        spacing: 8
        width: root.width

        enabled: thePlaybackModel.isPlayAllowed

        StyledFlickable {
            width: root.width
            height: playbackActions.height
            contentWidth: playbackActions.width
            contentHeight: height
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            interactive: root.isCompactMode && contentWidth > width

            Controls.ScrollBar.horizontal: StyledScrollBar {
                policy: Controls.ScrollBar.AsNeeded
            }

            PlaybackToolBarActions {
                id: playbackActions

                playbackModel: thePlaybackModel
                practiceModel: root.practiceModel
                floating: root.floating

                navPanel: root.navigationPanel
            }
        }

        Loader {
            active: root.floating

            width: childrenRect.width

            sourceComponent: Column {
                spacing: 8

                width: childrenRect.width

                StyledSlider {
                    id: playPositionSlider

                    width: playbackActions.width

                    value: thePlaybackModel.playPosition
                    stepSize: 0.05

                    navigation.panel: navPanel
                    navigation.order: playbackActions.navigationOrderEnd + 1

                    onMoved: {
                        thePlaybackModel.playPosition = value
                    }
                }

                PlaybackSpeedSlider {
                    width: playbackActions.width

                    playbackModel: thePlaybackModel

                    navigationPanel: navPanel
                    navigationOrderStart: playPositionSlider.navigation.order + 1
                }
            }
        }
    }
}
