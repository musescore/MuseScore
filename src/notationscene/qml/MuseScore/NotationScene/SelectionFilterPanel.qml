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
import QtQuick.Controls
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.NotationScene

import "internal"

Item {
    id: root

    property NavigationSection navigationSection: null
    property int navigationOrderStart: 0

    readonly property bool isAllSelected: notesInChordModel.isAllSelected && elementsModel.isAllSelected
    readonly property bool isNoneSelected: notesInChordModel.isNoneSelected && elementsModel.isNoneSelected

    SelectionRangeStatusModel {
        id: rangeStatusModel
    }

    StyledFlickable {
        id: flickable

        anchors {
            top: root.top
            left: root.left
            bottom: clearAllSelectAllRow.top
        }

        width: root.width

        contentWidth: flickable.width
        contentHeight: contentColumn.implicitHeight

        Component.onCompleted: {
            rangeStatusModel.load()
            voicesModel.load()
            notesInChordModel.load()
            elementsModel.load()
        }

        Column {
            id: contentColumn

            readonly property real buttonHeight: 24

            anchors {
                fill: parent
                leftMargin: 12
                rightMargin: 12
            }

            spacing: 10

            Column {
                id: rangeStatus

                width: parent.width
                spacing: 6

                visible: rangeStatusModel.canRevertToRange

                NavigationPanel {
                    id: rangeStatusNavigation

                    name: "RangeStatus"
                    section: root.navigationSection
                    order: root.navigationOrderStart
                    enabled: rangeStatus.visible
                }

                StyledTextLabel {
                    width: parent.width

                    //: Shown in the selection filter after an edit has turned a range selection into a list selection
                    text: qsTrc("notation", "The range is now a list selection")
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.WordWrap
                }

                FlatButton {
                    width: parent.width
                    height: contentColumn.buttonHeight

                    //: Button that selects the previous range again. "Esc" is the keyboard key
                    text: qsTrc("notation", "Back to range (Esc)")

                    navigation.panel: rangeStatusNavigation

                    onClicked: {
                        rangeStatusModel.revertToRange()
                    }
                }
            }

            SeparatorLine { visible: rangeStatus.visible }

            SelectionFilterSection {
                id: voicesSection

                sectionTitle: qsTrc("notation", "Voices")

                navigation {
                    section: root.navigationSection
                    order: root.navigationOrderStart + 1
                    direction: NavigationPanel.Horizontal
                }

                RowLayout {
                    id: voiceButtonsRow

                    width: parent.width
                    spacing: voicesSection.spacing

                    Repeater {
                        model: VoicesSelectionFilterModel {
                            id: voicesModel
                        }

                        delegate: FlatButton {
                            required property var model
                            required property int index

                            Layout.fillWidth: true
                            Layout.preferredHeight: contentColumn.buttonHeight

                            text: model.title

                            navigation.panel: voicesSection.navigation
                            navigation.column: index

                            accentButton: model.isSelected
                            onClicked: {
                                model.isSelected = !model.isSelected
                            }
                        }
                    }
                }
            }

            SeparatorLine {}

            SelectionFilterSection {
                id: notesInChordSection

                visible: notesInChordModel.enabled
                sectionTitle: qsTrc("notation", "Chords")

                navigation {
                    section: root.navigationSection
                    order: root.navigationOrderStart + 2
                    direction: NavigationPanel.Vertical
                }

                ColumnLayout {
                    id: notesInChordButtonsColumn

                    width: parent.width
                    spacing: 6

                    Repeater {
                        model: NotesInChordSelectionFilterModel {
                            id: notesInChordModel
                        }

                        delegate: FlatButton {
                            required property var model
                            required property int index

                            Layout.fillWidth: true
                            Layout.preferredHeight: contentColumn.buttonHeight

                            visible: model.isAllowed
                            text: model.title

                            navigation.panel: notesInChordSection.navigation
                            navigation.row: index

                            accentButton: model.isSelected
                            onClicked: {
                                model.isSelected = !model.isSelected
                            }
                        }
                    }

                    ToggleButton {
                        Layout.fillWidth: true

                        text: qsTrc("notation", "Include single notes")
                        checked: notesInChordModel.includeSingleNotes

                        navigation.name: "SingleNotesToggle"
                        navigation.panel: notesInChordSection.navigation
                        navigation.row: 100

                        onToggled: {
                            notesInChordModel.includeSingleNotes = !notesInChordModel.includeSingleNotes
                        }
                    }
                }
            }

            SeparatorLine { visible: notesInChordModel.enabled }

            SelectionFilterSection {
                id: notationElementsSection

                sectionTitle: qsTrc("notation", "Notation elements")

                navigation {
                    section: root.navigationSection
                    order: root.navigationOrderStart + 3
                    direction: NavigationPanel.Vertical
                }

                StyledListView {
                    width: parent.width
                    height: contentHeight

                    spacing: notationElementsSection.spacing
                    clip: false

                    model: ElementsSelectionFilterModel {
                        id: elementsModel
                    }

                    interactive: false

                    delegate: CheckBox {
                        required property var model
                        required property int index

                        width: ListView.view.width

                        text: model.title

                        navigation.panel: notationElementsSection.navigation
                        navigation.row: index

                        checked: model.isSelected
                        isIndeterminate: model.isIndeterminate
                        onClicked: {
                            model.isSelected = !checked
                        }
                    }
                }
            }
        }
    }

    Row {
        id: clearAllSelectAllRow

        property NavigationPanel navigation: NavigationPanel {
            name: "ClearAllSelectAllRow"
            section: root.navigationSection
            order: root.navigationOrderStart + 4
            direction: NavigationPanel.Horizontal
        }

        readonly property real buttonHeight: 30
        readonly property real buttonWidth: (clearAllSelectAllRow.width / 2) - (clearAllSelectAllRow.spacing / 2)

        topPadding: 12

        spacing: 8
        anchors {
            margins: 12
            bottom: root.bottom
            left: root.left
            right: root.right
        }

        FlatButton {
            id: clearAllbutton

            navigation.panel: clearAllSelectAllRow.navigation
            navigation.column: 0

            height: clearAllSelectAllRow.buttonHeight
            width: clearAllSelectAllRow.buttonWidth

            text: qsTrc("notation", "Clear all")
            enabled: !root.isNoneSelected

            onClicked: {
                //! NOTE: By design voicesModel is exempt from clear/select all
                notesInChordModel.clearAll()
                elementsModel.clearAll()
            }
        }

        FlatButton {
            id: selectAllButton

            navigation.panel: clearAllSelectAllRow.navigation
            navigation.column: 1

            height: clearAllSelectAllRow.buttonHeight
            width: clearAllSelectAllRow.buttonWidth

            text: qsTrc("notation", "Select all")
            enabled: !root.isAllSelected

            onClicked: {
                //! NOTE: By design voicesModel is exempt from clear/select all
                notesInChordModel.selectAll()
                elementsModel.selectAll()
            }
        }
    }
}
