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

import QtQuick

import Muse.UiComponents

StyledDropdown {
    id: root

    required property int tablatureOption
    required property string instrumentName

    navigation.accessible.name: root.instrumentName + " " + qsTrc("instruments", "notation type")

    model: [
        qsTrc("instruments", "Notation"),
        qsTrc("instruments", "Tablature"),
        qsTrc("instruments", "Tab & notation")
    ]
    currentIndex: Math.max(root.tablatureOption, 0)
    popupFitsContents: true
    leftPadding: 8
    rightPadding: 4
}
