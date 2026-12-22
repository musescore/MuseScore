/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited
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
import QtQuick 2.15
import QtQuick.Layouts 1.15

import Muse.Ui
import Muse.UiComponents
import MuseScore.NotationScene

Item {
    id: root

    property alias navigationSection: navPanel.section
    property int navigationOrderStart: 0

    ImageCapturePanelModel {
        id: panelModel
    }

    NavigationPanel {
        id: navPanel
        name: "ImageCapturePanel"
        direction: NavigationPanel.Horizontal
        order: root.navigationOrderStart
        enabled: root.enabled && root.visible
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        // Header
        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("notation", "Image Capture")
            font: ui.theme.largeBodyFont
            horizontalAlignment: Text.AlignLeft
        }

        SeparatorLine { Layout.fillWidth: true }

        // Capture mode toggle
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: captureModeLabel
                text: qsTrc("notation", "Capture mode:")
                horizontalAlignment: Text.AlignLeft
            }

            Item { Layout.fillWidth: true }

            ToggleButton {
                id: captureModeToggle

                checked: panelModel.captureModeEnabled

                navigation.panel: navPanel
                navigation.order: 1
                navigation.accessible.name: captureModeLabel.text

                onToggled: {
                    panelModel.captureModeEnabled = !panelModel.captureModeEnabled
                }
            }
        }

        StyledTextLabel {
            Layout.fillWidth: true
            visible: panelModel.captureModeEnabled && !panelModel.hasCapture
            text: panelModel.noteInputMode
                  ? qsTrc("notation", "Exit note input (Esc), then Shift+drag from an empty spot to select a region")
                  : qsTrc("notation", "Shift+drag from an empty spot on the score to select a region")
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }

        // Format selection
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: formatLabel
                text: qsTrc("notation", "Format:")
                horizontalAlignment: Text.AlignLeft
            }

            Item { Layout.fillWidth: true }

            StyledDropdown {
                id: formatDropdown

                Layout.preferredWidth: 100

                navigation.panel: navPanel
                navigation.order: 2
                navigation.accessible.name: formatLabel.text + " " + currentText

                model: [
                    { text: "PNG", value: "png" },
                    { text: "SVG", value: "svg" }
                ]

                currentIndex: panelModel.exportFormatIndex

                onActivated: function(index, value) {
                    panelModel.exportFormatIndex = index
                }
            }
        }

        // Export button
        FlatButton {
            id: exportButton

            Layout.fillWidth: true

            text: panelModel.exportButtonText
            enabled: panelModel.hasCapture

            navigation.panel: navPanel
            navigation.order: 3

            onClicked: {
                panelModel.exportCapture()
            }
        }

        // Spacer
        Item {
            Layout.fillHeight: true
        }
    }
}
