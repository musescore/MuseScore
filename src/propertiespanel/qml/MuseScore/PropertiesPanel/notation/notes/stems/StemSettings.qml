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

import Muse.Ui
import Muse.UiComponents

import MuseScore.PropertiesPanel

FocusableItem {
    id: root

    //@note Current design assumes that stems and hooks should be represented at the same tab,
    //      but semantically it's different things, so they should have different models
    required property ChordSettingsModel chordModel
    required property StemSettingsModel stemModel
    required property HookSettingsModel hookModel

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    implicitHeight: contentColumn.implicitHeight
    width: parent.width

    Column {
        id: contentColumn

        width: root.width
        spacing: 12

        ParenthesesSection {
            id: stemParentheses

            visible: root.stemModel && !root.stemModel.isEmpty && (propertyItem ? propertyItem.isVisible : false)
            propertyItem: root.stemModel ? root.stemModel.parentheses : null

            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart + 1
        }

        PropertyCheckBox {
            id: stemlessCheckBox
            text: qsTrc("propertiespanel", "Stemless")
            propertyItem: root.chordModel ? root.chordModel.isStemless : null

            navigation.name: "Stemless"
            navigation.panel: root.navigationPanel
            navigation.row: stemParentheses.navigationRowEnd + 1
        }

        PropertyCheckBox {
            id: showStemSlashCheckBox
            text: qsTrc("propertiespanel", "Show stem slash")
            propertyItem: root.chordModel ? root.chordModel.showStemSlash : null
            visible: root.chordModel ? root.chordModel.showStemSlashVisible : false
            enabled: root.chordModel ? root.chordModel.showStemSlashEnabled : false

            navigation.name: "Show stem slash"
            navigation.panel: root.navigationPanel
            navigation.row: stemlessCheckBox.navigation.row + 1
        }

        DirectionSection {
            id: stemDirectionGroup

            titleText: qsTrc("propertiespanel", "Stem direction")
            navigationName: "StemDirection"
            propertyItem: root.stemModel ? root.stemModel.stemDirection : null

            navigationPanel: root.navigationPanel
            navigationRowStart: showStemSlashCheckBox.navigation.row + 1
        }

        Column {
            width: parent.width
            spacing: 8

            StyledTextLabel {
                id: flagStyleLabel
                width: parent.width
                text: qsTrc("propertiespanel", "Flag style")
                horizontalAlignment: Text.AlignLeft
            }

            RadioButtonGroup {
                id: flagStyleGroup

                width: parent.width
                height: 70

                readonly property int navigationRowStart: stemDirectionGroup.navigationRowEnd + 1
                readonly property int navigationRowEnd: navigationRowStart + count

                model: [
                    { iconCode: IconCode.NOTEFLAGS_TRADITIONAL, text: qsTrc("propertiespanel", "Traditional", "Note flags"), value: false },
                    { iconCode: IconCode.NOTEFLAGS_STRAIGHT, text: qsTrc("propertiespanel", "Straight", "Note flags"), value: true }
                ]

                delegate: FlatRadioButton {
                    id: delegateItem

                    required property var modelData
                    required property int iconCode
                    required property bool value
                    required property int index

                    height: 70

                    navigation.name: "FlagStyle" + modelData.text
                    navigation.panel: root.navigationPanel
                    navigation.row: flagStyleGroup.navigationRowStart + index
                    navigation.accessible.name: flagStyleLabel.text + " " + modelData.text

                    Column {
                        anchors.centerIn: parent
                        spacing: 8

                        StyledIconLabel {
                            anchors.horizontalCenter: parent.horizontalCenter
                            iconCode: delegateItem.iconCode
                            font.pixelSize: 32
                        }

                        StyledTextLabel {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: delegateItem.modelData.text
                        }
                    }

                    checked: root.stemModel && root.stemModel.useStraightNoteFlags === value
                    onToggled: {
                        if (root.stemModel) {
                            root.stemModel.useStraightNoteFlags = value
                        }
                    }
                }
            }
        }

        ExpandableBlank {
            id: showItem
            isExpanded: false

            title: isExpanded ? qsTrc("propertiespanel", "Show less") : qsTrc("propertiespanel", "Show more")

            width: parent.width

            navigation.panel: root.navigationPanel
            navigation.row: flagStyleGroup.navigationRowEnd + 1

            contentItemComponent: Column {
                height: implicitHeight
                width: root.width

                spacing: 12

                Item {
                    height: childrenRect.height
                    width: parent.width

                    SpinBoxPropertyView {
                        id: thicknessView
                        anchors.left: parent.left
                        anchors.right: parent.horizontalCenter
                        anchors.rightMargin: 2

                        titleText: qsTrc("propertiespanel", "Thickness")
                        propertyItem: root.stemModel ? root.stemModel.thickness : null
                        enabled: root.stemModel ? !root.stemModel.isEmpty && propertyItem.isEnabled : false
                        measureUnitsSymbol: qsTrc("global", "sp")

                        maxValue: 4
                        minValue: 0.01
                        step: 0.01

                        navigationName: "Thickness"
                        navigationPanel: root.navigationPanel
                        navigationRowStart: showItem.navigation.row + 1
                    }

                    SpinBoxPropertyView {
                        id: lengthView
                        anchors.left: parent.horizontalCenter
                        anchors.leftMargin: 2
                        anchors.right: parent.right

                        titleText: qsTrc("propertiespanel", "Length")
                        propertyItem: root.stemModel ? root.stemModel.length : null
                        enabled: root.stemModel ? !root.stemModel.isEmpty && propertyItem.isEnabled : false
                        measureUnitsSymbol: qsTrc("global", "sp")

                        maxValue: 10
                        minValue: -10

                        navigationName: "Length"
                        navigationPanel: root.navigationPanel
                        navigationRowStart: thicknessView.navigationRowEnd + 1
                    }
                }

                OffsetSection {
                    id: stemOffsetSection
                    titleText: qsTrc("propertiespanel", "Stem offset")
                    propertyItem: root.stemModel ? root.stemModel.offset : null
                    enabled: root.stemModel ? !root.stemModel.isEmpty && propertyItem.isEnabled : false
                    measurementUnits: root.stemModel?.measurementUnits ?? CommonTypes.UNITS_UNKNOWN

                    navigationName: "StemOffset"
                    navigationPanel: root.navigationPanel
                    navigationRowStart: lengthView.navigationRowEnd + 1
                }

                OffsetSection {
                    titleText: qsTrc("propertiespanel", "Flag offset")
                    propertyItem: root.hookModel ? root.hookModel.offset : null
                    enabled: root.hookModel ? !root.hookModel.isEmpty && propertyItem.isEnabled : false
                    measurementUnits: root.hookModel?.measurementUnits ?? CommonTypes.UNITS_UNKNOWN

                    navigationName: "FlagOffset"
                    navigationPanel: root.navigationPanel
                    navigationRowStart: stemOffsetSection.navigationRowEnd + 1
                }
            }
        }
    }
}
