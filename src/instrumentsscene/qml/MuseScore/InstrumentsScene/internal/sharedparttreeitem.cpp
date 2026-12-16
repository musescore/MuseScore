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

bool SharedPartTreeItem::isAlwaysExpanded() const
{
    return !m_isCombined;
}

bool SharedPartTreeItem::applyDrop(const AbstractLayoutPanelTreeItem* dragged)
{
    return notation()->parts()->movePartsToSharedPart({ dragged->id() }, id());
}

std::optional<AbstractLayoutPanelTreeItem::RowMove> SharedPartTreeItem::resolveMove(int firstRow, int lastRow, int targetRow) const
{
    // Markings above the first instrument or below the last one are outside the group
    if (childType(firstRow) == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
        const int count = lastRow - firstRow + 1;

        if (targetRow < 0) {
            return RowMove { firstRow, count, row(), parentItem() };
        }

        if (targetRow > firstRow && targetRow >= lastPartRow()) {
            return RowMove { firstRow, count, row() + 1, parentItem() };
        }
    }

    return PartTreeItem::resolveMove(firstRow, lastRow, targetRow);
}

bool SharedPartTreeItem::canDragChildOut(int row) const
{
    return hasPartOutside({ childAtRow(row) });
}

bool SharedPartTreeItem::passesStateToChildren() const
{
    // Its instruments are selected and hidden on their own
    return false;
}

void SharedPartTreeItem::applyChildrenOrderToScore()
{
    // The score has one order for all instruments, groups included
    parentItem()->applyChildrenOrderToScore();
}

bool SharedPartTreeItem::canRemoveChildren(const QList<AbstractLayoutPanelTreeItem*>& children) const
{
    // Not all of its instruments: removing the group does that
    return hasPartOutside(children);
}

void SharedPartTreeItem::collectRemoval(INotationParts::ItemsRemoval& removal) const
{
    PartTreeItem::collectRemoval(removal);

    for (const AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() == LayoutPanelItemType::PART) {
            child->collectRemoval(removal);
        }
    }
}

bool SharedPartTreeItem::isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>&) const
{
    // Its instruments follow the selection instead
    return false;
}

void SharedPartTreeItem::onScoreChanged(const mu::engraving::ScoreChanges& changes)
{
    updateVisibility();
    setTitle(part()->partName().simplified());
    updateCombined();

    AbstractLayoutPanelTreeItem::onScoreChanged(changes);
}

bool SharedPartTreeItem::hasPartOutside(const QList<AbstractLayoutPanelTreeItem*>& children) const
{
    const auto isPart = [](const AbstractLayoutPanelTreeItem* child) {
        return child->type() == LayoutPanelItemType::PART;
    };

    const QList<AbstractLayoutPanelTreeItem*>& allChildren = childItems();
    const qsizetype leavingPartCount = std::count_if(children.cbegin(), children.cend(), isPart);

    return leavingPartCount < std::count_if(allChildren.cbegin(), allChildren.cend(), isPart);
}

int SharedPartTreeItem::lastPartRow() const
{
    for (int row = childCount() - 1; row >= 0; --row) {
        if (childType(row) == LayoutPanelItemType::PART) {
            return row;
        }
    }

    return -1;
}

void SharedPartTreeItem::updateCombined()
{
    const bool combined = engraving::toSharedPart(part())->enabled();
    if (m_isCombined == combined) {
        return;
    }

    m_isCombined = combined;
    emit isCombinedChanged();
    emit isAlwaysExpandedChanged();
}
