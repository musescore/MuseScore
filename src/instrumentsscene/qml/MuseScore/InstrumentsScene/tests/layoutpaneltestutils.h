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

#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"

#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/abstractlayoutpaneltreeitem.h"
#include "instrumentsscene/qml/MuseScore/InstrumentsScene/internal/systemobjectslayertreeitem.h"

namespace mu::instrumentsscene {
using Rows = std::vector<std::string>;
using SharedGroups = std::vector<std::pair<std::string, Rows> >;
using RowMove = AbstractLayoutPanelTreeItem::RowMove;

inline bool operator==(const RowMove& a, const RowMove& b)
{
    return a.sourceRow == b.sourceRow && a.count == b.count && a.destinationRow == b.destinationRow
           && a.destinationParent == b.destinationParent;
}

inline void PrintTo(const RowMove& move, std::ostream* os)
{
    *os << "{ " << move.sourceRow << ", " << move.count << ", " << move.destinationRow << ", " << move.destinationParent << " }";
}

//! E.g. "Flute", or "Markings (Flute)" and "Markings (Flute, staff 2)" for system markings rows
inline Rows rowNames(const QList<AbstractLayoutPanelTreeItem*>& items)
{
    Rows names;
    names.reserve(items.size());

    for (const AbstractLayoutPanelTreeItem* item : items) {
        if (item->type() != LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
            names.push_back(item->title().toStdString());
            continue;
        }

        const engraving::Staff* staff = static_cast<const SystemObjectsLayerTreeItem*>(item)->staff();
        muse::String name = u"Markings (" + staff->part()->partName();
        if (staff->rstaff() > 0) {
            name += u", staff " + muse::String::number(staff->rstaff() + 1);
        }

        names.push_back((name + u")").toStdString());
    }

    return names;
}

//! Each group's title and its rows, in panel order
inline SharedGroups groupRows(const QList<AbstractLayoutPanelTreeItem*>& topLevelItems)
{
    SharedGroups groups;
    for (const AbstractLayoutPanelTreeItem* item : topLevelItems) {
        if (item->type() == LayoutPanelItemType::SHARED_PART) {
            groups.emplace_back(item->title().toStdString(), rowNames(item->childItems()));
        }
    }

    return groups;
}
}
