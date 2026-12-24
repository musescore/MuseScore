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

import Muse.Ui
import Muse.UiComponents

import MuseScore.Engraving

Rectangle {

    id: root

    objectName: "DiagnosticEngravingElementsPanel"

    color: ui.theme.backgroundPrimaryColor

    Component.onCompleted: {
        elementsModel.init()
        elementsModel.reload()
    }

    EngravingElementsModel {
        id: elementsModel
    }

    Item {
        id: tools
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 8
        height: childrenRect.height

        FlatButton {
            id: reloadBtn
            text: "Reload"
            onClicked: elementsModel.reload()
        }

        StyledTextLabel {
            id: summaryLabel
            anchors.top: parent.top
            anchors.left: reloadBtn.right
            anchors.right: parent.right
            anchors.leftMargin: 8
            height: 32
            verticalAlignment: Text.AlignTop
            horizontalAlignment: Text.AlignLeft
            text: elementsModel.summary
            visible: true
        }

        FlatButton {
            id: moreBtn
            anchors.right: parent.right
            text: infoLabel.visible ? "Less" : "More"
            onClicked: infoLabel.visible = !infoLabel.visible
        }

        StyledTextLabel {
            id: infoLabel
            anchors.top: reloadBtn.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: visible ? implicitHeight : 0
            verticalAlignment: Text.AlignTop
            horizontalAlignment: Text.AlignLeft
            text: elementsModel.info
            visible: false
        }
    }

    StyledTreeView {
        id: view
        anchors.top: tools.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        model: elementsModel

        delegate: Rectangle {
            id: item

            required property int depth
            required property int row
            required property var itemData

            implicitWidth: view.width
            implicitHeight: 48

            color: item.itemData.color ? item.itemData.color
                                       : (item.row % 2 === 0 ? root.color : ui.theme.backgroundSecondaryColor)

            StyledTextLabel {
                anchors.fill: parent
                anchors.leftMargin: item.depth * 16
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideNone
                text: item.itemData.info
            }

            MouseArea {
                anchors.fill: parent
                onClicked: view.toggleExpanded(item.row)
            }

            FlatButton {
                id: btn1
                anchors.right: selBtn.left
                anchors.rightMargin: 8
                height: 16
                width: 32
                anchors.verticalCenter: parent.verticalCenter
                text: "Btn1"
                onClicked: elementsModel.click1(view.index(item.row, 0))
            }

            FlatButton {
                id: selBtn
                anchors.right: parent.right
                anchors.rightMargin: 8
                height: 16
                width: 32
                anchors.verticalCenter: parent.verticalCenter
                text: item.itemData.selected ? "Unsel" : "Sel"
                onClicked: elementsModel.select(view.index(item.row, 0), !item.itemData.selected)
            }
        }
    }
}
