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

#include "selectionrangestatusmodel.h"

#include "log.h"

#include "notation/inotation.h"
#include "notation/inotationinteraction.h"

using namespace mu::notation;

SelectionRangeStatusModel::SelectionRangeStatusModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void SelectionRangeStatusModel::load()
{
    TRACEFUNC;

    onNotationChanged();

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onNotationChanged();
    });
}

void SelectionRangeStatusModel::revertToRange()
{
    if (const INotationInteractionPtr interaction = currentNotationInteraction()) {
        interaction->revertToRange();
    }
}

bool SelectionRangeStatusModel::canRevertToRange() const
{
    const INotationInteractionPtr interaction = currentNotationInteraction();
    return interaction && interaction->canRevertToRange();
}

void SelectionRangeStatusModel::onNotationChanged()
{
    emit canRevertToRangeChanged();

    const INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return;
    }

    interaction->selectionChanged().onNotify(this, [this]() {
        emit canRevertToRangeChanged();
    }, Asyncable::Mode::SetReplace);
}

INotationInteractionPtr SelectionRangeStatusModel::currentNotationInteraction() const
{
    const INotationPtr notation = projectSession()->currentNotation();
    return notation ? notation->interaction() : nullptr;
}
