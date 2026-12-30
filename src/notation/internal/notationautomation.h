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
#include "../inotationundostack.h"

#include "async/asyncable.h"
#include "async/notification.h"

namespace mu::engraving {
class MasterScore;
class UndoableTransaction;
}

namespace mu::notation {
class NotationAutomation : public INotationAutomation, public muse::async::Asyncable
{
public:
    explicit NotationAutomation(INotationUndoStackPtr undoStack);

    bool isAutomationModeEnabled() const override;
    void setAutomationModeEnabled(bool enabled) override;
    muse::async::Notification automationModeEnabledChanged() const override;

    AutomationDataConstPtr automationData() const override;
    void editPoints(const AutomationCurveKey& key, AutomationPointEdits& edits) override;

    muse::async::Notification resetEditStateRequested() const override;

    muse::Ret navigate(MoveDirection direction, bool toTopBottom) override;
    muse::Ret nudge(MoveDirection direction, bool more) override;
    muse::Ret deleteSelected(MoveDirection selectDirection) override;

    void setNavigateFunc(const std::function<void(MoveDirection direction, bool toTopBottom)>& func) override;
    void setNudgeFunc(const std::function<void(MoveDirection direction, bool more)>& func) override;
    void setDeleteSelectedFunc(const std::function<void(MoveDirection selectDirection)>& func) override;

    //! NOTE: called by MasterNotation whenever the underlying score changes
    void setMasterScore(engraving::MasterScore* masterScore);

private:
    void onTransactionCommitted(const engraving::UndoableTransaction* transaction);
    void onTransactionAboutToUndoRedo(const engraving::UndoableTransaction* transaction);

    bool m_isAutomationModeEnabled = false;
    muse::async::Notification m_automationModeEnabledChanged;

    // These are the transactions that have been committed with automation mode ON...
    std::set<const engraving::UndoableTransaction*> m_automationModeTransactions;

    muse::async::Notification m_resetEditStateRequested;

    std::function<void(MoveDirection direction, bool toTopBottom)> m_navigateFunc;
    std::function<void(MoveDirection direction, bool more)> m_nudgeFunc;
    std::function<void(MoveDirection selectDirection)> m_deleteSelectedFunc;

    engraving::MasterScore* m_masterScore = nullptr;
    const INotationUndoStackPtr m_undoStack;
};
}
