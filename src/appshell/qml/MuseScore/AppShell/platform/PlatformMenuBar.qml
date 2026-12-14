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
import Qt.labs.platform as PLATFORM

import MuseScore.AppShell

Item {
    id: root

    readonly property bool available: menuModel.isGlobalMenuAvailable()

    PLATFORM.MenuBar {
        id: menuBar
    }

    PlatformAppMenuModel {
        id: menuModel
    }

    function load() {
        menuModel.load()

        var items = menuModel.items
        for (var i in items) {
            var item = items[i]
            var menu = makeMenu(item)

            menuBar.addMenu(menu)

            menu.load()

            item.subitemsChanged.connect(function(subitems, menuId) {
                for (var l in menuBar.menus) {
                    var menu = menuBar.menus[l]
                    if (menu.id === menuId) {
                        menu.subitems = subitems
                        menu.load()
                    }
                }
            })
        }

        menuModel.itemsChanged.connect(function() {
            for (var i in menuModel.items) {
                var menu = menuBar.menus[i]
                menu.subitems = menuModel.items[i].subitems
                menu.load()
            }
        })
    }

    function makeMenu(menuInfo) {
        var menu = menuComponent.createObject(menuBar)

        setUpMenu(menu, menuInfo)

        return menu
    }

    function setUpMenu(menu, menuInfo) {
        menu.id = menuInfo.id
        menu.title = menuInfo.title
        menu.enabled = menuInfo.enabled
        menu.subitems = menuInfo.subitems

        menuInfo.subitemsChanged.connect(function(subitems, menuId) {
            if (menu.id === menuId) {
                menu.subitems = subitems
                menu.load()
            }
        })
    }

    function makeMenuItem(parentMenu, itemInfo) {
        var menuItem = menuItemComponent.createObject(parentMenu)

        setUpMenuItem(menuItem, itemInfo)
        menuItem.info = itemInfo

        return menuItem
    }

    function setUpMenuItem(menuItem, itemInfo) {
        menuItem.id = itemInfo.id
        menuItem.text = itemInfo.title + "\t" + itemInfo.portableShortcuts
        menuItem.enabled = itemInfo.enabled
        menuItem.checked = itemInfo.checked
        menuItem.checkable = itemInfo.checkable
        menuItem.separator = !Boolean(itemInfo.title)
        menuItem.role = itemInfo.role
    }

    Component {
        id: menuComponent

        PLATFORM.Menu {
            property string id: ""
            property var subitems: []

            function load() {
                clear()

                for (var i in subitems) {
                    var item = subitems[i]
                    if (!Boolean(item)) {
                        continue
                    }

                    var isMenu = Boolean(item.subitems) && item.subitems.length > 0

                    if (isMenu) {
                        let menu = root.makeMenu(item)
                        addMenu(menu)
                        menu.load()
                    } else {
                        let menuItem = root.makeMenuItem(this, item)
                        addItem(menuItem)
                    }
                }
            }

            function update() {
                for (var i in subitems) {
                    let item = subitems[i]
                    let isMenu = Boolean(item.subitems) && item.subitems.length > 0

                    if (isMenu) {
                        root.setUpMenu(items[i].subMenu, item)
                    } else {
                        root.setUpMenuItem(items[i], item)
                    }
                }
            }

            onAboutToShow: {
                update()
            }
        }
    }

    Component {
        id: menuItemComponent

        PLATFORM.MenuItem {
            id: nativeItem

            property string id: ""
            property var info: null

            // AppKit checks the enabled flag for shortcuts even while the menu is closed,
            // so aboutToShow is too late to update it.
            property Connections infoConnections: Connections {
                target: nativeItem.info

                function onStateChanged() {
                    // Connections has its own `enabled`
                    nativeItem.enabled = nativeItem.info.enabled
                    nativeItem.checked = nativeItem.info.checked
                }
            }

            onTriggered: {
                Qt.callLater(menuModel.handleMenuItem, id)
            }
        }
    }
}
