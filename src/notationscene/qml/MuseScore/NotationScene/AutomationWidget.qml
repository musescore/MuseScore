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

import Muse.Ui
import Muse.UiComponents
import MuseScore.NotationScene

Item {
    id: root

    property var anchorPositionData: null

    visible: widgetModel.isVisible && Boolean(root.anchorPositionData)

    width: button.width
    height: button.height

    x: prv.positionX
    y: prv.positionY

    QtObject {
        id: prv

        property real positionX: 0
        property real positionY: 0

        function updatePosition() {
            if (menuLoader.isMenuOpened || !root.anchorPositionData) {
                return
            }
            prv.positionX = root.anchorPositionData.x
            prv.positionY = root.anchorPositionData.y - root.height
        }
    }

    onAnchorPositionDataChanged: prv.updatePosition()
    onHeightChanged: prv.updatePosition()

    AutomationWidgetModel {
        id: widgetModel
    }

    Component.onCompleted: {
        widgetModel.load()
        prv.updatePosition()
    }

    StyledRectangularShadow {
        anchors.fill: button
        blur: 12
        radius: button.backgroundRadius
    }

    Rectangle {
        anchors.fill: button
        color: ui.theme.backgroundPrimaryColor
        radius: button.backgroundRadius
    }

    FlatButton {
        id: button

        height: 30

        orientation: Qt.Horizontal
        icon: IconCode.AUTOMATION
        text: widgetModel.currentTypeTitle

        accentButton: menuLoader.isMenuOpened

        onClicked: {
            menuLoader.toggleOpened(widgetModel.items, button.width, 0)
        }

        StyledMenuLoader {
            id: menuLoader

            onHandleMenuItem: function(itemId) {
                widgetModel.handleMenuItem(itemId)
            }

            onClosed: prv.updatePosition()
        }
    }
}
