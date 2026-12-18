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
import MuseScore.NotationScene

AbstractElementPopup {
    id: root

    property alias notationViewNavigationSection: staveSharingChangeNavPanel.section
    property alias navigationOrderStart: staveSharingChangeNavPanel.order
    readonly property alias navigationOrderEnd: staveSharingChangeNavPanel.order

    contentWidth: content.width
    contentHeight: content.height

    margins: 0

    placementPolicies: PopupView.PreferLeft
    showArrow: false

    model: StaveSharingChangePopupModel {
        id: popupModel
    }

    function updatePosition() {
        root.y = 0
        Qt.callLater(root.repositionWindowIfNeed)
    }

    ColumnLayout {
        id: content

        width: 300
        spacing: 0

        NavigationPanel {
            id: staveSharingChangeNavPanel
            name: "StaveSharingChange"
            direction: NavigationPanel.Vertical
            accessible.name: qsTrc("notation", "Stave sharing change")

            onNavigationEvent: function(event) {
                if (event.type === NavigationEvent.Escape) {
                    root.close()
                }
            }
        }

        ColumnLayout {
            id: modeSection

            Layout.fillWidth: true
            Layout.margins: 12

            spacing: 4

            StyledTextLabel {
                id: titleLabel

                text: qsTrc("notation", "Stave sharing change")
                font: ui.theme.largeBodyBoldFont
                horizontalAlignment: Text.AlignLeft
            }

            StyledTextLabel {
                id: sharedPartNameLabel

                text: popupModel.sharedPartName
                font: ui.theme.bodyFont
                horizontalAlignment: Text.AlignLeft
            }

            StyledTextLabel {
                id: userMapValidWarning

                text: qsTrc("notation", "This stave configuration is invalid")
                font: ui.theme.bodyFont
                horizontalAlignment: Text.AlignLeft

                visible: !popupModel.isUserMapValid
            }

            RadioButtonGroup {
                id: defaultOrCustomButtons

                Layout.fillWidth: true
                Layout.topMargin: 4

                implicitHeight: ui.theme.defaultButtonSize
                spacing: 4

                model: [
                    {
                        text: qsTrc("notation", "Default"),
                        description: qsTrc("notation", "Allocate instruments to staves and voices automatically following the rules in Style > Stave sharing until the next stave sharing change."),
                        iconCode: IconCode.STAVE_SHARING_RESET,
                        value: true
                    },
                    {
                        text: qsTrc("notation", "Custom"),
                        description: qsTrc("notation", "Choose how instruments are allocated onto staves and voices manually until the next stave sharing change."),
                        iconCode: IconCode.STAVE_SHARING_SETTINGS,
                        value: false
                    }
                ]

                delegate: FlatRadioButton {
                    id: modeButton

                    required property var modelData
                    required property int index

                    text: modelData.text
                    checked: popupModel.resetToDefault === modelData.value

                    navigation.name: "StaveSharingMode" + modelData.text
                    navigation.panel: staveSharingChangeNavPanel
                    navigation.row: 1 + index // buttons get rows 1 and 2
                    navigation.accessible.name: titleLabel.text + " " + modelData.text
                    navigation.accessible.description: modelData.description

                    toolTipDescription: modelData.description

                    contentItem: Item {
                        RowLayout {
                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, parent.width)
                            spacing: 8

                            StyledIconLabel {
                                iconCode: modeButton.modelData.iconCode
                            }

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: modeButton.modelData.text
                            }
                        }
                    }

                    onToggled: {
                        popupModel.resetToDefault = modelData.value
                    }
                }
            }
        }

        SeparatorLine {
            visible: !popupModel.resetToDefault
        }

        ColumnLayout {
            id: mappingSection

            Layout.fillWidth: true
            Layout.margins: 12

            visible: !popupModel.resetToDefault

            spacing: 4

            RowLayout {
                id: columnHeaders

                Layout.fillWidth: true

                spacing: 4

                StyledTextLabel {
                    Layout.fillWidth: true

                    text: qsTrc("notation", "Instrument")
                    font: ui.theme.bodyBoldFont
                    horizontalAlignment: Text.AlignLeft
                }

                StyledTextLabel {
                    Layout.preferredWidth: 66

                    text: qsTrc("notation", "Staff")
                    font: ui.theme.bodyBoldFont
                    horizontalAlignment: Text.AlignLeft
                }

                StyledTextLabel {
                    Layout.preferredWidth: 66

                    text: qsTrc("notation", "Voice")
                    font: ui.theme.bodyBoldFont
                    horizontalAlignment: Text.AlignLeft
                }
            }

            Repeater {
                model: popupModel.trackMappings

                RowLayout {
                    id: mappingRow

                    required property var modelData
                    required property int index

                    Layout.fillWidth: true

                    spacing: 4

                    StyledTextLabel {
                        Layout.fillWidth: true

                        text: mappingRow.modelData.originPartName
                        horizontalAlignment: Text.AlignLeft
                    }

                    StyledDropdown {
                        Layout.preferredWidth: 66

                        navigation.name: "Stave" + mappingRow.index
                        navigation.panel: staveSharingChangeNavPanel
                        navigation.row: 3 + mappingRow.index * 2

                        model: popupModel.staveOptions

                        currentIndex: indexOfValue(mappingRow.modelData.staveIndex)

                        onActivated: function(index, value) {
                            popupModel.setTrackMappingStave(mappingRow.index, parseInt(value))
                        }
                    }

                    StyledDropdown {
                        Layout.preferredWidth: 66

                        navigation.name: "Voice" + mappingRow.index
                        navigation.panel: staveSharingChangeNavPanel
                        navigation.row: 3 + mappingRow.index * 2 + 1

                        model: popupModel.voiceOptions

                        currentIndex: indexOfValue(mappingRow.modelData.voiceIndex)

                        onActivated: function(index, value) {
                            popupModel.setTrackMappingVoice(mappingRow.index, parseInt(value))
                        }
                    }
                }
            }
        }
    }
}
