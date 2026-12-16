/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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
#include "roottreeitem.h"

#include "engraving/dom/score.h"

#include "parttreeitem.h"
#include "systemobjectslayertreeitem.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace muse;

static inline bool isPartItem(const AbstractLayoutPanelTreeItem* item)
{
    return item->type() == LayoutPanelItemType::PART || item->type() == LayoutPanelItemType::SHARED_PART;
}

static const PartTreeItem* nextPartItemAfter(const std::vector<AbstractLayoutPanelTreeItem*>& items, size_t row)
{
    for (size_t i = row + 1; i < items.size(); ++i) {
        if (items.at(i)->type() != LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
            return dynamic_cast<const PartTreeItem*>(items.at(i));
        }
    }

    return nullptr;
}

RootTreeItem::RootTreeItem(IMasterNotationPtr masterNotation, INotationPtr notation, QObject* parent)
    : AbstractLayoutPanelTreeItem(LayoutPanelItemType::ROOT, masterNotation, notation, parent)
{
}

std::vector<AbstractLayoutPanelTreeItem*> RootTreeItem::partLevelRows() const
{
    std::vector<AbstractLayoutPanelTreeItem*> rows;
    rows.reserve(childCount());

    for (AbstractLayoutPanelTreeItem* child : childItems()) {
        rows.push_back(child);
        if (child->type() == LayoutPanelItemType::SHARED_PART) {
            const QList<AbstractLayoutPanelTreeItem*>& members = child->childItems();
            rows.insert(rows.end(), members.cbegin(), members.cend());
        }
    }

    return rows;
}

PartTreeItem* RootTreeItem::partItem(const ID& partId) const
{
    for (AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() == LayoutPanelItemType::PART && child->id() == partId) {
            return static_cast<PartTreeItem*>(child);
        }

        if (child->type() == LayoutPanelItemType::SHARED_PART) {
            if (AbstractLayoutPanelTreeItem* member = child->childAtId(partId, LayoutPanelItemType::PART)) {
                return static_cast<PartTreeItem*>(member);
            }
        }
    }

    return nullptr;
}

void RootTreeItem::applyChildrenOrderToScore()
{
    INotationParts::PartsLayout layout;
    std::vector<std::pair<SystemObjectsLayerTreeItem*, const Staff*> > layerDestinations;

    const std::vector<AbstractLayoutPanelTreeItem*> rows = partLevelRows();

    for (size_t row = 0; row < rows.size(); ++row) {
        AbstractLayoutPanelTreeItem* child = rows.at(row);
        if (isPartItem(child)) {
            INotationParts::PartPlacement placement { child->id() };
            if (child->parentItem() != this) {
                placement.sharedPartId = child->parentItem()->id();
            }
            layout.parts.push_back(placement);
            continue;
        }

        // The first row's markings are always on the top staff
        if (row == 0 || child->type() != LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
            continue;
        }

        auto layer = static_cast<SystemObjectsLayerTreeItem*>(child);
        const Staff* staff = layer->staff();
        const PartTreeItem* partItemBelow = nextPartItemAfter(rows, row);
        const Part* partBelow = partItemBelow ? partItemBelow->part() : nullptr;
        const Staff* destination = nullptr;

        if (!partBelow) {
            destination = staff->score()->staves().back();
        } else if (partBelow == staff->part() && !staff->hasSystemObjectsBelowBottomStaff()) {
            destination = staff;
        } else {
            destination = partBelow->staff(0);
        }

        layerDestinations.emplace_back(layer, destination);
        layout.systemObjects.push_back({ staff->id(), destination->id(), !partBelow });
    }

    notation()->parts()->setPartsLayout(layout);

    // Markings that couldn't move are put back when the panel updates its markings rows
    for (const auto& [layer, destination] : layerDestinations) {
        layer->setStaff(destination);
    }
}

bool RootTreeItem::canRemoveChildren(const QList<AbstractLayoutPanelTreeItem*>&) const
{
    return true;
}

std::optional<RootTreeItem::RowMove> RootTreeItem::resolveMove(int firstRow, int lastRow, int targetRow) const
{
    // The top markings row stays first
    const int minRow = childType(0) == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER ? 1 : 0;
    if (firstRow < minRow || targetRow < minRow) {
        return std::nullopt;
    }

    return AbstractLayoutPanelTreeItem::resolveMove(firstRow, lastRow, targetRow);
}
