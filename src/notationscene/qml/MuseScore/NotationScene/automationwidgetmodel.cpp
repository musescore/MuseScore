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

#include "automationwidgetmodel.h"

#include "automation/notationautomationutils.h"
#include "notation/notationcommands.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::uicomponents;

AutomationWidgetModel::AutomationWidgetModel(QObject* parent)
    : AbstractMenuModel(parent)
{
}

void AutomationWidgetModel::load()
{
    AbstractMenuModel::load();

    commandsController()->automationModeEnabledChanged().onNotify(this, [this]() {
        emit isVisibleChanged();
    }, async::Asyncable::Mode::SetReplace /* FIXME */);

    notationConfiguration()->currentAutomationLaneChanged().onNotify(this, [this]() {
        updateChecked();
        emit currentTypeChanged();
    }, async::Asyncable::Mode::SetReplace /* FIXME */);

    if (items().empty()) {
        buildItems();
    } else {
        updateChecked();
    }
}

bool AutomationWidgetModel::isVisible() const
{
    return commandsController()->isAutomationModeEnabled();
}

QString AutomationWidgetModel::currentTypeTitle() const
{
    const AutomationLane lane = notationConfiguration()->currentAutomationLane();
    const TranslatableString title = NotationAutomationUtils::laneTitle(lane);
    return title.translated().toQString();
}

void AutomationWidgetModel::buildItems()
{
    MenuItemList items {
        makeLaneItem(AutomationLane::Dynamics),
        makeLaneItem(AutomationLane::Volume),
        makeLaneItem(AutomationLane::Pan),
        makeSeparator(),
        makeLaneItem(AutomationLane::MasterVolume),
        makeLaneItem(AutomationLane::MasterPan),
        makeSeparator(),
        makeLaneItem(AutomationLane::Tempo),
    };

    setItems(items);
}

void AutomationWidgetModel::updateChecked()
{
    const AutomationLane currentLane = notationConfiguration()->currentAutomationLane();

    for (MenuItem* item : items()) {
        SelectAutomationTypeCommand command;
        if (!rcommand::fromInputParams(item->commandQuery().params(), command)) {
            continue;
        }
        item->setChecked(command.type == currentLane);
    }
}

MenuItem* AutomationWidgetModel::makeLaneItem(AutomationLane lane)
{
    MenuItem* item = makeMenuItem(SelectAutomationTypeCommand::id, NotationAutomationUtils::laneTitle(lane));
    if (!item) {
        return item;
    }

    const rcommand::Params params = rcommand::toInputParams(SelectAutomationTypeCommand { lane });
    const rcommand::CommandQuery query = rcommand::make_query(SelectAutomationTypeCommand::id, params);
    item->setCommandQuery(query);

    item->setChecked(notationConfiguration()->currentAutomationLane() == lane);

    return item;
}

void AutomationWidgetModel::onCommandStateChanged(const rcommand::Command& command, const rcommand::CommandState& state)
{
    if (command == SelectAutomationTypeCommand::id) {
        return;
    }
    AbstractMenuModel::onCommandStateChanged(command, state);
}
