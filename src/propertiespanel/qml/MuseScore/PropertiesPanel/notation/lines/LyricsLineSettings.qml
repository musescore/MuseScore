/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

    required property LyricsLineSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "LyricsLineSettings"

    spacing: 12

    function focusOnFirst() {
        thicknessSection.focusOnFirst()
    }

    SpinBoxPropertyView {
        id: thicknessSection

        titleText: qsTrc("propertiespanel", "Thickness")
        propertyItem: model ? model.thickness : null

        step: 0.01
        maxValue: 10.00
        minValue: 0.01
        decimals: 2

        navigationName: "Thickness"
        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart
    }

    SpinBoxPropertyView {
        id: setVerse
        titleText: qsTrc("propertiespanel", "Set to verse")
        propertyItem: root.model ? root.model.verse : null

        visible: root.model ? root.model.isPartialLyricsLine : false

        decimals: 0
        step: 1
        minValue: 1

        navigationName: "Verse"
        navigationPanel: root.navigationPanel
        navigationRowStart: thicknessSection.navigationRowEnd + 1
    }

    CenterBetweenStavesSection {
        id: centerStavesSection

        isApplicable: root.model && root.model.isPartialLyricsLine && root.model.isStaveCenteringApplicable
        isAvailable: root.model && root.model.isStaveCenteringAvailable

        propertyItem: root.model ? root.model.centerBetweenStaves : null

        navigationPanel: root.navigationPanel
        navigationRowStart: setVerse.navigationRowEnd + 1
    }

    PlacementSection {
        id: placementSection

        visible: root.model ? root.model.isPartialLyricsLine : false

        propertyItem: root.model ? root.model.placement : null

        navigationPanel: root.navigationPanel
        navigationRowStart: centerStavesSection.navigationRowEnd + 1
    }

    ParenthesesSection {
        id: parenthesesSection

        propertyItem: root.model ? root.model.parentheses : null

        navigationPanel: root.navigationPanel
        navigationRowStart: placementSection.navigationRowEnd + 1
    }
}
