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

import MuseScore.InstrumentsScene

LayoutPanelCard {
    id: root

    row: -1
    isExpanded: false
    isPressed: true
    hasGroupBackground: false

    background.topLeftRadius: root.cardRadius
    background.topRightRadius: root.cardRadius
    background.bottomLeftRadius: root.cardRadius
    background.bottomRightRadius: root.cardRadius

    opacity: 0.9

    navigation.enabled: false

    StyledRectangularShadow {
        anchors.fill: root.background
        z: -1
    }

    states: [
        State {
            name: "DRAGGED_GROUP"
            when: root.type === LayoutPanelItemType.SHARED_PART

            PropertyChanges {
                target: root.background
                color: ui.blendColors(ui.theme.backgroundPrimaryColor, ui.theme.buttonColor, 0.5)
                opacity: 1
            }
        }
    ]
}
