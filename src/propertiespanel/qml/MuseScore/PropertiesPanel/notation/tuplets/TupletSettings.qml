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

Column {
    id: root

    required property TupletSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "TupletSettings"

    spacing: 12

    function focusOnFirst() {
        directionSection.focusOnFirst()
    }

    DirectionSection {
        id: directionSection

        propertyItem: root.model ? root.model.directionType : null

        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 1
    }

    FlatRadioButtonGroupPropertyView {
        id: numberTypeSection
        titleText: qsTrc("propertiespanel", "Number type")
        propertyItem: root.model ? root.model.numberType : null

        navigationPanel: root.navigationPanel
        navigationRowStart: directionSection.navigationRowEnd + 1

        model: root.model ? root.model.possibleNumberTypes() : null
    }

    FlatRadioButtonGroupPropertyView {
        id: bracketTypeSection
        titleText: qsTrc("propertiespanel", "Bracket type")
        propertyItem: root.model ? root.model.bracketType : null

        navigationPanel: root.navigationPanel
        navigationRowStart: numberTypeSection.navigationRowEnd + 1

        model: root.model ? root.model.possibleBracketTypes() : null
    }

    SeparatorLine { anchors.margins: -12 }

    SpinBoxPropertyView {
        id: lineThicknessSection
        titleText: qsTrc("propertiespanel", "Line thickness")
        propertyItem: root.model ? root.model.lineThickness : null

        navigationPanel: root.navigationPanel
        navigationRowStart: bracketTypeSection.navigationRowEnd + 1

        minValue: 0.1
        maxValue: 1
        step: 0.1
    }

    ParenthesesSection {
        id: parenthesesSection

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: lineThicknessSection.navigationRowEnd + 1
    }
}
