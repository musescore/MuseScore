/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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
import QtQuick.Controls
import QtQuick.Window

import Muse.Ui
import Muse.UiComponents

FocusScope {
    id: root

    property var currentText: ""

    property alias hint: valueInput.placeholderText

    property bool hasText: valueInput.text.length > 0

    property bool resizeVerticallyWithText: false

    property alias verticalScrollBarPolicy: verticalScrollBar.policy

    property real textSidePadding: 12
    property bool contextMenuEnabled: false

    readonly property alias inputField: valueInput
    readonly property alias background: background

    readonly property alias mouseArea: clickableArea
    property bool containsMouse: clickableArea.containsMouse

    property alias scrollableContentHeight: contentView.contentHeight

    readonly property alias navigation: navCtrl
    readonly property alias accessible: navCtrl.accessible

    signal textChanged(var newTextValue)
    signal textEditingFinished(var newTextValue)
    signal accepted()
    signal escaped()

    function selectAll() {
        valueInput.selectAll()
    }

    function ensureActiveFocus() {
        if (Window.window && Window.window.objectName.includes("_WindowView_QQuickView")) {
            // See also WindowView::eventFilter
            Window.window.flags &= ~Qt.WindowDoesNotAcceptFocus
            Window.window.requestActivate()
        }

        if (!root.activeFocus) {
            root.forceActiveFocus()
        }
    }

    onActiveFocusChanged: {
        if (activeFocus) {
            valueInput.forceActiveFocus()
        }
    }

    // Local patch (web/android): scale the text area frame with the UI font.
    implicitHeight: root.resizeVerticallyWithText ? Math.max(valueInput.height, Math.round(90 * ui.theme.uiScale)) : Math.round(90 * ui.theme.uiScale)
    implicitWidth: parent.width

    height: implicitHeight

    opacity: root.enabled ? 1.0 : ui.theme.itemOpacityDisabled

    FocusListener {
        item: root
    }

    NavigationControl {
        id: navCtrl
        name: root.objectName !== "" ? root.objectName : "TextInputArea"
        enabled: root.enabled && root.visible

        accessible.role: MUAccessible.EditableText
        accessible.name: valueInput.text
        accessible.visualItem: root
        accessible.text: valueInput.text
        accessible.selectedText: valueInput.selectedText
        accessible.selectionStart: valueInput.selectionStart
        accessible.selectionEnd: valueInput.selectionEnd
        accessible.cursorPosition: valueInput.cursorPosition

        onActiveChanged: {
            if (navCtrl.active) {
                root.ensureActiveFocus()
            }
        }
    }

    Rectangle {
        id: background
        anchors.fill: parent

        NavigationFocusBorder { navigationCtrl: navCtrl }

        color: ui.theme.textFieldColor
        border.color: ui.theme.strokeColor
        border.width: Math.max(ui.theme.borderWidth, 1)
        radius: Math.round(3 * ui.theme.uiScale)
    }

    ScrollView {
        id: contentView

        anchors.fill: parent

        ScrollBar.vertical: StyledScrollBar {
            id: verticalScrollBar

            anchors.margins: Math.round(8 * ui.theme.uiScale)
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
        }

        ScrollBar.horizontal: StyledScrollBar {
            anchors.margins: Math.round(8 * ui.theme.uiScale)
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
        }

        contentWidth: valueInput.width
        contentHeight: root.resizeVerticallyWithText ? -1 : valueInput.height

        // When a TextArea component is set as a direct child of a ScrollView, the result will always be scrollable in both directions. To override this,
        // we need to place the TextArea inside an Item and manually define contentWidth/Height
        Item {
            TextArea {
                id: valueInput

                objectName: "TextArea"

                width: root.width

                leftPadding: root.textSidePadding
                rightPadding: root.textSidePadding
                topPadding: root.textSidePadding
                bottomPadding: root.textSidePadding

                color: ui.theme.fontPrimaryColor
                font: ui.theme.bodyFont

                background: Item {}

                focus: false
                activeFocusOnPress: false
                selectByMouse: true
                selectionColor: Utils.colorWithAlpha(ui.theme.accentColor, ui.theme.accentOpacityNormal)
                selectedTextColor: ui.theme.fontPrimaryColor
                placeholderTextColor: Utils.colorWithAlpha(ui.theme.fontPrimaryColor, 0.3)
                visible: true

                text: root.currentText === undefined ? "" : root.currentText
                wrapMode: TextInput.Wrap

                ShortcutOverrideModel {
                    id: shortcutOverrideModel
                    // Direction keys should not trigger navigation, override them...
                    directionKeysForOverride: ShortcutOverrideModel.All
                }

                Component.onCompleted: {
                    shortcutOverrideModel.init()
                }

                Keys.onShortcutOverride: function(event) {
                    if (readOnly) {
                        return
                    }

                    switch (event.key) {
                    case Qt.Key_Escape:
                    case Qt.Key_Space:
                    case Qt.Key_Return:
                    case Qt.Key_Enter: {
                        event.accepted = true
                        return
                    }
                    default:
                        break
                    }

                    if (shortcutOverrideModel.isShortcutOverrideAllowed(event.key, event.modifiers)) {
                        event.accepted = true
                    } else {
                        event.accepted = false

                        root.focus = false
                        root.textEditingFinished(valueInput.text)
                    }
                }

                Keys.onPressed: function(event) {
                    if (event.key === Qt.Key_Escape) {
                        root.focus = false
                        root.textEditingFinished(valueInput.text)
                        root.escaped()
                    }
                }

                onActiveFocusChanged: {
                    if (activeFocus) {
                        navCtrl.requestActive()
                        selectAll()
                    } else {
                        deselect()
                        root.textEditingFinished(valueInput.text)
                    }
                }

                onTextChanged: {
                    root.textChanged(text)
                }

                onCursorRectangleChanged: {
                    ensureCursorVisible()
                }

                function ensureCursorVisible() {
                    if (!activeFocus) {
                        return
                    }

                    let flickable = contentView.contentItem
                    if (!flickable) {
                        return
                    }

                    let cursorY = valueInput.cursorRectangle.y
                    let cursorHeight = valueInput.cursorRectangle.height

                    let visibleTop = flickable.contentY
                    let visibleBottom = visibleTop + contentView.height

                    let topMargin = root.textSidePadding
                    let bottomMargin = root.textSidePadding

                    let eps = 2

                    if (cursorY + cursorHeight + bottomMargin > visibleBottom + eps) {
                        let newContentY = cursorY + cursorHeight + bottomMargin - contentView.height
                        flickable.contentY = Math.max(0, newContentY)
                    }

                    else if (cursorY - topMargin < visibleTop - eps) {
                        let newContentY = cursorY - topMargin
                        flickable.contentY = Math.max(0, newContentY)
                    }
                }
            }
        }
    }

    states: [
        State {
            name: "HOVERED"
            when: root.containsMouse && !valueInput.activeFocus
            PropertyChanges { target: background; border.color: Utils.colorWithAlpha(ui.theme.accentColor, 0.6) }
        },

        State {
            name: "FOCUSED"
            when: valueInput.activeFocus
            PropertyChanges { target: background; border.color: ui.theme.accentColor }
        }
    ]

    MouseArea {
        id: clickableArea
        anchors.fill: parent

        enabled: root.enabled
        propagateComposedEvents: true
        hoverEnabled: true
        cursorShape: Qt.IBeamCursor
        acceptedButtons: root.contextMenuEnabled ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton

        onPressed: function(mouse) {
            root.ensureActiveFocus()
            navCtrl.requestActiveByInteraction()

            if (mouse.button === Qt.RightButton) {
                editMenuLoader.active = true
                editMenuLoader.item.open(Qt.point(mouse.x, mouse.y))
                return
            }

            mouse.accepted = false
        }

        Loader {
            id: editMenuLoader

            active: false
            // Absolute, as this file is also copied to MuseApi.Controls without internal/
            source: "qrc:/qt/qml/Muse/UiComponents/internal/TextInputContextMenu.qml"

            onLoaded: {
                editMenuLoader.item.textInput = valueInput
            }
        }
    }
}
