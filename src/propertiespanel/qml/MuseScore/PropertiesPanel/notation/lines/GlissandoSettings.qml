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

    required property GlissandoSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "GlissandoSettings"

    spacing: 12

    function focusOnFirst() {
        lineSection.focusOnFirst()
    }

    FlatRadioButtonGroupPropertyView {
        id: lineSection
        titleText: qsTrc("propertiespanel", "Line type")
        propertyItem: root.model ? root.model.lineType : null
        model: root.model ? root.model.possibleLineTypes() : null

        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart
    }

    LineStyleSection {
        id: lineStyleSection

        thickness: root.model ? root.model.thickness : null

        lineStyle: root.model ? root.model.lineStyle : null
        dashLineLength: root.model ? root.model.dashLineLength : null
        dashGapLength: root.model ? root.model.dashGapLength : null

        navigationPanel: root.navigationPanel
        navigationRowStart: lineSection.navigationRowEnd + 1
    }

    SeparatorLine { anchors.margins: -12 }

    PropertyCheckBox {
        id: showTextCheckBox
        text: qsTrc("propertiespanel", "Show text")
        propertyItem: root.model ? root.model.showText : null

        navigation.name: "ShowTextCheckBox"
        navigation.panel: root.navigationPanel
        navigation.row: lineStyleSection.navigationRowEnd + 1
    }

    TextSection {
        id: textSection

        titleText: qsTrc("propertiespanel", "Text")
        propertyItem: root.model ? root.model.text : null

        navigationPanel: root.navigationPanel
        navigationRowStart: showTextCheckBox.navigation.row + 1
    }

    ParenthesesSection {
        id: parenthesesSection

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: textSection.navigationRowEnd + 1
    }
}
