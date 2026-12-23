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

import MuseScore.NotationScene
import Muse.Ui
import Muse.UiComponents

StyledFlickable {
    id: root

    contentWidth: Math.max(contentLayout.implicitWidth, root.width)
    contentHeight: contentLayout.implicitHeight

    ParenthesesPageModel {
        id: pageModel
    }

    QtObject {
        id: prv

        readonly property int styleButtonWidth: 106
        readonly property int styleButtonHeight: 70
        readonly property int styleColumnSpacing: 12

        readonly property var categoryItems: [
            pageModel.styleNotesAndRests,
            pageModel.styleAccidentals,
            pageModel.styleArticulations,
            pageModel.styleDynamics,
            pageModel.styleTempoAndExpression,
            pageModel.styleLinesAndSlurs,
            pageModel.styleClefsSignaturesAndBarlines,
            pageModel.styleChordSymbolsAndFretboards,
            pageModel.styleOther
        ]

        function allCategoriesEqual(targetStyle: int): bool {
            let result = true
            for (const item of prv.categoryItems) {
                if (!item || item.value !== targetStyle) {
                    result = false
                }
            }
            return result
        }

        function anyCategoryNonDefault(): bool {
            let result = false
            for (const item of prv.categoryItems) {
                if (item && !item.isDefault) {
                    result = true
                }
            }
            return result
        }
    }

    ColumnLayout {
        id: contentLayout
        width: parent.width
        spacing: 12

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "Style")

            ColumnLayout {
                width: parent.width
                spacing: 12

                RowLayout {
                    spacing: prv.styleColumnSpacing

                    FlatRadioButton {
                        id: masterRoundButton

                        Layout.preferredWidth: prv.styleButtonWidth
                        Layout.preferredHeight: prv.styleButtonHeight

                        autoExclusive: false

                        navigation.accessible.name: qsTrc("notation/editstyle/parentheses", "Parentheses")

                        Binding {
                            target: masterRoundButton
                            property: "checked"
                            value: prv.allCategoriesEqual(ParenthesesPageModel.STYLE_PARENTHESIS)
                        }

                        onToggled: {
                            if (!prv.allCategoriesEqual(ParenthesesPageModel.STYLE_PARENTHESIS)) {
                                pageModel.setAllCategoryStyles(ParenthesesPageModel.STYLE_PARENTHESIS)
                            }
                            masterRoundButton.checked = prv.allCategoriesEqual(ParenthesesPageModel.STYLE_PARENTHESIS)
                        }

                        Column {
                            anchors.centerIn: parent
                            spacing: 8

                            StyledIconLabel {
                                anchors.horizontalCenter: parent.horizontalCenter
                                iconCode: IconCode.BRACKET_PARENTHESES
                                font.pixelSize: 32
                            }

                            StyledTextLabel {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTrc("notation/editstyle/parentheses", "Parentheses")
                            }
                        }
                    }

                    FlatRadioButton {
                        id: masterBracketButton

                        Layout.preferredWidth: prv.styleButtonWidth
                        Layout.preferredHeight: prv.styleButtonHeight

                        autoExclusive: false

                        navigation.accessible.name: qsTrc("notation/editstyle/parentheses", "Brackets")

                        Binding {
                            target: masterBracketButton
                            property: "checked"
                            value: prv.allCategoriesEqual(ParenthesesPageModel.STYLE_BRACKET)
                        }

                        onToggled: {
                            if (!prv.allCategoriesEqual(ParenthesesPageModel.STYLE_BRACKET)) {
                                pageModel.setAllCategoryStyles(ParenthesesPageModel.STYLE_BRACKET)
                            }
                            masterBracketButton.checked = prv.allCategoriesEqual(ParenthesesPageModel.STYLE_BRACKET)
                        }

                        Column {
                            anchors.centerIn: parent
                            spacing: 8

                            StyledIconLabel {
                                anchors.horizontalCenter: parent.horizontalCenter
                                iconCode: IconCode.BRACKET_PARENTHESES_SQUARE
                                font.pixelSize: 32
                            }

                            StyledTextLabel {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: qsTrc("notation/editstyle/parentheses", "Brackets")
                            }
                        }
                    }

                    FlatButton {
                        Layout.alignment: Qt.AlignVCenter
                        icon: IconCode.UNDO
                        transparent: true
                        toolTipTitle: qsTrc("global", "Reset to default")
                        enabled: prv.anyCategoryNonDefault()
                        onClicked: {
                            pageModel.resetAllCategoryStyles()
                        }
                    }
                }

                ExpandableBlank {
                    Layout.fillWidth: true
                    isExpanded: false
                    title: qsTrc("notation/editstyle/parentheses", "Advanced settings")

                    contentItemComponent: ColumnLayout {
                        spacing: 8

                        Repeater {
                            model: [
                                { label: qsTrc("notation/editstyle/parentheses", "Notes & rests"), styleItem: pageModel.styleNotesAndRests },
                                { label: qsTrc("notation/editstyle/parentheses", "Accidentals"), styleItem: pageModel.styleAccidentals },
                                { label: qsTrc("notation/editstyle/parentheses", "Articulations, ornaments & fermatas"), styleItem: pageModel.styleArticulations },
                                { label: qsTrc("notation/editstyle/parentheses", "Dynamics"), styleItem: pageModel.styleDynamics },
                                { label: qsTrc("notation/editstyle/parentheses", "Tempo & expression text"), styleItem: pageModel.styleTempoAndExpression },
                                { label: qsTrc("notation/editstyle/parentheses", "Lines & slurs"), styleItem: pageModel.styleLinesAndSlurs },
                                { label: qsTrc("notation/editstyle/parentheses", "Clefs, key & time signatures, barlines"), styleItem: pageModel.styleClefsSignaturesAndBarlines },
                                { label: qsTrc("notation/editstyle/parentheses", "Chord symbols & fretboard diagrams"), styleItem: pageModel.styleChordSymbolsAndFretboards },
                                { label: qsTrc("notation/editstyle/parentheses", "Other elements"), styleItem: pageModel.styleOther }
                            ]

                            delegate: RowLayout {
                                id: categoryRow
                                required property var modelData

                                Layout.fillWidth: true
                                spacing: prv.styleColumnSpacing

                                Item {
                                    Layout.preferredWidth: prv.styleButtonWidth
                                    Layout.preferredHeight: 24

                                    RoundedRadioButton {
                                        id: rowRoundRadio

                                        anchors.centerIn: parent

                                        autoExclusive: false

                                        navigation.accessible.name: categoryRow.modelData.label + " - " + qsTrc("notation/editstyle/parentheses", "Parentheses")

                                        Binding {
                                            target: rowRoundRadio
                                            property: "checked"
                                            value: categoryRow.modelData.styleItem.value === ParenthesesPageModel.STYLE_PARENTHESIS
                                        }

                                        onToggled: {
                                            if (categoryRow.modelData.styleItem.value !== ParenthesesPageModel.STYLE_PARENTHESIS) {
                                                categoryRow.modelData.styleItem.value = ParenthesesPageModel.STYLE_PARENTHESIS
                                            }
                                            rowRoundRadio.checked = true
                                        }
                                    }
                                }

                                Item {
                                    Layout.preferredWidth: prv.styleButtonWidth
                                    Layout.preferredHeight: 24

                                    RoundedRadioButton {
                                        id: rowBracketRadio

                                        anchors.centerIn: parent

                                        autoExclusive: false

                                        navigation.accessible.name: categoryRow.modelData.label + " - " + qsTrc("notation/editstyle/parentheses", "Brackets")

                                        Binding {
                                            target: rowBracketRadio
                                            property: "checked"
                                            value: categoryRow.modelData.styleItem.value === ParenthesesPageModel.STYLE_BRACKET
                                        }

                                        onToggled: {
                                            if (categoryRow.modelData.styleItem.value !== ParenthesesPageModel.STYLE_BRACKET) {
                                                categoryRow.modelData.styleItem.value = ParenthesesPageModel.STYLE_BRACKET
                                            }
                                            rowBracketRadio.checked = true
                                        }
                                    }
                                }

                                StyledTextLabel {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignLeft
                                    wrapMode: Text.WordWrap
                                    text: categoryRow.modelData.label
                                }

                                StyleResetButton {
                                    styleItem: categoryRow.modelData.styleItem
                                }
                            }
                        }
                    }
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "Spacing")

            GridLayout {
                columns: 3
                columnSpacing: 8
                rowSpacing: 8

                StyledTextLabel {
                    text: qsTrc("notation/editstyle/parentheses", "Inner padding:")
                    horizontalAlignment: Text.AlignLeft
                }

                IncrementalPropertyControl {
                    Layout.preferredWidth: 80
                    currentValue: pageModel.internalPadding.value
                    minValue: 0.0
                    maxValue: 99.99
                    step: 0.05
                    decimals: 2
                    measureUnitsSymbol: qsTrc("global", "sp")
                    onValueEdited: function(newValue) {
                        pageModel.internalPadding.value = newValue
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.internalPadding
                }

                StyledTextLabel {
                    text: qsTrc("notation/editstyle/parentheses", "Outer padding:")
                    horizontalAlignment: Text.AlignLeft
                }

                IncrementalPropertyControl {
                    Layout.preferredWidth: 80
                    currentValue: pageModel.externalPadding.value
                    minValue: 0.0
                    maxValue: 99.99
                    step: 0.05
                    decimals: 2
                    measureUnitsSymbol: qsTrc("global", "sp")
                    onValueEdited: function(newValue) {
                        pageModel.externalPadding.value = newValue
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.externalPadding
                }

                StyledTextLabel {
                    text: qsTrc("notation/editstyle/parentheses", "Vertical overhang:")
                    horizontalAlignment: Text.AlignLeft
                }

                IncrementalPropertyControl {
                    Layout.preferredWidth: 80
                    currentValue: pageModel.verticalExtension.value
                    minValue: 0.0
                    maxValue: 99.99
                    step: 0.05
                    decimals: 2
                    measureUnitsSymbol: qsTrc("global", "sp")
                    onValueEdited: function(newValue) {
                        pageModel.verticalExtension.value = newValue
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.verticalExtension
                }

                StyledTextLabel {
                    text: qsTrc("notation/editstyle/parentheses", "Minimum height:")
                    horizontalAlignment: Text.AlignLeft
                }

                IncrementalPropertyControl {
                    Layout.preferredWidth: 80
                    currentValue: pageModel.minHeight.value
                    minValue: 0.25
                    maxValue: 99.99
                    step: 0.05
                    decimals: 2
                    measureUnitsSymbol: qsTrc("global", "sp")
                    onValueEdited: function(newValue) {
                        pageModel.minHeight.value = newValue
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.minHeight
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "Shape")

            ColumnLayout {
                width: parent.width
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    StyledGroupBox {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        title: qsTrc("notation/editstyle/parentheses", "Parentheses")

                        GridLayout {
                            width: parent.width
                            columns: 3
                            columnSpacing: 8
                            rowSpacing: 8

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("notation/editstyle/parentheses", "Middle line thickness:")
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.WordWrap
                            }

                            IncrementalPropertyControl {
                                Layout.preferredWidth: 80
                                currentValue: pageModel.midWidth.value
                                minValue: 0.01
                                maxValue: 99.99
                                step: 0.01
                                decimals: 2
                                measureUnitsSymbol: qsTrc("global", "sp")
                                onValueEdited: function(newValue) {
                                    pageModel.midWidth.value = newValue
                                }
                            }

                            StyleResetButton {
                                styleItem: pageModel.midWidth
                            }

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("notation/editstyle/parentheses", "End line thickness:")
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.WordWrap
                            }

                            IncrementalPropertyControl {
                                Layout.preferredWidth: 80
                                currentValue: pageModel.endWidth.value
                                minValue: 0.01
                                maxValue: 99.99
                                step: 0.01
                                decimals: 2
                                measureUnitsSymbol: qsTrc("global", "sp")
                                onValueEdited: function(newValue) {
                                    pageModel.endWidth.value = newValue
                                }
                            }

                            StyleResetButton {
                                styleItem: pageModel.endWidth
                            }

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("notation/editstyle/parentheses", "Curvature:")
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.WordWrap
                            }

                            IncrementalPropertyControl {
                                Layout.preferredWidth: 80
                                currentValue: pageModel.curvature.value
                                minValue: 0.0
                                maxValue: 10.0
                                step: 0.01
                                decimals: 2
                                onValueEdited: function(newValue) {
                                    pageModel.curvature.value = newValue
                                }
                            }

                            StyleResetButton {
                                styleItem: pageModel.curvature
                            }
                        }
                    }

                    StyledGroupBox {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        title: qsTrc("notation/editstyle/parentheses", "Brackets")

                        GridLayout {
                            width: parent.width
                            columns: 3
                            columnSpacing: 8
                            rowSpacing: 8

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("notation/editstyle/parentheses", "Line thickness:")
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.WordWrap
                            }

                            IncrementalPropertyControl {
                                Layout.preferredWidth: 80
                                currentValue: pageModel.bracketLineWidth.value
                                minValue: 0.01
                                maxValue: 99.99
                                step: 0.01
                                decimals: 2
                                measureUnitsSymbol: qsTrc("global", "sp")
                                onValueEdited: function(newValue) {
                                    pageModel.bracketLineWidth.value = newValue
                                }
                            }

                            StyleResetButton {
                                styleItem: pageModel.bracketLineWidth
                            }

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("notation/editstyle/parentheses", "Hook length:")
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.WordWrap
                            }

                            IncrementalPropertyControl {
                                Layout.preferredWidth: 80
                                currentValue: pageModel.bracketHookLen.value
                                minValue: 0.0
                                maxValue: 99.99
                                step: 0.05
                                decimals: 2
                                measureUnitsSymbol: qsTrc("global", "sp")
                                onValueEdited: function(newValue) {
                                    pageModel.bracketHookLen.value = newValue
                                }
                            }

                            StyleResetButton {
                                styleItem: pageModel.bracketHookLen
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    CheckBox {
                        Layout.fillWidth: true
                        text: qsTrc("notation/editstyle/parentheses", "Scale thickness and hooks with height")
                        checked: pageModel.scaleWithHeight.value === true
                        onClicked: {
                            pageModel.scaleWithHeight.value = !pageModel.scaleWithHeight.value
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.scaleWithHeight
                    }
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "SMuFL symbols")

            ColumnLayout {
                width: parent.width
                spacing: 10

                GridLayout {
                    Layout.fillWidth: true
                    columns: 5
                    columnSpacing: 8
                    rowSpacing: 8

                    StyledTextLabel {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                        text: qsTrc("notation/editstyle/parentheses", "Use SMuFL symbols for")
                    }

                    Item {
                        Layout.preferredWidth: 1
                    }

                    Item {
                        Layout.preferredWidth: 16
                    }

                    StyledTextLabel {
                        horizontalAlignment: Text.AlignLeft
                        text: qsTrc("notation/editstyle/parentheses", "Inner padding")
                    }

                    Item {
                        Layout.preferredWidth: 1
                    }

                    CheckBox {
                        Layout.fillWidth: true
                        text: qsTrc("notation/editstyle/parentheses", "Accidentals")
                        checked: pageModel.accidentalUseSmufl.value === true
                        onClicked: {
                            pageModel.accidentalUseSmufl.value = !pageModel.accidentalUseSmufl.value
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.accidentalUseSmufl
                    }

                    Item {
                        Layout.preferredWidth: 16
                    }

                    IncrementalPropertyControl {
                        Layout.preferredWidth: 88
                        enabled: pageModel.accidentalUseSmufl.value === true
                        currentValue: pageModel.accidentalSmuflPadding.value
                        minValue: -10.0
                        maxValue: 10.0
                        step: 0.025
                        decimals: 3
                        measureUnitsSymbol: qsTrc("global", "sp")
                        onValueEdited: function(newValue) {
                            pageModel.accidentalSmuflPadding.value = newValue
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.accidentalSmuflPadding
                    }

                    CheckBox {
                        Layout.fillWidth: true
                        text: qsTrc("notation/editstyle/parentheses", "Time signatures")
                        checked: pageModel.timeSigUseSmufl.value === true
                        onClicked: {
                            pageModel.timeSigUseSmufl.value = !pageModel.timeSigUseSmufl.value
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.timeSigUseSmufl
                    }

                    Item {
                        Layout.preferredWidth: 16
                    }

                    IncrementalPropertyControl {
                        Layout.preferredWidth: 88
                        enabled: pageModel.timeSigUseSmufl.value === true
                        currentValue: pageModel.timeSigSmuflPadding.value
                        minValue: -10.0
                        maxValue: 10.0
                        step: 0.025
                        decimals: 3
                        measureUnitsSymbol: qsTrc("global", "sp")
                        onValueEdited: function(newValue) {
                            pageModel.timeSigSmuflPadding.value = newValue
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.timeSigSmuflPadding
                    }

                    CheckBox {
                        Layout.fillWidth: true
                        text: qsTrc("notation/editstyle/parentheses", "Chord symbols")
                        checked: pageModel.chordSymbolUseSmufl.value === true
                        onClicked: {
                            pageModel.chordSymbolUseSmufl.value = !pageModel.chordSymbolUseSmufl.value
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.chordSymbolUseSmufl
                    }

                    Item {
                        Layout.preferredWidth: 16
                    }

                    IncrementalPropertyControl {
                        Layout.preferredWidth: 88
                        enabled: pageModel.chordSymbolUseSmufl.value === true
                        currentValue: pageModel.chordSymbolSmuflPadding.value
                        minValue: -10.0
                        maxValue: 10.0
                        step: 0.025
                        decimals: 3
                        measureUnitsSymbol: qsTrc("global", "sp")
                        onValueEdited: function(newValue) {
                            pageModel.chordSymbolSmuflPadding.value = newValue
                        }
                    }

                    StyleResetButton {
                        styleItem: pageModel.chordSymbolSmuflPadding
                    }
                }

                StyledTextLabel {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.WordWrap
                    opacity: 0.75
                    text: qsTrc("notation/editstyle/parentheses",
                                "Music font glyphs use fixed font outlines; the Shape settings above do not apply.")
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "Barlines, clefs, key & time signatures")

            RowLayout {
                width: parent.width
                spacing: 8

                CheckBox {
                    Layout.fillWidth: true
                    text: qsTrc("notation/editstyle/parentheses", "Small parentheses / brackets on barlines, clefs, key & time signatures")
                    checked: pageModel.smallParens.value === true
                    onClicked: {
                        pageModel.smallParens.value = !pageModel.smallParens.value
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.smallParens
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/parentheses", "System breaks")

            RowLayout {
                width: parent.width
                spacing: 8

                CheckBox {
                    Layout.fillWidth: true
                    text: qsTrc("notation/editstyle/parentheses", "Repeat parentheses / brackets at system breaks")
                    checked: pageModel.repeatAtSystemBreak.value === true
                    onClicked: {
                        pageModel.repeatAtSystemBreak.value = !pageModel.repeatAtSystemBreak.value
                    }
                }

                StyleResetButton {
                    styleItem: pageModel.repeatAtSystemBreak
                }
            }
        }
    }
}
