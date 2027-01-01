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

Column {
    id: root

    property alias offset: offsets.propertyItem

    property bool isSnappedToGrid: false
    property bool isFreezePlacementAvailable: true
    property string freezePlacementShortcut: ""
    property alias isVerticalOffsetAvailable: offsets.isVerticalOffsetAvailable
    property alias measurementUnits: offsets.measurementUnits

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 0
    property int navigationRowEnd: configureGridButton.navigation.row

    signal snapToGridToggled(var snap)
    signal configureGridRequested()
    
    signal freezeCurrentPlacementRequested()

    height: implicitHeight
    width: parent.width

    spacing: 12

    OffsetSection {
        id: offsets

        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart
    }

    FlatButton {
        id: freezePlacementButton
        width: parent.width

        enabled: root.isFreezePlacementAvailable

        navigation.name: "Freeze current placement"
        navigation.panel: root.navigationPanel
        navigation.row: offsets.navigationRowEnd + 1

        text: qsTrc("propertiespanel", "Freeze current placement")

        toolTipTitle: qsTrc("propertiespanel", "Freeze current placement")
        toolTipDescription: qsTrc("propertiespanel", "Turn off auto-place and freeze the selection’s current drawn position relative to the item’s anchor point.")
        toolTipShortcut: root.freezePlacementShortcut

        onClicked: {
            root.freezeCurrentPlacementRequested()
        }
    }

    CheckBox {
        id: snapToGridCheckbox
        width: parent.width

        navigation.name: "Snap to grid"
        navigation.panel: root.navigationPanel
        navigation.row: freezePlacementButton.navigation.row + 1

        text: qsTrc("propertiespanel", "Snap to grid")

        checked: isSnappedToGrid

        onClicked: {
            root.snapToGridToggled(!checked)
        }
    }

    FlatButton {
        id: configureGridButton
        width: parent.width

        navigation.name: "Configure grid"
        navigation.panel: root.navigationPanel
        navigation.row: snapToGridCheckbox.navigation.row + 1

        text: qsTrc("propertiespanel", "Configure grid")

        visible: snapToGridCheckbox.checked

        onClicked: {
            root.configureGridRequested()
        }
    }
}
