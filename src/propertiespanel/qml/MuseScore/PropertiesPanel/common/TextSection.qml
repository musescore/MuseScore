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

import Muse.UiComponents

PropertyView {
    id: root

    visible: Boolean(propertyItem)

    navigationName: "TextSection"

    property alias hint: textField.hint
    property alias validator: textField.validator

    function focusOnFirst() {
        textField.navigation.requestActive()
    }

    property bool keepUndefinedUnlessEdited: false

    TextInputField {
        id: textField

        property bool wasEdited: false

        isIndeterminate: root.propertyItem ? root.propertyItem.isUndefined : false
        currentText: root.propertyItem ? root.propertyItem.value : ""
        enabled: root.propertyItem ? root.propertyItem.isEnabled : false

        navigation.name: root.navigationName + " TextInputField"
        navigation.panel: root.navigationPanel
        navigation.row: root.navigationRowStart + 1
        navigation.accessible.name: root.titleText + " " + currentText

        onTextEdited: {
            wasEdited = true
        }

        onTextEditingFinished: function(newTextValue) {
            // With differing values the field is empty, so leaving it untouched must not overwrite them
            const keepMixedValues = root.keepUndefinedUnlessEdited && !wasEdited
            wasEdited = false

            if (root.propertyItem && !(keepMixedValues && root.propertyItem.isUndefined)) {
                root.propertyItem.value = newTextValue
            }
        }
    }
}
