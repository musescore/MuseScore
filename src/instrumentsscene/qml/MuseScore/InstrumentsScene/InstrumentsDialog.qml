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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.InstrumentsScene

StyledDialogView {
    id: root

    property bool canSelectMultipleInstruments: true
    property string currentInstrumentId: ""

    contentHeight: 500
    contentWidth: root.canSelectMultipleInstruments ? 900 : 600
    margins: 12

    title: canSelectMultipleInstruments ? qsTrc("instruments", "Add or remove instruments") :
                                          qsTrc("instruments", "Select instrument")

    onNavigationActivateRequested: {
        instrumentsPage.focusOnFirst()
    }

    function submit() {
        var result = {}
        result["instruments"] = instrumentsPage.instruments()
        result["scoreOrder"] = instrumentsPage.currentOrder()

        root.ret = { errcode: 0, value: result }
        root.hide()
    }

    Component.onCompleted: {
        if (root.canSelectMultipleInstruments) {
            theInstrumentsOnScoreModel.load()
        }
    }

    InstrumentsOnScoreListModel {
        id: theInstrumentsOnScoreModel
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 20

        ChooseInstrumentsPage {
            id: instrumentsPage

            Layout.fillWidth: true
            Layout.fillHeight: true

            canSelectMultipleInstruments: root.canSelectMultipleInstruments
            currentInstrumentId: root.currentInstrumentId
            highlightsNewInstruments: true

            navigationSection: root.navigationSection

            onSubmitRequested: {
                root.submit()
            }

            instrumentsOnScoreModel: theInstrumentsOnScoreModel
        }

        RowLayout {
            spacing: 12

            StyledTextLabel {
                id: descriptionLabel
                text: instrumentsPage.description
                displayTruncatedTextOnHover: true

                Layout.fillWidth: true
                Layout.maximumHeight: buttonBox.height

                font: ui.theme.bodyFont
                opacity: 0.7
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }

            ButtonBox {
                id: buttonBox

                Layout.preferredWidth: implicitWidth

                buttons: [ ButtonBoxModel.Cancel ]

                navigationPanel.section: root.navigationSection
                navigationPanel.order: 100

                FlatButton {
                    text: qsTrc("global", "OK")
                    navigation.name: "OK"
                    buttonRole: ButtonBoxModel.AcceptRole
                    buttonId: ButtonBoxModel.Ok
                    enabled: instrumentsPage.hasSelectedInstruments
                    accentButton: true

                    onClicked: {
                        root.submit()
                    }
                }

                onStandardButtonClicked: function(buttonId) {
                    if (buttonId === ButtonBoxModel.Cancel) {
                        root.reject()
                    }
                }
            }
        }
    }
}
