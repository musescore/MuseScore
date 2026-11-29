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
import QtQuick

import Muse.Ui
import Muse.UiComponents
import MuseScore.PropertiesPanel

import "../../common"
import "internal"

Column {
    id: root

    required property HorizontalFrameSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "HorizontalFrameSettings"

    height: implicitHeight
    spacing: 12

    function focusOnFirst() {
        widthSection.focusOnFirst()
    }

    PropertyCheckBox {
        id: matchStaffSize

        navigation.name: "Scale with staff size"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRowStart + 1

        text: qsTrc("propertiespanel", "Scale with staff size")
        propertyItem: root.model ? root.model.isSizeSpatiumDependent : null
    }

    SpinBoxPropertyView {
        id: widthSection
        anchors.left: parent.left
        anchors.right: parent.horizontalCenter
        anchors.rightMargin: 2

        titleText: qsTrc("propertiespanel", "Width")
        propertyItem: root.model ? root.model.frameWidth : null

        icon: IconCode.HORIZONTAL

        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 1
    }

    HorizontalGapsSection {
        id: horizontalGapsSection
        leftGap: root.model ? root.model.leftGap : null
        rightGap: root.model ? root.model.rightGap: null

        navigationPanel: root.navigationPanel
        navigationRowStart: widthSection.navigationRowEnd + 1
    }

    SeparatorLine { anchors.margins: -12 }

    PropertyCheckBox {
        id: displayKeysAndBrackets

        text: qsTrc("propertiespanel", "Display brackets, clefs and key signatures in the next measure")
        propertyItem: root.model ? root.model.shouldDisplayKeysAndBrackets : null

        navigation.name: "DisplayKeysAndBracketsCheckBox"
        navigation.panel: root.navigationPanel
        navigation.row: horizontalGapsSection.navigationRowEnd + 1
    }

    PropertyCheckBox {
        text: qsTrc("propertiespanel", "Place frame before instrument names at beginning of system")
        propertyItem: root.model ? root.model.beforeInstrumentNames : null

        navigation.name: "BeforeInstrumentNamesCheckBox"
        navigation.panel: root.navigationPanel
        navigation.row: displayKeysAndBrackets.navigationRowEnd + 1
    }
}
