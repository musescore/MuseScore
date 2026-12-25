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

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

import Muse.Ui
import Muse.UiComponents
import MuseScore.Braille

StyledFlickable {
    id: root
    enabled: brailleModel.enabled
    visible: enabled

    property NavigationPanel navigationPanel: NavigationPanel {
        name: "BrailleView"
        enabled: brailleTextArea.enabled && brailleTextArea.visible
        direction: NavigationPanel.Both
        accessible.name: qsTrc("braille/view", "Braille")
    }

    Component.onCompleted: {
        brailleModel.load()
        brailleTextArea.syncText()
    }

    BrailleModel {
        id: brailleModel
        property string keys_buffer: ""

        onBrailleInfoChanged: brailleTextArea.syncText()
        onCurrentItemChanged: brailleTextArea.syncSelection()
    }

    TextArea.flickable: TextArea {
        id: brailleTextArea
        color: ui.theme.fontPrimaryColor
        font {
            pixelSize: ui.theme.bodyFont.pixelSize
        }
        readOnly: true
        selectByKeyboard: true
        // Read-only text areas hide their caret; keep the coloured caret visible while focused.
        cursorVisible: activeFocus
        wrapMode: Text.AlignLeft

        property bool synchronizing: false
        property bool navigating: false
        property var caretNavigationKeys: new Set()
        // Keys counted for the current six-key chord. Their releases complete the chord
        // whatever modifiers are held by then.
        property var chordKeys: new Set()

        onActiveFocusChanged: {
            if (!activeFocus) {
                caretNavigationKeys.clear();
                chordKeys.clear();
                brailleModel.keys_buffer = "";
            }
        }

        function syncText() {
            synchronizing = true;
            text = brailleModel.brailleInfo;
            synchronizing = false;
            syncSelection();
        }

        function syncSelection() {
            if (navigating || !focus || brailleModel.currentItemPositionStart < 0
                    || brailleModel.currentItemPositionEnd < 0) {
                return;
            }
            synchronizing = true;
            cursorPosition = Math.min(length, brailleModel.currentItemPositionEnd);
            synchronizing = false;
        }

        function isCaretNavigation(event) {
            // macOS reports every arrow key with KeypadModifier, so ignore it here.
            return (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                    && (event.modifiers & ~Qt.KeypadModifier) === Qt.NoModifier;
        }

        function isPlainVerticalArrow(event) {
            return (event.key === Qt.Key_Up || event.key === Qt.Key_Down)
                    && (event.modifiers & ~Qt.KeypadModifier) === Qt.NoModifier;
        }

        function keepFocusAfterNoteInputStart() {
            // Starting note input moves focus to the score; return it to the Braille panel.
            if (brailleModel.inputMethod !== 0 && brailleModel.noteInputActive && !activeFocus) {
                root.navigationPanel.setActive(true);
                fakeNavCtrl.setActive(true);
            }
        }

        function isInputMethodShortcut(event) {
            return event.key === Qt.Key_B
                   && event.modifiers === (Qt.ControlModifier | Qt.ShiftModifier)
        }

        function isPassThroughShortcut(event) {
            // Six-key input only uses these Control and Alt combinations (see NotationBraille::setKeys);
            // others, such as Control+S, stay MuseScore shortcuts.
            const modifiers = event.modifiers & ~Qt.KeypadModifier;
            if ((modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0) {
                return false;
            }
            if (modifiers === Qt.ControlModifier) {
                return [Qt.Key_Left, Qt.Key_Right, Qt.Key_Home, Qt.Key_End].indexOf(event.key) < 0;
            }
            if (modifiers === Qt.AltModifier) {
                return [Qt.Key_Left, Qt.Key_Right].indexOf(event.key) < 0;
            }
            return true;
        }

        property var keyMap: new Map([
            [Qt.Key_0, "0"],
            [Qt.Key_1, "1"],
            [Qt.Key_2, "2"],
            [Qt.Key_3, "3"],
            [Qt.Key_4, "4"],
            [Qt.Key_5, "5"],
            [Qt.Key_6, "6"],
            [Qt.Key_7, "7"],
            [Qt.Key_8, "8"],
            [Qt.Key_9, "9"],
            [Qt.Key_A, "A"],
            [Qt.Key_B, "B"],
            [Qt.Key_C, "C"],
            [Qt.Key_D, "D"],
            [Qt.Key_E, "E"],
            [Qt.Key_F, "F"],
            [Qt.Key_G, "G"],
            [Qt.Key_H, "H"],
            [Qt.Key_I, "I"],
            [Qt.Key_J, "J"],
            [Qt.Key_K, "K"],
            [Qt.Key_L, "L"],
            [Qt.Key_M, "M"],
            [Qt.Key_N, "N"],
            [Qt.Key_O, "O"],
            [Qt.Key_P, "P"],
            [Qt.Key_Q, "Q"],
            [Qt.Key_R, "R"],
            [Qt.Key_S, "S"],
            [Qt.Key_T, "T"],
            [Qt.Key_U, "U"],
            [Qt.Key_V, "V"],
            [Qt.Key_W, "W"],
            [Qt.Key_X, "X"],
            [Qt.Key_Y, "Y"],
            [Qt.Key_Z, "Z"],
            [Qt.Key_Space, "Space"],
            [Qt.Key_Right, "Right"],
            [Qt.Key_Left, "Left"],
            [Qt.Key_Up, "Up"],
            [Qt.Key_Down, "Down"],
            [Qt.Key_PageUp, "PageUp"],
            [Qt.Key_PageDown, "PageDown"],
            [Qt.Key_Home, "Home"],
            [Qt.Key_End, "End"],
            [Qt.Key_Delete, "Delete"],
            [Qt.Key_Escape, "Escape"],
            [Qt.Key_Minus, "Minus"],
            [Qt.Key_Plus, "Plus"],
         ])

        cursorDelegate: Rectangle {
            id: brailleCursor
            visible: brailleTextArea.cursorVisible
            color: ui.theme.isDark && brailleModel.cursorColor == "black" ? ui.theme.fontPrimaryColor : brailleModel.cursorColor
            width: brailleTextArea.cursorRectangle.width

            SequentialAnimation {
                loops: Animation.Infinite
                running: brailleTextArea.cursorVisible

                PropertyAction {
                    target: brailleCursor
                    property: 'visible'
                    value: true
                }

                PauseAnimation {
                    duration: 600
                }

                PropertyAction {
                    target: brailleCursor
                    property: 'visible'
                    value: false
                }

                PauseAnimation {
                    duration: 600
                }

                onStopped: {
                    brailleCursor.visible = false
                }
            }
        }

        NavigationControl {
            id: fakeNavCtrl
            name: "Braille"
            enabled: brailleTextArea.enabled && brailleTextArea.visible

            panel: root.navigationPanel
            order: 1

            accessible.role: MUAccessible.EditableText
            accessible.name: brailleModel.inputMethod === 0
                             ? (brailleModel.noteInputActive
                                //: Braille input with 6 keyboard keys (F,D,S & J,K,L) to represent the 6 dots in a braille cell.
                                ? qsTrc("braille/view", "Six-key input mode")
                                : qsTrc("braille/view", "Navigation mode, six-key selected"))
                             : (brailleModel.noteInputActive
                                ? qsTrc("braille/view", "MuseScore shortcuts mode")
                                : qsTrc("braille/view", "MuseScore shortcuts, note input off"))
            // Screen readers speak this whenever the panel gets focus, so keep it to one short hint.
            accessible.description: Qt.platform.os === "osx"
                                    //: Keyboard hint for the Braille panel on macOS, spoken when the panel gets focus.
                                    ? qsTrc("braille/view", "Command+Shift+B switches input method.")
                                    //: Keyboard hint for the Braille panel, spoken when the panel gets focus.
                                    : qsTrc("braille/view", "Control+Shift+B switches input method.")
            accessible.visualItem: brailleTextArea
            accessible.text: brailleTextArea.text
            accessible.selectedText: brailleTextArea.selectedText
            accessible.selectionStart: brailleTextArea.selectionStart
            accessible.selectionEnd: brailleTextArea.selectionEnd
            accessible.cursorPosition: brailleTextArea.cursorPosition

            onActiveChanged: {
                if (fakeNavCtrl.active) {
                    brailleTextArea.forceActiveFocus();
                    brailleTextArea.syncSelection();
                } else {
                    brailleTextArea.focus = false
                }
            }
        }

        NavigationFocusBorder {
            navigationCtrl: fakeNavCtrl
            drawOutsideParent: false
        }

        onCursorPositionChanged: {
            if (!synchronizing && !navigating && activeFocus) {
                // Selection notifications must not snap a user-driven caret to the item's end.
                navigating = true;
                brailleModel.cursorPosition = cursorPosition;
                navigating = false;
            }
        }

        Component.onCompleted: {
            shortcutOverrideModel.init()
        }

        // Convert a 6-dot Unicode Braille character (U+2800-U+283F) to the
        // 6-key (F,D,S,J,K,L) format used by MuseScore's braille input system.
        function unicodeBrailleToKeys(text) {
            if (text.length !== 1) {
                return ""; // Not a single character.
            }

            var charCode = text.charCodeAt(0);

            if (charCode < 0x2800 || charCode > 0x283F) {
                return ""; // Not a 6-dot braille character.
            }

            var dots = charCode - 0x2800;

            if (dots === 0) {
                return "Space";
            }

            var keys = [];

            if (dots & 0x01) keys.push("F");   // Dot 1
            if (dots & 0x02) keys.push("D");   // Dot 2
            if (dots & 0x04) keys.push("S");   // Dot 3
            if (dots & 0x08) keys.push("J");   // Dot 4
            if (dots & 0x10) keys.push("K");   // Dot 5
            if (dots & 0x20) keys.push("L");   // Dot 6

            return keys.join("+");
        }

        ShortcutOverrideModel {
            id: shortcutOverrideModel
        }

        // Accept (i.e. block) keys that we want to handle in Keys.onPressed.
        // Keys not accepted here will undergo normal shortcut processing and
        // potentially trigger actions assigned by the user in Preferences.
        Keys.onShortcutOverride: function(event) {
            if (chordKeys.has(event.key)) {
                // A key held for the current six-key chord repeats; keep it away from MuseScore's shortcuts.
                event.accepted = true;
                return;
            }
            // Intercept 6-dot Unicode Braille characters from a braille display.
            if (brailleTextArea.unicodeBrailleToKeys(event.text) !== "") {
                event.accepted = true;
                return;
            }
            if (brailleTextArea.isCaretNavigation(event)) {
                // Plain arrows always navigate Braille cells, regardless of input method.
                event.accepted = true;
                return;
            }
            if (brailleTextArea.isInputMethodShortcut(event)) {
                // This panel-specific shortcut takes precedence over Insert B.
                event.accepted = true;
                return;
            }

            if (brailleModel.inputMethod !== 0 || !keyMap.has(event.key)) {
                if (brailleModel.inputMethod !== 0 && !brailleModel.noteInputActive) {
                    // The shortcut may start note input, which moves focus to the score.
                    Qt.callLater(brailleTextArea.keepFocusAfterNoteInputStart);
                }
                // Let MuseScore resolve the user's current shortcut assignments.
                event.accepted = false;
                return;
            }
            if (brailleTextArea.isPassThroughShortcut(event)) {
                event.accepted = false;
                return;
            }

            // Six-key input owns these keys while this method is selected.
            event.accepted = true;
        }

        Keys.onPressed: function(event) {
            if (chordKeys.has(event.key)) {
                // Auto-repeat of a key held for the current six-key chord; it counts only once.
                event.accepted = true;
                return;
            }
            if (brailleTextArea.isCaretNavigation(event)) {
                caretNavigationKeys.add(event.key);
                // Let TextArea move its caret; these keys are not six-key chord input.
                event.accepted = false;
                return;
            }
            if (brailleTextArea.isInputMethodShortcut(event)) {
                if (!event.isAutoRepeat) {
                    brailleModel.toggleInputMethod();
                    chordKeys.clear();
                    brailleModel.keys_buffer = "";
                }
                event.accepted = true;
                return;
            }

            //! NOTE: We must handle Tab here because we don't use Qt's navigation system
            //! and https://doc.qt.io/qt-5/qml-qtquick-controls2-textarea.html#tab-focus
            if (event.key === Qt.Key_Tab
                || event.key === Qt.Key_Backtab
                || event.key === Qt.Key_F6
                || event.key === Qt.Key_QuoteLeft
            ) {
                if (shortcutOverrideModel.handleShortcut(event.key, event.modifiers)) {
                    brailleTextArea.focus = false;
                    event.accepted = true;
                    return;
                }
            }

            // Handle Unicode Braille characters from braille display. The input method only applies to
            // the computer keyboard, so they enter notes with either method.
            if (event.text.length === 1) {
                var brailleKeys = unicodeBrailleToKeys(event.text);
                if (brailleKeys !== "") {
                    brailleModel.keys = brailleKeys;
                    // Set the focus back to braille.
                    root.navigationPanel.setActive(true);
                    fakeNavCtrl.setActive(true);
                    event.accepted = true;
                    return;
                }
            }

            if (brailleModel.inputMethod !== 0 || brailleTextArea.isPassThroughShortcut(event)) {
                // Unhandled keys remain available to MuseScore's shortcuts.
                event.accepted = false;
                return;
            }

            if (brailleTextArea.isPlainVerticalArrow(event)) {
                // Let TextArea move its caret between lines; these keys are not six-key chord input.
                event.accepted = false;
                return;
            }

            if (event.isAutoRepeat) {
                // Holding a key must not repeat six-key chords or toggles such as Space for playback.
                event.accepted = true;
                return;
            }

            // Note: Subsequent keys must be accepted in Keys.onShortcutOverride (above).

            // Handle keyboard keys used for braille navigation and 6-key input.
            if (event.key !== Qt.Key_Shift
                && event.key !== Qt.Key_Alt
                && event.key !== Qt.Key_Control
            ) {
                chordKeys.add(event.key);

                var keys = "";

                if (event.modifiers === Qt.ShiftModifier) {
                    keys = keys === "" ? "Shift" : keys += "+Shift";
                }

                if (event.modifiers === Qt.AltModifier) {
                    keys = keys === "" ? "Alt" : keys += "+Alt";
                }
                if (event.modifiers === Qt.ControlModifier) {
                    keys = keys === "" ? "Ctrl" : keys += "+Ctrl";
                }

                if (keys !== "") {
                    keys += "+";
                }

                if (keyMap.get(event.key) !== "") {
                    keys += keyMap.get(event.key);
                }

                if (keys !== "Left"
                    && keys !== "Right"
                    && keys !== "Up"
                    && keys !== "Down"
                ) {
                    if (brailleModel.keys_buffer !== "") {
                        brailleModel.keys_buffer += "+";
                    }
                    brailleModel.keys_buffer += keys;
                    event.accepted = true;
                }
            }
        }

        Keys.onReleased: function(event) {
            if (chordKeys.has(event.key)) {
                // Judge the release by its press; the modifiers held now do not matter.
                event.accepted = true;
                if (event.isAutoRepeat) {
                    return;
                }
                chordKeys.delete(event.key);
                if (chordKeys.size === 0) {
                    brailleModel.keys = brailleModel.keys_buffer;
                    brailleModel.keys_buffer = "";
                    // Set the focus back to braille.
                    root.navigationPanel.setActive(true);
                    fakeNavCtrl.setActive(true);
                }
                return;
            }
            if (caretNavigationKeys.has(event.key)) {
                if (!event.isAutoRepeat) {
                    caretNavigationKeys.delete(event.key);
                }
                event.accepted = true;
                return;
            }

            // Other releases, such as modifiers or keys left to MuseScore, do not complete a chord.
            event.accepted = false;
        }
    }
}
