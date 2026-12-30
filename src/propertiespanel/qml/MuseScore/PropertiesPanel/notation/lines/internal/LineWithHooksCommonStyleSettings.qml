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

import Muse.UiComponents
import Muse.Ui
import MuseScore.PropertiesPanel

import "../../../common"

Column {
    id: root

    required property TextLineSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    width: parent.width

    spacing: 12

    Column {
        width: parent.width

        spacing: 6

        PropertyCheckBox {
            text: qsTrc("propertiespanel", "Show line")
            propertyItem: root.model ? root.model.isLineVisible : null

            navigation.name: "ShowLineCheckBox"
            navigation.panel: root.navigationPanel
            navigation.row: root.navigationRowStart + 1
        }

        PropertyCheckBox {
            text: qsTrc("propertiespanel", "Allow diagonal")
            propertyItem: root.model ? root.model.allowDiagonal : null

            navigation.name: "AllowDiagonalCheckBox"
            navigation.panel: root.navigationPanel
            navigation.row: root.navigationRowStart + 2
        }
    }

    HooksAndArrowsSection {
        id: hooksSection

        model: root.model

        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart + 3
    }

    SeparatorLine { anchors.margins: -12; visible: hooksSection.visible }

    LineStyleSection {
        id: lineStyleSection

        thickness: root.model ? root.model.thickness : null

        lineStyle: root.model ? root.model.lineStyle : null
        dashLineLength: root.model ? root.model.dashLineLength : null
        dashGapLength: root.model ? root.model.dashGapLength : null

        navigationPanel: root.navigationPanel
        navigationRowStart: hooksSection.navigationRowEnd + 1
    }

    SeparatorLine { anchors.margins: -12; visible: placementSection.visible || positionSection.visible }

    PlacementSection {
        id: placementSection

        visible: Boolean(propertyItem && propertyItem.isVisible) && !(root.model && root.model.isCenterOnStaffAvailable)

        propertyItem: root.model ? root.model.placement : null
        enabled: root.model ? !root.model.isSystemObjectBelowBottomStaff : null

        navigationPanel: root.navigationPanel
        navigationRowStart: lineStyleSection.navigationRowEnd + 1
    }

    FlatRadioButtonGroupPropertyView {
        id: positionSection

        visible: Boolean(propertyItem && propertyItem.isVisible) && Boolean(root.model && root.model.isCenterOnStaffAvailable)

        titleText: qsTrc("propertiespanel", "Position")
        propertyItem: root.model ? root.model.position : null

        navigationName: "Position"
        navigationPanel: root.navigationPanel
        navigationRowStart: lineStyleSection.navigationRowEnd + 1

        model: [
            { text: qsTrc("propertiespanel", "Above"), value: PropertiesPanelAbstractModel.POSITION_ABOVE },
            { text: qsTrc("propertiespanel", "Center"), value: PropertiesPanelAbstractModel.POSITION_CENTER },
            { text: qsTrc("propertiespanel", "Below"), value: PropertiesPanelAbstractModel.POSITION_BELOW }
        ]
    }

    ParenthesesSection {
        id: parenthesesSection

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: Math.max(placementSection.navigationRowEnd, positionSection.navigationRowEnd) + 1
    }
}
