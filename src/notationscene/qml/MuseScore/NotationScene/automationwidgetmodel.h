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

#pragma once

#include <qqmlintegration.h>

#include "uicomponents/qml/Muse/UiComponents/abstractmenumodel.h"

#include "modularity/ioc.h"
#include "notation/types/automationlane.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationcommandscontroller.h"

namespace mu::notation {
class AutomationWidgetModel : public muse::uicomponents::AbstractMenuModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool isVisible READ isVisible NOTIFY isVisibleChanged)
    Q_PROPERTY(QString currentTypeTitle READ currentTypeTitle NOTIFY currentTypeChanged)

    muse::GlobalInject<INotationConfiguration> notationConfiguration;
    muse::ContextInject<INotationCommandsController> commandsController = { this };

public:
    explicit AutomationWidgetModel(QObject* parent = nullptr);

    Q_INVOKABLE void load() override;

    bool isVisible() const;
    QString currentTypeTitle() const;

signals:
    void isVisibleChanged();
    void currentTypeChanged();

private:
    void onCommandStateChanged(const muse::rcommand::Command& command, const muse::rcommand::CommandState& state) override;

    muse::uicomponents::MenuItem* makeLaneItem(AutomationLane lane);

    void buildItems();
    void updateChecked();
};
}
