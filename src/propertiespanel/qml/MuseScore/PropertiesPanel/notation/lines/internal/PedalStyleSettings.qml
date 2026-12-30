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

import "../../../common"

FocusableItem {
    id: root

    required property PedalSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    implicitHeight: contentColumn.height
    width: parent.width

    Column {
        id: contentColumn

        width: parent.width

        spacing: 12

        HooksAndArrowsSection {
            id: hooksSection

            model: root.model
            endHookType: root.model ? root.model.lineType : null

            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart + 1
        }

        PropertyCheckBox {
            id: showLineCheckBox
            visible: root.model && root.model.isChangingLineVisibilityAllowed

            text: qsTrc("propertiespanel", "Make line to asterisk visible")
            propertyItem: root.model ? root.model.isLineVisible : null

            navigation.name: "ShowLineWithRosetteCheckBox"
            navigation.panel: root.navigationPanel
            navigation.row: hooksSection.navigationRowEnd + 1
        }

        SeparatorLine { anchors.margins: -12 }

        LineStyleSection {
            id: lineStyleSection

            thickness: root.model ? root.model.thickness : null

            lineStyle: root.model ? root.model.lineStyle : null
            dashLineLength: root.model ? root.model.dashLineLength : null
            dashGapLength: root.model ? root.model.dashGapLength : null

            navigationPanel: root.navigationPanel
            navigationRowStart: showLineCheckBox.navigation.row + 1
        }

        ParenthesesSection {
            id: parenthesesSection

            propertyItem: root.model ? root.model.parentheses : null

            navigationPanel: root.navigationPanel
            navigationRowStart: lineStyleSection.navigationRowEnd + 1
        }
    }
}
