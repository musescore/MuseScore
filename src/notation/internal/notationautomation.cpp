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

#include "notationautomation.h"

#include "engraving/dom/masterscore.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "translation.h"
#include "log.h"

using namespace mu::notation;

NotationAutomation::NotationAutomation(INotationUndoStackPtr undoStack)
    : m_undoStack(std::move(undoStack))
{
}

void NotationAutomation::onTransactionCommitted(const engraving::UndoableTransaction* transaction)
{
    if (m_isAutomationModeEnabled) {
        m_automationModeTransactions.insert(transaction);
    }
}

void NotationAutomation::onTransactionAboutToUndoRedo(const engraving::UndoableTransaction* transaction)
{
    // Edits made in automation mode should enable automation mode when undone/redone, edits made
    // outside automation mode should disable automation mode when undone/redone...
    setAutomationModeEnabled(muse::contains(m_automationModeTransactions, transaction));
}

bool NotationAutomation::isAutomationModeEnabled() const
{
    return m_isAutomationModeEnabled;
}

void NotationAutomation::setAutomationModeEnabled(bool enabled)
{
    if (m_isAutomationModeEnabled == enabled) {
        return;
    }
    m_isAutomationModeEnabled = enabled;
    m_automationModeEnabledChanged.notify();
}

muse::async::Notification NotationAutomation::automationModeEnabledChanged() const
{
    return m_automationModeEnabledChanged;
}

AutomationDataConstPtr NotationAutomation::automationData() const
{
    return m_masterScore ? m_masterScore->automationData() : nullptr;
}

void NotationAutomation::editPoints(const AutomationCurveKey& key, AutomationPointEdits& edits)
{
    IF_ASSERT_FAILED(m_masterScore && m_undoStack) {
        return;
    }

    m_undoStack->transaction(muse::TranslatableString("undoableAction", "Edit automation points"),
                             [&](engraving::Transaction&) {
        m_masterScore->editAutomationPoints(key, edits);
    });
}

muse::async::Notification NotationAutomation::resetEditStateRequested() const
{
    return m_resetEditStateRequested;
}

muse::Ret NotationAutomation::navigate(MoveDirection direction, bool toTopBottom)
{
    if (!m_navigateFunc) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    m_navigateFunc(direction, toTopBottom);
    return muse::make_ok();
}

muse::Ret NotationAutomation::nudge(MoveDirection direction, bool more)
{
    if (!m_nudgeFunc) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    m_nudgeFunc(direction, more);
    return muse::make_ok();
}

muse::Ret NotationAutomation::deleteSelected(MoveDirection selectDirection)
{
    if (!m_deleteSelectedFunc) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    m_deleteSelectedFunc(selectDirection);
    return muse::make_ok();
}

void NotationAutomation::setNavigateFunc(const std::function<void(MoveDirection direction, bool toTopBottom)>& func)
{
    m_navigateFunc = func;
}

void NotationAutomation::setNudgeFunc(const std::function<void(MoveDirection direction, bool more)>& func)
{
    m_nudgeFunc = func;
}

void NotationAutomation::setDeleteSelectedFunc(const std::function<void(MoveDirection selectDirection)>& func)
{
    m_deleteSelectedFunc = func;
}

void NotationAutomation::setMasterScore(engraving::MasterScore* masterScore)
{
    m_masterScore = masterScore;
    m_automationModeTransactions.clear();

    engraving::UndoStack* undo = m_masterScore ? m_masterScore->undoStack() : nullptr;
    IF_ASSERT_FAILED(undo) {
        return;
    }

    undo->transactionCommittedChannel().onReceive(this, [this](const engraving::UndoableTransaction* transaction) {
        onTransactionCommitted(transaction);
    });

    undo->transactionAboutToUndoRedoChannel().onReceive(this, [this](const engraving::UndoableTransaction* transaction) {
        onTransactionAboutToUndoRedo(transaction);
    });

    undo->transactionAboutToBeDeletedChannel().onReceive(this, [this](const engraving::UndoableTransaction* transaction) {
        m_automationModeTransactions.erase(transaction);
    });
}
