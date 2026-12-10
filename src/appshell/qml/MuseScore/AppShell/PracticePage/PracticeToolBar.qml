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
import QtQuick.Controls as Controls
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell

Item {
    id: root

    property alias navigationPanel: navPanel
    required property PracticePanelModel practiceModel
    property bool floating: false
    property real maximumWidth: 0

    implicitWidth: content.implicitWidth + 24
    implicitHeight: 40
    width: !floating && maximumWidth > 0 ? Math.min(maximumWidth, implicitWidth) : implicitWidth
    clip: true

    function ensureControlVisible(control) {
        const x = control.mapToItem(flickable.contentItem, 0, 0).x
        if (x < flickable.contentX) {
            flickable.contentX = x
        } else if (x + control.width > flickable.contentX + flickable.width) {
            flickable.contentX = Math.min(flickable.contentWidth - flickable.width,
                                          x + control.width - flickable.width)
        }
    }

    NavigationPanel {
        id: navPanel
        name: "PracticeToolBar"
        enabled: root.enabled && root.visible
        accessible.name: qsTrc("appshell", "Practice toolbar")
    }

    StyledFlickable {
        id: flickable

        anchors.fill: parent
        contentWidth: Math.max(width, content.implicitWidth + 24)
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        interactive: !root.floating && contentWidth > width
        Controls.ScrollBar.vertical: null
        Controls.ScrollBar.horizontal: StyledScrollBar { policy: Controls.ScrollBar.AlwaysOn }

        RowLayout {
            id: content

            x: 12
            y: 0
            height: 36
            spacing: 8

            CheckBox {
                id: practiceMode
                text: qsTrc("appshell", "Practice mode")
                checked: practiceModel.practiceModeEnabled
                enabled: practiceModel.canTogglePracticeMode

                navigation.name: "PracticeModeToggle"
                navigation.panel: navPanel
                navigation.order: 0
                navigation.onActiveChanged: if (navigation.active) root.ensureControlVisible(practiceMode)

                onClicked: practiceModel.practiceModeEnabled = !checked
            }

            StyledDropdown {
                id: partDropdown
                Layout.preferredWidth: 160
                model: practiceModel.parts
                textRole: "text"
                valueRole: "value"
                currentIndex: indexOfValue(practiceModel.selectedPartId)
                displayText: currentText
                enabled: !practiceModel.isActive && count > 0

                navigation.name: "PracticePartDropdown"
                navigation.panel: navPanel
                navigation.order: 1
                navigation.onActiveChanged: if (navigation.active) root.ensureControlVisible(partDropdown)

                onActivated: function(index, value) {
                    practiceModel.selectedPartId = value
                }
            }

            ColumnLayout {
                spacing: 0

                StyledTextLabel {
                    text: practiceModel.countInBars === 0 ? qsTrc("appshell", "No count-in")
                          : practiceModel.countInBars === 1 ? qsTrc("appshell", "Count-in: 1 bar")
                          : qsTrc("appshell", "Count-in: %1 bars").arg(practiceModel.countInBars)
                }

                StyledSlider {
                    id: countInSlider
                    readonly property var barValues: [0, 1, 2, 4]
                    Layout.preferredWidth: 120
                    from: 0
                    to: 3
                    stepSize: 1
                    snapMode: Controls.Slider.SnapAlways
                    value: Math.max(0, barValues.indexOf(practiceModel.countInBars))
                    enabled: !practiceModel.isActive
                    navigation.name: "PracticeCountIn"
                    navigation.panel: navPanel
                    navigation.order: 2
                    navigation.accessible.name: qsTrc("appshell", "Count-in: %1 bars").arg(practiceModel.countInBars)
                    navigation.onActiveChanged: if (navigation.active) root.ensureControlVisible(countInSlider)
                    onMoved: practiceModel.countInBars = barValues[Math.round(value)]
                }
            }

            ColumnLayout {
                spacing: 0

                StyledTextLabel {
                    text: qsTrc("appshell", "Tolerance: %1").arg(
                              practiceModel.toleranceOptions[practiceModel.toleranceUnits].text)
                }

                StyledSlider {
                    id: toleranceSlider
                    Layout.preferredWidth: 170
                    from: 0
                    to: 16
                    stepSize: 1
                    snapMode: Controls.Slider.SnapAlways
                    value: practiceModel.toleranceUnits
                    enabled: !practiceModel.isActive
                    navigation.name: "PracticeTolerance"
                    navigation.panel: navPanel
                    navigation.order: 3
                    navigation.accessible.name: qsTrc("appshell", "Tolerance: %1").arg(
                                                    practiceModel.toleranceOptions[practiceModel.toleranceUnits].text)
                    navigation.onActiveChanged: if (navigation.active) root.ensureControlVisible(toleranceSlider)
                    onMoved: practiceModel.setToleranceUnits(Math.round(value))
                }
            }

            FlatButton {
                id: startStopButton
                Layout.preferredWidth: 64
                minWidth: 0
                margins: 8
                text: practiceModel.isActive ? qsTrc("appshell", "Stop") : qsTrc("appshell", "Start")
                enabled: practiceModel.isActive ? practiceModel.canStop : practiceModel.canStart
                navigation.name: "PracticeStartStop"
                navigation.panel: navPanel
                navigation.order: 4
                navigation.onActiveChanged: if (navigation.active) root.ensureControlVisible(startStopButton)
                onClicked: {
                    if (practiceModel.isActive) {
                        practiceModel.stopSession()
                    } else {
                        practiceModel.startSession()
                    }
                }
            }

        }

    }
}
