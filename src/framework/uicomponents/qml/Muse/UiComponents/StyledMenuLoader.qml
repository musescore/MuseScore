/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

import Muse.UiComponents

import "internal"

Loader {
    id: loader

    signal handleMenuItem(string itemId)
    signal openPrevMenu()
    signal openNextMenu()
    signal opened()
    signal closed(bool force)

    property StyledMenu menu: loader.item as StyledMenu
    property Item menuAnchorItem: null
    property bool hasSiblingMenus: false
    property var placementPolicies: PopupView.Default
    property var parentWindow: null
    property bool isSearchable: false
    property alias isMenuOpened: loader.active

    // Local patch (web/android): remembers how the last menu was closed, see
    // StyledMenu.qml's subMenuLoader.closed handler.
    property bool lastClosedByOutsidePress: false

    property string accessibleName: ""

    QtObject {
        id: prv

        // Local patch (web/android): unloading a closed menu is deferred to the
        // next event-loop turn. If another menu is opened in that window (e.g.
        // tapping a different top-level menu button while one is open, which on
        // a touch screen closes the old menu on press and opens the new one on
        // release), the stale unload used to deactivate the freshly opened
        // menu again. Track the scheduled unload and cancel it on loadMenu().
        property bool unloadScheduled: false

        function loadMenu() {
            unloadScheduled = false
            loader.active = true
        }

        function scheduleUnload(force) {
            unloadScheduled = true
            Qt.callLater(prv.unloadMenu, force)
        }

        function unloadMenu(force) {
            if (!unloadScheduled) {
                return
            }

            unloadScheduled = false
            loader.active = false
            Qt.callLater(loader.closed, force)
        }
    }

    active: false

    sourceComponent: StyledMenu {
        id: itemMenu

        openPolicies: PopupView.NoActivateFocus
        focusPolicies: PopupView.NoFocus

        accessibleName: loader.accessibleName
        hasSiblingMenus: loader.hasSiblingMenus
        placementPolicies: loader.placementPolicies
        parentWindow: loader.parentWindow
        isSearchable: loader.isSearchable

        onHandleMenuItem: function(itemId) {
            itemMenu.close()
            Qt.callLater(loader.handleMenuItem, itemId)
        }

        onOpenPrevMenu: {
           Qt.callLater(loader.openPrevMenu)
        }

        onOpenNextMenu: {
            Qt.callLater(loader.openNextMenu)
        }

        onClosed: function(force) {
            loader.lastClosedByOutsidePress = Boolean(itemMenu.closedByOutsidePress)
            prv.scheduleUnload(force)
        }

        onOpened: {
            focusOnOpenedMenuTimer.start()
        }
    }

    function open(model, x = -1, y = -1) {
        prv.loadMenu()

        var menu = loader.menu
        menu.parent = loader.parent
        menu.anchorItem = menuAnchorItem

        update(model, x, y)
        menu.open()

        Qt.callLater(loader.opened)
    }

    function toggleOpened(model, x = -1, y = -1) {
        prv.loadMenu()

        var menu = loader.menu
        if (menu.isOpened) {
            menu.close()
            return
        }

        open(model, x, y)
    }

    function toggleOpenedWithAlign(model, align) {
        prv.loadMenu()

        loader.menu.preferredAlign = align

        toggleOpened(model)
    }

    function close() {
        if (loader.isMenuOpened) {
            loader.menu.close()
        }
    }

    function update(model, x = -1, y = -1) {
        var menu = loader.menu
        if (!Boolean(menu)) {
            return
        }

        menu.closeSubMenu()

        menu.model = model

        if (x !== -1) {
            menu.x = x
        }

        if (y !== -1) {
            menu.y = y
        }
    }

    Timer {
        id: focusOnOpenedMenuTimer

        interval: 50
        running: false
        repeat: false

        onTriggered: {
            if (loader.menu) {
                loader.menu.requestFocus()
            }
        }
    }
}
