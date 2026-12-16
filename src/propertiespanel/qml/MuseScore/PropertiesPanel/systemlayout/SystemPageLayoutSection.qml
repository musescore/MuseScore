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
import QtQuick.Layouts

import Muse.UiComponents
import Muse.Ui
import MuseScore.PropertiesPanel

import "../common"
import "../measures"
import "."

PropertiesPanelSection {
    id: root

    required property SystemPageLayoutSettingsModel model

    readonly property bool isSystemTabAvailable: root.model ? root.model.isSystemTabAvailable : false

    implicitHeight: contentColumn.visible ? contentColumn.implicitHeight : switchToPageViewColumn.implicitHeight

    Column {
        id: switchToPageViewColumn

        width: parent.width
        spacing: 12

        visible: !contentColumn.visible

        StyledTextLabel {
            width: parent.width

            text: qsTrc("propertiespanel", "System and page layout options are available in page view.")
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }

        FlatButton {
            width: parent.width

            navigation.panel: root.navigationPanel
            navigation.name: "SwitchToPageView"
            navigation.row: root.navigationRowStart + 1

            text: qsTrc("propertiespanel", "Switch to page view")

            onClicked: {
                root.model.switchToPageView()
            }
        }
    }

    Column {
        id: contentColumn

        width: parent.width
        spacing: 12

        visible: root.model ? root.model.isSystemLayoutAvailable : false

        PropertiesPanelTabBar {
            id: tabBar

            visible: root.isSystemTabAvailable

            PropertiesPanelTabButton {
                text: qsTrc("propertiespanel", "System")

                navigation.name: "SystemTab"
                navigation.panel: root.navigationPanel
                navigation.row: root.navigationRowStart + 1

                maxWidth: tabBar.truncatedItemWidth
            }

            PropertiesPanelTabButton {
                text: qsTrc("propertiespanel", "Page")

                navigation.name: "PageTab"
                navigation.panel: root.navigationPanel
                navigation.row: root.navigationRowStart + 2

                maxWidth: tabBar.truncatedItemWidth
            }
        }

        StackLayout {
            id: lockMenu
            width: parent.width

            // Without the System tab (and the tab bar), only the Page section is available
            currentIndex: root.isSystemTabAvailable ? tabBar.currentIndex : pageSection.StackLayout.index

            height: itemAt(currentIndex)?.implicitHeight ?? 0

            MeasuresFlowSection {
                id: systemSection
                navigationPanel: root.navigationPanel
                navigationRowStart: root.navigationRowStart
                isLocked: root.model ? root.model.allSystemsAreLocked : false
                itemCount: root.model ? root.model.systemCount : 0
                lockLabel: qsTrc("propertiespanel", "Lock selected system(s)", "", root.model ? root.model.systemCount : 0)
                unlockLabel: qsTrc("propertiespanel", "Unlock selected system(s)", "", root.model ? root.model.systemCount : 0)
                lockToolTipTitle: qsTrc("propertiespanel", "Lock/unlock selected system(s)", "", root.model ? root.model.systemCount : 0)
                lockToolTipDescription: qsTrc("propertiespanel", "Keep measures on the selected system(s) together and prevent them from reflowing to the next system", root.model ? root.model.systemCount : 0)
                lockToolTipShortcut: root.model ? root.model.shortcutToggleSystemLock : ""
                lockNavigationName: "SystemLock"

                moveSectionTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to")
                                                                 : qsTrc("propertiespanel", "Move measures across systems")
                movePrevText: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Previous system")
                                                             : qsTrc("propertiespanel", "Previous")
                moveNextText: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Next system")
                                                             : qsTrc("propertiespanel", "Next")
                movePreviousToolTipTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to previous system")
                                                                         : qsTrc("propertiespanel", "Move measure(s) to previous system")
                moveNextToolTipTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to next system")
                                                                     : qsTrc("propertiespanel", "Move measure(s) to next system")

                movePreviousShortcut: root.model?.shortcutMoveMeasureUpSystem ?? ""
                moveNextShortcut: root.model ? root.model.shortcutMoveMeasureDownSystem : ""
                previousNavigationName: "SystemUp"
                nextNavigationName: "SystemDown"

                makeIntoText: qsTrc("propertiespanel", "New system from selection")
                makeIntoToolTipTitle: qsTrc("propertiespanel", "New system from selection")
                makeIntoToolTipDescription: qsTrc("propertiespanel", "Create a system containing only the selected measure(s)")
                makeIntoShortcut: root.model ? root.model.shortcutMakeIntoSystem : ""
                makeIntoNavigationName: "MakeSystem"

                isLockEnabled: root.model ? root.model.isToggleSystemLockEnabled : false
                isMoveNextPrevEnabled: root.model ? root.model.isMoveNextPrevSystemEnabled : false
                isMakeIntoEnabled: root.model ? root.model.isMakeIntoSystemEnabled : false

                controller: ({
                    movePrevious: () => root.model.moveMeasureUpSystem(),
                    moveNext: () => root.model.moveMeasureDownSystem(),
                    toggleLock: () => root.model.toggleSystemLock(),
                    makeInto: () => root.model.makeIntoSystem()
                })
            }

            MeasuresFlowSection {
                id: pageSection
                navigationPanel: root.navigationPanel
                navigationRowStart: root.navigationRowStart
                isLocked: root.model ? root.model.allPagesAreLocked : false
                itemCount: root.model ? root.model.pageCount : 0
                lockLabel: qsTrc("propertiespanel", "Lock selected page(s)", "", root.model ? root.model.pageCount : 0)
                unlockLabel: qsTrc("propertiespanel", "Unlock selected page(s)", "", root.model ? root.model.pageCount : 0)
                lockToolTipTitle: qsTrc("propertiespanel", "Lock/unlock selected page(s)", root.model ? root.model.pageCount : 0)
                lockToolTipDescription: qsTrc("propertiespanel", "Keep measures on the selected page(s) together and prevent them from reflowing to the next page", root.model ? root.model.pageCount : 0)
                lockToolTipShortcut: root.model ? root.model.shortcutTogglePageLock : ""
                lockNavigationName: "PageLock"

                moveSectionTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to")
                                                                 : qsTrc("propertiespanel", "Move systems across pages")
                movePrevText: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Previous page")
                                                             : qsTrc("propertiespanel", "Previous")
                moveNextText: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Next page")
                                                             : qsTrc("propertiespanel", "Next")
                movePreviousToolTipTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to previous page")
                                                                         : qsTrc("propertiespanel", "Move system(s) to previous page")
                moveNextToolTipTitle: root.model?.isBoxOnlySelection ? qsTrc("propertiespanel", "Move to next page")
                                                                     : qsTrc("propertiespanel", "Move system(s) to next page")

                movePreviousShortcut: root.model?.shortcutMoveSystemUpPage ?? ""
                moveNextShortcut: root.model ? root.model.shortcutMoveSystemDownPage : ""
                previousNavigationName: "PageUp"
                nextNavigationName: "PageDown"

                makeIntoText: qsTrc("propertiespanel", "New page from selection")
                makeIntoToolTipTitle: qsTrc("propertiespanel", "New page from selection")
                makeIntoToolTipDescription: qsTrc("propertiespanel", "Create a page containing only the selected measure(s)")
                makeIntoShortcut: root.model ? root.model.shortcutMakeIntoPage : ""
                makeIntoNavigationName: "MakePage"

                isLockEnabled: root.model ? root.model.isTogglePageLockEnabled : false
                isMoveNextPrevEnabled: root.model ? root.model.isMoveNextPrevPageEnabled : false
                isMakeIntoEnabled: root.model ? root.model.isMakeIntoPageEnabled : false

                controller: ({
                    movePrevious: () => root.model.moveSystemUpPage(),
                    moveNext: () => root.model.moveSystemDownPage(),
                    toggleLock: () => root.model.togglePageLock(),
                    makeInto: () => root.model.makeIntoPage()
                })
            }
        }
    }
}
