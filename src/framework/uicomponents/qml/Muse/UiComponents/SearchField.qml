/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

TextInputField {
    id: root

    property string searchText: currentText

    onTextChanged: function(newTextValue) {
        searchText = newTextValue.trim()
    }

    // Local patch (web/android): scale the search field with the UI font.
    width: Math.round(220 * ui.theme.uiScale)

    hint: qsTrc("ui", "Search")
    hintIcon: IconCode.SEARCH

    accessible.name: hint

    clearTextButtonVisible: Boolean(searchText) ?? false
}
