import QtQuick

import Muse.UiComponents
import MuseScore.Preferences

import "internal"

PreferencesPage {
    id: root

    PracticePreferencesModel {
        id: practiceModel
    }

    Column {
        width: parent.width
        spacing: root.sectionsSpacing

        BaseSection {
            title: qsTrc("preferences", "Practice session")

            CheckBox {
                checked: practiceModel.stopSessionOnPageExit
                text: qsTrc("preferences", "Stop the session when leaving the Practice page")
                onClicked: practiceModel.stopSessionOnPageExit = !checked
            }
        }

        BaseSection {
            title: qsTrc("preferences", "Practice timing (experimental)")

            IncrementalPropertyControlWithTitle {
                navigation.name: "PracticeAudioAlignmentOffset"
                navigation.panel: parent.navigation
                navigation.row: 0
                title: qsTrc("preferences", "Audio alignment offset")
                currentValue: practiceModel.audioAlignmentOffset
                minValue: -200
                maxValue: 200
                measureUnitsSymbol: qsTrc("preferences", "ms")
                onValueEdited: function(value) {
                    practiceModel.audioAlignmentOffset = value
                }
            }

            IncrementalPropertyControlWithTitle {
                navigation.name: "PracticeAccompanimentLookahead"
                navigation.panel: parent.navigation
                navigation.row: 1
                title: qsTrc("preferences", "Accompaniment lookahead")
                currentValue: practiceModel.accompanimentLookahead
                minValue: 0
                maxValue: 500
                measureUnitsSymbol: qsTrc("preferences", "ms")
                onValueEdited: function(value) {
                    practiceModel.accompanimentLookahead = value
                }
            }

            IncrementalPropertyControlWithTitle {
                navigation.name: "PracticeConductorInterval"
                navigation.panel: parent.navigation
                navigation.row: 2
                title: qsTrc("preferences", "Conductor update interval")
                currentValue: practiceModel.conductorInterval
                minValue: 1
                maxValue: 20
                measureUnitsSymbol: qsTrc("preferences", "ms")
                onValueEdited: function(value) {
                    practiceModel.conductorInterval = value
                }
            }

            StyledTextLabel {
                width: parent.width
                text: qsTrc(
                    "preferences",
                    "Positive audio offsets move accompaniment earlier. Changes apply to the next practice session."
                )
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignLeft
            }

            FlatButton {
                navigation.name: "ResetPracticeTiming"
                navigation.panel: parent.navigation
                navigation.row: 3
                text: qsTrc("preferences", "Reset practice timing to defaults")
                onClicked: practiceModel.resetToDefaults()
            }
        }
    }
}
