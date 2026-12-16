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

import "internal"

Rectangle {
    id: root

    required property InstrumentsOnScoreListModel instrumentsOnScoreModel

    property bool canSelectMultipleInstruments: true
    property string currentInstrumentId: ""
    readonly property string description: instrumentsModel.selectedInstrument ? instrumentsModel.selectedInstrument.description : ""

    readonly property bool hasSelectedInstruments: root.canSelectMultipleInstruments
                                                   ? root.instrumentsOnScoreModel.count > 0
                                                   : Boolean(instrumentsModel.selectedInstrument)

    property NavigationSection navigationSection: null

    property alias navigation: instrumentsView.navigation
    property bool highlightsNewInstruments: false

    signal submitRequested()

    function instruments() {
        if (root.canSelectMultipleInstruments) {
            return root.instrumentsOnScoreModel.instruments()
        }

        return [ instrumentsModel.selectedInstrument ]
    }

    function currentOrder() {
        if (root.canSelectMultipleInstruments) {
            return root.instrumentsOnScoreModel.currentOrder()
        }

        return undefined
    }

    function focusOnFirst() {
        familyView.focusOnFirst()
    }

    color: ui.theme.backgroundPrimaryColor

    InstrumentListModel {
        id: instrumentsModel

        onFocusRequested: function(groupIndex, instrumentIndex) {
            familyView.scrollToGroup(groupIndex)
            instrumentsView.focusInstrument(instrumentIndex)
        }
    }

    QtObject {
        id: prv

        function addSelectedInstrumentsToScore() {
            scoreListLoader.item.addInstruments(instrumentsModel.selectedInstrumentIdList())
        }
    }

    Component.onCompleted: {
        instrumentsModel.load(root.canSelectMultipleInstruments, root.currentInstrumentId)
    }

    RowLayout {
        anchors.fill: parent

        spacing: 12

        FamilyView {
            id: familyView

            Layout.minimumWidth: 200
            Layout.preferredWidth: root.canSelectMultipleInstruments ? root.width / 5 : 0
            Layout.fillWidth: !root.canSelectMultipleInstruments
            Layout.fillHeight: true

            navigation.section: root.navigationSection
            navigation.order: 2

            genres: instrumentsModel.genres
            groups: instrumentsModel.groups

            currentGenreIndex: instrumentsModel.currentGenreIndex
            currentGroupIndex: instrumentsModel.currentGroupIndex

            onGenreSelected: function(newIndex) {
                instrumentsModel.currentGenreIndex = newIndex
                instrumentsView.clearSearch()
            }

            onGroupSelected: function(newIndex) {
                instrumentsModel.currentGroupIndex = newIndex

                if (instrumentsView.searching) {
                    instrumentsView.clearSearch()
                }

                focusGroupNavigation(newIndex)
            }
        }

        SeparatorLine { orientation: Qt.Vertical }

        InstrumentsView {
            id: instrumentsView

            Layout.minimumWidth: 276
            Layout.preferredWidth: root.canSelectMultipleInstruments ? root.width / 4 : 0
            Layout.fillWidth: !root.canSelectMultipleInstruments
            Layout.fillHeight: true

            navigation.section: root.navigationSection
            navigation.order: 3

            instrumentsModel: instrumentsModel

            onAddSelectedInstrumentsToScoreRequested: {
                if (root.canSelectMultipleInstruments) {
                    prv.addSelectedInstrumentsToScore()
                } else {
                    root.submitRequested()
                }
            }
        }

        Loader {
            id: scoreListLoader

            Layout.fillWidth: true
            Layout.fillHeight: true

            active: root.canSelectMultipleInstruments
            visible: scoreListLoader.active

            sourceComponent: scoreListComp
        }
    }

    Component {
        id: scoreListComp

        RowLayout {
            function addInstruments(instrumentIds) {
                instrumentsOnScoreView.addInstruments(instrumentIds)
            }

            spacing: 12

            SeparatorLine { orientation: Qt.Vertical }

            FlatButton {
                NavigationPanel {
                    id: navSelectPanel
                    name: "SelectPanel"
                    enabled: root.enabled && root.visible
                    section: root.navigationSection
                    order: 4
                }

                navigation.name: "Select"
                navigation.panel: navSelectPanel
                navigation.order: 1

                toolTipTitle: qsTrc("instruments", "Add selected instruments to score")

                Layout.preferredWidth: 30

                enabled: instrumentsModel.hasSelection

                icon: IconCode.ARROW_RIGHT

                onClicked: {
                    prv.addSelectedInstrumentsToScore()
                }
            }

            SeparatorLine { orientation: Qt.Vertical }

            InstrumentsOnScoreView {
                id: instrumentsOnScoreView

                navigation.section: root.navigationSection
                navigation.order: 5

                Layout.fillWidth: true
                Layout.fillHeight: true

                instrumentsOnScoreModel: root.instrumentsOnScoreModel
                highlightsNewInstruments: root.highlightsNewInstruments
            }

            SeparatorLine { orientation: Qt.Vertical }

            Column {
                Layout.preferredWidth: 30
                Layout.alignment: Qt.AlignVCenter

                spacing: 12

                NavigationPanel {
                    id: navUpDownPanel
                    name: "UpDownSelected"
                    enabled: root.enabled && root.visible
                    section: root.navigationSection
                    order: 6
                    direction: NavigationPanel.Vertical
                }

                FlatButton {
                    enabled: root.instrumentsOnScoreModel.isMovingUpAvailable
                    icon: IconCode.ARROW_UP

                    navigation.name: "Up"
                    navigation.panel: navUpDownPanel
                    navigation.row: 1

                    toolTipTitle: qsTrc("instruments", "Move selected instruments up")

                    onClicked: {
                        root.instrumentsOnScoreModel.moveSelectionUp()
                    }
                }

                FlatButton {
                    enabled: root.instrumentsOnScoreModel.isMovingDownAvailable
                    icon: IconCode.ARROW_DOWN

                    navigation.name: "Down"
                    navigation.panel: navUpDownPanel
                    navigation.row: 2

                    toolTipTitle: qsTrc("instruments", "Move selected instruments down")

                    onClicked: {
                        root.instrumentsOnScoreModel.moveSelectionDown()
                    }
                }
            }
        }
    }
}
