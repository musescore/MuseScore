/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include "instrumentsonscorelistmodel.h"

#include <algorithm>
#include <set>
#include <unordered_set>
#include <utility>

#include "async/notifylist.h"
#include "containers.h"

#include "uicomponents/qml/Muse/UiComponents/itemmultiselectionmodel.h"

#include "log.h"

#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/sharedpart.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationparts.h"
#include "notation/inotationstyle.h"

using namespace muse;
using namespace muse::uicomponents;
using namespace muse::async;
using namespace mu::instrumentsscene;
using namespace mu::notation;

InstrumentsOnScoreListModel::InstrumentsOnScoreListModel(QObject* parent)
    : QAbstractListModel(parent), muse::Contextable(muse::iocCtxForQmlObject(this)),
    m_selection(new ItemMultiSelectionModel(this))
{
    connect(m_selection, &ItemMultiSelectionModel::selectionChanged, this,
            [this](const QItemSelection& selected, const QItemSelection& deselected) {
        for (const QItemSelectionRange& range : selected + deselected) {
            emit dataChanged(range.topLeft(), range.bottomRight(), { RoleIsSelected });
        }

        emit selectionChanged();
        emit isSoloistAvailableChanged();
        emit isSelectionSoloistChanged();
        updateMovingAvailability();
    });
}

QVariant InstrumentsOnScoreListModel::data(const QModelIndex& index, int role) const
{
    const InstrumentItem* instrument = modelIndexToItem(index);
    if (!instrument) {
        return QVariant();
    }

    switch (role) {
    case RoleIsSelected:
        return m_selection->isSelected(index);
    case RoleName:
        return instrument->name;
    case RoleDescription:
        return instrument->description;
    case RoleIsSoloist:
        return instrument->isSoloist;
    case RoleSharedGroupRole:
        return sharedGroupRole(index.row());
    case RoleSharedGroupId:
        return m_showsSharedGroups && instrument->sharedPartId.isValid() ? instrument->sharedPartId.toQString() : QString();
    case RoleIsNew:
        return !instrument->isExistingPart;
    case RoleTablatureOption:
        return instrument->hasTablatureVersion ? static_cast<int>(instrument->tablatureOption) : -1;
    default:
        break;
    }

    return QVariant();
}

bool InstrumentsOnScoreListModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    const InstrumentItem* instrument = modelIndexToItem(index);
    if (!instrument || role != RoleTablatureOption) {
        return false;
    }

    const int option = value.toInt();
    if (!instrument->hasTablatureVersion || option < static_cast<int>(TablatureOption::Notation)
        || option > static_cast<int>(TablatureOption::TablatureAndNotation)) {
        return false;
    }

    m_instruments[index.row()].tablatureOption = static_cast<TablatureOption>(option);
    emit dataChanged(index, index, { RoleTablatureOption });
    return true;
}

int InstrumentsOnScoreListModel::rowCount(const QModelIndex&) const
{
    return static_cast<int>(m_instruments.size());
}

QHash<int, QByteArray> InstrumentsOnScoreListModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { RoleIsSelected, "isSelected" },
        { RoleName, "name" },
        { RoleDescription, "description" },
        { RoleIsSoloist, "isSoloist" },
        { RoleSharedGroupRole, "sharedGroupRole" },
        { RoleSharedGroupId, "sharedGroupId" },
        { RoleIsNew, "isNew" },
        { RoleTablatureOption, "tablatureOption" },
    };

    return roles;
}

bool InstrumentsOnScoreListModel::hasSelection() const
{
    return m_selection->hasSelection();
}

bool InstrumentsOnScoreListModel::isMovingUpAvailable() const
{
    return m_isMovingUpAvailable;
}

bool InstrumentsOnScoreListModel::isMovingDownAvailable() const
{
    return m_isMovingDownAvailable;
}

void InstrumentsOnScoreListModel::updateMovingAvailability()
{
    const QList<int> rows = m_selection->selectedRows();
    if (rows.isEmpty() || !isSelectionMovable(rows)) {
        setIsMovingUpAvailable(false);
        setIsMovingDownAvailable(false);
        return;
    }

    const int firstBlockLast = blockLast(0);
    const int lastBlockFirst = blockFirst(static_cast<int>(m_instruments.size()) - 1);

    setIsMovingUpAvailable(*std::min_element(rows.cbegin(), rows.cend()) > firstBlockLast);
    setIsMovingDownAvailable(*std::max_element(rows.cbegin(), rows.cend()) < lastBlockFirst);
}

void InstrumentsOnScoreListModel::setIsMovingUpAvailable(bool available)
{
    if (m_isMovingUpAvailable == available) {
        return;
    }

    m_isMovingUpAvailable = available;
    emit isMovingUpAvailableChanged();
}

void InstrumentsOnScoreListModel::setIsMovingDownAvailable(bool available)
{
    if (m_isMovingDownAvailable == available) {
        return;
    }

    m_isMovingDownAvailable = available;
    emit isMovingDownAvailableChanged();
}

bool InstrumentsOnScoreListModel::isSelectionMovable(const QList<int>& rows) const
{
    // a group's instruments can't be moved, unless the group isn't shown
    return !m_showsSharedGroups || std::none_of(rows.cbegin(), rows.cend(), [this](int row) {
        return m_instruments.at(row).isGroupMember();
    });
}

QStringList InstrumentsOnScoreListModel::orders() const
{
    QStringList result;
    result.reserve(static_cast<int>(m_scoreOrders.size()));

    for (const ScoreOrder& order: m_scoreOrders) {
        result << order.getTranslatedName().toQString();
    }

    return result;
}

int InstrumentsOnScoreListModel::currentOrderIndex() const
{
    return m_currentOrderIndex;
}

bool InstrumentsOnScoreListModel::isSoloistAvailable() const
{
    const QList<int> rows = m_selection->selectedRows();

    // Not with a group selected, even along with instruments
    return !rows.isEmpty() && std::none_of(rows.cbegin(), rows.cend(), [this](int row) {
        return m_instruments.at(row).isSharedGroupHeader;
    });
}

bool InstrumentsOnScoreListModel::isSelectionSoloist() const
{
    const QList<int> rows = selectedInstrumentRows();

    return !rows.isEmpty() && std::all_of(rows.cbegin(), rows.cend(), [this](int row) {
        return m_instruments.at(row).isSoloist;
    });
}

void InstrumentsOnScoreListModel::load()
{
    TRACEFUNC;

    IMasterNotationPtr master = context()->masterNotation();
    auto parts = master ? master->parts()->partList() : NotifyList<const Part*>();

    INotationPtr notation = master ? master->notation() : nullptr;
    m_showsSharedGroups = notation && notation->style()->styleValue(StyleId::enableStaveSharing).toBool();

    InstrumentList instruments;
    instruments.reserve(static_cast<int>(parts.size()));
    m_sharedParts.clear();

    for (const Part* part : parts) {
        const mu::engraving::SharedPart* sharedPart = part->isSharedPart() ? mu::engraving::toSharedPart(part) : part->sharedPart();
        if (!sharedPart) {
            instruments << createItem(part);
            continue;
        }

        // A group's instruments follow its header, in score order, even if the score has them apart
        if (!m_sharedParts.try_emplace(sharedPart->id(), sharedPart->instrument()->id()).second) {
            continue;
        }

        if (m_showsSharedGroups) {
            InstrumentItem header = createItem(sharedPart);
            header.isSharedGroupHeader = true;
            instruments << header;
        }

        for (const Part* member : sharedPart->originParts()) {
            instruments << createItem(member);
        }
    }

    setInstruments(instruments);

    loadOrders();
}

InstrumentsOnScoreListModel::InstrumentItem InstrumentsOnScoreListModel::createItem(const Part* part)
{
    InstrumentItem instrument;
    instrument.id = ++m_lastInstrumentItemId;
    instrument.instrumentId = part->instrument()->id();
    instrument.partId = part->id();
    instrument.isExistingPart = true;
    instrument.name = part->partName();
    instrument.isSoloist = part->soloist();

    if (part->isSharedPart()) {
        instrument.sharedPartId = part->id();
    } else if (const mu::engraving::SharedPart* sharedPart = part->sharedPart()) {
        instrument.sharedPartId = sharedPart->id();
    }

    return instrument;
}

void InstrumentsOnScoreListModel::loadOrders()
{
    TRACEFUNC;

    m_scoreOrders = repository()->orders();

    const ScoreOrder& custom = customOrder();
    if (!muse::contains(m_scoreOrders, custom)) {
        m_scoreOrders.push_back(custom);
    }

    INotationPtr notation = context()->currentNotation();
    ScoreOrder currentOrder = notation ? notation->parts()->scoreOrder() : m_scoreOrders.front();
    bool orderCustomized = currentOrder.customized;

    if (!muse::contains(m_scoreOrders, currentOrder)) {
        currentOrder.customized = false;
        m_scoreOrders.push_back(currentOrder);
    }

    emit ordersChanged();

    for (size_t i = 0; i < m_scoreOrders.size(); ++i) {
        if (m_scoreOrders.at(i).id == currentOrder.id) {
            doSetCurrentOrderIndex(static_cast<int>(i));
            break;
        }
    }

    if (orderCustomized) {
        doSetCurrentOrderIndex(createCustomizedScoreOrder(currentOrder));
    }
}

int InstrumentsOnScoreListModel::addInstruments(const QVariantList& instruments)
{
    TRACEFUNC;

    InstrumentList newInstruments = m_instruments;
    int firstRow = -1;

    for (const QVariant& item : instruments) {
        const QVariantMap map = item.toMap();
        const InstrumentTemplate& templ = repository()->instrumentTemplate(map.value("instrumentId").toString());
        if (!templ.isValid()) {
            continue;
        }

        InstrumentItem instrument;
        instrument.id = ++m_lastInstrumentItemId;
        instrument.instrumentId = templ.id;
        instrument.name = formatInstrumentTitle(templ.trackName, templ.trait).toQString();
        instrument.description = templ.description.toQString();
        instrument.hasTablatureVersion = mu::engraving::searchTablatureTemplate(templ.id) != nullptr;

        if (instrument.hasTablatureVersion) {
            instrument.tablatureOption = static_cast<TablatureOption>(map.value("tablatureOption").toInt());
        }

        // Inserting above an earlier instrument shifts it down
        const int row = insertInstrument(newInstruments, instrument);
        firstRow = firstRow < 0 ? row : std::min(firstRow, row);
    }

    setInstruments(newInstruments);
    verifyScoreOrder();

    return firstRow;
}

void InstrumentsOnScoreListModel::selectRow(int row, bool extend)
{
    if (!extend || !m_selection->hasSelection()) {
        m_selection->select(index(row));
        return;
    }

    const int anchorRow = m_selection->selectedIndexes().last().row();
    const InstrumentItem& anchor = m_instruments.at(anchorRow);
    const InstrumentItem& clicked = m_instruments.at(row);
    const bool isInOneGroup = anchor.isInGroupOf(clicked) && clicked.isGroupMember();

    // A range across groups leaves out their instruments
    QItemSelection range;
    for (int rangeRow = std::min(anchorRow, row); rangeRow <= std::max(anchorRow, row); ++rangeRow) {
        if (rangeRow == row || isInOneGroup || !m_showsSharedGroups || !m_instruments.at(rangeRow).isGroupMember()) {
            range.select(index(rangeRow), index(rangeRow));
        }
    }

    m_selection->select(range, QItemSelectionModel::Select);
}

void InstrumentsOnScoreListModel::moveSelectionUp()
{
    if (!m_isMovingUpAvailable) {
        return;
    }

    const std::vector<RowRange> selected = selectedBlocks();

    // Gathered, in order, above the block above the first one (an instrument, or a whole group), which closes the gaps
    int destinationRow = blockFirst(selected.front().first - 1);

    // Moving a block up doesn't shift the selected blocks below it
    for (const RowRange& block : selected) {
        if (block.first != destinationRow) {
            moveBlock(block, destinationRow);
        }

        destinationRow += block.count();
    }

    updateMovingAvailability();
    verifyScoreOrder();
}

void InstrumentsOnScoreListModel::moveSelectionDown()
{
    if (!m_isMovingDownAvailable) {
        return;
    }

    const std::vector<RowRange> selected = selectedBlocks();

    // Gathered, in order, below the block below the last one
    int destinationRow = blockLast(selected.back().last + 1);

    // From the bottom up: moving a block down doesn't shift the selected blocks above it
    for (auto it = selected.crbegin(); it != selected.crend(); ++it) {
        if (it->last != destinationRow) {
            moveBlock(*it, destinationRow);
        }

        destinationRow -= it->count();
    }

    updateMovingAvailability();
    verifyScoreOrder();
}

void InstrumentsOnScoreListModel::removeSelection()
{
    if (!hasSelection()) {
        return;
    }

    InstrumentList remaining;
    for (const RowRange& block : blocks(m_instruments)) {
        bool allInstrumentsSelected = true;
        for (int row = block.first + 1; row <= block.last && allInstrumentsSelected; ++row) {
            allInstrumentsSelected = m_selection->isSelected(index(row));
        }

        // removing a group's header, or all its instruments, removes both
        const bool isHeader = m_instruments.at(block.first).isSharedGroupHeader;
        if (isHeader && (allInstrumentsSelected || m_selection->isSelected(index(block.first)))) {
            continue;
        }

        for (int row = block.first; row <= block.last; ++row) {
            if (!m_selection->isSelected(index(row))) {
                remaining << m_instruments.at(row);
            }
        }
    }

    setInstruments(remaining);
    verifyScoreOrder();
}

int InstrumentsOnScoreListModel::toggleSoloistForSelection()
{
    const QList<int> instrumentRows = selectedInstrumentRows();
    if (instrumentRows.isEmpty()) {
        return -1;
    }

    // In a mixed selection, all of them become soloists
    const bool makeSoloists = !isSelectionSoloist();

    for (int row : instrumentRows) {
        m_instruments[row].isSoloist = makeSoloists;
    }

    InstrumentList reorderedInstruments = m_instruments;
    InstrumentList movedInstruments;

    // Soloists are sorted separately, but a group's instruments stay in their group
    for (int row : instrumentRows) {
        const InstrumentItem& instrument = m_instruments.at(row);
        if (instrument.isGroupMember()) {
            emit dataChanged(index(row), index(row), { RoleIsSoloist });
            continue;
        }

        movedInstruments << instrument;
    }

    reorderedInstruments.removeIf([&movedInstruments](const InstrumentItem& item) {
        return std::any_of(movedInstruments.cbegin(), movedInstruments.cend(), [&item](const InstrumentItem& moved) {
            return moved.id == item.id;
        });
    });

    for (const InstrumentItem& instrument : movedInstruments) {
        insertInstrument(reorderedInstruments, instrument);
    }

    int firstRow = -1;

    if (!movedInstruments.isEmpty()) {
        // Kept, so that the selection can be toggled back
        setInstruments(reorderedInstruments, true);

        const QList<int> rows = m_selection->selectedRows();
        firstRow = *std::min_element(rows.cbegin(), rows.cend());
    }

    verifyScoreOrder();

    emit isSelectionSoloistChanged();

    return firstRow;
}

QVariant InstrumentsOnScoreListModel::currentOrder() const
{
    const ScoreOrder& order = currentScoreOrder();

    QVariantMap map;
    map["id"] = order.id.toQString();
    map["customized"] = order.customized;

    return map;
}

QVariantList InstrumentsOnScoreListModel::instruments() const
{
    TRACEFUNC;

    QVariantList result;
    result.reserve(m_instruments.size() + static_cast<int>(m_sharedParts.size()));

    auto appendPart = [&result](const ID& partId, const QString& instrumentId, bool isExistingPart, bool isSoloist,
                                TablatureOption tablatureOption = TablatureOption::Notation) {
        QVariantMap obj;
        obj["partId"] = partId.toQString();
        obj["instrumentId"] = instrumentId;
        obj["isExistingPart"] = isExistingPart;
        obj["isSoloist"] = isSoloist;
        obj["tablatureOption"] = static_cast<int>(tablatureOption);

        result << obj;
    };

    //! NOTE Parts that aren't listed are removed from the score: shared parts are listed before their first
    //! instrument, so they stay. A shared part none of whose instruments are left is removed
    std::set<ID> listedSharedParts;

    for (const InstrumentItem& instrument : m_instruments) {
        if (instrument.isSharedGroupHeader) {
            continue;
        }

        const ID& sharedPartId = instrument.sharedPartId;
        if (sharedPartId.isValid() && listedSharedParts.insert(sharedPartId).second) {
            if (auto it = m_sharedParts.find(sharedPartId); it != m_sharedParts.end()) {
                appendPart(sharedPartId, it->second, true, false);
            }
        }

        appendPart(instrument.partId, instrument.instrumentId, instrument.isExistingPart, instrument.isSoloist,
                   instrument.tablatureOption);
    }

    return result;
}

bool InstrumentsOnScoreListModel::isSharedGroupSelected(const QString& sharedGroupId) const
{
    if (!m_showsSharedGroups || sharedGroupId.isEmpty()) {
        return false;
    }

    const ID groupId(sharedGroupId);

    for (int row = 0; row < m_instruments.size(); ++row) {
        const InstrumentItem& instrument = m_instruments.at(row);
        if (instrument.isSharedGroupHeader && instrument.sharedPartId == groupId) {
            return m_selection->isSelected(index(row));
        }
    }

    return false;
}

void InstrumentsOnScoreListModel::setCurrentOrderIndex(int index)
{
    if (m_currentOrderIndex == index) {
        return;
    }

    doSetCurrentOrderIndex(index);
    updateInstrumentsOrder();
}

void InstrumentsOnScoreListModel::doSetCurrentOrderIndex(int index)
{
    m_currentOrderIndex = index;

    emit currentOrderChanged();
}

QList<int> InstrumentsOnScoreListModel::selectedInstrumentRows() const
{
    QList<int> rows = m_selection->selectedRows();
    std::sort(rows.begin(), rows.end());

    // Groups themselves can't be soloists (their instruments can)
    rows.removeIf([this](int row) {
        return m_instruments.at(row).isSharedGroupHeader;
    });

    return rows;
}

InstrumentsOnScoreListModel::SharedGroupRole InstrumentsOnScoreListModel::sharedGroupRole(int row) const
{
    if (!m_showsSharedGroups) {
        return NotInGroup;
    }

    const InstrumentItem& instrument = m_instruments.at(row);
    if (!instrument.sharedPartId.isValid()) {
        return NotInGroup;
    }

    if (instrument.isSharedGroupHeader) {
        return GroupHeader;
    }

    const bool nextIsMember = row + 1 < m_instruments.size() && m_instruments.at(row + 1).isInGroupOf(instrument);

    return nextIsMember ? GroupMember : GroupLastMember;
}

std::vector<InstrumentsOnScoreListModel::RowRange> InstrumentsOnScoreListModel::blocks(const InstrumentList& instruments) const
{
    // a group's header (sharing on only) with its instruments, or a single row
    std::vector<RowRange> result;

    for (int row = 0; row < instruments.size(); ++row) {
        const bool continuesGroup = !result.empty() && instruments.at(row).isInGroupOf(instruments.at(result.back().first));

        if (continuesGroup) {
            result.back().last = row;
        } else {
            result.push_back({ row, row });
        }
    }

    return result;
}

int InstrumentsOnScoreListModel::blockFirst(int row) const
{
    while (row > 0 && m_instruments.at(row).isInGroupOf(m_instruments.at(row - 1))) {
        --row;
    }

    return row;
}

int InstrumentsOnScoreListModel::blockLast(int row) const
{
    const int first = blockFirst(row);
    while (row + 1 < m_instruments.size() && m_instruments.at(row + 1).isInGroupOf(m_instruments.at(first))) {
        ++row;
    }

    return row;
}

int InstrumentsOnScoreListModel::sortingIndex(const InstrumentList& instruments, const RowRange& block) const
{
    // a group is sorted by its first instrument, not its header
    const int row = instruments.at(block.first).isSharedGroupHeader && block.count() > 1 ? block.first + 1 : block.first;
    const InstrumentItem& instrument = instruments.at(row);

    return currentScoreOrder().instrumentSortingIndex(instrument.instrumentId, instrument.isSoloist);
}

std::vector<InstrumentsOnScoreListModel::RowRange> InstrumentsOnScoreListModel::selectedBlocks() const
{
    // A selected header, or (group not shown) instrument, brings the whole group
    std::vector<RowRange> result;
    for (const RowRange& block : blocks(m_instruments)) {
        bool isBlockSelected = false;
        for (int row = block.first; row <= block.last && !isBlockSelected; ++row) {
            isBlockSelected = m_selection->isSelected(index(row));
        }

        if (isBlockSelected) {
            result.push_back(block);
        }
    }

    return result;
}

void InstrumentsOnScoreListModel::setInstruments(const InstrumentList& instruments, bool keepSelection)
{
    std::unordered_set<int> selectedIds;
    if (keepSelection) {
        for (int row : m_selection->selectedRows()) {
            selectedIds.insert(m_instruments.at(row).id);
        }
    }

    beginResetModel();
    m_selection->clear();
    m_instruments = instruments;
    endResetModel();

    emit countChanged();

    if (selectedIds.empty()) {
        return;
    }

    QItemSelection restored;
    for (int row = 0; row < m_instruments.size(); ++row) {
        if (selectedIds.contains(m_instruments.at(row).id)) {
            restored.select(index(row), index(row));
        }
    }

    m_selection->select(restored, QItemSelectionModel::Select);
}

void InstrumentsOnScoreListModel::moveBlock(const RowRange& block, int destinationRow)
{
    // destinationRow: where the block's first row (moving up) / last row (moving down) ends up
    const bool movingUp = destinationRow < block.first;

    beginMoveRows(QModelIndex(), block.first, block.last, QModelIndex(), movingUp ? destinationRow : destinationRow + 1);

    if (movingUp) {
        std::rotate(m_instruments.begin() + destinationRow, m_instruments.begin() + block.first, m_instruments.begin() + block.last + 1);
    } else {
        std::rotate(m_instruments.begin() + block.first, m_instruments.begin() + block.last + 1,
                    m_instruments.begin() + destinationRow + 1);
    }

    endMoveRows();
}

void InstrumentsOnScoreListModel::updateInstrumentsOrder()
{
    InstrumentList instruments = m_instruments;
    sortInstruments(instruments);
    setInstruments(instruments);
}

void InstrumentsOnScoreListModel::sortInstruments(InstrumentList& instruments)
{
    TRACEFUNC;

    //! NOTE Groups are sorted as a whole. The sorting index is worked out once per block: it searches all
    //! instrument templates
    const std::vector<RowRange> instrumentBlocks = blocks(instruments);
    std::vector<std::pair<int, RowRange> > keyed;
    keyed.reserve(instrumentBlocks.size());
    for (const RowRange& block : instrumentBlocks) {
        keyed.emplace_back(sortingIndex(instruments, block), block);
    }

    //! NOTE Stable: instruments with the same index (e.g. two of the same instrument) keep their order
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    InstrumentList sorted;
    sorted.reserve(instruments.size());
    for (const auto& entry : keyed) {
        sorted << instruments.mid(entry.second.first, entry.second.count());
    }

    instruments = std::move(sorted);
}

int InstrumentsOnScoreListModel::insertInstrument(InstrumentList& instruments, const InstrumentItem& newInstrument)
{
    const int newIndex = currentScoreOrder().instrumentSortingIndex(newInstrument.instrumentId, newInstrument.isSoloist);

    // Never in among a group's instruments
    for (const RowRange& block : blocks(instruments)) {
        if (sortingIndex(instruments, block) > newIndex) {
            instruments.insert(block.first, newInstrument);
            return block.first;
        }
    }

    instruments << newInstrument;
    return static_cast<int>(instruments.size()) - 1;
}

const InstrumentsOnScoreListModel::InstrumentItem* InstrumentsOnScoreListModel::modelIndexToItem(const QModelIndex& index) const
{
    const int row = index.row();
    if (row < 0 || row >= m_instruments.size()) {
        return nullptr;
    }

    return &m_instruments.at(row);
}

const ScoreOrder& InstrumentsOnScoreListModel::currentScoreOrder() const
{
    if (m_currentOrderIndex < 0 || m_currentOrderIndex >= static_cast<int>(m_scoreOrders.size())) {
        static ScoreOrder dummy;
        return dummy;
    }

    return m_scoreOrders.at(m_currentOrderIndex);
}

bool InstrumentsOnScoreListModel::matchesScoreOrder() const
{
    const std::vector<RowRange> instrumentBlocks = blocks(m_instruments);

    std::vector<int> blockIndices;
    blockIndices.reserve(instrumentBlocks.size());

    for (const RowRange& block : instrumentBlocks) {
        blockIndices.push_back(sortingIndex(m_instruments, block));
    }

    return currentScoreOrder().isScoreOrder(blockIndices);
}

void InstrumentsOnScoreListModel::verifyScoreOrder()
{
    const ScoreOrder& currentOrder = currentScoreOrder();
    bool matchingScoreOrder = matchesScoreOrder();

    if (matchingScoreOrder == currentOrder.customized) {
        if (matchingScoreOrder) {
            removeCustomizedScoreOrder(currentOrder);
        } else {
            doSetCurrentOrderIndex(createCustomizedScoreOrder(currentOrder));
        }
    }
}

int InstrumentsOnScoreListModel::createCustomizedScoreOrder(const ScoreOrder& order)
{
    ScoreOrder customizedOrder = order.clone();
    customizedOrder.customized = true;
    int customizedIndex = m_currentOrderIndex + 1;
    m_scoreOrders.insert(m_scoreOrders.begin() + customizedIndex, customizedOrder);

    emit ordersChanged();

    return customizedIndex;
}

void InstrumentsOnScoreListModel::removeCustomizedScoreOrder(const ScoreOrder& order)
{
    if (!order.customized) {
        return;
    }

    for (size_t i = 0; i < m_scoreOrders.size(); ++i) {
        if (!m_scoreOrders.at(i).customized && (m_scoreOrders.at(i).id == order.id)) {
            doSetCurrentOrderIndex(static_cast<int>(i));

            m_scoreOrders.erase(m_scoreOrders.begin() + i + 1);

            emit ordersChanged();
            break;
        }
    }
}
