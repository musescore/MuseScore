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

Item {
    id: root

    readonly property bool isOpened: Boolean(popupLoader.openedPopup) && popupLoader.openedPopup.isOpened
    readonly property AbstractLayoutPanelTreeItem openedItem: root.isOpened ? prv.item : null

    QtObject {
        id: prv

        property AbstractLayoutPanelTreeItem item: null
    }

    // Moved onto the clicked cog. Ends the popup's shadow padding before the cog's right edge
    width: root.parent ? root.parent.width - (popupLoader.openedPopup ? popupLoader.openedPopup.padding : 0) : 0
    height: root.parent ? root.parent.height : 0

    // The cog's row was destroyed
    onParentChanged: {
        if (!root.parent && root.isOpened) {
            popupLoader.openedPopup.close()
        }
    }

    function toggle(item: AbstractLayoutPanelTreeItem, button: FlatButton) {
        if (root.isOpened) {
            popupLoader.openedPopup.close()
            return
        }

        prv.item = item
        root.parent = button

        const type = item ? item.type : LayoutPanelItemType.UNDEFINED
        let comp = null
        let params = {}

        if (type === LayoutPanelItemType.PART) {
            comp = instrumentSettingsComp

            params["partId"] = item.id
            params["instrumentId"] = (item as PartTreeItem).instrumentId()
        } else if (type === LayoutPanelItemType.STAFF) {
            comp = staffSettingsComp

            params["id"] = item.id
        } else if (type === LayoutPanelItemType.SYSTEM_OBJECTS_LAYER && !item.settingsEnabled) {
            // Nothing to configure yet: explains system markings instead
            comp = systemObjectsLayerHelpComp
        } else if (type === LayoutPanelItemType.SYSTEM_OBJECTS_LAYER) {
            comp = systemObjectsLayerSettingsComp

            params["staffId"] = (item as SystemObjectsLayerTreeItem).staffId()
        }

        popupLoader.open(comp, button, params)
    }

    Loader {
        id: popupLoader

        readonly property StyledPopupView openedPopup: popupLoader.item as StyledPopupView

        function open(comp: Component, button: FlatButton, params) {
            popupLoader.sourceComponent = comp
            if (!popupLoader.openedPopup) {
                return
            }

            const popup = popupLoader.openedPopup

            popup.showArrow = false
            popup.placementPolicies = PopupView.PreferRight
            popup.parent = root

            // Top-aligned with the button, moved up only as far as needed to stay within the window
            const windowMargin = 8
            popup.y = Qt.binding(function() {
                const anchorTop = root.mapToItem(null, 0, 0).y
                const visibleHeight = popup.height - popup.padding * 2
                const overflow = anchorTop + visibleHeight - (root.Window.height - windowMargin)
                return -Math.max(0, Math.min(overflow, anchorTop - windowMargin))
            })

            popup.needActiveFirstItem = button.navigation.highlight

            popup.load(params)

            popup.closed.connect(function() {
                popupLoader.sourceComponent = null
            })

            popup.open()
        }
    }

    Component {
        id: instrumentSettingsComp

        InstrumentSettingsPopup {
            onReplaceInstrumentRequested: {
                // The popup would close when the dialog to select the new
                // instrument is shown; when it closes, it is unloaded, i.e.
                // deleted, which means that it is deleted while a signal
                // handler inside it is being executed. This causes a crash.
                // To prevent that, let the popup close itself, and perform the
                // actual operation "later", i.e. not (directly or indirectly)
                // inside the signal handler in the popup.
                Qt.callLater((prv.item as PartTreeItem).replaceInstrument)
            }

            onResetAllFormattingRequested: {
                // Same as above
                Qt.callLater((prv.item as PartTreeItem).resetAllFormatting)
            }
        }
    }

    Component {
        id: staffSettingsComp

        StaffSettingsPopup {}
    }

    Component {
        id: systemObjectsLayerSettingsComp

        SystemObjectsLayerSettingsPopup {}
    }

    // Shown instead of the system markings settings while the score has no system markings to configure
    Component {
        id: systemObjectsLayerHelpComp

        SystemObjectsLayerHelpPopup {}
    }
}
