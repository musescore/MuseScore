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

pragma ComponentBehavior: Bound

import QtQuick

import Muse.UiComponents
import Muse.Ui

import MuseScore.NotationScene
import MuseScore.Playback

Item {
    id: root

    property PlaybackToolBarModel playbackModel: null
    property var playbackPageAdapter: null

    property NavigationPanel navPanel: null
    readonly property int navigationOrderEnd: tempoLoader.navigationOrderEnd

    property bool floating: false

    // Not `+ endSeparator.width`: this way, the separator itself is outside the view,
    // which means that it will be exactly at the position of the KDDockWidgets separator
    // between this toolbar and the undo/redo toolbar.
    width: endSeparator.visible ? endSeparator.x
                                : tempoLoader.x + tempoLoader.width
    height: 30

    ListView {
        id: buttonsListView

        anchors.left: parent.left

        width: contentWidth
        height: contentHeight

        contentHeight: root.height
        spacing: 4

        model: root.playbackModel

        orientation: Qt.Horizontal
        interactive: false

        readonly property int navigationOrderEnd: count

        delegate: FlatButton {
            id: btn

            required property MenuItem item
            required property int index

            width: 30
            height: width
            enabled: Boolean(item) && item.enabled
                     && (item.id !== "play" || !Boolean(root.playbackPageAdapter)
                         || root.playbackPageAdapter.canTogglePlayback)

            icon: Boolean(item) && item.id === "play" && Boolean(root.playbackPageAdapter)
                  ? (root.playbackPageAdapter.isPlaybackRunning ? IconCode.PAUSE : IconCode.PLAY)
                  : (Boolean(item) ? item.icon : IconCode.NONE)

            toolTipTitle: Boolean(item) ? item.title : ""
            toolTipDescription: Boolean(item) ? item.description : ""
            toolTipShortcut: Boolean(item) ? item.shortcuts : ""

            iconFont: ui.theme.toolbarIconsFont

            accentButton: (Boolean(item) && item.checked) || menuLoader.isMenuOpened
            transparent: !accentButton

            navigation.panel: root.navPanel
            navigation.name: toolTipTitle
            navigation.order: index
            accessible.name: (item.checkable ? (item.checked ? item.title + "  " + qsTrc("global", "On") :
                                                               item.title + "  " + qsTrc("global", "Off")) : item.title)

            onClicked: {
                if (menuLoader.isMenuOpened || item.subitems.length) {
                    menuLoader.toggleOpened(item.subitems)
                    return
                }

                if (item.id === "play" && Boolean(root.playbackPageAdapter)) {
                    root.playbackPageAdapter.togglePlayback()
                    return
                }

                Qt.callLater(root.playbackModel.handleMenuItem, item.id)
            }

            StyledMenuLoader {
                id: menuLoader

                onHandleMenuItem: function(itemId) {
                    root.playbackModel.handleMenuItem(itemId)
                }
            }
        }
    }

    SeparatorLine {
        id: buttonsSeparator

        anchors.left: buttonsListView.right
        anchors.leftMargin: 6
        anchors.topMargin: 2
        anchors.bottomMargin: 2

        orientation: Qt.Vertical
        visible: !root.floating
    }

    TimeInputField {
        id: timeField

        anchors.left: buttonsSeparator.right
        anchors.leftMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 1 // for nicer visual alignment

        //! NOTE: explicit width prevents the content from jumping around
        // when a score is being played
        // See: https://github.com/musescore/MuseScore/issues/9633
        width: 64

        maxTime: root.playbackModel.maxPlayTime
        maxMillisecondsNumber: 9
        time: root.playbackPageAdapter?.isActive
              ? root.playbackPageAdapter.playTime
              : root.playbackModel.playTime
        enabled: !root.playbackPageAdapter?.isActive

        navigationPanel: root.navPanel
        navigationOrderStart: buttonsListView.navigationOrderEnd + 1

        onTimeEdited: function(newTime) {
            root.playbackModel.playTime = newTime
        }
    }

    MeasureAndBeatFields {
        id: measureAndBeatFields

        anchors.left: timeField.right
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 1 // for nicer visual alignment

        measureNumber: root.playbackPageAdapter?.isActive
                       ? root.playbackPageAdapter.measureNumber
                       : root.playbackModel.measureNumber
        maxMeasureNumber: root.playbackModel.maxMeasureNumber
        beatNumber: root.playbackPageAdapter?.isActive
                    ? root.playbackPageAdapter.beatNumber
                    : root.playbackModel.beatNumber
        maxBeatNumber: root.playbackModel.maxBeatNumber
        enabled: !root.playbackPageAdapter?.isActive

        font: timeField.font

        navigationPanel: root.navPanel
        navigationOrderStart: timeField.navigationOrderEnd + 1

        onMeasureNumberEdited: function(newValue) {
            root.playbackModel.measureNumber = newValue
        }

        onBeatNumberEdited: function(newValue) {
            root.playbackModel.beatNumber = newValue
        }
    }

    Row {
        id: repeatOccurrenceField
        anchors.left: measureAndBeatFields.right
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3
        enabled: (!root.playbackPageAdapter || !root.playbackPageAdapter.isActive)
                 && repeatOccurrenceField.occurrenceCount > 1

        readonly property int occurrenceCount: root.playbackPageAdapter
                                              ? root.playbackPageAdapter.repeatOccurrenceCount
                                              : root.playbackModel.repeatOccurrenceCount
        readonly property int navigationOrderEnd: occurrenceNumberField.navigation.order

        StyledIconLabel {
            anchors.verticalCenter: parent.verticalCenter
            iconCode: IconCode.PLAY_REPEATS
            font: ui.theme.toolbarIconsFont
        }

        NumberInputField {
            id: occurrenceNumberField
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            value: repeatOccurrenceField.occurrenceCount > 1
                   ? (root.playbackPageAdapter ? root.playbackPageAdapter.repeatOccurrenceIndex
                                               : root.playbackModel.repeatOccurrenceIndex) + 1 : 1
            minValue: 1
            maxValue: Math.max(1, repeatOccurrenceField.occurrenceCount)
            addLeadingZeros: false
            font: timeField.font
            navigation.panel: root.navPanel
            navigation.name: "RepeatOccurrence"
            navigation.order: measureAndBeatFields.navigationOrderEnd + 1
            accessible.name: qsTrc("playback", "Repeat occurrence")

            onValueEdited: function(newValue) {
                const index = Math.max(0, Math.round(newValue) - 1)
                if (root.playbackPageAdapter) {
                    root.playbackPageAdapter.setRepeatOccurrenceIndex(index)
                } else {
                    root.playbackModel.setRepeatOccurrenceIndex(index)
                }
            }
        }
    }

    Loader {
        id: tempoLoader

        anchors.left: repeatOccurrenceField.right
        anchors.leftMargin: 6

        readonly property int navigationOrderEnd: item?.navigation?.order ?? measureAndBeatFields.navigationOrderEnd

        // Fixed width prevents items from jumping around; but we
        // scale it according to the font size to prevent clipping
        readonly property real tempoViewWidth: 60 * (ui.theme.bodyFont.pixelSize / ui.theme.defaultFont.pixelSize)

        sourceComponent: root.floating ? tempoViewComponent : tempoButtonComponent

        Component {
            id: tempoViewComponent

            Item {
                implicitWidth: tempoLoader.tempoViewWidth
                implicitHeight: root.height

                TempoView {
                    id: tempoView
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.verticalCenterOffset: 1 // for nicer visual alignment

                    noteSymbol: root.playbackModel.tempo.noteSymbol
                    tempoValue: root.playbackModel.tempo.value

                    noteSymbolFont.pixelSize: ui.theme.iconsFont.pixelSize
                    tempoValueFont: timeField.font
                }
            }
        }

        Component {
            id: tempoButtonComponent

            FlatButton {
                implicitWidth: tempoLoader.tempoViewWidth
                implicitHeight: root.height

                accentButton: playbackSpeedPopup.isOpened
                transparent: !accentButton

                toolTipTitle: qsTrc("playback", "Speed")

                navigation.panel: root.navPanel
                navigation.order: (repeatOccurrenceField.visible
                                   ? repeatOccurrenceField.navigationOrderEnd
                                   : measureAndBeatFields.navigationOrderEnd) + 1

                contentItem: TempoView {
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: 1 // for nicer visual alignment

                    noteSymbol: root.playbackModel.tempo.noteSymbol
                    tempoValue: root.playbackModel.tempo.value

                    noteSymbolFont.pixelSize: ui.theme.iconsFont.pixelSize
                    tempoValueFont: timeField.font
                }

                onClicked: {
                    playbackSpeedPopup.toggleOpened()
                }

                PlaybackSpeedPopup {
                    id: playbackSpeedPopup

                    playbackModel: root.playbackModel
                }
            }
        }
    }

    SeparatorLine {
        id: endSeparator
        anchors.left: tempoLoader.right
        anchors.leftMargin: 6
        anchors.topMargin: 2
        anchors.bottomMargin: 2

        orientation: Qt.Vertical
        visible: !root.floating
    }
}
