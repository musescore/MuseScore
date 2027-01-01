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
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"

#include "notation/iexcerptnotation.h"
#include "notation/inotation.h"
#include "notation/inotationparts.h"

#include "stafftreeitem.h"

#include "log.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

static int draggedRootRow(const AbstractLayoutPanelTreeItem* dragged)
{
    const PartTreeItem* draggedGroup = static_cast<const PartTreeItem*>(dragged)->sharedGroupHeader();
    return draggedGroup ? draggedGroup->row() : dragged->row();
}

PartTreeItem::PartTreeItem(IMasterNotationPtr masterNotation, INotationPtr notation, QObject* parent, LayoutPanelItemType::ItemType type)
    : AbstractLayoutPanelTreeItem(type, masterNotation, notation, parent), Contextable(iocCtxForQmlObject(this))
{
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

    setId(part->id());

    const String instName = part->partName();
    setTitle(instName.simplified()); // Collapse whitespace...

    setIsVisible(visible);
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

PartTreeItem* PartTreeItem::sharedGroupHeader() const
{
    if (type() == LayoutPanelItemType::SHARED_PART) {
        return const_cast<PartTreeItem*>(this);
    }

    AbstractLayoutPanelTreeItem* parent = parentItem();
    return parent && parent->type() == LayoutPanelItemType::SHARED_PART ? static_cast<PartTreeItem*>(parent) : nullptr;
}

void PartTreeItem::onScoreChanged(const mu::engraving::ScoreChanges&)
{
    if (!m_part) {
        return;
    }

    setTitle(m_part->partName().simplified());
    updateVisibility();
}

void PartTreeItem::onChildrenChanged()
{
    for (AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() == LayoutPanelItemType::STAFF) {
            connect(child, &AbstractLayoutPanelTreeItem::isSelectedChanged, this, qOverload<>(&PartTreeItem::updateStaffLinkIndicators),
                    Qt::UniqueConnection);
        }
    }

    updateStaffLinks();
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
    // Also removed from the part scores. The uninitialised excerpts are not part scores yet
    const ExcerptNotationList& excerpts = masterNotation()->excerpts();
    return std::any_of(excerpts.cbegin(), excerpts.cend(), [](const IExcerptNotationPtr& excerpt) {
        return excerpt->isInited();
    });
}

void PartTreeItem::collectRemoval(INotationParts::ItemsRemoval& removal) const
{
    removal.partIds.push_back(id());
}

bool PartTreeItem::canAcceptDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const
{
    if (isAboveGroupDrop(dragged, position)) {
        return true;
    }

    const PartTreeItem* group = groupToJoin(dragged);
    if (!group) {
        return true;
    }

    // Only from above: resolveMove() puts it after the group
    return draggedRootRow(dragged) < group->row();
}

AbstractLayoutPanelTreeItem* PartTreeItem::dropTarget(const AbstractLayoutPanelTreeItem* dragged,
                                                      LayoutPanelItemType::DropPosition position) const
{
    if (position == LayoutPanelItemType::BELOW_ITEM || isAboveGroupDrop(dragged, position)) {
        return nullptr;
    }

    return groupToJoin(dragged);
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

bool PartTreeItem::isAboveGroupDrop(const AbstractLayoutPanelTreeItem* dragged, LayoutPanelItemType::DropPosition position) const
{
    if (type() != LayoutPanelItemType::SHARED_PART || position != LayoutPanelItemType::ON_ITEM_TOP_HALF || !groupToJoin(dragged)) {
        return false;
    }

    return draggedRootRow(dragged) > row();
}

std::optional<AbstractLayoutPanelTreeItem::RowMove> PartTreeItem::resolveMove(int firstRow, int lastRow, int targetRow) const
{
    if (childType(targetRow) == LayoutPanelItemType::CONTROL_ADD_STAFF) {
        return std::nullopt;
    }

    return AbstractLayoutPanelTreeItem::resolveMove(firstRow, lastRow, targetRow);
}

bool PartTreeItem::isSelectedInScore(const std::vector<mu::engraving::EngravingItem*>& selection) const
{
    return std::any_of(selection.cbegin(), selection.cend(), [this](const mu::engraving::EngravingItem* element) {
        return element->part() && element->part()->id() == id();
    });
}

std::vector<PartTreeItem::StaffRow> PartTreeItem::staffRows() const
{
    std::vector<StaffRow> rows;
    for (AbstractLayoutPanelTreeItem* child : childItems()) {
        if (child->type() != LayoutPanelItemType::STAFF) {
            continue;
        }

        const Staff* staff = notation()->parts()->staff(child->id());
        rows.push_back({ static_cast<StaffTreeItem*>(child), staff ? staff->links() : nullptr });
    }

    return rows;
}

void PartTreeItem::updateStaffLinks()
{
    const std::vector<StaffRow> rows = staffRows();

    QHash<QString, int> nameCounts;
    for (const StaffRow& row : rows) {
        ++nameCounts[row.item->staffName()];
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

    QVariantMap linkIndicators;
    for (auto it = linkGroups.cbegin(); it != linkGroups.cend(); ++it) {
        if (it.value().size() < 2) { // a line needs two linked staves in this part
            continue;
        }

        const std::vector<LinkIndicator> indicators = staffLinkIndicators(rows, it.key());
        QVariantMap groupIndicators;
        for (size_t i = 0; i < rows.size(); ++i) {
            groupIndicators.insert(rows.at(i).item->id().toQString(), indicators.at(i).toMap());
        }

        for (const StaffTreeItem* staff : it.value()) {
            linkIndicators.insert(staff->id().toQString(), groupIndicators);
        }
    }

    if (m_linkIndicators != linkIndicators) {
        m_linkIndicators = linkIndicators;
        emit linkIndicatorsChanged();
    }

    updateStaffLinkIndicators(rows);
}

QVariantMap PartTreeItem::linkIndicators() const
{
    return m_linkIndicators;
}

void PartTreeItem::updateStaffLinkIndicators()
{
    updateStaffLinkIndicators(staffRows());
}

void PartTreeItem::updateStaffLinkIndicators(const std::vector<StaffRow>& rows)
{
    const auto selected = std::find_if(rows.cbegin(), rows.cend(), [](const StaffRow& row) {
        return row.item->isLinked() && row.item->isSelected();
    });
    const LinkedObjects* selectedLinks = selected != rows.cend() ? selected->links : nullptr;

    const std::vector<LinkIndicator> indicators = staffLinkIndicators(rows, selectedLinks);
    for (size_t i = 0; i < rows.size(); ++i) {
        rows.at(i).item->setLinkIndicator(indicators.at(i));
    }
}

std::vector<LinkIndicator> PartTreeItem::staffLinkIndicators(const std::vector<StaffRow>& rows, const LinkedObjects* activeLinks)
{
    size_t firstRow = rows.size();
    size_t lastRow = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        if (activeLinks && rows.at(i).links == activeLinks) {
            firstRow = std::min(firstRow, i);
            lastRow = i;
        }
    }

    std::vector<LinkIndicator> indicators;
    indicators.reserve(rows.size());

    for (size_t i = 0; i < rows.size(); ++i) {
        const bool isConnected = activeLinks && rows.at(i).links == activeLinks;
        const bool up = i > firstRow && i <= lastRow;
        const bool down = i >= firstRow && i < lastRow;

        indicators.push_back(LinkIndicator {
            .up = up,
            .down = down,
            .showsIcon = rows.at(i).item->isLinked() && (isConnected || !up || !down),
            .dimmed = activeLinks && !isConnected,
        });
    }

    return indicators;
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
