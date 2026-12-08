/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 */
import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

StyledDialogView {
    id: root

    title: qsTrc("notation", "MIDI Quantization Settings")

    contentWidth: 420
    contentHeight: content.implicitHeight
    margins: 16
    modal: true

    property int tsNum: 4
    property int tsDenom: 4
    property int gridIndex: 2
    property bool allowTriplets: false
    property bool regroupRhythms: true
    property bool deSwing: false
    property bool preserveVelocity: false
    property bool generateDynamics: false
    property int latencyMs: 20
    property int bufSize: 0
    property int smpRate: 0
    property bool showSplitOption: false
    property int splitIndex: 0
    property int voiceModeIndex: 1

    readonly property var gridOptions: [
        { text: qsTrc("notation", "Quarter note (1/4)"), value: 480 },
        { text: qsTrc("notation", "Eighth note (1/8)"), value: 240 },
        { text: qsTrc("notation", "Sixteenth note (1/16)"), value: 120 },
        { text: qsTrc("notation", "Thirty-second note (1/32)"), value: 60 }
    ]

    readonly property var splitOptions: [
        { text: qsTrc("notation", "No split (active staff only)"), value: -1 },
        { text: qsTrc("notation", "F3 (below F3 -> left hand)"), value: 53 },
        { text: qsTrc("notation", "G3 (below G3 -> left hand)"), value: 55 },
        { text: qsTrc("notation", "A3 (below A3 -> left hand)"), value: 57 },
        { text: qsTrc("notation", "B3 (below B3 -> left hand)"), value: 59 },
        { text: qsTrc("notation", "C4 (below C4 -> left hand)"), value: 60 },
        { text: qsTrc("notation", "D4 (below D4 -> left hand)"), value: 62 },
        { text: qsTrc("notation", "E4 (below E4 -> left hand)"), value: 64 }
    ]

    readonly property var voiceOptions: [
        { text: qsTrc("notation", "Auto polyphony (up to 2 voices per staff)"), value: 0 },
        { text: qsTrc("notation", "Chords only (1 voice per staff)"), value: 1 },
        { text: qsTrc("notation", "Overdub into Voice 2 (keep Voice 1)"), value: 2 },
        { text: qsTrc("notation", "Overdub into Voice 3 (keep Voices 1–2)"), value: 3 }
    ]

    property int savedSplitIndex: 5

    Component.onCompleted: {
        savedSplitIndex = splitIndex > 0 ? splitIndex : 5
        if (voiceModeIndex >= 2) {
            splitIndex = 0
        }
    }

    NavigationPanel {
        id: navPanel
        name: "MidiQuantizeNavPanel"
        enabled: Boolean(root.enabled) && Boolean(root.visible)
        section: root.navigationSection
        order: 1
        direction: NavigationPanel.Vertical
    }

    ColumnLayout {
        id: content
        width: parent.width
        spacing: 14

        StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            font: ui.theme.bodyBoldFont
            text: qsTrc("notation", "Time signature: %1/%2").arg(root.tsNum).arg(root.tsDenom)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: gridLabel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTrc("notation", "Smallest note value:")
            }

            StyledDropdown {
                id: gridDropdown
                Layout.preferredWidth: 215
                model: root.gridOptions
                currentIndex: root.gridIndex
                navigation.name: "GridDropdown"
                navigation.panel: navPanel
                navigation.row: 1
                navigation.accessible.name: gridLabel.text + " " + currentText
                onActivated: function(index) { root.gridIndex = index }
            }
        }

        CheckBox {
            id: tripletCheck
            Layout.fillWidth: true
            checked: root.allowTriplets
            text: qsTrc("notation", "Allow triplets (eighth / quarter)")
            navigation.name: "TripletsCheckBox"
            navigation.panel: navPanel
            navigation.row: 2
            navigation.accessible.name: text
            onClicked: { root.allowTriplets = !root.allowTriplets }
        }

        CheckBox {
            id: regroupCheck
            Layout.fillWidth: true
            checked: root.regroupRhythms
            text: qsTrc("notation", "Regroup rhythms (fix beaming & ties)")
            navigation.name: "RegroupCheckBox"
            navigation.panel: navPanel
            navigation.row: 3
            navigation.accessible.name: text
            onClicked: { root.regroupRhythms = !root.regroupRhythms }
        }
        CheckBox {
            Layout.fillWidth: true
            checked: root.deSwing
            text: qsTrc("notation", "Swing input → straight notation")
            navigation.panel: navPanel; navigation.row: 4
            onClicked: { root.deSwing = !root.deSwing }
        }
        CheckBox {
            Layout.fillWidth: true
            checked: root.preserveVelocity
            text: qsTrc("notation", "Preserve recorded MIDI velocity")
            navigation.panel: navPanel; navigation.row: 5
            onClicked: { root.preserveVelocity = !root.preserveVelocity }
        }
        CheckBox {
            Layout.fillWidth: true
            checked: root.generateDynamics
            text: qsTrc("notation", "Generate dynamics & accents from velocity")
            navigation.panel: navPanel; navigation.row: 6
            onClicked: { root.generateDynamics = !root.generateDynamics }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: latencyLabel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.WordWrap
                text: (root.bufSize > 0 && root.smpRate > 0)
                    ? qsTrc("notation", "Audio latency compensation (buffer %1 @ %2 Hz):").arg(root.bufSize).arg(root.smpRate)
                    : qsTrc("notation", "Audio latency compensation:")
            }

            IncrementalPropertyControl {
                id: latencyControl
                Layout.preferredWidth: 110
                currentValue: root.latencyMs
                minValue: 0
                maxValue: 200
                step: 1
                decimals: 0
                measureUnitsSymbol: qsTrc("global", "ms")
                navigation.name: "LatencyControl"
                navigation.panel: navPanel
                navigation.row: 9
                navigation.accessible.name: latencyLabel.text + " " + currentValue + " ms"
                onValueEdited: function(newValue) { root.latencyMs = newValue }
            }
        }

        RowLayout {
            visible: root.showSplitOption
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: splitLabel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTrc("notation", "Hand split point:")
            }

            StyledDropdown {
                id: splitDropdown
                Layout.preferredWidth: 215
                model: root.splitOptions
                currentIndex: root.splitIndex
                navigation.name: "SplitDropdown"
                navigation.panel: navPanel
                navigation.row: 7
                navigation.accessible.name: splitLabel.text + " " + currentText
                onActivated: function(index) {
                    root.splitIndex = index
                    if (index > 0) root.savedSplitIndex = index
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StyledTextLabel {
                id: voiceLabel
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTrc("notation", "Voice mode:")
            }

            StyledDropdown {
                id: voiceDropdown
                Layout.preferredWidth: 215
                model: root.voiceOptions
                currentIndex: root.voiceModeIndex
                navigation.name: "VoiceModeDropdown"
                navigation.panel: navPanel
                navigation.row: 8
                navigation.accessible.name: voiceLabel.text + " " + currentText
                onActivated: function(index) {
                    root.voiceModeIndex = index
                    if (index >= 2) {
                        root.splitIndex = 0
                    } else if (root.savedSplitIndex > 0 && root.splitIndex === 0) {
                        root.splitIndex = root.savedSplitIndex
                    }
                }
            }
        }

        ButtonBox {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Layout.alignment: Qt.AlignRight | Qt.AlignBottom
            buttons: [ ButtonBoxModel.Cancel ]
            navigationPanel.section: root.navigationSection
            navigationPanel.order: 2

            FlatButton {
                text: qsTrc("notation", "Apply & Write Notes")
                buttonRole: ButtonBoxModel.AcceptRole
                buttonId: ButtonBoxModel.Ok
                accentButton: true
                onClicked: {
                    var res = {
                        gridIndex: root.gridIndex,
                        gridTicks: root.gridOptions[root.gridIndex].value,
                        allowTriplets: root.allowTriplets,
                        regroupRhythms: root.regroupRhythms,
                        deSwing: root.deSwing,
                        preserveVelocity: root.preserveVelocity,
                        generateDynamics: root.generateDynamics,
                        latencyMs: root.latencyMs,
                        splitIndex: root.splitIndex,
                        splitPitch: root.showSplitOption ? root.splitOptions[root.splitIndex].value : -1,
                        voiceModeIndex: root.voiceModeIndex,
                        voiceMode: root.voiceOptions[root.voiceModeIndex].value
                    }
                    root.ret = { errcode: 0, value: JSON.stringify(res) }
                    root.hide()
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
