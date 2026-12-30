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

#include "layoutpaneltreemodel.h"

#include <algorithm>
#include <map>

#include <QSet>

#include "async/notifylist.h"

#include "translation.h"
#include "defer.h"

#include "engraving/dom/excerpt.h"
#include "engraving/dom/score.h"
#include "engraving/dom/sharedpart.h"

#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationinteraction.h" // IWYU pragma: keep
#include "notation/inotationselection.h" // IWYU pragma: keep
#include "notation/inotationstyle.h" // IWYU pragma: keep
#include "notation/inotationundostack.h" // IWYU pragma: keep

#include "roottreeitem.h"
#include "parttreeitem.h"
#include "sharedparttreeitem.h"
#include "stafftreeitem.h"
#include "staffcontroltreeitem.h"
#include "systemobjectslayertreeitem.h"
#include "instrumentscommands.h"

#include "uicomponents/qml/Muse/UiComponents/itemmultiselectionmodel.h"

#include "log.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace muse;
using namespace muse::uicomponents;

static const QString REMOVE_MENU_ITEM_ID("remove");
static const QString MOVE_TO_GROUP_MENU_ITEM_ID("move-to-group");
static const QString NEW_GROUP_MENU_ITEM_ID("move-to-new-group");
static const QString UNGROUP_MENU_ITEM_ID("ungroup-instruments");

static const QString TREE_NAVIGATION_PANEL_NAME("LayoutPanelTree");

static bool needsAddStaffRow(const Part* masterPart, const PartTreeItem* partItem)
{
    // Instruments in a shared-staves group can't add staves
    return masterPart && !masterPart->sharedPart() && partItem->existsInScore();
}

LayoutPanelTreeModel::LayoutPanelTreeModel(QObject* parent)
    : QAbstractItemModel(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void LayoutPanelTreeModel::classBegin()
{
    init();
}

void LayoutPanelTreeModel::init()
{
    m_partsNotifyReceiver = std::make_shared<muse::async::Asyncable>();

    m_selectionModel = new ItemMultiSelectionModel(this);
    m_selectionModel->setAllowedModifiers(Qt::ShiftModifier);

    connect(m_selectionModel, &ItemMultiSelectionModel::selectionChanged,
            this, [this](const QItemSelection& selected, const QItemSelection& deselected) {
        setItemsSelected(deselected.indexes(), false);
        setItemsSelected(selected.indexes(), true);

        const QModelIndexList selectedIndexes = m_selectionModel->selectedIndexes();
        updateRearrangementAvailability();
        updateRemovingAvailability(selectedIndexes);
        updateSelectedItemsType(selectedIndexes);
    });

    connect(this, &LayoutPanelTreeModel::rowsInserted, this, [this]() {
        updateRemovingAvailability(m_selectionModel->selectedIndexes());
        updateIsAddingSystemMarkingsAvailable();
    });

    connect(this, &LayoutPanelTreeModel::rowsRemoved, this, &LayoutPanelTreeModel::updateIsAddingSystemMarkingsAvailable);
    connect(this, &LayoutPanelTreeModel::modelReset, this, &LayoutPanelTreeModel::updateIsAddingSystemMarkingsAvailable);

    onMasterNotationChanged();
    context()->masterNotationChanged().onNotify(this, [this]() {
        onMasterNotationChanged();
    });

    onNotationChanged();
    context()->currentNotationChanged().onNotify(this, [this]() {
        onNotationChanged();
    });

    commandShortcutsRegister()->shortcutsChanged().onNotify(this, [this]() {
        emit addInstrumentsKeyboardShortcutChanged();
    });
}

void LayoutPanelTreeModel::onMasterNotationChanged()
{
    m_masterNotation = context()->masterNotation();
}

void LayoutPanelTreeModel::onNotationChanged()
{
    m_partsNotifyReceiver->async_disconnectAll();

    if (m_isLoadingBlocked) {
        m_notationChangedWhileLoadingWasBlocked = true;
        return;
    }

    m_notation = context()->currentNotation();
    m_showsOtherInstruments = false;

    if (m_notation) {
        load();
        setupExcerptNameConnection();
    } else {
        clear();
    }

    m_notationChangedWhileLoadingWasBlocked = false;
}

bool LayoutPanelTreeModel::isMasterScore() const
{
    return m_notation && m_notation->isMaster();
}

LayoutPanelTreeModel::~LayoutPanelTreeModel()
{
    deleteItems();
}

bool LayoutPanelTreeModel::shouldShowSystemObjectLayers() const
{
    // Only show system object staves in master score
    // TODO: extend system object staves logic to parts
    return isMasterScore();
}

void LayoutPanelTreeModel::setLoadingBlocked(bool blocked)
{
    m_isLoadingBlocked = blocked;

    if (!m_isLoadingBlocked && m_notationChangedWhileLoadingWasBlocked) {
        onNotationChanged();
    }
}

void LayoutPanelTreeModel::setupPartsConnections()
{
    async::NotifyList<const Part*> notationParts = m_notation->parts()->partList();

    notationParts.onChanged(m_partsNotifyReceiver.get(), [this]() {
        load();
    }, Mode::SetReplace);

    auto updateMasterPartItem = [this](const muse::ID& partId) {
        PartTreeItem* partItem = m_rootItem->partItem(partId);
        if (!partItem) {
            return;
        }

        partItem->init(m_masterNotation->parts()->part(partId));
        updateRemovingAvailability(m_selectionModel->selectedIndexes());
    };

    notationParts.onItemAdded(m_partsNotifyReceiver.get(), [updateMasterPartItem](const Part* part) {
        updateMasterPartItem(part->id());
    }, Mode::SetReplace);

    notationParts.onItemChanged(m_partsNotifyReceiver.get(), [updateMasterPartItem](const Part* part) {
        updateMasterPartItem(part->id());
    }, Mode::SetReplace);

    m_notation->parts()->systemObjectStavesChanged().onNotify(this, [this]() {
        m_shouldUpdateSystemObjectLayers = true;
        if (!m_isLoadingBlocked) {
            load();
        }
    }, Mode::SetReplace);

    m_notation->parts()->sharedPartsChanged().onNotify(this, [this]() {
        updateIsStaveSharingEnabled();
        syncSharedGroups();
        updateAddStaffControls();
    }, Mode::SetReplace);
}

void LayoutPanelTreeModel::setupStavesConnections(const muse::ID& partId)
{
    async::NotifyList<const Staff*> notationStaves = m_notation->parts()->staffList(partId);

    notationStaves.onItemChanged(m_partsNotifyReceiver.get(), [this, partId](const Staff* staff) {
        PartTreeItem* partItem = m_rootItem->partItem(partId);
        if (!partItem) {
            return;
        }

        auto staffItem = static_cast<StaffTreeItem*>(partItem->childAtId(staff->id(), LayoutPanelItemType::STAFF));
        if (!staffItem) {
            return;
        }

        staffItem->init(m_masterNotation->parts()->staff(staff->id()));
        partItem->updateStaffLinks();
    }, Mode::SetReplace);

    notationStaves.onItemRemoved(m_partsNotifyReceiver.get(), [this, partId](const Staff* staff) {
        PartTreeItem* partItem = m_rootItem->partItem(partId);
        if (!partItem) {
            return;
        }

        const int staffRow = partItem->childRowAtId(staff->id(), LayoutPanelItemType::STAFF);
        if (staffRow == -1) {
            return;
        }

        QModelIndex partIndex = indexOf(partItem);

        beginRemoveRows(partIndex, staffRow, staffRow);
        partItem->removeChildren(staffRow);
        endRemoveRows();
    }, Mode::SetReplace);

    notationStaves.onItemAdded(m_partsNotifyReceiver.get(), [this, partId](const Staff* staff) {
        PartTreeItem* partItem = m_rootItem->partItem(partId);
        if (!partItem) {
            return;
        }

        if (partItem->childAtId(staff->id(), LayoutPanelItemType::STAFF)) {
            return; // this staff item already exists in the part
        }

        const Staff* masterStaff = m_masterNotation->parts()->staff(staff->id());
        size_t staffIdx = muse::indexOf(masterStaff->part()->staves(), const_cast<Staff*>(masterStaff));
        if (staffIdx == muse::nidx) {
            return;
        }

        StaffTreeItem* staffItem = buildMasterStaffItem(masterStaff, partItem);
        QModelIndex partIndex = indexOf(partItem);
        int dstRow = static_cast<int>(staffIdx);

        beginInsertRows(partIndex, dstRow, dstRow);
        partItem->insertChild(staffItem, dstRow);
        endInsertRows();
    }, Mode::SetReplace);
}

void LayoutPanelTreeModel::setupNotationConnections()
{
    m_notation->interaction()->selectionChanged().onNotify(this, [this]() {
        updateSelectedRows();
    }, Mode::SetReplace);

    m_notation->undoStack()->changesChannel().onReceive(this, [this](const mu::engraving::ScoreChanges& changes) {
        if (changes.isTextEditing) {
            return;
        }

        if (!m_layoutPanelVisible) {
            m_scoreChanged = true;
            return;
        }

        onScoreChanged(changes);
    }, Mode::SetReplace /*because this channel is from MasterScore*/);
}

void LayoutPanelTreeModel::setupExcerptNameConnection()
{
    const engraving::Excerpt* excerpt = m_notation->elements()->msScore()->excerpt();
    if (!excerpt) {
        return;
    }

    excerpt->nameChanged().onNotify(m_partsNotifyReceiver.get(), [this]() {
        emit scoreChanged();
    });
}

void LayoutPanelTreeModel::updateSelectedRows()
{
    if (!m_layoutPanelVisible || !m_notation) {
        return;
    }

    m_selectionModel->clear();

    const std::vector<EngravingItem*>& selectedElements = m_notation->interaction()->selection()->elements();
    if (selectedElements.empty()) {
        return;
    }

    for (AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        if (item->isSelectedInScore(selectedElements)) {
            m_selectionModel->select(createIndex(item->row(), 0, item), QItemSelectionModel::Select);
        }
    }
}

void LayoutPanelTreeModel::onScoreChanged(const mu::engraving::ScoreChanges& changes)
{
    if (!m_rootItem) {
        return;
    }

    updateIsStaveSharingEnabled();
    updateIsHideEmptyStavesEnabled();

    m_rootItem->onScoreChanged(changes);

    m_scoreChanged = false;
}

void LayoutPanelTreeModel::clear()
{
    TRACEFUNC;

    beginResetModel();
    deleteItems();
    endResetModel();

    updateIsHideEmptyStavesEnabled();
    setHasHiddenOtherInstruments(false);

    emit scoreChanged();
    emit isEmptyChanged();
    emit isAddingAvailableChanged(false);
}

void LayoutPanelTreeModel::deleteItems()
{
    setDropTarget(nullptr);

    if (isDragInProgress()) {
        resetDrag();
    }

    m_selectionModel->clear();
    delete m_rootItem;
    m_rootItem = nullptr;
}

void LayoutPanelTreeModel::load()
{
    if (m_isLoadingBlocked) {
        return;
    }

    TRACEFUNC;

    beginResetModel();
    deleteItems();

    m_rootItem = new RootTreeItem(m_masterNotation, m_notation, this);

    async::NotifyList<const Part*> masterParts = m_masterNotation->parts()->partList();
    async::NotifyList<const Part*> excerptParts = m_notation->parts()->partList();
    // For master score we should use score's order, for others - custom
    if (!isMasterScore()) {
        sortParts(masterParts, excerptParts);
    }

    const bool showSystemObjectLayers = shouldShowSystemObjectLayers();
    const std::vector<Staff*>& systemObjectStaves = m_masterNotation->notation()->parts()->systemObjectStaves();

    SystemObjectGroupsByStaff systemObjects;
    if (showSystemObjectLayers) {
        systemObjects = collectSystemObjectGroups(systemObjectStaves);
    }

    const bool hidesOtherInstruments = !isMasterScore() && !m_showsOtherInstruments;
    bool hasHiddenOtherInstruments = false;

    QList<AbstractLayoutPanelTreeItem*> rootRows;
    QList<AbstractLayoutPanelTreeItem*> groupRows;
    SharedPartTreeItem* currentGroup = nullptr;

    auto flushGroup = [&currentGroup, &groupRows]() {
        if (currentGroup) {
            currentGroup->insertChildren(groupRows, 0);
            groupRows.clear();
        }
    };

    for (const Part* part : masterParts) {
        if (!isMasterScore() && part->isSharedPart()) {
            continue;
        }

        if (hidesOtherInstruments && !m_notation->parts()->partExists(part->id())) {
            hasHiddenOtherInstruments = true;
            continue;
        }

        // A group's instruments, and the markings above them, are its rows
        const bool isInGroup = currentGroup && part->sharedPart() == currentGroup->part();
        QList<AbstractLayoutPanelTreeItem*>& rows = isInGroup ? groupRows : rootRows;

        if (showSystemObjectLayers) {
            for (Staff* staff : part->staves()) {
                if (!staff->hasSystemObjectsBelowBottomStaff() && muse::contains(systemObjectStaves, staff)) {
                    rows << buildSystemObjectsLayerItem(staff, systemObjects[staff]);
                }
            }
        }

        if (part->isSharedPart()) {
            flushGroup();
            currentGroup = buildSharedPartItem(part);
            rootRows << currentGroup;
        } else {
            rows << buildMasterPartItem(part);
        }

        if (showSystemObjectLayers) {
            for (Staff* staff : part->staves()) {
                if (staff->hasSystemObjectsBelowBottomStaff()) {
                    rootRows << buildSystemObjectsLayerItem(staff, systemObjects[staff]);
                }
            }
        }
    }

    flushGroup();
    m_rootItem->insertChildren(rootRows, 0);

    endResetModel();

    for (AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        initExpanded(item);
    }

    m_shouldUpdateSystemObjectLayers = false;

    setupPartsConnections();
    setupNotationConnections();

    updateIsAddingSystemMarkingsAvailable();

    updateIsStaveSharingEnabled();
    updateIsHideEmptyStavesEnabled();
    setHasHiddenOtherInstruments(hasHiddenOtherInstruments);

    emit scoreChanged();
    emit isEmptyChanged();
    emit isAddingAvailableChanged(true);
}

void LayoutPanelTreeModel::showOtherInstruments()
{
    if (!m_hasHiddenOtherInstruments) {
        return;
    }

    m_showsOtherInstruments = true;
    load();
}

void LayoutPanelTreeModel::toggleStaveSharing(bool on)
{
    m_notation->parts()->toggleStaveSharing(on);
    updateIsStaveSharingEnabled();
}

QVariantList LayoutPanelTreeModel::sharedGroupMenuItems() const
{
    return {
        QVariantMap { { "id", UNGROUP_MENU_ITEM_ID }, { "title", muse::qtrc("layoutpanel", "Ungroup instruments") } }
    };
}

void LayoutPanelTreeModel::handleSharedGroupMenuItem(const QString& sharedPartId, const QString& itemId)
{
    if (itemId == UNGROUP_MENU_ITEM_ID) {
        INotationPartsPtr parts = m_masterNotation ? m_masterNotation->parts() : nullptr;
        if (parts) {
            parts->ungroupSharedPart(ID(sharedPartId));
        }
    }
}

void LayoutPanelTreeModel::setSharedGroupCombined(const QModelIndex& index, bool combined)
{
    for (const QModelIndex& affectedIndex : affectedIndexes(index)) {
        const AbstractLayoutPanelTreeItem* item = modelIndexToItem(affectedIndex);
        if (!item) {
            continue;
        }

        setLoadingBlocked(true);
        m_notation->parts()->setSharedPartEnabled(item->id(), combined);
        setLoadingBlocked(false);
    }
}

void LayoutPanelTreeModel::toggleHideEmptyStaves(bool on)
{
    if (!m_notation || isHideEmptyStavesEnabled() == on) {
        return;
    }

    m_notation->undoStack()->prepareChanges(TranslatableString("undoableAction", "Hide empty staves"));
    m_notation->style()->setStyleValue(StyleId::hideEmptyStaves, on);
    m_notation->undoStack()->commitChanges();

    updateIsHideEmptyStavesEnabled();
}

void LayoutPanelTreeModel::sortParts(PartList& parts, const PartList& referenceParts)
{
    std::map<ID, size_t> referenceIdx;
    for (const Part* part : referenceParts) {
        referenceIdx.emplace(part->id(), referenceIdx.size());
    }

    // Parts not in referenceParts go last
    const auto idx = [&referenceIdx](const Part* part) {
        const std::map<ID, size_t>::const_iterator it = referenceIdx.find(part->id());
        return it != referenceIdx.end() ? it->second : referenceIdx.size();
    };

    std::stable_sort(parts.begin(), parts.end(), [&idx](const Part* partA, const Part* partB) {
        return idx(partA) < idx(partB);
    });
}

void LayoutPanelTreeModel::setLayoutPanelVisible(bool visible)
{
    if (m_layoutPanelVisible == visible) {
        return;
    }

    m_layoutPanelVisible = visible;

    if (visible) {
        updateSelectedRows();

        if (m_scoreChanged) {
            onScoreChanged({});
            m_shouldUpdateSystemObjectLayers = true;
            updateSystemObjectLayers();
        }
    }
}

void LayoutPanelTreeModel::selectRow(const QModelIndex& rowIndex, bool extend)
{
    const QModelIndexList selectedIndexes = m_selectionModel->selectedIndexes();
    if (!extend || selectedIndexes.empty()) {
        m_selectionModel->select(rowIndex, QItemSelectionModel::ClearAndSelect);
        return;
    }

    m_selectionModel->select(rowRange(selectedIndexes.last(), rowIndex), QItemSelectionModel::Select);
}

QItemSelection LayoutPanelTreeModel::rowRange(const QModelIndex& from, const QModelIndex& to) const
{
    QItemSelection range;

    // In score order, group instruments included
    const std::vector<AbstractLayoutPanelTreeItem*> rows = m_rootItem->partLevelRows();
    const size_t fromRow = muse::indexOf(rows, modelIndexToItem(from));
    const size_t toRow = muse::indexOf(rows, modelIndexToItem(to));
    if (fromRow != muse::nidx && toRow != muse::nidx) {
        for (size_t row = std::min(fromRow, toRow); row <= std::max(fromRow, toRow); ++row) {
            const QModelIndex index = indexOf(rows.at(row));
            range.select(index, index);
        }

        return range;
    }

    if (from.parent() == to.parent()) {
        range.select(from, to);
    }

    return range;
}

void LayoutPanelTreeModel::clearSelection()
{
    m_selectionModel->clear();
}

void LayoutPanelTreeModel::addInstruments()
{
    commandDispatcher()->dispatch(SelectInstrumentsCommand {});
}

void LayoutPanelTreeModel::addSystemMarkings()
{
    if (const Staff* staff = resolveNewSystemObjectStaff()) {
        m_systemStaffToSelect = staff->id();
        m_masterNotation->parts()->addSystemObjects({ staff->id() });
    }
}

void LayoutPanelTreeModel::moveSelectedRowsUp()
{
    if (!m_isMovingUpAvailable) {
        return;
    }

    moveSelectedRows(/*up*/ true);
}

void LayoutPanelTreeModel::moveSelectedRowsDown()
{
    if (!m_isMovingDownAvailable) {
        return;
    }

    moveSelectedRows(/*up*/ false);
}

void LayoutPanelTreeModel::moveSelectedRows(bool up)
{
    const QModelIndexList selectedIndexList = sortedSelectedIndexes();
    if (selectedIndexList.isEmpty()) {
        return;
    }

    const QModelIndex& first = selectedIndexList.first();
    const int lastRow = selectedIndexList.last().row();
    moveRowRange(first.parent(), first.row(), lastRow, up ? first.row() - 1 : lastRow + 1);
}

void LayoutPanelTreeModel::removeSelectedRows()
{
    if (!m_isRemovingAvailable || isDragInProgress()) {
        return;
    }

    const QModelIndexList selectedIndexList = sortedSelectedIndexes();
    if (selectedIndexList.empty()) {
        return;
    }

    const bool needsConfirmation = std::any_of(selectedIndexList.cbegin(), selectedIndexList.cend(), [this](const QModelIndex& index) {
        return modelIndexToItem(index)->needsRemovalConfirmation();
    });

    if (!needsConfirmation) {
        removeChildRows(selectedIndexList);
        return;
    }

    const QList<QPersistentModelIndex> persistentIndexes(selectedIndexList.cbegin(), selectedIndexList.cend());
    const int count = selectedIndexList.size();

    askAboutRemovingInstruments(count).onResolve(this, [this, persistentIndexes](bool remove) {
        if (!remove || !m_isRemovingAvailable || isDragInProgress()) {
            return;
        }

        QModelIndexList indexes;
        for (const QPersistentModelIndex& index : persistentIndexes) {
            if (index.isValid()) {
                indexes << index;
            }
        }

        if (!indexes.isEmpty()) {
            removeChildRows(indexes);
        }
    });
}

void LayoutPanelTreeModel::removeChildRows(const QModelIndexList& indexes)
{
    const std::vector<ChildRows> rowsByParent = childRowsByParent(indexes);

    setLoadingBlocked(true);

    INotationParts::ItemsRemoval removal;

    for (const ChildRows& rows : rowsByParent) {
        std::vector<int> childRows;
        for (const AbstractLayoutPanelTreeItem* child : rows.children) {
            childRows.push_back(child->row());
            child->collectRemoval(removal);
        }

        std::sort(childRows.begin(), childRows.end(), std::greater<int>());

        const QModelIndex parentIndex = indexOf(rows.parent);
        size_t i = 0;
        while (i < childRows.size()) {
            const int lastRow = childRows[i];
            int firstRow = lastRow;
            while (++i < childRows.size() && childRows[i] == firstRow - 1) {
                firstRow = childRows[i];
            }

            beginRemoveRows(parentIndex, firstRow, lastRow);
            rows.parent->removeChildren(firstRow, lastRow - firstRow + 1);
            endRemoveRows();
        }
    }

    // After the rows, so the score's notifications don't find them; one undo step
    m_masterNotation->parts()->removeItems(removal);

    for (const ChildRows& rows : rowsByParent) {
        for (AbstractLayoutPanelTreeItem* child : rows.children) {
            child->deleteLater();
        }
    }

    setLoadingBlocked(false);

    emit isEmptyChanged();

    updateSystemObjectLayers();
}

QVariantList LayoutPanelTreeModel::rowContextMenuItems() const
{
    const std::vector<const PartTreeItem*> selectedParts = selectedPartItems();

    const QModelIndexList selectedIndexes = m_selectionModel->selectedIndexes();
    const qsizetype systemMarkingsCount = std::count_if(selectedIndexes.cbegin(), selectedIndexes.cend(), [this](const QModelIndex& index) {
        return modelIndexToItem(index)->type() == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER;
    });

    if (selectedParts.empty() && systemMarkingsCount == 0) {
        return {};
    }

    QString removeTitle;
    if (systemMarkingsCount == 0) {
        removeTitle = muse::qtrc("layoutpanel", "Remove instrument(s)", nullptr, static_cast<int>(selectedParts.size()));
    } else if (selectedParts.empty()) {
        removeTitle = muse::qtrc("layoutpanel", "Remove system markings");
    } else {
        removeTitle = muse::qtrc("layoutpanel", "Remove selected");
    }

    QVariantList items;
    items << QVariantMap { { "id", REMOVE_MENU_ITEM_ID }, { "title", removeTitle }, { "enabled", m_isRemovingAvailable } };

    if (!isMasterScore()) {
        return items;
    }

    const std::vector<const PartTreeItem*> sharableParts = selectedSharablePartItems();

    // Markings and instruments that can't share staves stay
    if (sharableParts.empty()) {
        return items;
    }

    const std::vector<const PartTreeItem*> groups = sharedGroupsToMoveInto(sharableParts);

    QVariantList groupItems;
    for (const PartTreeItem* group : groups) {
        groupItems << QVariantMap { { "id", MOVE_TO_GROUP_MENU_ITEM_ID + ':' + group->idStr() }, { "title", group->title() } };
    }

    if (!groupItems.empty()) {
        groupItems << QVariantMap(); // separator
    }

    const QString newGroupTitle = muse::qtrc("layoutpanel", "New group with instrument(s)", nullptr,
                                             static_cast<int>(sharableParts.size()));
    groupItems << QVariantMap { { "id", NEW_GROUP_MENU_ITEM_ID }, { "title", newGroupTitle } };

    items << QVariantMap { { "id", MOVE_TO_GROUP_MENU_ITEM_ID },
        { "title", muse::qtrc("layoutpanel", "Move to shared stave group") },
        { "subitems", groupItems } };

    return items;
}

void LayoutPanelTreeModel::handleRowContextMenuItem(const QString& itemId)
{
    if (itemId == REMOVE_MENU_ITEM_ID) {
        removeSelectedRows();
        return;
    }

    const std::vector<const PartTreeItem*> partItems = selectedSharablePartItems();

    IDList partIds;
    partIds.reserve(partItems.size());
    for (const PartTreeItem* item : partItems) {
        partIds.push_back(item->id());
    }

    if (partIds.empty()) {
        return;
    }

    if (itemId == NEW_GROUP_MENU_ITEM_ID) {
        movePartsToNewSharedGroup(partIds);
        return;
    }

    const QString groupItemPrefix = MOVE_TO_GROUP_MENU_ITEM_ID + ':';
    if (itemId.startsWith(groupItemPrefix)) {
        movePartsToSharedGroup(partIds, ID(itemId.mid(groupItemPrefix.size())));
    }
}

std::vector<const PartTreeItem*> LayoutPanelTreeModel::sharedGroupsToMoveInto(const std::vector<const PartTreeItem*>& parts) const
{
    // The group all the instruments are already in isn't offered
    const PartTreeItem* currentGroup = parts.front()->sharedGroupHeader();
    for (const PartTreeItem* part : parts) {
        if (part->sharedGroupHeader() != currentGroup) {
            currentGroup = nullptr;
            break;
        }
    }

    const QList<AbstractLayoutPanelTreeItem*>& rows = m_rootItem->childItems();

    std::vector<const PartTreeItem*> groups;
    groups.reserve(rows.size());
    for (const AbstractLayoutPanelTreeItem* item : rows) {
        if (item->type() == LayoutPanelItemType::SHARED_PART && item != currentGroup) {
            groups.push_back(static_cast<const PartTreeItem*>(item));
        }
    }

    return groups;
}

std::vector<const PartTreeItem*> LayoutPanelTreeModel::selectedPartItems() const
{
    std::vector<const PartTreeItem*> partItems;
    for (const QModelIndex& index : sortedSelectedIndexes()) {
        const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
        if (item->type() == LayoutPanelItemType::PART) {
            partItems.push_back(static_cast<const PartTreeItem*>(item));
        }
    }

    return partItems;
}

std::vector<const PartTreeItem*> LayoutPanelTreeModel::selectedSharablePartItems() const
{
    const INotationPartsPtr notationParts = m_notation->parts();

    std::vector<const PartTreeItem*> parts = selectedPartItems();
    muse::remove_if(parts, [&notationParts](const PartTreeItem* part) {
        return !notationParts->canShareStaves(part->part());
    });

    return parts;
}

void LayoutPanelTreeModel::movePartsToSharedGroup(const IDList& partIds, const ID& sharedPartId)
{
    expandSharedGroup(sharedPartId);
    m_notation->parts()->movePartsToSharedPart(partIds, sharedPartId);
}

void LayoutPanelTreeModel::movePartsToNewSharedGroup(const IDList& partIds)
{
    if (const SharedPart* sharedPart = m_notation->parts()->movePartsToNewSharedPart(partIds)) {
        expandSharedGroup(sharedPart->id());
    }
}

void LayoutPanelTreeModel::expandSharedGroup(const ID& sharedPartId)
{
    if (const AbstractLayoutPanelTreeItem* group = m_rootItem->childAtId(sharedPartId, LayoutPanelItemType::SHARED_PART)) {
        setExpanded(indexOf(group), true);
    }

    // Also for a new group, opened on the next reload
    m_userExpandedItems.insert(sharedPartId);
}

bool LayoutPanelTreeModel::moveRowRange(const QModelIndex& parent, int firstRow, int lastRow, int targetRow)
{
    AbstractLayoutPanelTreeItem* parentItem = itemOrRoot(parent);
    if (!parentItem) {
        return false;
    }

    const std::optional<AbstractLayoutPanelTreeItem::RowMove> move = parentItem->resolveMove(firstRow, lastRow, targetRow);
    if (!move) {
        return false;
    }

    setLoadingBlocked(true);
    DEFER {
        setLoadingBlocked(false);
    };

    AbstractLayoutPanelTreeItem* destinationParent = move->destinationParent ? move->destinationParent : parentItem;

    // E.g. a destination inside the moved rows, or right below them
    if (!moveItemRows(parentItem, move->sourceRow, move->count, destinationParent, move->destinationRow)) {
        return false;
    }

    if (!isDragInProgress()) {
        destinationParent->applyChildrenOrderToScore();
        updateSystemObjectLayers();
    }

    updateRearrangementAvailability();

    return true;
}

bool LayoutPanelTreeModel::moveItemRows(AbstractLayoutPanelTreeItem* sourceParent, int sourceRow, int count,
                                        AbstractLayoutPanelTreeItem* destinationParent, int destinationRow)
{
    if (!beginMoveRows(indexOf(sourceParent), sourceRow, sourceRow + count - 1, indexOf(destinationParent), destinationRow)) {
        return false;
    }

    if (sourceParent == destinationParent) {
        sourceParent->moveChildren(sourceRow, count, destinationRow);
    } else {
        const QList<AbstractLayoutPanelTreeItem*> rows = sourceParent->childItems().mid(sourceRow, count);
        sourceParent->removeChildren(sourceRow, count);
        destinationParent->insertChildren(rows, destinationRow);
    }

    endMoveRows();

    return true;
}

void LayoutPanelTreeModel::startActiveDrag(const QModelIndex& draggedIndex)
{
    m_dragHoverIndex = QPersistentModelIndex();
    m_isDragHoverPending = false;

    const AbstractLayoutPanelTreeItem* dragged = modelIndexToItem(draggedIndex);
    const bool wasExpanded = dragged && isExpanded(dragged);

    m_draggedIndex = draggedIndex;
    m_dragStartRow = draggedIndex.row();
    m_dragStartParent = dragged ? dragged->parentItem() : nullptr;
    emit draggedIndexChanged();
    emit dataChanged(draggedIndex, draggedIndex, { IsDraggedRole });

    if (wasExpanded) {
        notifyExpanded(dragged);
    }
}

void LayoutPanelTreeModel::dragEnter(const QModelIndex& index, LayoutPanelItemType::DropPosition position)
{
    if (!m_draggedIndex.isValid()) {
        return;
    }

    // Reported on every mouse move
    if (index == m_dragHoverIndex && position == m_dragHoverPosition) {
        return;
    }

    m_dragHoverIndex = index;
    m_dragHoverPosition = position;
    queueDragHover();
}

void LayoutPanelTreeModel::dragMove(const QModelIndex& index, qreal y, qreal dropTargetHeight)
{
    if (!index.isValid()) {
        dragLeave();
        return;
    }

    if (y >= dropTargetHeight) {
        dragEnter(index, LayoutPanelItemType::BELOW_ITEM);
        return;
    }

    dragEnter(index, y < dropTargetHeight / 2 ? LayoutPanelItemType::ON_ITEM_TOP_HALF : LayoutPanelItemType::ON_ITEM_BOTTOM_HALF);
}

void LayoutPanelTreeModel::dragLeave()
{
    if (!m_draggedIndex.isValid() || !m_dragHoverIndex.isValid()) {
        return;
    }

    m_dragHoverIndex = QPersistentModelIndex();
    queueDragHover();
}

bool LayoutPanelTreeModel::isDragInProgress() const
{
    return m_dragStartRow != -1;
}

void LayoutPanelTreeModel::resetDrag()
{
    const QModelIndex dragged = m_draggedIndex;

    m_draggedIndex = QPersistentModelIndex();
    m_dragStartRow = -1;
    m_dragStartParent = nullptr;
    emit draggedIndexChanged();

    if (dragged.isValid()) {
        emit dataChanged(dragged, dragged, { IsDraggedRole });
    }
}

void LayoutPanelTreeModel::queueDragHover()
{
    if (m_isDragHoverPending) {
        return;
    }

    // Not from inside the drop handler: a live move rebuilds the rows
    m_isDragHoverPending = true;
    QMetaObject::invokeMethod(this, &LayoutPanelTreeModel::applyDragHover, Qt::QueuedConnection);
}

void LayoutPanelTreeModel::applyDragHover()
{
    if (!m_isDragHoverPending) {
        return;
    }

    m_isDragHoverPending = false;

    if (m_dragHoverIndex.isValid()) {
        dragOver(m_dragHoverIndex, m_dragHoverPosition);
    } else {
        setDropTarget(nullptr);
    }
}

void LayoutPanelTreeModel::dragOver(const QModelIndex& targetIndex, LayoutPanelItemType::DropPosition position)
{
    AbstractLayoutPanelTreeItem* source = draggedItem();
    const AbstractLayoutPanelTreeItem* hovered = modelIndexToItem(targetIndex);
    const AbstractLayoutPanelTreeItem* target = hovered;
    if (!source || !target) {
        return;
    }

    // A deeper row stands for its ancestor at the dragged row's level, or at its parent's level to leave the parent
    const AbstractLayoutPanelTreeItem* sourceParent = source->parentItem();
    const bool isBelow = position == LayoutPanelItemType::BELOW_ITEM;
    const auto isOnDragLevel = [sourceParent, isBelow](const AbstractLayoutPanelTreeItem* item) {
        // The gap below its group stands for the group, to leave it downwards
        if (isBelow && item->parentItem() == sourceParent && sourceParent->parentItem()) {
            return false;
        }

        return item->parentItem() == sourceParent || item->parentItem() == sourceParent->parentItem();
    };

    while (target->parentItem() && !isOnDragLevel(target)) {
        target = target->parentItem();
    }

    if (!isOnDragLevel(target)) {
        setDropTarget(nullptr);
        return;
    }

    // The deepest row with a target wins, so a member's group isn't asked about the member's halves
    AbstractLayoutPanelTreeItem* dropTarget = nullptr;
    for (const AbstractLayoutPanelTreeItem* item = hovered; !dropTarget && item != target->parentItem(); item = item->parentItem()) {
        dropTarget = item->dropTarget(source, position);
    }
    setDropTarget(dropTarget);

    if (dropTarget || !target->canAcceptDrop(source, position)) {
        return;
    }

    // Past a row with its children shown only from its far half: the move shifts it, and it would move straight back
    const bool showsChildren = isExpanded(target);
    if (!isBelow && showsChildren && isDraggedRowAbove(target) != isInTargetBottomHalf(target, hovered, position)) {
        return;
    }

    if (moveDraggedRowOnto(target, position)) {
        emit draggedIndexChanged();
    }
}

bool LayoutPanelTreeModel::isDraggedRowAbove(const AbstractLayoutPanelTreeItem* target) const
{
    const AbstractLayoutPanelTreeItem* source = draggedItem();
    const AbstractLayoutPanelTreeItem* sourceParent = source->parentItem();

    // On the parent's level, the parent's row counts
    const int sourceRow = target->parentItem() == sourceParent ? source->row() : sourceParent->row();

    return sourceRow < target->row();
}

bool LayoutPanelTreeModel::isInTargetBottomHalf(const AbstractLayoutPanelTreeItem* target, const AbstractLayoutPanelTreeItem* hovered,
                                                LayoutPanelItemType::DropPosition position) const
{
    // hovered is target or one of its rows; they're all about the same height
    int rowsAbove = 0;
    for (const AbstractLayoutPanelTreeItem* item = hovered; item != target; item = item->parentItem()) {
        rowsAbove += 1; // the parent's own row
        for (int row = 0; row < item->row(); ++row) {
            rowsAbove += shownRowCount(item->parentItem()->childAtRow(row));
        }
    }

    // In half rows; below the row counts as its bottom half
    const int halfRow = 2 * rowsAbove + (position == LayoutPanelItemType::ON_ITEM_TOP_HALF ? 0 : 1);

    return halfRow >= shownRowCount(target);
}

bool LayoutPanelTreeModel::moveDraggedRowOnto(const AbstractLayoutPanelTreeItem* target, LayoutPanelItemType::DropPosition position)
{
    AbstractLayoutPanelTreeItem* source = draggedItem();
    AbstractLayoutPanelTreeItem* sourceParent = source->parentItem();
    const int row = m_draggedIndex.row();

    if (target->parentItem() == sourceParent) {
        const bool insertAfter = position == LayoutPanelItemType::BELOW_ITEM && !isDraggedRowAbove(target);
        return moveRowRange(m_draggedIndex.parent(), row, row, insertAfter ? target->row() + 1 : target->row());
    }

    // On the parent's level: out of the parent, past the target
    if (!sourceParent->canDragChildOut(row)) {
        return false;
    }

    AbstractLayoutPanelTreeItem* destinationParent = sourceParent->parentItem();
    const bool up = position != LayoutPanelItemType::BELOW_ITEM && !isDraggedRowAbove(target);
    if (!moveItemRows(sourceParent, row, 1, destinationParent, up ? target->row() : target->row() + 1)) {
        return false;
    }

    updateRearrangementAvailability();

    return true;
}

void LayoutPanelTreeModel::setDropTarget(AbstractLayoutPanelTreeItem* target)
{
    if (m_dropTarget == target) {
        return;
    }

    m_dropTarget = target;
    emit dropTargetChanged();
}

void LayoutPanelTreeModel::endActiveDrag()
{
    if (!isDragInProgress()) {
        return;
    }

    // Released before the last hover was handled
    applyDragHover();

    AbstractLayoutPanelTreeItem* item = draggedItem();
    const bool isMoved = item && (item->row() != m_dragStartRow || item->parentItem() != m_dragStartParent);
    resetDrag();

    if (item && isExpanded(item)) {
        notifyExpanded(item);
    }

    AbstractLayoutPanelTreeItem* dropTarget = m_dropTarget;
    setDropTarget(nullptr);

    if (item && dropTarget) {
        // The live moves are dropped: the panel reloads from the score
        if (!dropTarget->applyDrop(item)) {
            load();
        }
        return;
    }

    if (isMoved) {
        setLoadingBlocked(true);
        item->parentItem()->applyChildrenOrderToScore();
        setLoadingBlocked(false);
    }

    updateSystemObjectLayers();
}

bool LayoutPanelTreeModel::cancelActiveDrag()
{
    if (!isDragInProgress()) {
        return false;
    }

    m_isDragHoverPending = false;
    setDropTarget(nullptr);

    AbstractLayoutPanelTreeItem* item = draggedItem();
    AbstractLayoutPanelTreeItem* startParent = m_dragStartParent;
    const int startRow = m_dragStartRow;

    // Before the move: the view's rows keep their old indexes until it rebuilds
    resetDrag();

    // Only the dragged row was moved live, and only in the panel
    if (item) {
        const int row = item->row();
        const bool down = item->parentItem() == startParent && startRow > row;
        moveItemRows(item->parentItem(), row, 1, startParent, down ? startRow + 1 : startRow);
    }

    updateRearrangementAvailability();

    if (item && isExpanded(item)) {
        notifyExpanded(item);
    }

    return true;
}

void LayoutPanelTreeModel::changeVisibility(const QModelIndex& index, bool visible)
{
    for (const QModelIndex& affectedIndex : affectedIndexes(index)) {
        setLoadingBlocked(true);

        AbstractLayoutPanelTreeItem* item = modelIndexToItem(affectedIndex);
        item->setIsVisible(visible);

        setLoadingBlocked(false);
    }
}

QModelIndexList LayoutPanelTreeModel::affectedIndexes(const QModelIndex& index) const
{
    const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
    if (item && item->isSelected()) {
        return m_selectionModel->selectedIndexes();
    }

    return { index };
}

void LayoutPanelTreeModel::setExpanded(const QModelIndex& index, bool expand)
{
    const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
    if (!item) {
        return;
    }

    const muse::ui::INavigationControl* control = navigationController()->activeControl();
    const bool isTreeFocused = control && control->panel()->name() == TREE_NAVIGATION_PANEL_NAME;
    const AbstractLayoutPanelTreeItem* focusedItem = isTreeFocused
                                                     ? muse::value(visibleRows(), static_cast<size_t>(control->index().row))
                                                     : nullptr;

    if (!applyExpanded(item, expand) || !focusedItem) {
        return;
    }

    const muse::ui::INavigationPanel* panel = control->panel();
    NavigationTarget target { panel->section()->name().toStdString(), panel->name().toStdString(), control->index() };

    // Rows move, so focus goes to the focused item's new row
    const std::vector<const AbstractLayoutPanelTreeItem*> rows = visibleRows();
    size_t row = muse::indexOf(rows, focusedItem);

    // The collapse hid the focused row
    if (row == muse::nidx) {
        row = muse::indexOf(rows, item);
        target.index.column = 0;
    }

    target.index.row = static_cast<int>(row);
    m_navigationToRestore = target;
}

void LayoutPanelTreeModel::setAllExpanded(bool expand)
{
    if (!m_rootItem) {
        return;
    }

    for (const AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        applyExpanded(item, expand);
    }
}

void LayoutPanelTreeModel::restoreNavigation()
{
    if (!m_navigationToRestore) {
        return;
    }

    const NavigationTarget target = *m_navigationToRestore;
    m_navigationToRestore.reset();

    navigationController()->requestActivateByIndex(target.section, target.panel, target.index);
}

QModelIndex LayoutPanelTreeModel::index(int row, int column, const QModelIndex& parent) const
{
    if (!hasIndex(row, column, parent)) {
        return QModelIndex();
    }

    return createIndex(row, column, itemOrRoot(parent)->childAtRow(row));
}

QModelIndex LayoutPanelTreeModel::parent(const QModelIndex& child) const
{
    return child.isValid() ? indexOf(modelIndexToItem(child)->parentItem()) : QModelIndex();
}

int LayoutPanelTreeModel::rowCount(const QModelIndex& parent) const
{
    const AbstractLayoutPanelTreeItem* parentItem = itemOrRoot(parent);
    return parentItem ? parentItem->childCount() : 0;
}

int LayoutPanelTreeModel::columnCount(const QModelIndex&) const
{
    return 1;
}

QVariant LayoutPanelTreeModel::data(const QModelIndex& index, int role) const
{
    AbstractLayoutPanelTreeItem* item = index.isValid() ? modelIndexToItem(index) : nullptr;
    if (!item) {
        return QVariant();
    }

    switch (role) {
    case ItemRole: return QVariant::fromValue<AbstractLayoutPanelTreeItem*>(item);
    case ItemTypeRole: return static_cast<int>(item->type());
    case IsDraggedRole: return m_draggedIndex == index;
    }

    return QVariant();
}

QHash<int, QByteArray> LayoutPanelTreeModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { ItemRole, "item" },
        { ItemTypeRole, "itemType" },
        { IsDraggedRole, "isDragged" }
    };

    return roles;
}

void LayoutPanelTreeModel::setIsMovingUpAvailable(bool isMovingUpAvailable)
{
    if (m_isMovingUpAvailable == isMovingUpAvailable) {
        return;
    }

    m_isMovingUpAvailable = isMovingUpAvailable;
    emit isMovingUpAvailableChanged(m_isMovingUpAvailable);
}

void LayoutPanelTreeModel::setIsMovingDownAvailable(bool isMovingDownAvailable)
{
    if (m_isMovingDownAvailable == isMovingDownAvailable) {
        return;
    }

    m_isMovingDownAvailable = isMovingDownAvailable;
    emit isMovingDownAvailableChanged(m_isMovingDownAvailable);
}

bool LayoutPanelTreeModel::isMovingUpAvailable() const
{
    return m_isMovingUpAvailable;
}

bool LayoutPanelTreeModel::isMovingDownAvailable() const
{
    return m_isMovingDownAvailable;
}

bool LayoutPanelTreeModel::isRemovingAvailable() const
{
    return m_isRemovingAvailable;
}

bool LayoutPanelTreeModel::isAddingAvailable() const
{
    return m_notation != nullptr;
}

bool LayoutPanelTreeModel::isAddingSystemMarkingsAvailable() const
{
    return m_isAddingSystemMarkingsAvailable;
}

bool LayoutPanelTreeModel::isEmpty() const
{
    return m_rootItem ? m_rootItem->isEmpty() : true;
}

int LayoutPanelTreeModel::selectedItemsType() const
{
    return static_cast<int>(m_selectedItemsType);
}

bool LayoutPanelTreeModel::isStaveSharingEnabled() const
{
    return m_isStaveSharingEnabled;
}

bool LayoutPanelTreeModel::isStaveSharingAvailable() const
{
    return isMasterScore();
}

bool LayoutPanelTreeModel::isHideEmptyStavesEnabled() const
{
    return m_isHideEmptyStavesEnabled;
}

QString LayoutPanelTreeModel::scoreName() const
{
    if (!m_notation) {
        return QString();
    }

    if (isMasterScore()) {
        return muse::qtrc("layoutpanel", "Main score");
    }

    //: %1 is the name of a part
    return muse::qtrc("layoutpanel", "Part: %1").arg(m_notation->name().toQString());
}

bool LayoutPanelTreeModel::hasHiddenOtherInstruments() const
{
    return m_hasHiddenOtherInstruments;
}

AbstractLayoutPanelTreeItem* LayoutPanelTreeModel::draggedItem() const
{
    return modelIndexToItem(m_draggedIndex);
}

AbstractLayoutPanelTreeItem* LayoutPanelTreeModel::dropTarget() const
{
    return m_dropTarget;
}

bool LayoutPanelTreeModel::isExpanded(const AbstractLayoutPanelTreeItem* item) const
{
    if (item == draggedItem() || item->isEmpty()) {
        return false;
    }

    return item->isAlwaysExpanded() || muse::contains(m_userExpandedItems, item->id());
}

QString LayoutPanelTreeModel::addInstrumentsKeyboardShortcut() const
{
    muse::shortcuts::Shortcut shortcut = commandShortcutsRegister()->shortcut(SelectInstrumentsCommand::id);
    if (shortcut.sequences.empty()) {
        return {};
    }

    return muse::shortcuts::sequencesToNativeText({ shortcut.sequences[0] });
}

void LayoutPanelTreeModel::setIsRemovingAvailable(bool isRemovingAvailable)
{
    if (m_isRemovingAvailable == isRemovingAvailable) {
        return;
    }

    m_isRemovingAvailable = isRemovingAvailable;
    emit isRemovingAvailableChanged(m_isRemovingAvailable);
}

void LayoutPanelTreeModel::setHasHiddenOtherInstruments(bool hasHidden)
{
    if (m_hasHiddenOtherInstruments == hasHidden) {
        return;
    }

    m_hasHiddenOtherInstruments = hasHidden;
    emit hasHiddenOtherInstrumentsChanged();
}

void LayoutPanelTreeModel::updateRearrangementAvailability()
{
    const QModelIndexList selectedIndexList = sortedSelectedIndexes();

    if (selectedIndexList.isEmpty() || !isMovableSelection(selectedIndexList)) {
        setIsMovingUpAvailable(false);
        setIsMovingDownAvailable(false);
        return;
    }

    const int firstRow = selectedIndexList.first().row();
    const int lastRow = selectedIndexList.last().row();
    const AbstractLayoutPanelTreeItem* parentItem = itemOrRoot(selectedIndexList.first().parent());

    setIsMovingUpAvailable(parentItem->resolveMove(firstRow, lastRow, firstRow - 1).has_value());
    setIsMovingDownAvailable(parentItem->resolveMove(firstRow, lastRow, lastRow + 1).has_value());
}

bool LayoutPanelTreeModel::isMovableSelection(const QModelIndexList& sortedIndexes) const
{
    const QModelIndex& first = sortedIndexes.first();
    const LayoutPanelItemType::ItemType type = modelIndexToItem(first)->type();

    const auto hasFirstParentAndType = [this, &first, type](const QModelIndex& index) {
        return index.parent() == first.parent() && modelIndexToItem(index)->type() == type;
    };

    if (!std::all_of(sortedIndexes.cbegin(), sortedIndexes.cend(), hasFirstParentAndType)) {
        return false;
    }

    // An unselected row of the same type in between would move along
    const AbstractLayoutPanelTreeItem* parentItem = itemOrRoot(first.parent());
    for (int row = first.row(); row <= sortedIndexes.last().row(); ++row) {
        const AbstractLayoutPanelTreeItem* item = parentItem->childAtRow(row);
        if (item->type() == type && !item->isSelected()) {
            return false;
        }
    }

    return true;
}

void LayoutPanelTreeModel::updateRemovingAvailability(const QModelIndexList& selectedIndexes)
{
    const auto isRemovable = [this](const QModelIndex& index) {
        const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
        return item && item->isRemovable();
    };

    if (selectedIndexes.empty() || !std::all_of(selectedIndexes.cbegin(), selectedIndexes.cend(), isRemovable)) {
        setIsRemovingAvailable(false);
        return;
    }

    // Each parent decides about its own rows
    const std::vector<ChildRows> rowsByParent = childRowsByParent(selectedIndexes);
    setIsRemovingAvailable(std::all_of(rowsByParent.cbegin(), rowsByParent.cend(), [](const ChildRows& rows) {
        return rows.parent->canRemoveChildren(rows.children);
    }));
}

std::vector<LayoutPanelTreeModel::ChildRows> LayoutPanelTreeModel::childRowsByParent(const QModelIndexList& indexes) const
{
    QSet<const AbstractLayoutPanelTreeItem*> items;
    for (const QModelIndex& index : indexes) {
        items << modelIndexToItem(index);
    }

    const auto hasSelectedAncestor = [&items](const AbstractLayoutPanelTreeItem* item) {
        for (const AbstractLayoutPanelTreeItem* parent = item->parentItem(); parent; parent = parent->parentItem()) {
            if (items.contains(parent)) {
                return true;
            }
        }
        return false;
    };

    std::vector<ChildRows> result;

    for (const QModelIndex& index : indexes) {
        AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);

        // Removed with its ancestor
        if (hasSelectedAncestor(item)) {
            continue;
        }

        AbstractLayoutPanelTreeItem* parent = item->parentItem();
        std::vector<ChildRows>::iterator it = std::find_if(result.begin(), result.end(), [parent](const ChildRows& rows) {
            return rows.parent == parent;
        });

        if (it == result.end()) {
            result.push_back({ parent, { item } });
        } else {
            it->children << item;
        }
    }

    return result;
}

void LayoutPanelTreeModel::updateSelectedItemsType(const QModelIndexList& selectedIndexes)
{
    LayoutPanelItemType::ItemType selectedItemsType = LayoutPanelItemType::ItemType::UNDEFINED;

    for (const QModelIndex& index : selectedIndexes) {
        const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
        if (item) {
            selectedItemsType = item->type();
            break;
        }
    }

    if (m_selectedItemsType != selectedItemsType) {
        m_selectedItemsType = selectedItemsType;
        emit selectedItemsTypeChanged(static_cast<int>(m_selectedItemsType));
    }
}

void LayoutPanelTreeModel::updateIsAddingSystemMarkingsAvailable()
{
    bool addingSysMarkAvailable = false;

    if (isAddingAvailable() && isMasterScore()) {
        const std::vector<AbstractLayoutPanelTreeItem*> children = m_rootItem->partLevelRows();
        const std::ptrdiff_t systemLayerCount = std::count_if(children.cbegin(),
                                                              children.cend(), [](const AbstractLayoutPanelTreeItem* item) {
            return item->type() == LayoutPanelItemType::SYSTEM_OBJECTS_LAYER;
        });

        addingSysMarkAvailable = systemLayerCount < 0.5 * children.size();
    }

    if (addingSysMarkAvailable != m_isAddingSystemMarkingsAvailable) {
        m_isAddingSystemMarkingsAvailable = addingSysMarkAvailable;
        emit isAddingSystemMarkingsAvailableChanged(m_isAddingSystemMarkingsAvailable);
    }
}

void LayoutPanelTreeModel::updateIsStaveSharingEnabled()
{
    bool enabled = m_notation->style()->styleValue(StyleId::enableStaveSharing).toBool();
    if (enabled == m_isStaveSharingEnabled) {
        return;
    }

    m_isStaveSharingEnabled = enabled;
    emit isStaveSharingEnabledChanged(enabled);
}

void LayoutPanelTreeModel::updateIsHideEmptyStavesEnabled()
{
    bool enabled = m_notation && m_notation->style()->styleValue(StyleId::hideEmptyStaves).toBool();
    if (enabled == m_isHideEmptyStavesEnabled) {
        return;
    }

    m_isHideEmptyStavesEnabled = enabled;
    emit isHideEmptyStavesEnabledChanged(enabled);
}

void LayoutPanelTreeModel::setItemsSelected(const QModelIndexList& indexes, bool selected)
{
    for (const QModelIndex& index : indexes) {
        if (AbstractLayoutPanelTreeItem* item = modelIndexToItem(index)) {
            if (!item->isSelectable()) {
                continue;
            }
            item->setIsSelected(selected);
        }
    }
}

void LayoutPanelTreeModel::initExpanded(AbstractLayoutPanelTreeItem* item)
{
    connect(item, &AbstractLayoutPanelTreeItem::isAlwaysExpandedChanged, this, [this, item]() {
        // Rows kept open don't change
        if (item != draggedItem() && !muse::contains(m_userExpandedItems, item->id())) {
            notifyExpanded(item);
        }
    });

    // The view shows expanded rows only when told; a group that can't collapse too
    if (isExpanded(item)) {
        emit expandedChanged(indexOf(item), true);
    }
}

bool LayoutPanelTreeModel::applyExpanded(const AbstractLayoutPanelTreeItem* item, bool expand)
{
    if (item->isEmpty() || item->isAlwaysExpanded()) {
        return false;
    }

    const bool wasExpanded = isExpanded(item);
    if (expand) {
        m_userExpandedItems.insert(item->id());
    } else {
        m_userExpandedItems.erase(item->id());
    }

    if (isExpanded(item) == wasExpanded) {
        return false;
    }

    notifyExpanded(item);
    return true;
}

void LayoutPanelTreeModel::notifyExpanded(const AbstractLayoutPanelTreeItem* item)
{
    const bool expanded = isExpanded(item);
    emit expandedChanged(indexOf(item), expanded);

    // The view doesn't keep the state of rows it doesn't show, e.g. a collapsed group's instruments
    if (expanded) {
        for (const AbstractLayoutPanelTreeItem* child : item->childItems()) {
            emit expandedChanged(indexOf(child), isExpanded(child));
        }
    }
}

void LayoutPanelTreeModel::forEachShownRow(const AbstractLayoutPanelTreeItem* item,
                                           const std::function<void(const AbstractLayoutPanelTreeItem*)>& visit) const
{
    visit(item);

    if (!isExpanded(item)) {
        return;
    }

    for (const AbstractLayoutPanelTreeItem* child : item->childItems()) {
        forEachShownRow(child, visit);
    }
}

int LayoutPanelTreeModel::shownRowCount(const AbstractLayoutPanelTreeItem* item) const
{
    int count = 0;
    forEachShownRow(item, [&count](const AbstractLayoutPanelTreeItem*) { ++count; });
    return count;
}

std::vector<const AbstractLayoutPanelTreeItem*> LayoutPanelTreeModel::visibleRows() const
{
    std::vector<const AbstractLayoutPanelTreeItem*> rows;
    if (!m_rootItem) {
        return rows;
    }

    // Same order as the view
    for (const AbstractLayoutPanelTreeItem* item : m_rootItem->childItems()) {
        forEachShownRow(item, [&rows](const AbstractLayoutPanelTreeItem* row) { rows.push_back(row); });
    }

    return rows;
}

QModelIndexList LayoutPanelTreeModel::sortedSelectedIndexes() const
{
    QModelIndexList indexes = m_selectionModel->selectedIndexes();
    std::stable_sort(indexes.begin(), indexes.end(), [](const QModelIndex& f, const QModelIndex& s) {
        return f.row() < s.row();
    });

    return indexes;
}

AbstractLayoutPanelTreeItem* LayoutPanelTreeModel::modelIndexToItem(const QModelIndex& index) const
{
    return static_cast<AbstractLayoutPanelTreeItem*>(index.internalPointer());
}

AbstractLayoutPanelTreeItem* LayoutPanelTreeModel::itemOrRoot(const QModelIndex& index) const
{
    return index.isValid() ? modelIndexToItem(index) : m_rootItem;
}

muse::async::Promise<bool> LayoutPanelTreeModel::askAboutRemovingInstruments(int count)
{
    return muse::async::make_promise<bool>([this, count](auto resolve) {
        interactive()->warning(
            muse::trc("layoutpanel", "Are you sure you want to delete the selected instrument(s)?", nullptr, count),
            muse::trc("layoutpanel", "This will remove the instrument(s) from the full score and all part scores.", nullptr, count),
            { IInteractive::Button::No, IInteractive::Button::Yes }
            )
        .onResolve(this, [resolve](const IInteractive::Result& result) {
            (void)resolve(result.standardButton() == IInteractive::Button::Yes);
        });

        return muse::async::Promise<bool>::dummy_result();
    }, muse::async::PromiseType::AsyncByBody);
}

SharedPartTreeItem* LayoutPanelTreeModel::buildSharedPartItem(const Part* part)
{
    auto sharedPartItem = new SharedPartTreeItem(m_masterNotation, m_notation, m_rootItem);
    sharedPartItem->init(part);

    return sharedPartItem;
}

PartTreeItem* LayoutPanelTreeModel::buildMasterPartItem(const Part* masterPart)
{
    TRACEFUNC;

    auto partItem = new PartTreeItem(m_masterNotation, m_notation, m_rootItem);
    partItem->init(masterPart);

    QList<AbstractLayoutPanelTreeItem*> rows;
    for (const Staff* staff : m_masterNotation->parts()->staffList(partItem->id())) {
        rows << buildMasterStaffItem(staff, partItem);
    }

    if (needsAddStaffRow(masterPart, partItem)) {
        rows << buildAddStaffControlItem(partItem->id(), partItem);
    }

    partItem->insertChildren(rows, 0);

    setupStavesConnections(partItem->id());

    return partItem;
}

StaffTreeItem* LayoutPanelTreeModel::buildMasterStaffItem(const Staff* masterStaff, QObject* parent)
{
    auto result = new StaffTreeItem(m_masterNotation, m_notation, parent);
    result->init(masterStaff);

    return result;
}

SystemObjectsLayerTreeItem* LayoutPanelTreeModel::buildSystemObjectsLayerItem(const mu::notation::Staff* masterStaff,
                                                                              const SystemObjectGroups& systemObjects)
{
    auto result = new SystemObjectsLayerTreeItem(m_masterNotation, m_notation, m_rootItem);
    result->init(masterStaff, systemObjects);

    return result;
}

StaffControlTreeItem* LayoutPanelTreeModel::buildAddStaffControlItem(const muse::ID& partId, QObject* parent)
{
    auto result = new StaffControlTreeItem(m_masterNotation, m_notation, parent);
    result->init(partId);

    return result;
}

void LayoutPanelTreeModel::updateSystemObjectLayers()
{
    if (!m_masterNotation || !m_rootItem || !m_shouldUpdateSystemObjectLayers) {
        return;
    }

    if (!shouldShowSystemObjectLayers()) {
        return;
    }

    TRACEFUNC;

    m_shouldUpdateSystemObjectLayers = false;

    // Create copy, because we're going to modify them
    const INotationPartsPtr notationParts = m_masterNotation->notation()->parts();
    std::vector<Staff*> newSystemObjectStaves = notationParts->systemObjectStaves();
    const std::vector<AbstractLayoutPanelTreeItem*> children = m_rootItem->partLevelRows();

    // Remove old system object layers
    std::vector<SystemObjectsLayerTreeItem*> existingSystemObjectLayers;
    QHash<const Part*, const PartTreeItem*> partItems;

    for (AbstractLayoutPanelTreeItem* item : children) {
        const LayoutPanelItemType::ItemType type = item->type();
        if (type == LayoutPanelItemType::PART || type == LayoutPanelItemType::SHARED_PART) {
            const PartTreeItem* partItem = static_cast<const PartTreeItem*>(item);
            partItems.insert(partItem->part(), partItem);
            continue;
        }

        if (type != LayoutPanelItemType::SYSTEM_OBJECTS_LAYER) {
            continue;
        }

        auto layerItem = static_cast<SystemObjectsLayerTreeItem*>(item);
        if (muse::remove(newSystemObjectStaves, const_cast<Staff*>(layerItem->staff()))) {
            existingSystemObjectLayers.push_back(layerItem);
            continue;
        }

        AbstractLayoutPanelTreeItem* parentItem = layerItem->parentItem();
        int row = layerItem->row();
        beginRemoveRows(indexOf(parentItem), row, row);
        parentItem->removeChildren(row);
        endRemoveRows();
    }

    SystemObjectGroupsByStaff systemObjects = collectSystemObjectGroups(notationParts->systemObjectStaves());

    auto layerAnchor = [](const Staff* staff, const PartTreeItem* partItem) -> const AbstractLayoutPanelTreeItem* {
        // Below: after the whole group
        const PartTreeItem* group = partItem->sharedGroupHeader();
        return staff->hasSystemObjectsBelowBottomStaff() && group ? group : partItem;
    };

    // Update position of existing layers if changed
    for (SystemObjectsLayerTreeItem* layerItem : existingSystemObjectLayers) {
        const PartTreeItem* partItem = partItems.value(layerItem->staff()->part());
        IF_ASSERT_FAILED(partItem) {
            continue;
        }

        const bool isBelow = layerItem->staff()->hasSystemObjectsBelowBottomStaff();
        const AbstractLayoutPanelTreeItem* anchor = layerAnchor(layerItem->staff(), partItem);
        AbstractLayoutPanelTreeItem* parent = anchor->parentItem();
        const int targetRow = isBelow ? anchor->row() + 1 : anchor->row();
        const int correctLayerRow = isBelow ? anchor->row() + 1 : anchor->row() - 1;

        if (layerItem->parentItem() != parent || layerItem->row() != correctLayerRow) {
            moveItemRows(layerItem->parentItem(), layerItem->row(), 1, parent, targetRow);
        }

        layerItem->setSystemObjects(systemObjects[layerItem->staff()]);
    }

    // Create new system object layers
    for (const Staff* staff : newSystemObjectStaves) {
        const PartTreeItem* partItem = partItems.value(staff->part());
        if (!partItem) {
            continue;
        }

        AbstractLayoutPanelTreeItem* newItem = buildSystemObjectsLayerItem(staff, systemObjects[staff]);
        const AbstractLayoutPanelTreeItem* anchor = layerAnchor(staff, partItem);
        AbstractLayoutPanelTreeItem* parent = anchor->parentItem();
        const int row = staff->hasSystemObjectsBelowBottomStaff() ? anchor->row() + 1 : anchor->row();

        beginInsertRows(indexOf(parent), row, row);
        parent->insertChild(newItem, row);
        endInsertRows();

        const bool isFirstRow = parent == m_rootItem && row == 0;
        if (!isFirstRow && m_systemStaffToSelect == staff->id()) {
            m_selectionModel->select(indexOf(newItem));
            m_systemStaffToSelect = ID();
        }
    }

    updateIsAddingSystemMarkingsAvailable();
}

void LayoutPanelTreeModel::updateAddStaffControls()
{
    if (!m_rootItem) {
        return;
    }

    for (AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        if (item->type() != LayoutPanelItemType::PART) {
            continue;
        }

        PartTreeItem* partItem = static_cast<PartTreeItem*>(item);
        const Part* masterPart = m_masterNotation->parts()->part(partItem->id());
        const int lastRow = partItem->childCount() - 1;
        const bool hasControl = partItem->childType(lastRow) == LayoutPanelItemType::CONTROL_ADD_STAFF;
        const bool needsControl = needsAddStaffRow(masterPart, partItem);
        const QModelIndex partIndex = indexOf(partItem);

        if (needsControl && !hasControl) {
            beginInsertRows(partIndex, lastRow + 1, lastRow + 1);
            partItem->appendChild(buildAddStaffControlItem(partItem->id(), partItem));
            endInsertRows();
        } else if (!needsControl && hasControl) {
            AbstractLayoutPanelTreeItem* control = partItem->childAtRow(lastRow);

            beginRemoveRows(partIndex, lastRow, lastRow);
            partItem->removeChildren(lastRow);
            endRemoveRows();

            control->deleteLater();
        }
    }
}

const Staff* LayoutPanelTreeModel::resolveNewSystemObjectStaff() const
{
    const std::vector<Staff*>& systemObjectStaves = m_notation->parts()->systemObjectStaves();

    const auto resolveStaff = [&](const AbstractLayoutPanelTreeItem* item) -> const Staff* {
        if (item->type() != LayoutPanelItemType::PART) {
            return nullptr;
        }

        const Part* part = static_cast<const PartTreeItem*>(item)->part();
        for (Staff* staff : part->staves()) {
            if (muse::contains(systemObjectStaves, staff)) {
                return nullptr;
            }
        }

        return part->staff(0);
    };

    const QModelIndexList selectedIndexes = m_selectionModel->selectedIndexes();
    for (const QModelIndex& index : selectedIndexes) {
        const AbstractLayoutPanelTreeItem* item = modelIndexToItem(index);
        if (const Staff* staff = resolveStaff(item)) {
            return staff;
        }
    }

    for (const AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        if (const Staff* staff = resolveStaff(item)) {
            return staff;
        }
    }

    return nullptr;
}

QModelIndex LayoutPanelTreeModel::indexOf(const AbstractLayoutPanelTreeItem* item) const
{
    if (!item || item == m_rootItem) {
        return QModelIndex();
    }

    return createIndex(item->row(), 0, item);
}

void LayoutPanelTreeModel::syncSharedGroups()
{
    if (!m_rootItem || !isMasterScore()) {
        return;
    }

    // E.g. undo of a drag out of a group: the score's order is the same, the instrument's group isn't
    bool isChanged = false;
    PartTreeItem* group = nullptr;
    int nextRootRow = 0;

    for (AbstractLayoutPanelTreeItem* item : m_rootItem->partLevelRows()) {
        if (item->type() == LayoutPanelItemType::SHARED_PART) {
            group = static_cast<PartTreeItem*>(item);
            nextRootRow = group->row() + 1;
            continue;
        }

        if (item->type() != LayoutPanelItemType::PART) {
            continue;
        }

        const PartTreeItem* partItem = static_cast<const PartTreeItem*>(item);
        const bool isInGroup = group && partItem->part()->sharedPart() == group->part();
        AbstractLayoutPanelTreeItem* parentItem = item->parentItem();

        if (isInGroup && parentItem != group) {
            moveItemRows(parentItem, item->row(), 1, group, group->childCount());
            isChanged = true;
        } else if (!isInGroup && parentItem != m_rootItem) {
            moveItemRows(parentItem, item->row(), 1, m_rootItem, nextRootRow);
            isChanged = true;
        }

        if (!isInGroup) {
            nextRootRow = item->row() + 1;
        }
    }

    if (isChanged) {
        // The markings above the moved instruments
        m_shouldUpdateSystemObjectLayers = true;
        updateSystemObjectLayers();
    }
}
