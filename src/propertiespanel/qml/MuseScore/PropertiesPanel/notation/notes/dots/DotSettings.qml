/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

import Muse.Ui
import Muse.UiComponents
import MuseScore.PropertiesPanel

FocusableItem {
    id: root

    width: parent.width
    implicitHeight: contentColumn.implicitHeight

    required property DotSettingsModel dotModel

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    Column {
        id: contentColumn

        width: root.width
        spacing: 12

        ParenthesesSection {
            id: dotParentheses

            propertyItem: root.dotModel ? root.dotModel.parentheses : null

            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart + 1
        }

        FlatRadioButtonGroupPropertyView {
            id: dotPositionView

            titleText: qsTrc("propertiespanel", "Position")
            propertyItem: root.dotModel ? root.dotModel.dotPosition : null

            navigationName: "DotPosition"
            navigationPanel: root.navigationPanel
            navigationRowStart: dotParentheses.navigationRowEnd + 1

            model: [
                { text: qsTrc("propertiespanel", "Auto"), value: NoteHead.DOT_POSITION_AUTO, title: qsTrc("propertiespanel", "Auto", "augmentation dot position") },
                { iconCode: IconCode.DOT_BELOW_LINE, value: NoteHead.DOT_POSITION_DOWN, title: qsTrc("propertiespanel", "Down", "augmentation dot position") },
                { iconCode: IconCode.DOT_ABOVE_LINE, value: NoteHead.DOT_POSITION_UP, title: qsTrc("propertiespanel", "Up", "augmentation dot position") }
            ]
        }
    }
}
