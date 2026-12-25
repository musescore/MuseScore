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

import Muse.Ui
import Muse.UiComponents
import MuseScore.PropertiesPanel

import "../../common"

Column {
    id: root

    required property ParenthesisSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1
    readonly property int navigationRowEnd: curvatureSection.navigationRowEnd

    width: parent ? parent.width : 0
    spacing: 12

    function focusOnFirst() {
        middleWidthSection.focusOnFirst()
    }

    function forceFocusIn() {
        focusOnFirst()
    }

    Column {
        width: parent.width
        spacing: 8

        StyledTextLabel {
            width: parent.width
            text: qsTrc("propertiespanel", "Line thickness")
            horizontalAlignment: Text.AlignLeft
        }

        Item {
            width: parent.width
            height: Math.max(middleWidthSection.implicitHeight, endWidthSection.implicitHeight)

            SpinBoxPropertyView {
                id: middleWidthSection

                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.horizontalCenter
                anchors.rightMargin: 4

                titleText: qsTrc("propertiespanel", "Middle")
                propertyItem: root.model ? root.model.midWidth : null
                minValue: 0.01
                maxValue: 99.99
                step: 0.01
                decimals: 2
                measureUnitsSymbol: qsTrc("global", "sp")

                navigationName: "ParenthesisMidWidth"
                navigationPanel: root.navigationPanel
                navigationRowStart: root.navigationRowStart
            }

            SpinBoxPropertyView {
                id: endWidthSection

                anchors.top: parent.top
                anchors.left: parent.horizontalCenter
                anchors.leftMargin: 4
                anchors.right: parent.right

                titleText: qsTrc("propertiespanel", "End")
                propertyItem: root.model ? root.model.endWidth : null
                minValue: 0.01
                maxValue: 99.99
                step: 0.01
                decimals: 2
                measureUnitsSymbol: qsTrc("global", "sp")

                navigationName: "ParenthesisEndWidth"
                navigationPanel: root.navigationPanel
                navigationRowStart: middleWidthSection.navigationRowEnd + 1
            }
        }
    }

    Item {
        width: parent.width
        height: curvatureSection.implicitHeight

        SpinBoxPropertyView {
            id: curvatureSection

            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.horizontalCenter
            anchors.rightMargin: 4

            titleText: qsTrc("propertiespanel", "Curvature")
            propertyItem: root.model ? root.model.curvature : null
            minValue: 0.0
            maxValue: 10.0
            step: 0.01
            decimals: 2

            navigationName: "ParenthesisCurvature"
            navigationPanel: root.navigationPanel
            navigationRowStart: endWidthSection.navigationRowEnd + 1
        }
    }
}
