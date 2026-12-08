/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited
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
#include "sharedparttreeitem.h"

#include <algorithm>

#include "engraving/dom/sharedpart.h"
#include "engraving/dom/score.h"

#include "notation/inotation.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace muse;

SharedPartTreeItem::SharedPartTreeItem(IMasterNotationPtr masterNotation, INotationPtr notation, QObject* parent)
    : PartTreeItem(masterNotation, notation, parent, LayoutPanelItemType::ItemType::SHARED_PART)
{
}

void SharedPartTreeItem::init(const notation::Part* part)
{
    PartTreeItem::init(part);

    updateCombined();
}

bool SharedPartTreeItem::isCombined() const
{
    return m_isCombined;
}

bool SharedPartTreeItem::applyDrop(const AbstractLayoutPanelTreeItem* dragged)
{
    return notation()->parts()->movePartsToSharedPart({ dragged->id() }, id());
}

bool SharedPartTreeItem::isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>&) const
{
    // Its instruments follow the selection instead
    return false;
}

void SharedPartTreeItem::onScoreChanged(const mu::engraving::ScoreChanges& changes)
{
    updateVisibility();

    if (isTitleAffected(changes)) {
        setTitle(part()->partName().simplified());
    }

    updateCombined();
}

void SharedPartTreeItem::updateCombined()
{
    const bool combined = engraving::toSharedPart(part())->enabled();
    setIsExpandable(combined);

    if (m_isCombined == combined) {
        return;
    }

    m_isCombined = combined;
    emit isCombinedChanged();
}

bool SharedPartTreeItem::isTitleAffected(const mu::engraving::ScoreChanges& changes) const
{
    const engraving::SharedPart* sharedPart = engraving::toSharedPart(part());
    const std::vector<engraving::Part*>& originParts = sharedPart->originParts();

    for (const auto& changed : changes.changedObjects) {
        const engraving::EngravingObject* object = changed.first;
        if (object == sharedPart || std::find(originParts.cbegin(), originParts.cend(), object) != originParts.cend()) {
            return true;
        }
    }

    return false;
}
