/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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
import QtQuick.Controls

import Muse.Ui
import Muse.UiComponents

GroupBox {
    id: root

    // Local patch (web/android): scale the group box frame with the UI font.
    padding: Math.round(12 * ui.theme.uiScale)
    spacing: Math.round(4 * ui.theme.uiScale)

    background: Rectangle {
        y: root.label && root.label.visible
           ? root.topInset + root.implicitLabelHeight + root.spacing
           : root.topInset

        height: root.height - y

        color: ui.theme.backgroundPrimaryColor
        border.color: ui.theme.strokeColor
        radius: Math.round(3 * ui.theme.uiScale)
    }

    label: StyledTextLabel {
        visible: !isEmpty
        x: root.leftInset
        y: root.topInset
        width: Math.min(root.availableWidth, implicitWidth)
        text: root.title
        horizontalAlignment: Text.AlignLeft
        elide: Text.ElideRight
    }
}
