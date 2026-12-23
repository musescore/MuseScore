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
import MuseScore.PropertiesPanel

import "../../common"

Column {
    id: root

    required property ParenthesisSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    readonly property bool isUniformRound: Boolean(root.model) && root.model.hasRoundParentheses && !root.model.hasBracketParentheses
    readonly property bool isUniformBracket: Boolean(root.model) && !root.model.hasRoundParentheses && root.model.hasBracketParentheses
    readonly property bool isMixedStyle: Boolean(root.model) && root.model.hasRoundParentheses && root.model.hasBracketParentheses
    readonly property bool isUniformSmufl: Boolean(root.model)
                                           && root.model.useSmuflSymbol.isVisible
                                           && !root.model.useSmuflSymbol.isUndefined
                                           && Boolean(root.model.useSmuflSymbol.value)

    objectName: "ParenthesisSettings"

    width: parent.width
    spacing: 12

    function focusOnFirst() {
        if (syncPairCheckBox.visible) {
            syncPairCheckBox.navigation.requestActive()
        } else {
            parenthesisStyle.focusOnFirst()
        }
    }

    PropertyCheckBox {
        id: syncPairCheckBox

        visible: propertyItem ? propertyItem.isVisible : false
        text: qsTrc("propertiespanel", "Synchronize to matching parenthesis")
        propertyItem: root.model ? root.model.syncPair : null

        navigation.name: "SyncToMatchingParenthesis"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRowStart
    }

    FlatRadioButtonGroupPropertyView {
        id: parenthesisStyle

        titleText: qsTrc("propertiespanel", "Style")
        propertyItem: root.model ? root.model.style : null
        model: [
            {
                iconCode: IconCode.BRACKET_PARENTHESES,
                value: ParenthesisTypes.STYLE_PARENTHESIS,
                title: qsTrc("propertiespanel", "Parentheses", "parenthesis style")
            },
            {
                iconCode: IconCode.BRACKET_PARENTHESES_SQUARE,
                value: ParenthesisTypes.STYLE_BRACKET,
                title: qsTrc("propertiespanel", "Brackets", "parenthesis style")
            }
        ]

        navigationName: "ParenthesisStyle"
        navigationPanel: root.navigationPanel
        navigationRowStart: syncPairCheckBox.navigation.row + 1
    }

    PropertyCheckBox {
        id: useSmuflSymbolCheckBox

        visible: propertyItem ? propertyItem.isVisible : false
        text: qsTrc("propertiespanel", "Use SMuFL symbol")
        propertyItem: root.model ? root.model.useSmuflSymbol : null

        navigation.name: "UseSmuflSymbol"
        navigation.panel: root.navigationPanel
        navigation.row: parenthesisStyle.navigationRowEnd + 1
    }

    PropertyCheckBox {
        id: repeatAtSystemBreakCheckBox

        visible: propertyItem ? propertyItem.isVisible : false
        text: qsTrc("propertiespanel", "Repeat at system breaks")
        propertyItem: root.model ? root.model.repeatAtSystemBreak : null

        navigation.name: "RepeatAtSystemBreak"
        navigation.panel: root.navigationPanel
        navigation.row: useSmuflSymbolCheckBox.navigation.row + 1
    }

    PropertyView {
        id: verticalExtension

        titleText: qsTrc("propertiespanel", "Vertical extension")
        propertyItem: root.model ? root.model.verticalExtension : null

        navigationName: "ParenthesisVerticalExtension"
        navigationPanel: root.navigationPanel
        navigationRowStart: repeatAtSystemBreakCheckBox.navigation.row + 1
        navigationRowEnd: bottomExtensionControl.navigation.row

        function focusOnFirst() {
            topExtensionControl.navigation.requestActive()
        }

        Item {
            width: parent.width
            height: Math.max(topExtensionControl.implicitHeight, bottomExtensionControl.implicitHeight)

            IncrementalPropertyControl {
                id: topExtensionControl

                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.horizontalCenter
                anchors.rightMargin: 4

                icon: IconCode.ARROW_UP
                iconMode: IncrementalPropertyControl.Left
                enabled: root.model && root.model.topExtension ? root.model.topExtension.isEnabled : false
                isIndeterminate: root.model && root.model.topExtension ? root.model.topExtension.isUndefined : false
                currentValue: root.model && root.model.topExtension && !root.model.topExtension.isUndefined
                              ? root.model.topExtension.value : 0.0
                minValue: root.model ? root.model.minTopExtension : -99.99
                maxValue: 99.99
                step: 0.1
                decimals: 2
                measureUnitsSymbol: qsTrc("global", "sp")

                navigation.name: "ParenthesisTopExtension"
                navigation.panel: verticalExtension.navigationPanel
                navigation.row: verticalExtension.navigationRowStart + 1
                navigation.accessible.name: qsTrc("propertiespanel", "Top extension")

                onValueEdited: function(newValue) {
                    if (root.model && root.model.topExtension) {
                        root.model.topExtension.value = newValue
                    }
                }
            }

            IncrementalPropertyControl {
                id: bottomExtensionControl

                anchors.top: parent.top
                anchors.left: parent.horizontalCenter
                anchors.leftMargin: 4
                anchors.right: parent.right

                icon: IconCode.ARROW_DOWN
                iconMode: IncrementalPropertyControl.Left
                enabled: root.model && root.model.bottomExtension ? root.model.bottomExtension.isEnabled : false
                isIndeterminate: root.model && root.model.bottomExtension ? root.model.bottomExtension.isUndefined : false
                currentValue: root.model && root.model.bottomExtension && !root.model.bottomExtension.isUndefined
                              ? root.model.bottomExtension.value : 0.0
                minValue: root.model ? root.model.minBottomExtension : -99.99
                maxValue: 99.99
                step: 0.1
                decimals: 2
                measureUnitsSymbol: qsTrc("global", "sp")

                navigation.name: "ParenthesisBottomExtension"
                navigation.panel: verticalExtension.navigationPanel
                navigation.row: topExtensionControl.navigation.row + 1
                navigation.accessible.name: qsTrc("propertiespanel", "Bottom extension")

                onValueEdited: function(newValue) {
                    if (root.model && root.model.bottomExtension) {
                        root.model.bottomExtension.value = newValue
                    }
                }
            }
        }
    }

    ExpandableBlank {
        id: showMoreSection

        width: parent.width

        isExpanded: false
        visible: !root.isUniformSmufl && (root.isUniformRound || root.isUniformBracket || root.isMixedStyle)
        title: isExpanded ? qsTrc("propertiespanel", "Show less") : qsTrc("propertiespanel", "Show more")

        navigation.name: "ParenthesisAdvancedSettings"
        navigation.panel: root.navigationPanel
        navigation.row: verticalExtension.navigationRowEnd + 1

        contentItemComponent: Item {
            width: parent ? parent.width : 0
            implicitHeight: root.isUniformRound ? inlineRoundSection.implicitHeight
                            : (root.isUniformBracket ? inlineBracketSection.implicitHeight
                               : (root.isMixedStyle ? mixedStyleButtons.implicitHeight : 0))
            height: implicitHeight

            ParenthesisGeometrySection {
                id: inlineRoundSection

                width: parent.width

                visible: root.isUniformRound
                model: root.model

                navigationPanel: root.navigationPanel
                navigationRowStart: showMoreSection.navigation.row + 1
            }

            BracketGeometrySection {
                id: inlineBracketSection

                width: parent.width

                visible: root.isUniformBracket
                model: root.model

                navigationPanel: root.navigationPanel
                navigationRowStart: showMoreSection.navigation.row + 1
            }

            GridLayout {
                id: mixedStyleButtons

                width: parent.width

                visible: root.isMixedStyle
                columns: 2
                columnSpacing: 4

                onVisibleChanged: {
                    if (!visible) {
                        roundOverlayButton.close()
                        bracketOverlayButton.close()
                    }
                }

                Component.onDestruction: {
                    roundOverlayButton.close()
                    bracketOverlayButton.close()
                }

                PropertiesPanelPopupButton {
                    id: roundOverlayButton

                    popupAvailableWidth: mixedStyleButtons.width
                    text: qsTrc("propertiespanel", "Parentheses", "parenthesis style")
                    icon: IconCode.BRACKET_PARENTHESES

                    navigation.name: "ParenthesisGeometryPopup"
                    navigation.panel: root.navigationPanel
                    navigation.row: showMoreSection.navigation.row + 1

                    onClicked: {
                        if (bracketOverlayButton.isOpened) {
                            bracketOverlayButton.close()
                        }
                    }

                    popupContent: ParenthesisGeometrySection {
                        width: parent ? parent.width : 0
                        model: root.model
                        navigationPanel: roundOverlayButton.popupNavigationPanel
                        navigationRowStart: 1
                    }
                }

                PropertiesPanelPopupButton {
                    id: bracketOverlayButton

                    popupAvailableWidth: mixedStyleButtons.width
                    text: qsTrc("propertiespanel", "Brackets", "parenthesis style")
                    icon: IconCode.BRACKET_PARENTHESES_SQUARE

                    navigation.name: "BracketGeometryPopup"
                    navigation.panel: root.navigationPanel
                    navigation.row: showMoreSection.navigation.row + 2

                    onClicked: {
                        if (roundOverlayButton.isOpened) {
                            roundOverlayButton.close()
                        }
                    }

                    popupContent: BracketGeometrySection {
                        width: parent ? parent.width : 0
                        model: root.model
                        navigationPanel: bracketOverlayButton.popupNavigationPanel
                        navigationRowStart: 1
                    }
                }
            }
        }
    }
}
