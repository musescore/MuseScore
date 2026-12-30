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
 
import MuseScore.Playback 1.0
import QtQuick
import QtQuick.Layouts

import Muse.UiComponents
import Muse.Ui

Item {
    id: root

    property alias measureNumber: measureNumberField.value
    property alias maxMeasureNumber: measureNumberField.maxValue

    property alias beatNumber: beatNumberField.value
    property alias maxBeatNumber: beatNumberField.maxValue

    property font font: ui.theme.largeBodyFont

    property NavigationPanel navigationPanel: null
    property int navigationOrderStart: 0
    readonly property int navigationOrderEnd: beatNumberField.navigation.order

    signal measureNumberEdited(var newValue)
    signal beatNumberEdited(var newValue)

    implicitWidth: contentRow.implicitWidth
    implicitHeight: contentRow.implicitHeight

    RowLayout {
        id: contentRow

        anchors.centerIn: parent

        spacing: Math.round(3 * ui.theme.uiScale)

        Item {
            //! NOTE: explicit width prevents the content from jumping around
            // when a score is being played
            // See: https://github.com/musescore/MuseScore/issues/9633
            Layout.preferredWidth: Math.round(26 * ui.theme.uiScale)

            NumberInputField {
                id: measureNumberField

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                minValue: 1
                addLeadingZeros: false

                font: root.font

                navigation.panel: root.navigationPanel
                navigation.order: root.navigationOrderStart
                navigation.name: "measure"
                accessible.name: qsTrc("playback", "Measure", "Measure number")

                onValueEdited: function(newValue) {
                    root.measureNumberEdited(newValue)
                }
            }
        }

        StyledTextLabel {
            text: "."
            font: root.font
        }

        Item {
            //! NOTE: explicit width prevents the content from jumping around
            // when a score is being played
            // See: https://github.com/musescore/MuseScore/issues/9633
            Layout.preferredWidth: Math.round(20 * ui.theme.uiScale)

            NumberInputField {
                id: beatNumberField

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter

                minValue: 1
                addLeadingZeros: false

                font: root.font

                navigation.panel: root.navigationPanel
                navigation.order: root.navigationOrderStart + 1
                navigation.name: "beat"
                accessible.name: qsTrc("playback", "Beat", "Beat number")

                onValueEdited: function(newValue) {
                    root.beatNumberEdited(newValue)
                }
            }
        }
    }
}
