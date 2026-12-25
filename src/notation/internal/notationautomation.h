/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include "../inotationautomation.h"
#include "../inotationconfiguration.h"
#include "../inotationundostack.h"

#include "async/asyncable.h"
#include "async/notification.h"
#include "modularity/ioc.h"
#include "project/iprojectsession.h"

namespace mu::engraving {
class MasterScore;
}

namespace mu::project {
class INotationProject;
}

namespace mu::notation {
class NotationAutomation : public INotationAutomation, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<project::IProjectSession> projectSession = { this };

public:
    NotationAutomation(project::INotationProject* project, INotationUndoStackPtr undoStack, const muse::modularity::ContextPtr& iocCtx);

    bool isAutomationModeEnabled() const override;
    void setAutomationModeEnabled(bool enabled) override;
    muse::async::Notification automationModeEnabledChanged() const override;

    AutomationDataConstPtr automationData() const override;
    void editPoints(const AutomationCurveKey& key, AutomationPointEdits& edits) override;

    AutomationCurveKeyList staffCurveKeys(const engraving::Score* score) const override;

    std::vector<AutomationPointKey> selectedPoints() const override;
    void setSelectedPoints(const std::vector<AutomationPointKey>& points) override;
    muse::async::Notification selectedPointsChanged() const override;

    muse::async::Notification resetEditStateRequested() const override;

    muse::Ret navigate(MoveDirection direction, bool toTopBottom) override;
    muse::Ret nudge(MoveDirection direction, bool more) override;
    muse::Ret deleteSelected(MoveDirection selectDirection) override;

    muse::async::Channel<AutomationActionResult> actionFinished() const override;

    //! NOTE: called by MasterNotation whenever the underlying score changes
    void setMasterScore(engraving::MasterScore* masterScore);

private:
    using Action = AutomationActionResult::Action;
    using Status = AutomationActionResult::Status;

    //! NOTE: The score of the current notation (e.g. a part), if it belongs to this master score
    const engraving::Score* currentScore() const;
    bool isMuseSamplerDynamics(const engraving::Score* score, const AutomationCurveKey& key, engraving::utick_t tick) const;

    void nudgeValue(MoveDirection direction, bool more);
    void nudgePosition(MoveDirection direction, bool more);

    void notifyActionFinished(Action action, Status status, MoveDirection direction,
                              const std::vector<AutomationPointKey>& previousSelection);

    bool m_isAutomationModeEnabled = false;
    muse::async::Notification m_automationModeEnabledChanged;

    muse::async::Notification m_resetEditStateRequested;

    std::vector<AutomationPointKey> m_selectedPoints;
    muse::async::Notification m_selectedPointsChanged;

    muse::async::Channel<AutomationActionResult> m_actionFinished;

    engraving::MasterScore* m_masterScore = nullptr;
    project::INotationProject* m_project = nullptr;
    const INotationUndoStackPtr m_undoStack;
};
}
