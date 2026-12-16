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
#include "notationparts.h"

#include <map>
#include <set>

#include "translation.h"

#include "engraving/dom/barline.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/page.h"
#include "engraving/editing/addremoveelement.h"
#include "engraving/editing/editexcerpt.h"
#include "engraving/editing/editpagelocks.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/editstaff.h"
#include "engraving/editing/editstavesharing.h"
#include "engraving/dom/sharedpart.h"
#include "engraving/editing/editsystemlocks.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transpose.h"

#include "igetscore.h"
#include "inotationnoteinput.h" // IWYU pragma: keep

#include "log.h"

using namespace muse;
using namespace muse::async;
using namespace mu::notation;
using namespace mu::engraving;

static const mu::engraving::Fraction DEFAULT_TICK = mu::engraving::Fraction(0, 1);

NotationParts::NotationParts(IGetScore* getScore, INotationInteractionPtr interaction, INotationUndoStackPtr undoStack,
                             INotationStylePtr style)
    : m_getScore(getScore), m_undoStack(undoStack), m_interaction(interaction), m_style(style)
{
    m_getScore->scoreInited().onNotify(this, [this]() {
        listenUndoStackChanges();
        listenStyleChanges();
    });
}

NotifyList<const Part*> NotationParts::partList() const
{
    NotifyList<const Part*> result;
    result.setNotify(m_partChangedNotifier.notify());

    if (Score* _score = score()) {
        for (const Part* part: _score->parts()) {
            result.push_back(part);
        }
    }

    return result;
}

NotifyList<const Staff*> NotationParts::staffList(const ID& partId) const
{
    NotifyList<const Staff*> result;
    ChangedNotifier<const Staff*>& notifier = m_staffChangedNotifierMap[partId];
    result.setNotify(notifier.notify());

    const Part* part = this->part(partId);
    if (!part) {
        return result;
    }

    for (const Staff* staff: part->staves()) {
        result.push_back(staff);
    }

    return result;
}

bool NotationParts::hasParts() const
{
    const Score* score = this->score();
    if (!score) {
        return false;
    }

    return !score->parts().empty();
}

const Part* NotationParts::part(const ID& partId) const
{
    return partModifiable(partId);
}

bool NotationParts::partExists(const ID& partId) const
{
    return part(partId) != nullptr;
}

const Staff* NotationParts::staff(const ID& staffId) const
{
    return staffModifiable(staffId);
}

bool NotationParts::staffExists(const ID& staffId) const
{
    return staff(staffId) != nullptr;
}

StaffConfig NotationParts::staffConfig(const ID& staffId, Fraction tick) const
{
    StaffConfig config;
    Staff* staff = staffModifiable(staffId);
    if (!staff) {
        return config;
    }

    mu::engraving::StaffType* staffType = staff->staffType(tick);
    if (!staffType) {
        return config;
    }

    config.visible = staff->visible();
    config.userDistance = staff->userDist();
    config.cutaway = staff->cutaway();
    config.hideSystemBarline = staff->hideSystemBarLine();
    config.mergeMatchingRests = staff->mergeMatchingRests();
    config.clefTypeList = staff->defaultClefType();
    config.reflectTranspositionInLinkedTab = staff->reflectTranspositionInLinkedTab();

    config.staffType = *staffType;

    return config;
}

ScoreOrder NotationParts::scoreOrder() const
{
    return score()->scoreOrder();
}

Part* NotationParts::partModifiable(const ID& partId) const
{
    return score()->partById(partId.toUint64());
}

Staff* NotationParts::staffModifiable(const ID& staffId) const
{
    return score()->staffById(staffId.toUint64());
}

std::vector<Staff*> NotationParts::staves(const IDList& stavesIds) const
{
    std::vector<Staff*> staves;

    if (stavesIds.empty()) {
        return staves;
    }

    for (Staff* staff : score()->staves()) {
        if (muse::contains(stavesIds, staff->id())) {
            staves.push_back(staff);
        }
    }

    return staves;
}

std::vector<Part*> NotationParts::parts(const IDList& partsIds) const
{
    std::vector<Part*> parts;

    for (Part* part : score()->parts()) {
        if (std::find(partsIds.cbegin(), partsIds.cend(), part->id()) != partsIds.cend()) {
            parts.push_back(part);
        }
    }

    return parts;
}

void NotationParts::setParts(const PartInstrumentList& parts, const ScoreOrder& order)
{
    TRACEFUNC;

    endInteractionWithScore();
    startEdit(TranslatableString("undoableAction", "Add/remove instruments"));

    doSetScoreOrder(order);
    const std::set<String> removedInstrumentIds = removeMissingParts(parts);
    insertNewParts(parts, score()->keyList(), removedInstrumentIds);
    updateSoloist(parts);
    sortParts(parts);
    setBracketsAndBarlines();
    updatePartsAndSystemObjectStaves();

    apply();
}

void NotationParts::setScoreOrder(const ScoreOrder& order)
{
    if (score()->scoreOrder() == order) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Set score order"));

    doSetScoreOrder(order);
    setBracketsAndBarlines();

    apply();
}

void NotationParts::setPartVisible(const ID& partId, bool visible)
{
    TRACEFUNC;

    Part* part = partModifiable(partId);
    if (!part) {
        return;
    }

    if (part->show() == visible) {
        return;
    }

    const TranslatableString actionName = visible
                                          ? TranslatableString("undoableAction", "Show instrument")
                                          : TranslatableString("undoableAction", "Hide instrument");

    startEdit(actionName);

    mu::engraving::EditPart::setPartVisible(score(), part, visible);

    if (visible) {
        engraving::Transaction& tx = score()->transactionManager()->currentOrDummyTransaction();
        EditPageLocks::removePageLocksContainingMMRests(tx, score());
        EditSystemLocks::removeSystemLocksContainingMMRests(tx, score());
    }

    apply();

    notifyAboutPartChanged(part);
}

void NotationParts::setPartSharpFlat(const ID& partId, const SharpFlat& sharpFlat)
{
    TRACEFUNC;

    Part* part = partModifiable(partId);
    if (!part) {
        return;
    }

    int shartFlatInt = static_cast<int>(sharpFlat);
    if (part->getProperty(mu::engraving::Pid::PREFER_SHARP_FLAT) == shartFlatInt) {
        return;
    }

    auto calcActionName = [](const SharpFlat& sharpFlat) -> TranslatableString {
        switch (sharpFlat) {
        case SharpFlat::NONE: return TranslatableString("undoableAction", "Set sharps/flats no preference");
        case SharpFlat::FLATS: return TranslatableString("undoableAction", "Set prefer flats");
        case SharpFlat::SHARPS: return TranslatableString("undoableAction", "Set prefer sharps");
        case SharpFlat::AUTO: return TranslatableString("undoableAction", "Set sharps/flats automatic");
        }
        return TranslatableString("undoableAction", "Set sharps/flats preference");
    };

    startEdit(calcActionName(sharpFlat));

    mu::engraving::EditPart::setPartSharpFlat(score(), part, sharpFlat);

    apply();

    notifyAboutPartChanged(part);
}

void NotationParts::listenUndoStackChanges()
{
    if (!score()) {
        return;
    }

    updatePartsAndSystemObjectStaves();

    m_undoStack->changesChannel().onReceive(this, [this](const ScoreChanges& changes) {
        if (changes.isTextEditing || changes.changedTypes.empty() || m_ignoreUndoStackChanges) {
            return;
        }

        static const ElementTypeSet TYPES_TO_CHECK {
            ElementType::SCORE,
            ElementType::STAFF,
            ElementType::PART,
            ElementType::SHARED_PART,
        };

        for (ElementType type : TYPES_TO_CHECK) {
            if (muse::contains(changes.changedTypes, type)) {
                updatePartsAndSystemObjectStaves(changes);
                return;
            }
        }
    });
}

void NotationParts::updatePartsAndSystemObjectStaves(const mu::engraving::ScoreChanges& changes)
{
    const bool partsChanged = m_parts != score()->parts();
    m_parts = score()->parts();

    std::vector<Staff*> newSystemObjectStaves = score()->systemObjectStavesWithTopStaff();
    const bool systemObjectStavesChanged = m_systemObjectStaves != newSystemObjectStaves;
    m_systemObjectStaves = std::move(newSystemObjectStaves);

    if (partsChanged) {
        m_partChangedNotifier.changed();
    }

    if (systemObjectStavesChanged) {
        m_systemObjectStavesChanged.notify();
    }

    if (muse::contains(changes.changedTypes, ElementType::SHARED_PART)) {
        m_sharedPartsChanged.notify();
    }

    std::vector<Staff*> removedStaves;
    std::vector<Staff*> addedStaves;

    bool stavesSorted = false;

    for (auto& pair : changes.changedObjects) {
        if (muse::contains(pair.second, CommandType::SortStaves)) {
            stavesSorted = true;
            break;
        }

        if (!pair.first->isStaff()) {
            continue;
        }

        Staff* staff = toStaff(pair.first);

        if (muse::contains(pair.second, CommandType::RemoveStaff)) {
            removedStaves.push_back(staff);
        } else if (muse::contains(pair.second, CommandType::InsertStaff)) {
            addedStaves.push_back(staff);
        }
    }

    if (stavesSorted && !partsChanged) {
        m_partChangedNotifier.changed();
        return;
    }

    for (Staff* staff : removedStaves) {
        notifyAboutStaffRemoved(staff);
    }

    for (Staff* staff: addedStaves) {
        notifyAboutStaffAdded(staff);
    }
}

void NotationParts::listenStyleChanges()
{
    if (!score()) {
        return;
    }

    m_style->styleChanged().onNotify(this, [this]{ m_sharedPartsChanged.notify(); });
}

void NotationParts::doSetScoreOrder(const ScoreOrder& order)
{
    EditPart::setScoreOrder(score(), order);

    m_scoreOrderChanged.notify();
}

void NotationParts::setInstrumentName(const InstrumentKey& instrumentKey, const QString& name)
{
    TRACEFUNC;

    Part* part = partModifiable(instrumentKey.partId);
    if (!part) {
        return;
    }

    const mu::engraving::Instrument* instrument = part->instrument(instrumentKey.tick);
    if (!instrument) {
        return;
    }

    String newName = String::fromQString(name);
    if (instrument->longName() == newName) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Set instrument name"));

    mu::engraving::EditPart::setInstrumentName(score(), part, instrumentKey.tick, name);

    apply();

    notifyAboutPartChanged(part);
}

void NotationParts::setInstrumentAbbreviature(const InstrumentKey& instrumentKey, const QString& abbreviature)
{
    TRACEFUNC;

    Part* part = partModifiable(instrumentKey.partId);
    if (!part) {
        return;
    }

    const mu::engraving::Instrument* instrument = part->instrument(instrumentKey.tick);
    if (!instrument) {
        return;
    }

    if (instrument->abbreviatureAsPlainText() == abbreviature) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Set abbreviated instrument name"));

    mu::engraving::EditPart::setInstrumentAbbreviature(score(), part, instrumentKey.tick, abbreviature);

    apply();

    notifyAboutPartChanged(part);
}

void NotationParts::setInstrumentGroupNameOptions(const std::vector<InstrumentKey>& instruments, bool useCustom, const QString& name,
                                                  const QString& shortName)
{
    TRACEFUNC;

    startEdit(TranslatableString("undoableAction", "Set instrument custom group name"));

    std::vector<Part*> changedParts;

    for (const InstrumentKey& key : instruments) {
        Part* part = partModifiable(key.partId);
        if (!part) {
            continue;
        }

        const mu::engraving::Instrument* instrument = part->instrument(key.tick);
        if (!instrument) {
            continue;
        }

        const InstrumentLabel& instrLabel = instrument->instrumentLabel();
        if (instrLabel.useCustomGroupName() == useCustom && instrLabel.customNameLongGroup() == name
            && instrLabel.customNameShortGroup() == shortName) {
            continue;
        }

        mu::engraving::EditPart::setInstrumentGroupNameOptions(score(), part, key.tick, useCustom, name, shortName);

        changedParts.push_back(part);
    }

    apply();

    for (Part* p : changedParts) {
        notifyAboutPartChanged(p);
    }
}

void NotationParts::setInstrumentNumber(const InstrumentKey& instrumentKey, int v)
{
    TRACEFUNC;

    Part* part = partModifiable(instrumentKey.partId);
    if (!part) {
        return;
    }

    const mu::engraving::Instrument* instrument = part->instrument(instrumentKey.tick);
    if (!instrument) {
        return;
    }

    if (instrument->number() == v) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Set instrument number"));

    score()->undo(new mu::engraving::ChangeInstrumentNumber(instrumentKey.tick, part, v));

    apply();

    notifyAboutPartChanged(part);
}

bool NotationParts::setVoiceVisible(const ID& staffId, int voiceIndex, bool visible)
{
    TRACEFUNC;

    Staff* staff = staffModifiable(staffId);
    if (!staff) {
        return false;
    }

    const TranslatableString actionName = visible
                                          ? TranslatableString("undoableAction", "Show voice %1").arg(voiceIndex + 1)
                                          : TranslatableString("undoableAction", "Hide voice %1").arg(voiceIndex + 1);

    startEdit(actionName);

    bool result = EditPart::setVoiceVisible(score(), staff, voiceIndex, visible);
    if (!result) {
        rollback();
        return false;
    }

    //! HACK: Excerpt::setVoiceVisible recreates the staff,
    //! so later in listenUndoStackChanges() we will call notifyAboutStaffRemoved() and notifyAboutStaffAdded(),
    //! which will result in the wrong UI state in the Layout panel.
    //! We should not recreate the staff here, only update it
    m_ignoreUndoStackChanges = true;
    apply();
    m_ignoreUndoStackChanges = false;

    Staff* newStaff = staffModifiable(staffId);
    notifyAboutStaffChanged(newStaff);

    return true;
}

void NotationParts::setStaffVisible(const ID& staffId, bool visible)
{
    TRACEFUNC;

    Staff* staff = staffModifiable(staffId);
    if (!staff) {
        return;
    }

    StaffConfig config = staffConfig(staffId);
    if (config.visible == visible) {
        return;
    }

    const TranslatableString actionName = visible
                                          ? TranslatableString("undoableAction", "Show staff")
                                          : TranslatableString("undoableAction", "Hide staff");

    startEdit(actionName);

    config.visible = visible;
    doSetStaffConfig(staff, config);

    if (visible) {
        engraving::Transaction& tx = score()->transactionManager()->currentOrDummyTransaction();
        EditPageLocks::removePageLocksContainingMMRests(tx, score());
        EditSystemLocks::removeSystemLocksContainingMMRests(tx, score());
    }

    apply();

    notifyAboutStaffChanged(staff);
}

void NotationParts::setStaffType(const ID& staffId, StaffTypeId type)
{
    TRACEFUNC;

    Staff* staff = staffModifiable(staffId);
    const mu::engraving::StaffType* staffType = mu::engraving::StaffType::preset(type);

    if (!staff || !staffType) {
        return;
    }

    if (staff->staffType(DEFAULT_TICK) == staffType) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Set staff type"));

    mu::engraving::EditPart::setStaffType(score(), staff, type);

    apply();

    notifyAboutStaffChanged(staff);
}

void NotationParts::setStaffConfig(const ID& staffId, const StaffConfig& config, Fraction tick)
{
    TRACEFUNC;

    Staff* staff = staffModifiable(staffId);
    if (!staff) {
        return;
    }

    if (staffConfig(staffId) == config) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Edit staff properties"));

    doSetStaffConfig(staff, config, tick);

    apply();

    notifyAboutStaffChanged(staff);
}

void NotationParts::setSharedPartEnabled(const muse::ID& partId, bool enable)
{
    TRACEFUNC;

    Part* part = partModifiable(partId);
    if (!part) {
        return;
    }

    if (part->getProperty(Pid::SHARED_PART_ENABLED).toBool() == enable) {
        return;
    }

    const TranslatableString actionName = enable
                                          ? TranslatableString("undoableAction", "Enable shared staff")
                                          : TranslatableString("undoableAction", "Disable shared staff");

    startEdit(actionName);

    part->undoChangeProperty(Pid::SHARED_PART_ENABLED, enable);

    apply();

    notifyAboutPartChanged(part);
}

bool NotationParts::appendStaff(Staff* staff, const ID& destinationPartId)
{
    TRACEFUNC;

    IF_ASSERT_FAILED(staff) {
        return false;
    }

    Part* destinationPart = partModifiable(destinationPartId);
    if (!destinationPart) {
        return false;
    }

    startEdit(TranslatableString("undoableAction", "Add staff"));
    doAppendStaff(staff, destinationPart);
    apply();

    return true;
}

bool NotationParts::appendStaffLinkedToMaster(Staff* staff, Staff* masterSourceStaff, const muse::ID& destinationPartId)
{
    TRACEFUNC;

    IF_ASSERT_FAILED(staff && masterSourceStaff) {
        return false;
    }

    Part* destinationPart = partModifiable(destinationPartId);
    if (!destinationPart) {
        return false;
    }

    startEdit(TranslatableString("undoableAction", "Add staff"));

    doAppendStaff(staff, destinationPart, /*createRests*/ false);
    score()->undo(new mu::engraving::Link(staff, masterSourceStaff));

    mu::engraving::Excerpt::cloneStaff2(masterSourceStaff, staff, Fraction(0, 1), score()->endTick());

    return true;
}

bool NotationParts::appendLinkedStaff(Staff* staff, const muse::ID& sourceStaffId, const muse::ID& destinationPartId)
{
    TRACEFUNC;

    IF_ASSERT_FAILED(staff) {
        return false;
    }

    Staff* sourceStaff = staffModifiable(sourceStaffId);
    Part* destinationPart = partModifiable(destinationPartId);
    if (!sourceStaff || !destinationPart) {
        return false;
    }

    startEdit(TranslatableString("undoableAction", "Add linked staff"));

    doAppendStaff(staff, destinationPart, false);

    ///! NOTE: need to unlink before linking
    staff->setLinks(nullptr);
    mu::engraving::Excerpt::cloneStaff(sourceStaff, staff);

    apply();

    return true;
}

void NotationParts::insertPart(Part* part, size_t index)
{
    TRACEFUNC;

    if (!part) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Add instrument"));

    engraving::Transaction& tx = score()->transactionManager()->currentOrDummyTransaction();
    EditPageLocks::removePageLocksContainingMMRests(tx, score());
    EditSystemLocks::removeSystemLocksContainingMMRests(tx, score());

    doInsertPart(part, index);

    apply();

    notifyAboutPartAdded(part);
}

void NotationParts::replacePart(const ID& partId, Part* newPart)
{
    TRACEFUNC;

    Part* part = partModifiable(partId);
    if (!part || !newPart) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Reset instrument formatting"));

    size_t partIndex = muse::indexOf(score()->parts(), part);
    score()->cmdRemovePart(part);
    doInsertPart(newPart, partIndex);

    apply();

    notifyAboutPartReplaced(part, newPart);
}

void NotationParts::replaceInstrument(const InstrumentKey& instrumentKey, const Instrument& newInstrument, const StaffType* newStaffType)
{
    TRACEFUNC;

    Part* part = partModifiable(instrumentKey.partId);
    if (!part) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Replace instrument"));

    if (isMainInstrumentForPart(instrumentKey, part)) {
        mu::engraving::EditPart::replacePartInstrument(score(), part, newInstrument, newStaffType);
    } else {
        if (!mu::engraving::EditPart::replaceInstrumentAtTick(score(), part, instrumentKey.tick, newInstrument)) {
            rollback();
            return;
        }
    }

    apply();

    notifyAboutPartChanged(part);
}

void NotationParts::replaceDrumset(const InstrumentKey& instrumentKey, const Drumset& newDrumset, bool undoable)
{
    Part* part = partModifiable(instrumentKey.partId);
    if (!part) {
        return;
    }

    if (undoable) {
        startEdit(TranslatableString("undoableAction", "Edit drumset"));

        for (auto pair : part->instruments()) {
            Instrument* instrument = pair.second;
            if (instrument && instrument->drumset() && instrument->id() == instrumentKey.instrumentId) {
                EditPart::replaceDrumset(score(), part, Fraction::fromTicks(pair.first), newDrumset);
            }
        }

        apply();
    } else {
        for (auto pair : part->instruments()) {
            Instrument* instrument = pair.second;
            if (instrument && instrument->drumset() && instrument->id() == instrumentKey.instrumentId) {
                instrument->setDrumset(&newDrumset);
            }
        }
    }

    notifyAboutPartChanged(part);
    m_interaction->noteInput()->stateChanged().notify();
}

const std::vector<Staff*>& NotationParts::systemObjectStaves() const
{
    return m_systemObjectStaves;
}

muse::async::Notification NotationParts::systemObjectStavesChanged() const
{
    return m_systemObjectStavesChanged;
}

void NotationParts::addSystemObjects(const muse::IDList& stavesIds)
{
    std::vector<Staff*> staves = this->staves(stavesIds);
    if (staves.empty()) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Add system markings"));

    EditPart::addSystemObjects(score(), staves);

    apply();
}

void NotationParts::removeSystemObjects(const IDList& stavesIds)
{
    std::vector<Staff*> staves = this->staves(stavesIds);
    if (staves.empty()) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Remove system markings"));

    EditPart::removeSystemObjects(score(), staves);

    apply();
}

void NotationParts::moveSystemObjects(const ID& sourceStaffId, const ID& destinationStaffId)
{
    Staff* srcStaff = staffModifiable(sourceStaffId);
    if (!srcStaff || !srcStaff->isSystemObjectStaff()) {
        return;
    }

    Staff* dstStaff = staffModifiable(destinationStaffId);
    if (!dstStaff) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Move system markings"));

    EditPart::moveSystemObjects(score(), srcStaff, dstStaff);

    apply();
}

void NotationParts::moveSystemObjectLayerBelowBottomStaff()
{
    startEdit(TranslatableString("undoableAction", "Add system object layer below the bottom staff"));

    score()->undoChangeStyleVal(Sid::systemObjectsBelowBottomStaff, true);

    apply();
}

void NotationParts::moveSystemObjectLayerAboveBottomStaff()
{
    startEdit(TranslatableString("undoableAction", "Remove system object layer below the bottom staff"));

    score()->undoChangeStyleVal(Sid::systemObjectsBelowBottomStaff, false);

    apply();
}

void NotationParts::toggleStaveSharing(bool on)
{
    undoStack()->transaction(TranslatableString("undoableAction", "Toggle stave sharing"), [&](engraving::Transaction& tx) {
        EditStaveSharing::toggleStaveSharing(tx, score(), on);
    });
    m_partsChanged.notify();
}

muse::ID NotationParts::createSharedPart(const muse::IDList& partIds, const muse::ID& destinationPartId, InsertMode mode)
{
    std::vector<Part*> sourceParts;
    for (Part* part : parts(partIds)) {
        if (!part->isSharedPart()) {
            sourceParts.push_back(part);
        }
    }
    if (sourceParts.empty()) {
        return muse::ID();
    }

    Part* destinationPart = destinationPartId.isValid() ? partModifiable(destinationPartId) : nullptr;

    endInteractionWithScore();

    SharedPart* sharedPart = nullptr;
    undoStack()->transaction(TranslatableString("undoableAction", "Create shared staff"), [&](engraving::Transaction& tx) {
        if (destinationPart && !muse::contains(sourceParts, destinationPart)) {
            EditPart::moveParts(score(), sourceParts, destinationPart, mode == InsertMode::After);
        } else if (sourceParts.size() > 1) {
            EditPart::moveParts(score(), std::vector<Part*>(sourceParts.begin() + 1, sourceParts.end()), sourceParts.front(), true);
        }

        sharedPart = EditStaveSharing::cmdCreateSharedPartForPart(tx, score(), sourceParts.front());
        for (size_t i = 1; i < sourceParts.size(); ++i) {
            EditStaveSharing::cmdAddPartToSharedPart(tx, sharedPart, sourceParts[i]);
        }
    });

    m_partsChanged.notify();
    m_sharedPartsChanged.notify();

    return sharedPart ? sharedPart->id() : muse::ID();
}

void NotationParts::addPartsToSharedPart(const muse::IDList& partIds, const muse::ID& sharedPartId)
{
    Part* shared = partModifiable(sharedPartId);
    if (!shared || !shared->isSharedPart()) {
        return;
    }
    SharedPart* sharedPart = engraving::toSharedPart(shared);

    std::vector<Part*> sourceParts;
    for (Part* part : parts(partIds)) {
        if (!part->isSharedPart()) {
            sourceParts.push_back(part);
        }
    }
    if (sourceParts.empty()) {
        return;
    }

    // The shared part's last part (that isn't being moved)
    Part* lastPart = nullptr;
    for (Part* part : score()->parts()) {
        if (part->sharedPart() == sharedPart && !muse::contains(sourceParts, part)) {
            lastPart = part;
        }
    }

    endInteractionWithScore();

    undoStack()->transaction(TranslatableString("undoableAction", "Add to shared staff"), [&](engraving::Transaction& tx) {
        if (lastPart) {
            EditPart::moveParts(score(), sourceParts, lastPart, true);
        }
        for (Part* part : sourceParts) {
            EditStaveSharing::cmdAddPartToSharedPart(tx, sharedPart, part);
        }
    });

    m_partsChanged.notify();
    m_sharedPartsChanged.notify();
}

void NotationParts::ungroupSharedPart(const muse::ID& sharedPartId)
{
    Part* part = partModifiable(sharedPartId);
    if (!part || !part->isSharedPart()) {
        return;
    }

    startEdit(TranslatableString("undoableAction", "Ungroup instruments"));

    // Disconnects the instruments from the shared part (see EditStaveSharing::handleRemovePart) before removing it
    score()->cmdRemovePart(part);

    apply();

    m_partsChanged.notify();
    m_sharedPartsChanged.notify();
}

void NotationParts::removePartFromSharedPart(const muse::ID& partId, const muse::ID& destinationPartId, InsertMode mode)
{
    Part* part = partModifiable(partId);
    if (!part || !part->sharedPart()) {
        return;
    }

    Part* destinationPart = destinationPartId.isValid() ? partModifiable(destinationPartId) : nullptr;

    endInteractionWithScore();

    undoStack()->transaction(TranslatableString("undoableAction", "Remove from shared staff"), [&](engraving::Transaction& tx) {
        if (destinationPart && destinationPart != part) {
            EditPart::moveParts(score(), { part }, destinationPart, mode == InsertMode::After);
        }
        EditStaveSharing::cmdRemovePartFromSharedPart(tx, part);
    });

    m_partsChanged.notify();
    m_sharedPartsChanged.notify();
}

void NotationParts::duplicateParts(const muse::IDList& partIds)
{
    TRACEFUNC;

    std::vector<Part*> sourceParts;
    for (Part* part : score()->parts()) { // in score order
        if (!part->isSharedPart() && muse::contains(partIds, part->id())) {
            sourceParts.push_back(part);
        }
    }

    if (sourceParts.empty()) {
        return;
    }

    endInteractionWithScore();
    startEdit(sourceParts.size() == 1
              ? TranslatableString("undoableAction", "Duplicate instrument")
              : TranslatableString("undoableAction", "Duplicate instruments"));

    for (Part* sourcePart : sourceParts) {
        const InstrumentTemplate* templ = mu::engraving::searchTemplateIndexForId(sourcePart->instrumentId()).instrTemplate;
        if (!templ) {
            continue;
        }

        // After the source part, or after the last part of its shared-staves group
        const std::vector<Part*>& parts = score()->parts();
        size_t index = muse::indexOf(parts, sourcePart) + 1;
        if (SharedPart* sharedPart = sourcePart->sharedPart()) {
            for (size_t i = 0; i < parts.size(); ++i) {
                if (parts[i]->sharedPart() == sharedPart) {
                    index = std::max(index, i + 1);
                }
            }
        }

        Part* part = new Part(score());
        part->setSoloist(sourcePart->soloist());
        part->setInstrument(Instrument::fromTemplate(templ));
        part->setLongName(sourcePart->longName());
        part->setShortName(sourcePart->shortName());

        score()->undoInsertPart(part, index);
        appendStaves(part, *templ, score()->keyList());

        m_partChangedNotifier.itemAdded(part);
    }

    setBracketsAndBarlines();

    apply();
}

Notification NotationParts::sharedPartsChanged() const
{
    return m_sharedPartsChanged;
}

Notification NotationParts::partsChanged() const
{
    return m_partsChanged;
}

Notification NotationParts::scoreOrderChanged() const
{
    return m_scoreOrderChanged;
}

mu::engraving::Score* NotationParts::score() const
{
    return m_getScore->score();
}

INotationUndoStackPtr NotationParts::undoStack() const
{
    return m_undoStack;
}

void NotationParts::startEdit(const muse::TranslatableString& actionName)
{
    undoStack()->prepareChanges(actionName);
}

void NotationParts::apply()
{
    undoStack()->commitChanges();

    m_partsChanged.notify();
}

void NotationParts::rollback()
{
    undoStack()->rollbackChanges();
}

void NotationParts::removeParts(const IDList& partsIds)
{
    removeParts(partsIds, /*renumberInstruments*/ true);
}

void NotationParts::removeParts(const IDList& partsIds, bool renumberInstruments)
{
    TRACEFUNC;

    std::vector<Part*> partsToRemove = parts(partsIds);
    if (partsToRemove.empty()) {
        return;
    }

    endInteractionWithScore();
    startEdit(TranslatableString("undoableAction", "Remove instruments"));

    const std::set<String> removedInstrumentIds = instrumentIds(partsToRemove);
    doRemoveParts(partsToRemove);

    PartInstrumentList parts;
    for (mu::engraving::Part* part: score()->parts()) {
        PartInstrument pi;
        pi.isExistingPart = true;
        pi.partId = part->id();
        parts << pi;
    }

    if (renumberInstruments) {
        renumberExistingParts(parts, removedInstrumentIds);
    }

    sortParts(parts);

    setBracketsAndBarlines();

    apply();

    for (const Part* part : partsToRemove) {
        notifyAboutPartRemoved(part);
    }
}

void NotationParts::doRemoveParts(const std::vector<Part*>& parts)
{
    TRACEFUNC;

    EditPart::removeParts(score(), parts);

    onPartsRemoved(parts);
}

void NotationParts::onPartsRemoved(const std::vector<Part*>&)
{
}

void NotationParts::doAppendStaff(Staff* staff, Part* destinationPart, bool createRests)
{
    staff_idx_t staffLocalIndex = destinationPart->nstaves();
    mu::engraving::KeyList keyList = *destinationPart->staff(staffLocalIndex - 1)->keyList();

    staff->setScore(score());
    staff->setPart(destinationPart);

    insertStaff(staff, staffLocalIndex, createRests);

    staff_idx_t staffGlobalIndex = staff->idx();
    score()->adjustKeySigs(staffGlobalIndex, staffGlobalIndex + 1, keyList);

    score()->updateBracesAndBarlines(destinationPart, staffLocalIndex);
    setBracketsAndBarlines();

    destinationPart->instrument()->setClefType(staffLocalIndex, staff->defaultClefType());
}

void NotationParts::doSetStaffConfig(Staff* staff, const StaffConfig& config, Fraction tick)
{
    mu::engraving::StaffType* staffType = staff->staffType(tick);
    if (!staffType) {
        return;
    }

    score()->undo(new mu::engraving::ChangeStaff(staff, config.visible, config.clefTypeList, config.userDistance, config.cutaway,
                                                 config.hideSystemBarline, config.mergeMatchingRests,
                                                 config.reflectTranspositionInLinkedTab));

    score()->undo(new mu::engraving::ChangeStaffType(staff, config.staffType, tick));
}

void NotationParts::doInsertPart(Part* part, size_t index)
{
    TRACEFUNC;

    std::vector<Staff*> stavesCopy(part->staves());
    part->clearStaves();

    mu::engraving::InstrumentList instrumentsCopy = part->instruments();
    part->setInstruments({});

    if (Excerpt* excerpt = score()->excerpt()) {
        score()->undo(new AddPartToExcerpt(excerpt, part, index));
    } else {
        score()->undoInsertPart(part, index);
    }

    for (auto it = instrumentsCopy.cbegin(); it != instrumentsCopy.cend(); ++it) {
        part->setInstrument(new Instrument(*it->second), it->first);
    }

    mu::engraving::Fraction startTick = score()->firstMeasure()->tick();
    mu::engraving::Fraction endTick = score()->lastMeasure()->endTick();

    for (size_t staffIndex = 0; staffIndex < stavesCopy.size(); ++staffIndex) {
        Staff* staff = stavesCopy[staffIndex];

        Staff* staffCopy = engraving::Factory::createStaff(part);
        staffCopy->setId(staff->id());
        staffCopy->setScore(score());
        staffCopy->setPart(part);
        staffCopy->init(staff);

        insertStaff(staffCopy, static_cast<int>(staffIndex), /* createRests = */ false);
        score()->undo(new mu::engraving::Link(staffCopy, staff));

        mu::engraving::Excerpt::cloneStaff2(staff, staffCopy, startTick, endTick);
    }

    score()->remapBracketsAndBarlines();
}

void NotationParts::removeStaves(const IDList& stavesIds)
{
    TRACEFUNC;

    std::vector<Staff*> stavesToRemove = staves(stavesIds);
    if (stavesToRemove.empty()) {
        return;
    }

    endInteractionWithScore();
    startEdit(TranslatableString("undoableAction", "Remove staves"));

    EditPart::removeStaves(score(), stavesToRemove);

    apply();
}

void NotationParts::moveParts(const IDList& sourcePartsIds, const ID& destinationPartId, InsertMode mode)
{
    TRACEFUNC;

    std::vector<Part*> sourceParts = parts(sourcePartsIds);
    if (sourceParts.empty()) {
        return;
    }

    Part* destinationPart = partModifiable(destinationPartId);
    if (!destinationPart) {
        return;
    }

    endInteractionWithScore();
    startEdit(TranslatableString("undoableAction", "Move instruments"));

    EditPart::moveParts(score(), sourceParts, destinationPart, mode == InsertMode::After);

    apply();
}

void NotationParts::moveStaves(const IDList& sourceStavesIds, const ID& destinationStaffId, InsertMode mode)
{
    TRACEFUNC;

    Staff* destinationStaff = staffModifiable(destinationStaffId);
    if (!destinationStaff) {
        return;
    }

    std::vector<Staff*> staves = this->staves(sourceStavesIds);
    if (staves.empty()) {
        return;
    }

    for (const Staff* staff : staves) {
        IF_ASSERT_FAILED_X(staff->part() == destinationStaff->part(), "All staves must have the same part!") {
            return;
        }
    }

    endInteractionWithScore();
    startEdit(TranslatableString("undoableAction", "Move staves"));

    EditPart::moveStaves(score(), staves, destinationStaff, mode == InsertMode::After);

    apply();
}

void NotationParts::appendStaves(Part* part, const InstrumentTemplate& templ, const mu::engraving::KeyList& keyList)
{
    TRACEFUNC;

    IF_ASSERT_FAILED(part) {
        return;
    }

    for (staff_idx_t staffIndex = 0; staffIndex < templ.staffCount; ++staffIndex) {
        Staff* staff = engraving::Factory::createStaff(part);
        const mu::engraving::StaffType* staffType = templ.staffTypePreset;
        if (!staffType) {
            staffType = mu::engraving::StaffType::preset(StaffTypeId::STANDARD);
        }

        insertStaff(staff, staffIndex);
        staff->init(&templ, staffType, staffIndex);
    }

    if (!part->nstaves()) {
        return;
    }

    staff_idx_t firstStaffIndex = part->staff(0)->idx();
    staff_idx_t endStaffIndex = firstStaffIndex + part->nstaves();
    score()->adjustKeySigs(firstStaffIndex, endStaffIndex, keyList);
}

void NotationParts::appendLinkedTablatureStaff(Part* part, TablatureOption option)
{
    if (option == TablatureOption::None || !part->nstaves()) {
        return;
    }

    const InstrumentTemplate* tablatureTemplate = mu::engraving::searchTablatureTemplate(part->instrumentId());
    if (!tablatureTemplate) {
        return;
    }

    // The tablature staff is linked to the (first) notation staff; whichever of them wasn't chosen is hidden
    Staff* notationStaff = part->staff(0);
    Staff* tablatureStaff = engraving::Factory::createStaff(part);
    const staff_idx_t staffLocalIndex = part->nstaves();

    insertStaff(tablatureStaff, staffLocalIndex, false);
    tablatureStaff->init(tablatureTemplate, tablatureTemplate->staffTypePreset, 0);
    part->instrument()->setClefType(staffLocalIndex, tablatureStaff->defaultClefType());

    tablatureStaff->setLinks(nullptr);
    mu::engraving::Excerpt::cloneStaff(notationStaff, tablatureStaff);

    tablatureStaff->setVisible(option != TablatureOption::Notation);
    notationStaff->setVisible(option != TablatureOption::Tablature);
}

void NotationParts::insertStaff(Staff* staff, staff_idx_t destinationStaffIndex, bool createRest)
{
    TRACEFUNC;

    score()->undoInsertStaff(staff, destinationStaffIndex, createRest);
}

std::set<String> NotationParts::removeMissingParts(const PartInstrumentList& newParts)
{
    TRACEFUNC;

    auto needRemove = [&newParts](const Part* part) {
        for (const PartInstrument& pi : newParts) {
            if (pi.partId == part->id()) {
                return false;
            }
        }

        return true;
    };

    std::vector<Part*> partsToRemove;

    for (Part* part: score()->parts()) {
        if (needRemove(part)) {
            partsToRemove.push_back(part);
        }
    }

    const std::set<String> removedInstrumentIds = instrumentIds(partsToRemove);
    doRemoveParts(partsToRemove);

    return removedInstrumentIds;
}

void NotationParts::insertNewParts(const PartInstrumentList& parts, const mu::engraving::KeyList& keyList,
                                   const std::set<String>& removedInstrumentIds)
{
    TRACEFUNC;

    size_t partIdx = 0;
    const std::vector<int> instrumentNumbers = resolveInstrumentNumbers(parts);

    for (const PartInstrument& pi: parts) {
        const int instrumentNumber = instrumentNumbers.at(partIdx);

        if (pi.isExistingPart) {
            // Only renumber existing parts of instruments being added or removed (see #34998)
            Part* existingPart = score()->partById(pi.partId);
            if (existingPart && instrumentNumber >= 0 && existingPart->number() != instrumentNumber
                && (isNewInstrument(pi.instrumentTemplate, parts)
                    || muse::contains(removedInstrumentIds, existingPart->instrument()->id()))) {
                score()->undo(new mu::engraving::ChangeInstrumentNumber(Fraction(-1, 1), existingPart, instrumentNumber));
            }
            ++partIdx;
            continue;
        }

        Instrument instrument = Instrument::fromTemplate(&pi.instrumentTemplate);
        const String& longN = instrument.longName();
        const String& shortN = instrument.shortName();

        InstrumentTrait trait = instrument.trait();
        const String& transp = trait.type == TraitType::Transposition && !trait.isHiddenOnScore ? trait.name : String();

        Part* part = new Part(score());
        part->setSoloist(pi.isSoloist);
        part->setInstrument(instrument);

        part->setLongName(muse::qtrc("notation", longN));
        part->setShortName(muse::qtrc("notation", shortN));
        part->setTransposition(muse::qtrc("notation", transp));

        part->setNumber(std::max(instrumentNumber, 0));

        if (Excerpt* excerpt = score()->excerpt()) {
            score()->undo(new AddPartToExcerpt(excerpt, part, partIdx));
        } else {
            score()->undoInsertPart(part, partIdx);
        }
        appendStaves(part, pi.instrumentTemplate, keyList);
        appendLinkedTablatureStaff(part, pi.tablatureOption);
        ++partIdx;

        m_partChangedNotifier.itemAdded(part);
    }
}

void NotationParts::insertNewParts(const PartInstrumentList& parts)
{
    TRACEFUNC;
    insertNewParts(parts, score()->keyList());
}

void NotationParts::updateSoloist(const PartInstrumentList& parts)
{
    TRACEFUNC;

    for (const PartInstrument& pi: parts) {
        Part* part = partModifiable(pi.partId);

        if (pi.isExistingPart && part && !part->isSharedPart() && (pi.isSoloist != part->soloist())) {
            score()->undo(new mu::engraving::SetSoloist(part, pi.isSoloist));
        }
    }
}

void NotationParts::sortParts(const PartInstrumentList& parts)
{
    TRACEFUNC;

    std::vector<mu::engraving::staff_idx_t> staffMapping;

    int partIndex = 0;
    for (const PartInstrument& pi: parts) {
        mu::engraving::Part* currentPart = pi.isExistingPart ? partModifiable(pi.partId) : score()->parts()[partIndex];

        for (mu::engraving::Staff* staff : currentPart->staves()) {
            mu::engraving::staff_idx_t actualStaffIndex = muse::indexOf(score()->staves(), staff);
            staffMapping.push_back(actualStaffIndex);
        }
        ++partIndex;
    }

    score()->undo(new mu::engraving::SortStaves(score(), staffMapping));
}

bool NotationParts::isNewInstrument(const InstrumentTemplate& instrument, const PartInstrumentList& parts) const
{
    for (const PartInstrument& pi : parts) {
        if (!pi.isExistingPart && pi.instrumentTemplate.id == instrument.id) {
            return true;
        }
    }

    return false;
}

std::set<String> NotationParts::instrumentIds(const std::vector<Part*>& parts) const
{
    std::set<String> ids;
    for (const Part* part : parts) {
        if (!part->isSharedPart()) {
            ids.insert(part->instrument()->id());
        }
    }

    return ids;
}

void NotationParts::renumberExistingParts(const PartInstrumentList& parts, const std::set<String>& instrumentIds)
{
    // E.g. after removing "Flute 2", the remaining flute is just "Flute" again
    if (instrumentIds.empty()) {
        return;
    }

    const std::vector<int> instrumentNumbers = resolveInstrumentNumbers(parts);

    for (size_t i = 0; i < instrumentNumbers.size(); ++i) {
        const PartInstrument& pi = parts.at(i);
        Part* part = pi.isExistingPart ? score()->partById(pi.partId) : nullptr;
        const int instrumentNumber = instrumentNumbers.at(i);

        if (part && instrumentNumber >= 0 && part->number() != instrumentNumber
            && muse::contains(instrumentIds, part->instrument()->id())) {
            score()->undo(new mu::engraving::ChangeInstrumentNumber(Fraction(-1, 1), part, instrumentNumber));
        }
    }
}

std::vector<int> NotationParts::resolveInstrumentNumbers(const PartInstrumentList& parts) const
{
    // Instruments of the same kind are numbered in their (new) order, unless there's only one of them. Shared staves
    // (listed with their instruments) aren't numbered, and neither are instruments already numbered in their name
    // (e.g. "Violins 1" in templates), though they still count towards the others' numbers.
    // Returns the number for each instrument, or -1 to leave it as it is
    auto instrumentId = [this](const PartInstrument& pi) -> String {
        if (!pi.isExistingPart) {
            return pi.instrumentTemplate.id;
        }

        const Part* part = score()->partById(pi.partId);
        return part && !part->isSharedPart() ? part->instrument()->id() : String();
    };

    auto isNumberedInName = [this](const PartInstrument& pi) {
        const Part* part = pi.isExistingPart ? score()->partById(pi.partId) : nullptr;
        if (!part) {
            return false;
        }

        const String& name = part->instrument()->longName();
        return !name.empty() && name.back().isDigit();
    };

    std::map<String, int> counts;
    for (const PartInstrument& pi : parts) {
        const String id = instrumentId(pi);
        if (!id.empty()) {
            ++counts[id];
        }
    }

    std::vector<int> numbers;
    std::map<String, int> ordinals;

    for (const PartInstrument& pi : parts) {
        const String id = instrumentId(pi);
        if (id.empty()) {
            numbers.push_back(-1);
            continue;
        }

        const int ordinal = ++ordinals[id];

        numbers.push_back(!isNumberedInName(pi) && counts[id] > 1 ? ordinal : 0);
    }

    return numbers;
}

void NotationParts::setBracketsAndBarlines()
{
    score()->setBracketsAndBarlines();
}

void NotationParts::endInteractionWithScore()
{
    m_interaction->clearSelection();
    m_interaction->noteInput()->endNoteInput(/*resetState=*/ true);
}

void NotationParts::notifyAboutPartChanged(const Part* part) const
{
    IF_ASSERT_FAILED(part) {
        return;
    }

    m_partChangedNotifier.itemChanged(part);
}

void NotationParts::notifyAboutPartAdded(const Part* part) const
{
    IF_ASSERT_FAILED(part) {
        return;
    }

    m_partChangedNotifier.itemAdded(part);
}

void NotationParts::notifyAboutPartRemoved(const Part* part) const
{
    IF_ASSERT_FAILED(part) {
        return;
    }

    m_partChangedNotifier.itemRemoved(part);
}

void NotationParts::notifyAboutPartReplaced(const Part* oldPart, const Part* newPart) const
{
    IF_ASSERT_FAILED(oldPart && newPart) {
        return;
    }

    m_partChangedNotifier.itemReplaced(oldPart, newPart);
}

void NotationParts::notifyAboutStaffChanged(const Staff* staff) const
{
    IF_ASSERT_FAILED(staff && staff->part()) {
        return;
    }

    ChangedNotifier<const Staff*>& notifier = m_staffChangedNotifierMap[staff->part()->id()];
    notifier.itemChanged(staff);
}

void NotationParts::notifyAboutStaffAdded(const Staff* staff) const
{
    IF_ASSERT_FAILED(staff && staff->part()) {
        return;
    }

    ChangedNotifier<const Staff*>& notifier = m_staffChangedNotifierMap[staff->part()->id()];
    notifier.itemAdded(staff);
}

void NotationParts::notifyAboutStaffRemoved(const Staff* staff) const
{
    IF_ASSERT_FAILED(staff && staff->part()) {
        return;
    }

    ChangedNotifier<const Staff*>& notifier = m_staffChangedNotifierMap[staff->part()->id()];
    notifier.itemRemoved(staff);
}
