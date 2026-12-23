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

import "../common"

Column {
    id: root

    required property TextSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 0

    width: parent.width

    spacing: 12

    function forceFocusIn() {
        matchStaffSize.navigation.requestActive()
    }

    SpinBoxPropertyView {
        id: symbolSize

        anchors.left: parent.left

        navigationName: "Symbol size"
        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 1

        titleText: qsTrc("propertiespanel", "Symbol size")
        measureUnitsSymbol: "pt"
        propertyItem: root.model ? root.model.symbolSize : null
        visible: root.model ? root.model.isSymbolSizeAvailable : false

        decimals: 0
        step: 1
        minValue: 0
        maxValue: 1000
    }

    SpinBoxPropertyView {
        id: symbolScale

        anchors.left: parent.left

        navigationName: "Symbol scale"
        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 1

        titleText: qsTrc("propertiespanel", "Scale")
        measureUnitsSymbol: "%"
        propertyItem: root.model ? root.model.symbolScale: null
        visible: root.model ? !root.model.isSymbolSizeAvailable : false


        decimals: 0
        step: 1
        minValue: 0
        maxValue: 1000
    }

    Item {
        height: childrenRect.height
        width: parent.width

        PropertyCheckBox {
            id: matchStaffSize
            anchors.left: parent.left
            anchors.right: subscriptOptionsButtonList.left
            anchors.rightMargin: 8
            anchors.verticalCenter: subscriptOptionsButtonList.verticalCenter

            navigation.name: "Scale with staff size"
            navigation.panel: root.navigationPanel
            navigation.row: root.model && root.model.isSymbolSizeAvailable ? symbolSize.navigationRowEnd  : symbolScale.navigationRowEnd + 1

            text: qsTrc("propertiespanel", "Scale with staff size")
            propertyItem: root.model ? root.model.isSizeSpatiumDependent : null
        }

        RadioButtonGroup {
            id: subscriptOptionsButtonList

            property int navigationRowStart: matchStaffSize.navigation.row + 1
            property int navigationRowEnd: navigationRowStart + count

            anchors.right: parent.right
            height: 30

            visible: root.model ? root.model.isScriptSizeAvailable : false

            model: [
                { iconCode: IconCode.TEXT_SUBSCRIPT, value: TextTypes.TEXT_SUBSCRIPT_BOTTOM, title: qsTrc("propertiespanel", "Subscript") },
                { iconCode: IconCode.TEXT_SUPERSCRIPT, value: TextTypes.TEXT_SUBSCRIPT_TOP, title: qsTrc("propertiespanel", "Superscript") }
            ]

            delegate: FlatRadioButton {
                required iconCode
                required property int value
                required property string title
                required property int index

                navigation.name: "ScriptOptions" + index
                navigation.panel: root.navigationPanel
                navigation.row: subscriptOptionsButtonList.navigationRowStart + index
                navigation.accessible.name: title

                width: 30
                transparent: true

                checked: root.model && !root.model.textScriptAlignment.isUndefined ? root.model.textScriptAlignment.value === value
                                                                                   : false
                onClicked: {
                    if (root.model.textScriptAlignment.value === value) {
                        root.model.textScriptAlignment.value = TextTypes.TEXT_SUBSCRIPT_NORMAL
                    } else {
                        root.model.textScriptAlignment.value = value
                    }
                }
            }
        }
    }

    ParenthesesSection {
        id: textParentheses

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: subscriptOptionsButtonList.navigationRowEnd + 1
    }

    FrameSettings {
        id: frameSettings
        visible: root.model ? !root.model.isDynamicSpecificSettings : false
        height: visible ? implicitHeight : 0

        navigationPanel: root.navigationPanel
        navigationRowStart: textParentheses.navigationRowEnd + 1

        frameType: root.model ? root.model.frameType : null
        frameBorderColor: root.model ? root.model.frameBorderColor : null
        frameFillColor: root.model ? root.model.frameFillColor : null
        frameThickness: root.model ? root.model.frameThickness : null
        frameMargin: root.model ? root.model.frameMargin : null
        frameCornerRadius: root.model ? root.model.frameCornerRadius : null
    }

    SeparatorLine {
        visible: root.model ? root.model.isLineSpacingAvailable : false
        anchors.margins: -12
    }

    SpinBoxPropertyView {
        id: textLineSpacingSection
        anchors.left: parent.left
        anchors.right: parent.horizontalCenter
        anchors.rightMargin: 2

        visible: root.model ? root.model.isLineSpacingAvailable : false

        navigationName: "Line Spacing"
        navigationPanel: root.navigationPanel
        navigationRowStart: frameSettings.navigationRowEnd + 1

        titleText: qsTrc("propertiespanel", "Line spacing")
        //: Stands for "Lines". Used for text line spacing controls, for example.
        measureUnitsSymbol: qsTrc("global", "li")
        propertyItem: root.model ? root.model.textLineSpacing : null

        decimals: 2
        step: 0.1
        minValue: 0
        maxValue: 10
    }

    SeparatorLine {
        visible: root.model ? !root.model.isDynamicSpecificSettings : false
        anchors.margins: -12
    }

    DropdownPropertyView {
        id: textStyleSection
        titleText: qsTrc("propertiespanel", "Text style")
        propertyItem: root.model ? root.model.textType : null

        navigationName: "Text style"
        navigationPanel: root.navigationPanel
        navigationRowStart: textLineSpacingSection.navigationRowEnd + 1

        visible: root.model ? !root.model.isDynamicSpecificSettings : false
        height: visible ? implicitHeight : 0

        model: root.model ? root.model.textStyles : []
    }

    PlacementSection {
        id: textPlacementSection
        propertyItem: root.model ? root.model.textPlacement : null

        visible: root.model ? !root.model.isDynamicSpecificSettings && root.model.isPositionAvailable: false
        enabled: root.model ? !root.model.isSystemObjectBelowBottomStaff : false
        height: visible ? implicitHeight : 0

        navigationPanel: root.navigationPanel
        navigationRowStart: textStyleSection.navigationRowEnd + 1
    }

    FlatButton {
        width: parent.width

        navigation.name: "Staff text properties"
        navigation.panel: root.navigationPanel
        navigation.row: textPlacementSection.navigationRowEnd + 1

        text: qsTrc("propertiespanel", "Staff text properties")

        visible: root.model ? root.model.areStaffTextPropertiesAvailable : false

        onClicked: {
            root.model.showStaffTextProperties()
        }
    }
}
