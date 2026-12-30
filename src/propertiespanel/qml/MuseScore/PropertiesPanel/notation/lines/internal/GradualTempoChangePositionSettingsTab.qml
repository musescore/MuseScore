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

    required property GradualTempoChangeSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    implicitHeight: contentColumn.height
    width: parent.width

    Column {
        id: contentColumn

        width: parent.width

        spacing: 12

        PlacementSection {
            id: placementSection

            propertyItem: root.model ? root.model.placement : null
            enabled: root.model ? !root.model.isSystemObjectBelowBottomStaff : false

            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }

        CheckBoxPropertyView {
            id: avoidRehearsalMarks

            navigationName: "Avoid rehearsal marks"
            navigationPanel: root.navigationPanel
            navigationRowStart: placementSection.navigationRowEnd + 1

            titleText: qsTrc("propertiespanel", "Avoid rehearsal marks")
            propertyItem: root.model ? root.model.avoidRehearsalMarks : null
        }

        SeparatorLine {
            anchors.margins: -12
        }

        StyledTextLabel {
            width: parent.width
            text: qsTrc("propertiespanel", "Alignment with adjacent tempo text")
            horizontalAlignment: Text.AlignLeft
        }

        PropertyCheckBox {
            id: snapAfter
            text: qsTrc("propertiespanel", "Snap to next")
            propertyItem: root.model ? root.model.snapAfter : null

            navigation.panel: root.navigationPanel
            navigation.row: avoidRehearsalMarks.navigationRowEnd + 1
        }
    }
}
