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

    required property TempoSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "TempoSettings"

    spacing: 12

    function focusOnFirst() {
        followWrittenTempoCheckbox.navigation.requestActive()
    }

    PropertyCheckBox {
        id: followWrittenTempoCheckbox
        text: qsTrc("propertiespanel", "Follow written tempo")
        propertyItem: root.model ? root.model.followText : null

        navigation.name: "FollowCheckBox"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRowStart + 1
    }

    SpinBoxPropertyView {
        id: overrideTempo
        titleText: qsTrc("propertiespanel", "Override written tempo")
        propertyItem: root.model ? root.model.tempo : null
        enabled: root.model ? !root.model.isEmpty && !followWrittenTempoCheckbox.checked : false

        measureUnitsSymbol: qsTrc("propertiespanel", "BPM")

        navigationName: "Override"
        navigationPanel: root.navigationPanel
        navigationRowStart: followWrittenTempoCheckbox.navigation.row + 1
    }

    CheckBoxPropertyView {
        navigationName: "Avoid rehearsal marks"
        navigationPanel: root.navigationPanel
        navigationRowStart: overrideTempo.navigationRowEnd + 1

        titleText: qsTrc("propertiespanel", "Avoid rehearsal marks")
        propertyItem: root.model ? root.model.avoidRehearsalMarks : null
    }
}
