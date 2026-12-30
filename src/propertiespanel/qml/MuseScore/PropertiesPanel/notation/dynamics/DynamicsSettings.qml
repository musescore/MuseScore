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

import "../../common"

Column {
    id: root
    width: parent.width
    height: childrenRect.height

    required property DynamicsSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "DynamicsSettings"

    spacing: 12

    function focusOnFirst() {
        avoidBarLines.navigation.requestActive()
    }

    SpinBoxPropertyView {
        id: dynamicScale

        anchors.left: parent.left

        navigationName: "Scale"
        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 1

        titleText: qsTrc("propertiespanel", "Scale")
        measureUnitsSymbol: "%"
        propertyItem: root.model ? root.model.dynamicScale : null

        decimals: 0
        step: 1
        minValue: 0
        maxValue: 1000
    }

    CheckBoxPropertyView {
        id: avoidBarLines

        navigationName: "Avoid barlines"
        navigationPanel: root.navigationPanel
        navigationRowStart: dynamicScale.navigationRowEnd + 1

        titleText: qsTrc("propertiespanel", "Avoid barlines")
        propertyItem: root.model ? root.model.avoidBarLines : null
    }

    VoicesAndPositionSection {
        id: voicesAndPositionSection

        navigationPanel: root.navigationPanel
        navigationRowStart: avoidBarLines.navigationRowEnd + 1

        model: root.model
    }

    ParenthesesSection {
        id: parenthesesSection

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: voicesAndPositionSection.navigationRowEnd + 1
    }

    ExpandableBlank {
        id: showItem
        isExpanded: false
        title: isExpanded ? qsTrc("propertiespanel", "Show less") : qsTrc("propertiespanel", "Show more")

        width: parent.width

        navigation.panel: root.navigationPanel
        navigation.row: parenthesesSection.navigationRowEnd + 1

        contentItemComponent: Column {
            width: parent.width
            spacing: root.spacing

            FlatRadioButtonGroupPropertyView {
                id: dynamicAlignmentGroup

                requestHeight: 55
                requestIconFontSize: 32

                titleText: qsTrc("propertiespanel", "Alignment with notehead")
                propertyItem: root.model ? root.model.centerOnNotehead : null

                navigationPanel: root.navigationPanel
                navigationRowStart: showItem.navigation.row + 1

                model: [
                    { iconCode: IconCode.DYNAMIC_CENTER_1, value: true, title: qsTrc("propertiespanel", "Center on notehead") },
                    { iconCode: IconCode.DYNAMIC_CENTER_2, value: false, title: qsTrc("propertiespanel", "Use text centering") }
                ]
            }

            FrameSettings {
                id: frameSettings

                navigationPanel: root.navigationPanel
                navigationRowStart: dynamicAlignmentGroup.navigationRowEnd + 1

                frameType: root.model ? root.model.frameType : null
                frameBorderColor: root.model ? root.model.frameBorderColor : null
                frameFillColor: root.model ? root.model.frameFillColor : null
                frameThickness: root.model ? root.model.frameThickness : null
                frameMargin: root.model ? root.model.frameMargin : null
                frameCornerRadius: root.model ? root.model.frameCornerRadius : null
            }
        }
    }
}
