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
pragma ComponentBehavior: Bound

import QtQuick

import Muse.UiComponents

import "../../../common"
import MuseScore.Inspector

ExpandableBlank {
    id: root

    required property BreathPlaybackModel model

    property int navigationRowEnd: (contentItem as SpinBoxPropertyView).navigationRowEnd

    enabled: model ? !model.isEmpty : false

    title: model ? model.title : ""

    width: parent.width

    contentItemComponent: SpinBoxPropertyView {
        id: pauseTimeSection
        anchors.left: parent.left
        anchors.right: parent.horizontalCenter
        anchors.rightMargin: 2

        navigationName: "Pause time"
        navigationPanel: root.navigation.panel
        navigationRowStart: root.navigation.row + 1

        titleText: qsTrc("inspector", "Pause time")
        propertyItem: root.model ? root.model.pauseTime : null

        minValue: 0.0
        maxValue: 60.0
        measureUnitsSymbol: "s"
    }
}
