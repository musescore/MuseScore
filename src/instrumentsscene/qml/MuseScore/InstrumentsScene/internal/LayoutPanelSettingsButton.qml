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

import Muse.Ui
import Muse.UiComponents

import MuseScore.InstrumentsScene

FlatButton {
    id: root

    required property AbstractLayoutPanelTreeItem item
    property bool isPopupOpened: false

    // Rows hide it via opacity, not visible, to keep it keyboard-accessible
    readonly property bool isActive: root.isPopupOpened || root.mouseArea.containsMouse || root.navigation.highlight

    visible: Boolean(root.item?.settingsAvailable)
    enabled: Boolean(root.item?.settingsEnabled)

    transparent: !root.isPopupOpened
    accentButton: root.isPopupOpened

    objectName: "SettingsBtn"
    navigation.column: 3
    navigation.accessible.name: qsTrc("layoutpanel", "Settings")

    icon: IconCode.SETTINGS_COG
}
