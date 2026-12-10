/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

pragma ComponentBehavior: Bound

import QtQuick

import Muse.Ui
import Muse.UiComponents
import Muse.Dock
import MuseScore.AppShell

import MuseScore.NotationScene
import MuseScore.Playback

DockPage {
    id: root

    objectName: "Practice"
    uri: "musescore://practice"

    required property NavigationSection topToolbarKeyNavSec
    property bool isCurrentPage: false

    property NavigationSection practiceToolBarKeyNavSec: NavigationSection {
        name: "PracticeToolBarSection"
        order: 2
    }

    property NavigationSection keynavBottomPanelSec: NavigationSection {
        name: "PracticeBottomPanel"
        enabled: root.visible
        order: 7
    }

    property NotationPageModel pageModel: NotationPageModel {}
    property PracticePanelModel practiceModel: PracticePanelModel {}
    property bool practiceModelInitialized: false

    onInited: {
        Qt.callLater(pageModel.init)
        Qt.callLater(function() {
            root.practiceModel.init()
            root.practiceModelInitialized = true
            root.practiceModel.onPageVisibilityChanged(root.isCurrentPage)
        })
    }

    onIsCurrentPageChanged: {
        if (practiceModelInitialized) {
            practiceModel.onPageVisibilityChanged(isCurrentPage)
        }
    }

    readonly property int horizontalPanelMinHeight: 100
    readonly property int horizontalPanelMaxHeight: 520

    readonly property int panelMinDimension: 10
    readonly property int panelMaxDimension: 7500 //! NOTE: Value found experimentally - see issue #27770

    readonly property string horizontalPanelsGroup: "HORIZONTAL_PANELS"

    readonly property var horizontalPanelDropDestinations: [
        root.panelTopDropDestination,
        root.panelBottomDropDestination
    ]

    mainToolBars: [
        DockToolBar {
            id: notationToolBar

            objectName: root.objectName + "_notationToolBar"
            title: qsTrc("appshell", "Notation toolbar")

            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false

            alignment: DockToolBarAlignment.Center
            contentBottomPadding: 2

            navigationSection: root.topToolbarKeyNavSec

            NotationToolBar {
                navigationPanel.section: notationToolBar.navigationSection
                navigationPanel.order: 2
            }
        },

        DockToolBar {
            id: playbackToolBar

            objectName: root.objectName + "_playbackToolBar"
            title: qsTrc("appshell", "Playback controls")

            separatorsVisible: false
            alignment: DockToolBarAlignment.Right
            resizable: !floating

            contentBottomPadding: floating ? 8 : 2
            contentTopPadding: floating ? 8 : 0

            dropDestinations: [
                { "dock": notationToolBar, "dropLocation": Location.Right }
            ]

            navigationSection: root.topToolbarKeyNavSec

            PlaybackToolBar {
                playbackPageAdapter: root.practiceModel
                navigationPanelSection: playbackToolBar.navigationSection
                navigationPanelOrder: 3

                floating: playbackToolBar.floating
            }
        }
    ]

    toolBars: [
        DockToolBar {
            id: practiceToolBar

            objectName: "practiceToolBar"
            title: qsTrc("appshell", "Practice toolbar")

            floatable: true

            dropDestinations: [
                root.toolBarTopDropDestination,
                root.toolBarBottomDropDestination
            ]

            thickness: 40
            resizable: !floating

            navigationSection: root.practiceToolBarKeyNavSec

            PracticeToolBar {
                practiceModel: root.practiceModel
                floating: practiceToolBar.floating
                maximumWidth: practiceToolBar.width
                navigationPanel.section: practiceToolBar.navigationSection
                navigationPanel.order: 1
            }
        }
    ]

    panels: [
        DockPanel {
            objectName: "practiceProgressPanel"
            title: qsTrc("appshell", "Practice")
            location: Location.Right
            width: 280
            minimumWidth: 220
            maximumWidth: 500
            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension
            closable: false
            floatable: false

            PracticeProgressPanel {
                practiceModel: root.practiceModel
            }
        },

        DockPanel {
            id: mixerPanel

            objectName: "practiceMixerPanel"
            title: qsTrc("appshell", "Mixer")

            height: 368
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.keynavBottomPanelSec

            MixerPanel {
                id: mixerPanelComponent

                navigationSection: mixerPanel.navigationSection
                contentNavigationPanelOrderStart: mixerPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    mixerPanel.contextMenuModel = contextMenuModel
                    mixerPanel.toolbarComponent = toolbarComponent
                }

                Component.onDestruction: {
                    mixerPanel.contextMenuModel = null
                    mixerPanel.toolbarComponent = null
                }

                onResizeRequested: function(newWidth, newHeight) {
                    mixerPanel.resize(newWidth, newHeight)
                }

                Connections {
                    target: mixerPanel
                    function onPanelShown() {
                        mixerPanelComponent.resizePanelToContentHeight()
                    }
                }
            }
        },

        DockPanel {
            id: pianoKeyboardPanel

            objectName: root.pageModel.practicePianoKeyboardPanelName()
            title: qsTrc("appshell", "Piano keyboard")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup
            location: Location.Bottom
            dropDestinations: root.horizontalPanelDropDestinations
            navigationSection: root.keynavBottomPanelSec
            visible: false

            PianoKeyboardPanel {
                navigationSection: pianoKeyboardPanel.navigationSection
                contentNavigationPanelOrderStart: pianoKeyboardPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    pianoKeyboardPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: timelinePanel

            objectName: root.pageModel.practiceTimelinePanelName()
            title: qsTrc("appshell", "Timeline")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup
            location: Location.Bottom
            dropDestinations: root.horizontalPanelDropDestinations
            navigationSection: root.keynavBottomPanelSec

            //! NOTE: hidden by default
            visible: false

            Timeline {
                navigationSection: timelinePanel.navigationSection
                contentNavigationPanelOrderStart: timelinePanel.contentNavigationPanelOrderStart
            }
        }
    ]

    central: NotationView {
        name: "PracticeNotationView"
        practiceMode: true
        interactionLocked: true
        persistentPlaybackCursor: true
    }

    statusBar: DockStatusBar {
        objectName: "practiceStatusBar"

        navigationSection: content.navigationSection

        NotationStatusBar {
            id: content
        }
    }
}
