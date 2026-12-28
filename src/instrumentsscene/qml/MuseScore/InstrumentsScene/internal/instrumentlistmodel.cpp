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

#include "instrumentlistmodel.h"

#include <algorithm>
#include <set>
#include <utility>

#include "translation.h"

#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/stafftype.h"

#include "log.h"

using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace muse::uicomponents;

static const QString ALL_INSTRUMENTS_GENRE_ID("ALL_INSTRUMENTS");
static const QString NONE_GROUP_ID("");
static const QString FIRST_GROUP_ID("FIRST_GROUP_ID");

InstrumentListModel::InstrumentListModel(QObject* parent)
    : QAbstractListModel(parent), m_selection(new ItemMultiSelectionModel(this))
{
    connect(m_selection, &ItemMultiSelectionModel::selectionChanged, this,
            [this](const QItemSelection& selected, const QItemSelection& deselected) {
        for (const QItemSelection& changed : { selected, deselected }) {
            for (const QItemSelectionRange& range : changed) {
                emit dataChanged(range.topLeft(), range.bottomRight(), { RoleIsSelected });
            }
        }

        emit selectionChanged();
    });
}

QVariant InstrumentListModel::data(const QModelIndex& index, int role) const
{
    int row = index.row();

    if (!isInstrumentIndexValid(row)) {
        return false;
    }

    const CombinedInstrument& instrument = m_instruments.at(row);

    switch (role) {
    case RoleName:
        return instrument.name;
    case RoleDescription:
        return instrument.templates.at(instrument.currentTemplateIndex)->description.toQString();
    case RoleTraits: {
        QStringList traits;
        traits.reserve(static_cast<int>(instrument.templates.size()));

        for (const InstrumentTemplate* templ : instrument.templates) {
            traits << templ->trait.name;
        }

        return traits;
    }
    case RoleCurrentTraitIndex:
        return static_cast<int>(instrument.currentTemplateIndex);
    case RoleTablatureOption:
        return hasTablatureChoice(instrument) ? static_cast<int>(instrument.tablatureOption) : -1;
    case RoleIsSelected:
        return m_selection->isSelected(index);
    }

    return QVariant();
}

bool InstrumentListModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    int row = index.row();

    if (!isInstrumentIndexValid(row)) {
        return false;
    }

    switch (role) {
    case RoleName:
    case RoleDescription:
    case RoleTraits:
    case RoleIsSelected:
        break;
    case RoleTablatureOption: {
        CombinedInstrument& instrument = m_instruments[row];
        const int option = value.toInt();
        if (!hasTablatureChoice(instrument) || option < static_cast<int>(TablatureOption::Notation)
            || option > static_cast<int>(TablatureOption::TablatureAndNotation)) {
            return false;
        }

        instrument.tablatureOption = static_cast<TablatureOption>(option);
        emit dataChanged(index, index, { RoleTablatureOption });
        selectInstrument(row);
        return true;
    }
    case RoleCurrentTraitIndex:
        CombinedInstrument& instrument = m_instruments[row];
        instrument.currentTemplateIndex = value.toInt();
        selectInstrument(index.row());
        emit dataChanged(index, index, { RoleCurrentTraitIndex, RoleTablatureOption });
        emit selectionChanged();
        return true;
    }

    return false;
}

int InstrumentListModel::rowCount(const QModelIndex&) const
{
    return m_instruments.size();
}

QHash<int, QByteArray> InstrumentListModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { RoleName, "name" },
        { RoleDescription, "description" },
        { RoleIsSelected, "isSelected" },
        { RoleTraits, "traits" },
        { RoleCurrentTraitIndex, "currentTraitIndex" },
        { RoleTablatureOption, "tablatureOption" }
    };

    return roles;
}

QStringList InstrumentListModel::genres() const
{
    QStringList result;
    result.reserve(static_cast<int>(m_genres.size()));

    for (const InstrumentGenre* genre: m_genres) {
        result << genre->name;
    }

    return result;
}

QStringList InstrumentListModel::groups() const
{
    QStringList result;
    result.reserve(static_cast<int>(m_groups.size()));

    for (const InstrumentGroup* group: m_groups) {
        result << group->name;
    }

    return result;
}

int InstrumentListModel::currentGenreIndex() const
{
    for (size_t i = 0; i < m_genres.size(); ++i) {
        if (m_genres.at(i)->id == m_currentGenreId) {
            return static_cast<int>(i);
        }
    }

    return -1;
}

int InstrumentListModel::currentGroupIndex() const
{
    for (size_t i = 0; i < m_groups.size(); ++i) {
        if (m_groups.at(i)->id == m_currentGroupId) {
            return static_cast<int>(i);
        }
    }

    return -1;
}

bool InstrumentListModel::hasSelection() const
{
    return m_selection->hasSelection();
}

QVariant InstrumentListModel::selectedInstrument() const
{
    QList<int> selectedRows = m_selection->selectedRows();
    if (selectedRows.length() != 1) {
        return QVariant();
    }

    const CombinedInstrument& instrument = m_instruments.at(selectedRows.at(0));
    const InstrumentTemplate* templ = instrument.templates.at(instrument.currentTemplateIndex);

    QVariantMap obj;
    obj["instrumentId"] = templ->id.toQString();
    obj["description"] = templ->description.toQString();

    return obj;
}

void InstrumentListModel::load(bool canSelectMultipleInstruments, const QString& currentInstrumentId)
{
    TRACEFUNC;

    m_selection->setSingleItemSelectionMode(!canSelectMultipleInstruments);

    // while adding, tablature versions are hidden: new instruments get a tablature choice in InstrumentsOnScoreListModel
    m_hidesTablatureVersions = canSelectMultipleInstruments;

    loadGenres();
    loadGroups();

    if (currentInstrumentId.isEmpty()) {
        init(COMMON_GENRE_ID, FIRST_GROUP_ID);
    } else {
        const InstrumentTemplate& templ = repository()->instrumentTemplate(currentInstrumentId);
        init(COMMON_GENRE_ID, templ.groupId);
    }
}

void InstrumentListModel::setSearchText(const QString& text)
{
    if (m_searchText == text) {
        return;
    }

    m_searchText = text;
    updateStateBySearch();
}

void InstrumentListModel::selectInstrument(int instrumentIndex)
{
    if (!isInstrumentIndexValid(instrumentIndex)) {
        return;
    }

    QModelIndex modelIndex = index(instrumentIndex);
    m_selection->select(modelIndex);

    if (isSearching()) {
        const CombinedInstrument& instrument = m_instruments.at(instrumentIndex);

        if (m_selection->selection().size() == 1 && !instrument.templates.empty()) {
            doSetCurrentGroup(instrument.templates.front()->groupId);
        } else {
            doSetCurrentGroup(NONE_GROUP_ID);
        }
    }
}

QVariantList InstrumentListModel::selectedInstruments() const
{
    QVariantList result;
    std::set<QString> ids;

    for (int row : m_selection->selectedRows()) {
        const CombinedInstrument& instrument = m_instruments.at(row);
        if (instrument.currentTemplateIndex >= instrument.templates.size()) {
            continue;
        }

        const InstrumentTemplate* templ = instrument.templates.at(instrument.currentTemplateIndex);
        const QString id = templ->id.toQString();
        if (id.isEmpty() || !ids.insert(id).second) {
            continue;
        }

        const TablatureOption option = hasTablatureChoice(instrument) ? instrument.tablatureOption : TablatureOption::Notation;
        result << QVariantMap { { "instrumentId", id }, { "tablatureOption", static_cast<int>(option) } };
    }

    return result;
}

void InstrumentListModel::setCurrentGenreIndex(int index)
{
    size_t idx = static_cast<size_t>(index);
    if (idx < m_genres.size()) {
        setCurrentGenre(m_genres.at(idx)->id);
    }
}

void InstrumentListModel::setCurrentGroupIndex(int index)
{
    size_t idx = static_cast<size_t>(index);
    if (idx < m_groups.size()) {
        setCurrentGroup(m_groups.at(idx)->id);
    }
}

void InstrumentListModel::init(const QString& genreId, const QString& groupId)
{
    TRACEFUNC;

    setCurrentGenre(genreId);

    QString newGroupId = groupId;
    if (newGroupId == FIRST_GROUP_ID) {
        newGroupId = !m_groups.empty() ? m_groups.front()->id.toQString() : NONE_GROUP_ID;
    }

    setCurrentGroup(newGroupId);

    m_instrumentsLoadingAllowed = true;
    loadInstruments();
}

void InstrumentListModel::loadGenres()
{
    TRACEFUNC;

    static InstrumentGenre allInstrumentsGenre;
    allInstrumentsGenre.id = ALL_INSTRUMENTS_GENRE_ID;
    allInstrumentsGenre.name = muse::qtrc("instruments", "All instruments");

    m_genres.push_back(&allInstrumentsGenre);

    for (const InstrumentGenre* genre: repository()->genres()) {
        if (genre->id == COMMON_GENRE_ID) {
            m_genres.insert(m_genres.begin(), genre);
        } else {
            m_genres.push_back(genre);
        }
    }

    emit genresChanged();
}

void InstrumentListModel::loadGroups()
{
    TRACEFUNC;

    auto isGroupAccepted = [this](const InstrumentGroup* group) {
        constexpr bool compareWithCurrentGroup = false;

        return std::any_of(group->instrumentTemplates.cbegin(), group->instrumentTemplates.cend(),
                           [this](const InstrumentTemplate* templ) {
            return isInstrumentAccepted(*templ, compareWithCurrentGroup);
        });
    };

    InstrumentGroupList acceptedGroups;

    for (const InstrumentGroup* group : repository()->groups()) {
        if (isGroupAccepted(group)) {
            acceptedGroups.push_back(group);
        }
    }

    if (m_groups == acceptedGroups) {
        return;
    }

    m_groups = std::move(acceptedGroups);
    emit groupsChanged();

    if (m_currentGroupId != NONE_GROUP_ID) {
        const bool currentGroupInNewGenre = std::any_of(m_groups.cbegin(), m_groups.cend(), [this](const InstrumentGroup* group) {
            return group->id == m_currentGroupId;
        });

        if (!currentGroupInNewGenre && !isSearching()) {
            setCurrentGroupIndex(0);
        }

        emit currentGroupIndexChanged();
    }
}

void InstrumentListModel::loadInstruments()
{
    if (!m_instrumentsLoadingAllowed) {
        return;
    }

    TRACEFUNC;

    using InstrumentName = QString;
    QHash<InstrumentName, InstrumentTemplateList> templatesByInstrumentName;

    for (const InstrumentTemplate* templ: repository()->instrumentTemplates()) {
        if (!isInstrumentAccepted(*templ)) {
            continue;
        }

        const InstrumentName& instrumentName = templ->trackName;
        InstrumentTemplateList& templates = templatesByInstrumentName[instrumentName];

        if (templ->trait.isDefault) {
            templates.insert(templates.begin(), templ);
        } else {
            templates.push_back(templ);
        }
    }

    QList<CombinedInstrument> instruments;
    instruments.reserve(templatesByInstrumentName.size());

    for (auto [instrumentName, templates] : templatesByInstrumentName.asKeyValueRange()) {
        CombinedInstrument instrument;

        if (templates.size() == 1) {
            // Only one trait option so let's display it in the instrument name.
            const InstrumentTemplate* templ = templates.at(0);
            instrument.name = formatInstrumentTitle(muse::String::fromQString(instrumentName), templ->trait).toQString();
        } else {
            // Multiple traits to choose from so don't add any to instrument name yet.
            instrument.name = instrumentName;
        }

        instrument.templates = std::move(templates);
        instrument.currentTemplateIndex = 0;

        instruments << std::move(instrument);
    }

    if (m_instruments == instruments) {
        return;
    }

    m_selection->clear();

    beginResetModel();

    m_instruments = std::move(instruments);
    sortInstruments(m_instruments);

    endResetModel();
}

void InstrumentListModel::sortInstruments(Instruments& instruments) const
{
    TRACEFUNC;

    std::sort(instruments.begin(), instruments.end(), [this](const CombinedInstrument& instrument1, const CombinedInstrument& instrument2) {
        int searchTextPosition1 = instrument1.name.indexOf(m_searchText, 0, Qt::CaseInsensitive);
        int searchTextPosition2 = instrument2.name.indexOf(m_searchText, 0, Qt::CaseInsensitive);

        if (searchTextPosition1 == searchTextPosition2) {
            size_t ti1 = instrument1.currentTemplateIndex;
            size_t ti2 = instrument2.currentTemplateIndex;
            if (ti1 < instrument1.templates.size() && ti2 < instrument2.templates.size()) {
                int instrumentIndex1 = instrument1.templates.at(ti1)->sequenceOrder;
                int instrumentIndex2 = instrument2.templates.at(ti2)->sequenceOrder;
                return instrumentIndex1 < instrumentIndex2;
            } else {
                return QString::compare(instrument1.name, instrument2.name, Qt::CaseInsensitive) < 0;
            }
        }

        return searchTextPosition1 < searchTextPosition2;
    });
}

bool InstrumentListModel::isSearching() const
{
    return !m_searchText.isEmpty();
}

void InstrumentListModel::updateStateBySearch()
{
    TRACEFUNC;

    bool searching = isSearching();

    //! The current group may not be present in the saved genre,
    //! so let's keep ALL_INSTRUMENTS_GENRE_ID as the current genre
    if (!searching && m_currentGroupId != NONE_GROUP_ID && m_savedGroupId != m_currentGroupId) {
        m_savedGenreId.clear();
    }

    bool genreSaved = !m_savedGenreId.isEmpty();
    bool needSaveGenre = !genreSaved && m_currentGenreId != ALL_INSTRUMENTS_GENRE_ID;

    if (searching && needSaveGenre) {
        m_savedGenreId = m_currentGenreId;
        setCurrentGenre(ALL_INSTRUMENTS_GENRE_ID);
    } else if (!searching && genreSaved) {
        setCurrentGenre(m_savedGenreId);
        m_savedGenreId.clear();
    } else {
        loadGroups();
        loadInstruments();
    }

    bool groupSaved = !m_savedGroupId.isEmpty();
    if (searching && !groupSaved) {
        m_savedGroupId = m_currentGroupId;
        setCurrentGroup(NONE_GROUP_ID);
    } else if (!searching && groupSaved) {
        if (m_currentGroupId == NONE_GROUP_ID) {
            setCurrentGroup(m_savedGroupId);
        }
        m_savedGroupId.clear();
    }
}

bool InstrumentListModel::isInstrumentAccepted(const InstrumentTemplate& instrument, bool compareWithCurrentGroup) const
{
    if (isSearching()) {
        if (!instrument.trackName.toQString().contains(m_searchText, Qt::CaseInsensitive)) {
            return false;
        }
    } else if (instrument.groupId != m_currentGroupId && compareWithCurrentGroup) {
        return false;
    } else if (m_currentGenreId != ALL_INSTRUMENTS_GENRE_ID && !instrument.containsGenre(m_currentGenreId)) {
        return false;
    }

    // Only the tablature version that can be chosen instead (see searchTablatureTemplate()) is hidden
    if (m_hidesTablatureVersions && instrument.staffTypePreset && instrument.staffTypePreset->isTabStaff()) {
        const InstrumentTemplate* tablatureVersion = mu::engraving::searchTablatureTemplate(instrument.initId);
        return !tablatureVersion || tablatureVersion->id != instrument.id;
    }

    return true;
}

bool InstrumentListModel::isInstrumentIndexValid(int index) const
{
    return index >= 0 && index < m_instruments.size();
}

bool InstrumentListModel::hasTablatureChoice(const CombinedInstrument& instrument) const
{
    if (!m_hidesTablatureVersions || instrument.currentTemplateIndex >= instrument.templates.size()) {
        return false;
    }

    const InstrumentTemplate* templ = instrument.templates.at(instrument.currentTemplateIndex);
    return mu::engraving::searchTablatureTemplate(templ->id) != nullptr;
}

void InstrumentListModel::setCurrentGenre(const QString& genreId)
{
    if (m_currentGenreId == genreId) {
        return;
    }

    m_currentGenreId = genreId;
    emit currentGenreIndexChanged();

    loadGroups();
    loadInstruments();
}

void InstrumentListModel::setCurrentGroup(const QString& groupId)
{
    doSetCurrentGroup(groupId);
    loadInstruments();
}

void InstrumentListModel::doSetCurrentGroup(const QString& groupId)
{
    if (m_currentGroupId == groupId) {
        return;
    }

    m_currentGroupId = groupId;
    emit currentGroupIndexChanged();
}
