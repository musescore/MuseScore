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

BaseSection {
    id: root

    title: qsTrc("preferences", "Advanced options")

    property var tables: null
    property string brailleTable: ""

    property var directions: null
    property int intervalDirection: -1

    property var barsToShowOptions: null
    property int barsToShow: 1

    property var barAlignmentOptions: null
    property int barAlignment: 0
	property bool showMeasureNumbers: true

    signal brailleTableChangeRequested(string table)
    signal intervalDirectionChangeRequested(int direction)
    signal barsToShowChangeRequested(int value)
    signal barAlignmentChangeRequested(int value)
	signal showMeasureNumbersChangeRequested(bool value)

    ComboBoxWithTitle {
        title: qsTrc("preferences", "Braille table for lyrics")
        columnWidth: root.columnWidth

        currentIndex: indexOfValue(root.brailleTable)
        model: root.tables

        navigationName: "BrailleTableBox"
        navigationPanel: root.navigation
        navigationRow: 1

        onValueEdited: function(newIndex, newValue) {
            root.brailleTableChangeRequested(newValue);
        }
    }

    ComboBoxWithTitle {
        title: qsTrc("preferences", "Interval direction")
        columnWidth: root.columnWidth

        currentIndex: indexOfValue(root.intervalDirection)
        model: root.directions

        navigationName: "IntervalDirectionBox"
        navigationPanel: root.navigation
        navigationRow: 2

        onValueEdited: function(newIndex, newValue) {
            root.intervalDirectionChangeRequested(newValue);
        }
    }

    ComboBoxWithTitle {
        title: qsTrc("preferences", "Bars to show")
        columnWidth: root.columnWidth

        currentIndex: indexOfValue(root.barsToShow)
        model: root.barsToShowOptions

        navigationName: "BarsToShowBox"
        navigationPanel: root.navigation
        navigationRow: 3

        onValueEdited: function(newIndex, newValue) {
            root.barsToShowChangeRequested(newValue);
        }
    }

    ComboBoxWithTitle {
        title: qsTrc("preferences", "Bar alignment")
        columnWidth: root.columnWidth

        currentIndex: indexOfValue(root.barAlignment)
        model: root.barAlignmentOptions

        navigationName: "BarAlignmentBox"
        navigationPanel: root.navigation
        navigationRow: 4

        onValueEdited: function(newIndex, newValue) {
            root.barAlignmentChangeRequested(newValue);
        }
    }

	CheckBox {
		width: parent.width
		text: qsTrc("preferences", "Show measure numbers")
		checked: root.showMeasureNumbers

		navigation.name: "ShowMeasureNumbersBox"
		navigation.panel: root.navigation
		navigation.row: 5

		onClicked: root.showMeasureNumbersChangeRequested(!checked)
	}

	StyledTextLabel {
		width: parent.width
		text: qsTrc("preferences", "Bar alignment applies to the braille panel and BRF export. Section-by-section gives each staff in full after a heading with section number, measure range and available print references. Route to either end of the range to select that measure. Show measure numbers also controls these headings. One-bar display keeps a single measure number. Page Up and Page Down move between groups.")
		horizontalAlignment: Qt.AlignLeft
		wrapMode: Text.WordWrap
	}
}
