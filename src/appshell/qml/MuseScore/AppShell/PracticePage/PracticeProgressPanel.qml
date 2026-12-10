/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 */
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell

Item {
    id: root

    required property PracticePanelModel practiceModel

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 16

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell", "Current target")
            font: ui.theme.bodyBoldFont
            horizontalAlignment: Text.AlignLeft
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: root.practiceModel.expectedTargetText
            font.pixelSize: 36
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignLeft
        }

        StyledTextLabel {
            Layout.fillWidth: true
            visible: root.practiceModel.feedbackMessage.length > 0
            text: root.practiceModel.feedbackMessage
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignLeft
        }

        SeparatorLine {}

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell", "Correct targets: %1").arg(root.practiceModel.correctTargets)
            horizontalAlignment: Text.AlignLeft
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell", "Incorrect notes: %1").arg(root.practiceModel.incorrectNotes)
            horizontalAlignment: Text.AlignLeft
        }

        StyledTextLabel {
            Layout.fillWidth: true
            visible: root.practiceModel.startOccurrenceCount > 1
            text: qsTrc("appshell", "Start pass: %1 of %2")
                .arg(root.practiceModel.startOccurrenceIndex + 1)
                .arg(root.practiceModel.startOccurrenceCount)
            horizontalAlignment: Text.AlignLeft
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell", "MIDI: %1").arg(root.practiceModel.midiInputDeviceName)
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignLeft
        }

        Item { Layout.fillHeight: true }
    }
}
