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
#include "parttreeitem.h"

#include <algorithm>

#include "async/notifylist.h"

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/linkedobjects.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/dom/staff.h"

#include "notation/inotation.h"
#include "notation/inotationparts.h"

#include "stafftreeitem.h"

#include "log.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

PartTreeItem::PartTreeItem(IMasterNotationPtr masterNotation, INotationPtr notation, QObject* parent, LayoutPanelItemType::ItemType type)
    : AbstractLayoutPanelTreeItem(type, masterNotation, notation, parent), Contextable(iocCtxForQmlObject(this))
{
    setSettingsAvailable(true);
    setIsExpandable(true);
    setIsSelectable(true);

    listenVisibilityChanged();
}

void PartTreeItem::init(const notation::Part* masterPart)
{
    IF_ASSERT_FAILED(masterPart) {
        return;
    }

    const Part* part = notation()->parts()->part(masterPart->id());
    m_partExists = part != nullptr;

    if (!m_partExists) {
        part = masterPart;
    }

    bool visible = m_partExists && part->getProperty(Pid::VISIBLE).toBool();
    bool enabled = !isCombinedOntoSharedStaves(part);

    setId(part->id());

    const String instName = part->partName();
    setTitle(instName.simplified()); // Collapse whitespace...

    setIsVisible(visible);
    setIsEnabled(enabled);
    setIsRemovable(m_partExists);
    setSettingsEnabled(m_partExists);

    m_part = part;
    m_ignoreVisibilityChange = false;
}

const Part* PartTreeItem::part() const
{
    return m_part;
}

bool PartTreeItem::existsInScore() const
{
    return m_partExists;
}

LayoutPanelItemType::SharedGroupRole PartTreeItem::sharedGroupRole() const
{
    return m_sharedGroupRole;
}

PartTreeItem* PartTreeItem::sharedGroupHeader() const
{
    return m_sharedGroupHeader.data();
}

void PartTreeItem::setSharedGroup(LayoutPanelItemType::SharedGroupRole role, PartTreeItem* header)
{
    if (m_sharedGroupRole == role && m_sharedGroupHeader == header) {
        return;
    }

    m_sharedGroupRole = role;
    m_sharedGroupHeader = header;
    emit sharedGroupChanged();
}

void PartTreeItem::onScoreChanged(const mu::engraving::ScoreChanges&)
{
    if (!m_part) {
        return;
    }

    setTitle(m_part->partName().simplified());
    updateVisibility();
    setIsEnabled(!isCombinedOntoSharedStaves(m_part));
}

void PartTreeItem::onChildrenChanged()
{
    updateStaffLinks();
}

bool PartTreeItem::isCombinedOntoSharedStaves(const Part* part) const
{
    if (!notation()->isMaster()) {
        return false;
    }

    return part->sharedPart() && part->sharedPart()->enabled();
}

void PartTreeItem::updateVisibility()
{
    m_ignoreVisibilityChange = true;
    setIsVisible(m_partExists && m_part->getProperty(Pid::VISIBLE).toBool());
    m_ignoreVisibilityChange = false;
}

void PartTreeItem::listenVisibilityChanged()
{
    connect(this, &AbstractLayoutPanelTreeItem::isVisibleChanged, this, [this](bool isVisible) {
        if (m_ignoreVisibilityChange) {
            return;
        }

        INotationPartsPtr parts = notation()->parts();
        if (!parts) {
            return;
        }

        if (parts->partExists(id())) {
            parts->setPartVisible(id(), isVisible);
        } else if (isVisible) {
            createAndAddPart(id());
        }
    });
}

void PartTreeItem::createAndAddPart(const ID& masterPartId)
{
    const Part* masterPart = masterNotation()->parts()->part(masterPartId);
    if (!masterPart) {
        return;
    }

    size_t index = resolveNewPartIndex(masterPartId);

    // The clone would keep the main score's shared part, which doesn't exist in parts. While it's enabled
    // (instruments combined), the instrument would stay hidden in the part (see Part::show())
    Part* part = masterPart->clone();
    part->setSharedPart(nullptr);

    notation()->parts()->insertPart(part, index);
}

size_t PartTreeItem::resolveNewPartIndex(const ID& partId) const
{
    IF_ASSERT_FAILED(parentItem()) {
        return 0;
    }

    bool partFound = false;
    ID firstVisiblePartId;

    for (const AbstractLayoutPanelTreeItem* item : parentItem()->childItems()) {
        if (item->id() == partId) {
            partFound = true;
            continue;
        }

        if (!partFound) {
            continue;
        }

        if (item->isVisible()) {
            firstVisiblePartId = item->id();
            break;
        }
    }

    auto parts = notation()->parts()->partList();

    for (size_t i = 0; i < parts.size(); ++i) {
        if (ID(parts[i]->id()) == firstVisiblePartId) {
            return i;
        }
    }

    return parts.size();
}

void PartTreeItem::applyChildrenOrderToScore()
{
    IDList staffIds;
    for (const AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() == LayoutPanelItemType::STAFF) {
            staffIds.push_back(child->id());
        }
    }

    notation()->parts()->reorderStaves(staffIds);
}

bool PartTreeItem::needsRemovalConfirmation() const
{
    // Also removed from the part scores
    return !masterNotation()->excerpts().empty();
}

void PartTreeItem::removeChildrenFromScore(const QList<AbstractLayoutPanelTreeItem*>& children)
{
    INotationParts::ItemsRemoval removal;

    for (const AbstractLayoutPanelTreeItem* child : children) {
        removal.staffIds.push_back(child->id());
    }

    masterNotation()->parts()->removeItems(removal);
}

bool PartTreeItem::canAcceptDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition) const
{
    // Only from above: resolveMove() puts it after the group
    return !groupToJoin(dragged) || dragged->row() < row();
}

AbstractLayoutPanelTreeItem* PartTreeItem::dropTarget(const AbstractLayoutPanelTreeItem* dragged,
                                                      LayoutPanelItemType::DropPosition position) const
{
    return position == LayoutPanelItemType::ON_ITEM ? groupToJoin(dragged) : nullptr;
}

PartTreeItem* PartTreeItem::groupToJoin(const AbstractLayoutPanelTreeItem* dragged) const
{
    if (dragged->type() != LayoutPanelItemType::PART) {
        return nullptr;
    }

    const PartTreeItem* draggedPart = static_cast<const PartTreeItem*>(dragged);
    if (!notation()->parts()->canShareStaves(draggedPart->part())) {
        return nullptr;
    }

    PartTreeItem* group = sharedGroupHeader();
    if (!group || draggedPart->sharedGroupHeader() == group) {
        return nullptr;
    }

    return group;
}

std::optional<AbstractLayoutPanelTreeItem::RowMove> PartTreeItem::resolveMove(int firstRow, int lastRow, int targetRow, bool isDrag) const
{
    if (childType(targetRow) == LayoutPanelItemType::CONTROL_ADD_STAFF) {
        return std::nullopt;
    }

    return AbstractLayoutPanelTreeItem::resolveMove(firstRow, lastRow, targetRow, isDrag);
}

bool PartTreeItem::isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const
{
    return std::any_of(selection.cbegin(), selection.cend(), [this](const mu::engraving::EngravingItem* element) {
        return element->part() && element->part()->id() == id();
    });
}

bool PartTreeItem::isHiddenByCollapse() const
{
    const PartTreeItem* header = sharedGroupHeader();
    return header && header != this && !header->isExpanded();
}

void PartTreeItem::updateStaffLinks()
{
    struct StaffRow {
        StaffTreeItem* item = nullptr;
        const LinkedObjects* links = nullptr;
    };

    std::vector<StaffRow> rows;
    QHash<QString, int> nameCounts;
    for (AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() != LayoutPanelItemType::STAFF) {
            continue;
        }

        const Staff* staff = notation()->parts()->staff(child->id());
        StaffTreeItem* staffItem = static_cast<StaffTreeItem*>(child);
        rows.push_back({ staffItem, staff ? staff->links() : nullptr });
        ++nameCounts[staffItem->staffName()];
    }

    QHash<QString, int> nameOrdinals;
    QHash<const LinkedObjects*, std::vector<const StaffTreeItem*> > linkGroups;
    for (const StaffRow& row : rows) {
        const QString& name = row.item->staffName();
        row.item->setTitle(nameCounts[name] > 1 ? QString("%1 (%2)").arg(name).arg(++nameOrdinals[name]) : name);

        if (row.links) {
            linkGroups[row.links].push_back(row.item);
        }
    }

    for (const StaffRow& row : rows) {
        QStringList linkedTitles;
        for (const StaffTreeItem* other : linkGroups.value(row.links)) {
            if (other != row.item) {
                linkedTitles << other->title();
            }
        }

        row.item->setLinkedStaffTitles(linkedTitles);
    }
}

QString PartTreeItem::instrumentId() const
{
    return m_part ? m_part->instrumentId().toQString() : QString();
}

void PartTreeItem::replaceInstrument()
{
    InstrumentKey instrumentKey;
    instrumentKey.partId = id();
    instrumentKey.instrumentId = instrumentId();
    instrumentKey.tick = Part::MAIN_INSTRUMENT_TICK;

    async::Promise<InstrumentTemplate> templ = selectInstrumentsScenario()->selectInstrument(instrumentKey);
    templ.onResolve(this, [this, instrumentKey](const InstrumentTemplate& val) {
        Instrument instrument = Instrument::fromTemplate(&val);

        const StaffType* staffType = val.staffTypePreset;
        if (!staffType) {
            staffType = StaffType::getDefaultPreset(val.staffGroup);
        }

        masterNotation()->parts()->replaceInstrument(instrumentKey, instrument, staffType);
    });
}

void PartTreeItem::resetAllFormatting()
{
    std::string title = muse::trc("layoutpanel", "Are you sure you want to reset all formatting?");
    std::string body = muse::trc("layoutpanel", "This action can not be undone");

    interactive()->question(title, body, {
        IInteractive::Button::No,
        IInteractive::Button::Yes
    })
    .onResolve(this, [this](const IInteractive::Result& res) {
        if (res.isButton(IInteractive::Button::Yes)) {
            const Part* masterPart = masterNotation()->parts()->part(id());

            // The clone would keep the main score's shared part, which doesn't exist in parts. While it's enabled
            // (instruments combined), the instrument would stay hidden in the part (see Part::show())
            Part* part = masterPart->clone();
            part->setSharedPart(nullptr);

            notation()->parts()->replacePart(id(), part);
        }
    });
}
