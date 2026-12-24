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

RowLayout {
    id: root

    property string title: ""
    property bool isItemVisible: false
    property var linkIndicator: ({})
    property string linkDescription: ""
    required property bool canChangeVisibility

    required property NavigationPanel navigationPanel
    required property int navigationRow

    signal visibilityToggled(bool visible)

    spacing: 2

    VisibilityBox {
        enabled: root.canChangeVisibility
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
        id: linkCell

        readonly property int iconGap: 10 // between the line and the middle of the icon

        Layout.preferredWidth: ui.theme.defaultButtonSize
        Layout.fillHeight: true

        Loader {
            anchors.fill: linkCell

            active: Boolean(root.linkIndicator.up || root.linkIndicator.down || root.linkIndicator.showsIcon)

            sourceComponent: Item {
                id: linkContent

                Rectangle {
                    anchors.horizontalCenter: linkContent.horizontalCenter
                    y: 0
                    width: 1
                    height: linkCell.height / 2 - (root.linkIndicator.showsIcon ? linkCell.iconGap : 0)

                    visible: root.linkIndicator.up ?? false
                    color: ui.theme.fontPrimaryColor
                    opacity: 0.5
                }

                Rectangle {
                    id: lineDown

                    anchors.horizontalCenter: linkContent.horizontalCenter
                    y: linkCell.height / 2 + (root.linkIndicator.showsIcon ? linkCell.iconGap : 0)
                    width: 1
                    height: linkCell.height - lineDown.y

                    visible: root.linkIndicator.down ?? false
                    color: ui.theme.fontPrimaryColor
                    opacity: 0.5
                }

                FlatButton {
                    id: linkButton

                    anchors.fill: linkContent

                    visible: root.linkIndicator.showsIcon ?? false
                    opacity: root.linkIndicator.dimmed ? 0.3 : 1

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
        }
    }

    StyledTextLabel {
        Layout.fillWidth: true
        Layout.leftMargin: 2 // the instrument title's 4px after the chevron
        Layout.rightMargin: 8

        text: root.title
        horizontalAlignment: Text.AlignLeft
        opacity: root.isItemVisible ? 1 : 0.7
    }
}
