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

import Muse.Ui
import Muse.UiComponents
import MuseScore.Inspector

Rectangle {
    id: root

    property alias model: sectionList.model
    property var notationView: null

    property NavigationSection navigationSection: null
    property int navigationOrderStart: 1

    color: ui.theme.backgroundPrimaryColor

    onVisibleChanged: {
        inspectorListModel.setInspectorVisible(root.visible)
    }

    function focusFirstItem() {
        var item = sectionList.itemAtIndex(0)
        if (item) {
            item.navigationPanel.requestActive()
        }
    }

    InspectorPopupControllerModel {
        id: popupController
    }

    onNotationViewChanged: {
        popupController.setNotationView(root.notationView)
    }

    StyledListView {
        id: sectionList
        anchors.fill: parent

        // Local patch (web/android): scale the inspector layout with the UI font.
        topMargin: Math.round(12 * ui.theme.uiScale)
        bottomMargin: Math.round(12 * ui.theme.uiScale)

        spacing: Math.round(12 * ui.theme.uiScale)

        interactive: !popupController.isAnyPopupOpen

        function ensureContentVisible(invisibleContentHeight) {
            if (sectionList.contentY + invisibleContentHeight > 0) {
                sectionList.contentY += invisibleContentHeight
            } else {
                sectionList.contentY = 0
            }
        }

        Behavior on contentY {
            NumberAnimation { duration: 250 }
        }

        model: InspectorListModel {
            id: inspectorListModel
        }

        onContentHeightChanged: {
            returnToBounds()

            if (contentHeight > cacheBuffer) {
                cacheBuffer = contentHeight
            }
        }

        onContentYChanged: {
            popupController.repositionPopupIfNeed()
        }

        delegate: Column {
            id: delegateItem

            required property AbstractInspectorModel inspectorSectionModel
            required property int index

            width: ListView.view.width
            spacing: sectionList.spacing

            property var navigationPanel: _item.navigationPanel

            SeparatorLine {
                visible: delegateItem.index !== 0
            }

            InspectorSectionDelegate {
                id: _item

                anchors.left: parent.left
                anchors.leftMargin: Math.round(12 * ui.theme.uiScale)
                anchors.right: parent.right
                anchors.rightMargin: Math.round(12 * ui.theme.uiScale)

                sectionModel: delegateItem.inspectorSectionModel
                anchorItem: root
                navigationPanel.section: root.navigationSection
                navigationPanel.order: root.navigationOrderStart + delegateItem.index

                onEnsureContentVisibleRequested: function(invisibleContentHeight) {
                    sectionList.ensureContentVisible(invisibleContentHeight)
                }
            }
        }
    }
}
