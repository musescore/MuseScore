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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

RowLayout {
    id: root

    required property string title
    required property bool isItemVisible
    required property bool isLinked
    required property string linkDescription
    required property int depth
    required property bool isEnabled
    required property bool useVisibilityButton

    required property NavigationPanel navigationPanel
    required property int navigationRow

    signal visibilityToggled(bool visible)

    spacing: 2

    VisibilityBox {
        Layout.alignment: Qt.AlignLeft
        Layout.preferredWidth: width

        visible: root.useVisibilityButton
        enabled: root.isEnabled
        isVisible: root.isItemVisible

        objectName: "VisibleBtn"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRow
        navigation.column: 1

        onVisibleToggled: {
            root.visibilityToggled(!root.isItemVisible)
        }
    }

    // In place of the expand button, so the name lines up with the instrument's
    Item {
        Layout.preferredWidth: ui.theme.defaultButtonSize
        Layout.fillHeight: true
        Layout.leftMargin: 12 * root.depth

        FlatButton {
            id: linkButton

            anchors.fill: parent

            visible: root.isLinked

            objectName: "LinkBtn"
            navigation.panel: root.navigationPanel
            navigation.row: root.navigationRow
            navigation.column: 2 // the expand button's column, free for staves

            transparent: true
            icon: IconCode.LINK

            toolTipTitle: qsTrc("layoutpanel", "Linked staff")
            toolTipDescription: root.linkDescription

            // Pressing hides the hover tooltip
            onClicked: {
                ui.tooltip.show(linkButton, linkButton.toolTipTitle, linkButton.toolTipDescription)
            }
        }
    }

    StyledTextLabel {
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 8

        text: root.title
        horizontalAlignment: Text.AlignLeft
        opacity: root.isItemVisible ? 1 : 0.75
    }
}
