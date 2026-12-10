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

#include "notationtoolbarmodel.h"

#include "uicomponents/qml/Muse/UiComponents/toolbaritem.h"

#include "notation/notationcommands.h"
#include "appshell/appshellcommands.h"

using namespace muse;
using namespace mu::notation;
using namespace muse::uicomponents;

void NotationToolBarModel::load()
{
    if (m_loaded) {
        return;
    }

    AbstractToolBarModel::load();

    std::vector<rcommand::Command> commands = {
        OpenPartsCommand::id,
        appshell::DOCK_TOGGLE_MIXER_COMMAND,
        TOGGLE_AUTOMATION_COMMAND
    };

    ToolBarItemList items;
    for (const rcommand::Command& command : commands) {
        ToolBarItem* item = makeItem(command);
        if (!item) {
            continue;
        }

        item->setShowTitle(!isCompactMode());
        item->setIsTitleBold(true);

        items << item;
    }

    setItems(items);

    context()->masterNotationChanged().onNotify(this, [this]() {
        load();
    });

    m_loaded = true;
}

void NotationToolBarModel::onCommandStateChanged(const rcommand::Command& command, const rcommand::CommandState& state)
{
    AbstractToolBarModel::onCommandStateChanged(command, state);
}
