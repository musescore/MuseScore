/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include <set>

#include "staffconfig.h"
#include "transaction/undoablecommand.h"

#include "../compat/midi/midipatch.h"
#include "../dom/drumset.h"
#include "../dom/instrtemplate.h"
#include "../dom/part.h"
#include "../dom/score.h"
#include "../dom/stringdata.h"

namespace mu::engraving {
class InsertPart : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, InsertPart)

    Part* m_part = nullptr;
    size_t m_targetPartIdx = 0;

public:
    InsertPart(Part* p, size_t targetPartIdx);
    void undo() override;
    void redo() override;
    void cleanup(bool) override;

    UNDO_TYPE(CommandType::InsertPart)
    UNDO_NAME("InsertPart")
    UNDO_CHANGED_OBJECTS({ m_part })
};

class RemovePart : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, RemovePart)

    Part* m_part = nullptr;
    size_t m_partIdx = muse::nidx;

public:
    RemovePart(Part*, size_t partIdx);
    void undo() override;
    void redo() override;
    void cleanup(bool) override;

    UNDO_TYPE(CommandType::RemovePart)
    UNDO_NAME("RemovePart")
    UNDO_CHANGED_OBJECTS({ m_part })
};

class SetSoloist : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, SetSoloist)

    Part* part = nullptr;
    bool soloist = false;

public:
    SetSoloist(Part* p, bool b);
    void undo() override;
    void redo() override;

    UNDO_TYPE(CommandType::SetSoloist)
    UNDO_NAME("SetSoloist")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangePart : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangePart)

    Part* part = nullptr;
    Instrument* instrument = nullptr;

    void flip() override;

public:
    ChangePart(Part*, Instrument*);
    void cleanup(bool) override;

    UNDO_TYPE(CommandType::ChangePart)
    UNDO_NAME("ChangePart")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangeInstrumentLong : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeInstrumentLong)

    Part* part = nullptr;
    Fraction tick;
    String longName;

    void flip() override;

public:
    ChangeInstrumentLong(const Fraction&, Part*, const String&);

    UNDO_TYPE(CommandType::ChangeInstrumentLong)
    UNDO_NAME("ChangeInstrumentLong")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangeInstrumentShort : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeInstrumentShort)

    Part* part = nullptr;
    Fraction tick;
    String shortName;

    void flip() override;

public:
    ChangeInstrumentShort(const Fraction&, Part*, const String&);

    UNDO_TYPE(CommandType::ChangeInstrumentShort)
    UNDO_NAME("ChangeInstrumentShort")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangeInstrumentGroupOptions : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeInstrumentGroupOptions)

    Part* part = nullptr;
    Fraction tick;
    bool useCustom;
    String longName;
    String shortName;

    void flip() override;

public:
    ChangeInstrumentGroupOptions(const Fraction&, Part*, bool, const String&, const String&);

    UNDO_TYPE(CommandType::ChangeInstrumentGroupOptions)
    UNDO_NAME("ChangeInstrumentGroupOptions")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangeInstrumentNumber : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeInstrumentNumber)

    Part* part = nullptr;
    Fraction tick;
    int number;

    void flip() override;

public:
    ChangeInstrumentNumber(const Fraction&, Part*, int v);

    UNDO_TYPE(CommandType::ChangeInstrumentNumber)
    UNDO_NAME("ChangeInstrumentNumber")
    UNDO_CHANGED_OBJECTS({ part })
};

class ChangeDrumset : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangeDrumset)

    Instrument* instrument = nullptr;
    Drumset drumset;
    Part* part = nullptr;

    void flip() override;

public:
    ChangeDrumset(Instrument* i, const Drumset& d, Part* p)
        : instrument(i), drumset(d), part(p) {}

    UNDO_TYPE(CommandType::ChangeDrumset)
    UNDO_NAME("ChangeDrumset")
};

class ChangeStringData : public UndoableCommand
{
    Instrument* m_instrument = nullptr;
    StringTunings* m_stringTunings = nullptr;
    StringData m_stringData;

public:
    ChangeStringData(StringTunings* stringTunings, const StringData& stringData)
        : m_stringTunings(stringTunings), m_stringData(stringData) {}
    ChangeStringData(Instrument* instrument, const StringData& stringData)
        : m_instrument(instrument), m_stringData(stringData) {}

    void flip() override;
    UNDO_NAME("ChangeStringData")
};

class ChangePatch : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, ChangePatch)

    Score* score = nullptr;
    InstrChannel* channel = nullptr;
    MidiPatch patch;

    void flip() override;

public:
    ChangePatch(Score* s, InstrChannel* c, const MidiPatch& pt)
        : score(s), channel(c), patch(pt) {}
    UNDO_NAME("ChangePatch")
    UNDO_CHANGED_OBJECTS({ score })
};

class SetUserBankController : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, SetUserBankController)

    InstrChannel* channel = nullptr;
    bool val = false;

    void flip() override;

public:
    SetUserBankController(InstrChannel* c, bool v)
        : channel(c), val(v) {}
    UNDO_NAME("SetUserBankController")
};

class Staff;
class StaffType;
class Transaction;

class EditPart
{
public:
    struct PartEntry {
        Part* part = nullptr;                                   // existing
        const InstrumentTemplate* instrumentTemplate = nullptr; // new
        bool isSoloist = false;
        TablatureOption tablatureOption = TablatureOption::Notation; // new instruments that have a tablature version
    };

    struct SetPartsResult {
        std::vector<Part*> addedParts;
        std::vector<Part*> removedParts;
    };

    static void createExcerptsOfParts(Transaction& tx, MasterScore* master, const std::vector<Part*>& parts);
    static SetPartsResult setParts(Transaction& tx, Score* score, const std::vector<PartEntry>& entries, const ScoreOrder& order);
    static void setScoreOrder(Transaction& tx, Score* score, const ScoreOrder& order);

    static void setPartVisible(Transaction& tx, Score* score, Part* part, bool visible);
    static bool setVoiceVisible(Transaction& tx, Score* score, Staff* staff, int voiceIndex, bool visible);
    static void setStaffVisible(Transaction& tx, Score* score, Staff* staff, bool visible);
    static void setPartSharpFlat(Transaction& tx, Score* score, Part* part, PreferSharpFlat sharpFlat);
    static void setInstrumentName(Transaction& tx, Score* score, Part* part, const Fraction& tick, const String& name);
    static void setInstrumentAbbreviature(Transaction& tx, Score* score, Part* part, const Fraction& tick, const String& abbreviature);
    static bool setInstrumentGroupNameOptions(Transaction& tx, Score* score, Part* part, const Fraction& tick, bool useCustom,
                                              const String& longName, const String& shortName);
    static void setInstrumentNumber(Transaction& tx, Score* score, Part* part, const Fraction& tick, int number);
    static void setStaffType(Transaction& tx, Score* score, Staff* staff, StaffTypes typeId);
    static void setStaffConfig(Transaction& tx, Score* score, Staff* staff, const StaffConfig& config, const Fraction& tick = Fraction());
    static void setSharedPartEnabled(Transaction& tx, Score* score, Part* part, bool enabled);

    static void removeParts(Transaction& tx, Score* score, const std::vector<Part*>& parts);
    static void removeStaves(Transaction& tx, Score* score, const std::vector<Staff*>& staves);

    struct SystemObjectsMove {
        Staff* staff = nullptr;
        Staff* destination = nullptr;
        bool belowBottomStaff = false;
    };

    //! A part and its shared part afterwards
    struct PartPlacement {
        Part* part = nullptr;
        SharedPart* sharedPart = nullptr; // nullptr: not in a shared part
    };

    //! The parts' new order and shared parts, and where their system markings go
    struct PartsLayout {
        std::vector<PartPlacement> parts;
        std::vector<SystemObjectsMove> systemObjects;
    };

    //! A non-empty layout must list each of the score's parts exactly once
    static bool isValidPartsLayout(const Score* score, const PartsLayout& layout);
    static bool partsLayoutChangesScore(const Score* score, const PartsLayout& layout);
    static void setPartsLayout(Transaction& tx, Score* score, const PartsLayout& layout);

    static bool reorderStavesChangesScore(const std::vector<Staff*>& staves);
    static void reorderStaves(Transaction& tx, Score* score, const std::vector<Staff*>& staves);

    static void moveParts(Transaction& tx, Score* score, const std::vector<Part*>& sourceParts, Part* destinationPart, bool insertAfter);

    static bool movePartsToSharedPartChangesScore(const std::vector<Part*>& parts, const SharedPart* sharedPart);
    static void movePartsToSharedPart(Transaction& tx, Score* score, const std::vector<Part*>& parts, SharedPart* sharedPart);
    static SharedPart* movePartsToNewSharedPart(Transaction& tx, Score* score, const std::vector<Part*>& parts);
    static void moveStaves(Transaction& tx, Score* score, const std::vector<Staff*>& sourceStaves, Staff* destinationStaff,
                           bool insertAfter);

    static Staff* appendStaff(Transaction& tx, Score* score, Part* destinationPart);
    static void appendStaff(Transaction& tx, Score* score, Staff* staff, Part* destinationPart, bool createRests = true);

    static Staff* appendLinkedStaff(Transaction& tx, Score* score, Staff* sourceStaff, Part* destinationPart);
    static void appendLinkedStaff(Transaction& tx, Score* score, Staff* staff, Staff* sourceStaff, Part* destinationPart);

    static void insertPart(Transaction& tx, Score* score, const InstrumentTemplate* templ, size_t index);
    static void insertPart(Transaction& tx, Score* score, Part* part, size_t index);

    static void replacePart(Transaction& tx, Score* score, Part* oldPart, const InstrumentTemplate* templ);
    static void replacePart(Transaction& tx, Score* score, Part* oldPart, Part* newPart);

    static bool replaceInstrument(Transaction& tx, Score* score, Part* part, const Fraction& tick, const Instrument& newInstrument,
                                  const StaffType* newStaffType = nullptr);
    static void replacePartInstrument(Transaction& tx, Score* score, Part* part, const Instrument& newInstrument,
                                      const StaffType* newStaffType = nullptr);
    static void replaceDrumset(Transaction& tx, Score* score, Part* part, const Fraction& tick, const Drumset& newDrumset,
                               bool undoable = true);

    static void addSystemObjects(Transaction& tx, Score* score, const std::vector<Staff*>& staves);
    static void removeSystemObjects(Transaction& tx, Score* score, const std::vector<Staff*>& staves);
    static void moveSystemObjects(Transaction& tx, Score* score, Staff* sourceStaff, Staff* destinationStaff);

private:
    static bool doReplaceInstrument(Transaction& tx, Score* score, Part* part, const Fraction& tick, const Instrument& newInstrument,
                                    const StaffType* newStaffType);
    static void renameExcerptOfPart(Transaction& tx, MasterScore* master, const Part* part);

    static void doRemoveParts(Transaction& tx, Score* score, const std::vector<Part*>& parts);
    static void doRemoveStaves(Transaction& tx, Score* score, const std::vector<Staff*>& staves);
    static void doReorderParts(Transaction& tx, Score* score, const std::vector<Part*>& parts, const std::vector<SystemObjectsMove>& moves);

    static void doAppendStaff(Transaction& tx, Score* score, Staff* staff, Part* destinationPart, bool createRests);
    static void doAppendLinkedStaff(Transaction& tx, Score* score, Staff* staff, Staff* sourceStaff, Part* destinationPart);

    static void doReplaceDrumset(Transaction& tx, Score* score, Part* part, const Fraction& tick, const Drumset& newDrumset, bool undoable);

    static void removeLocksContainingMMRests(Transaction& tx, Score* score);

    static void appendStaves(Transaction& tx, Score* score, Part* part, const InstrumentTemplate& templ, const KeyList& keyList);
    static Part* insertPart(Transaction& tx, Score* score, const InstrumentTemplate& templ, size_t index, const KeyList& keyList);
    static void appendLinkedTablatureStaff(Transaction& tx, Score* score, Part* part, const InstrumentTemplate& tablatureTemplate);
    static void doInsertPart(Transaction& tx, Score* score, Part* part, size_t index);
    static void insertPartCopy(Transaction& tx, Score* score, Part* part, size_t index);

    static std::vector<Part*> removeMissingParts(Transaction& tx, Score* score, const std::vector<PartEntry>& entries);
    static std::vector<Part*> insertNewParts(Transaction& tx, Score* score, const std::vector<PartEntry>& entries, const KeyList& keyList);
    static std::vector<int> resolveInstrumentNumbers(const std::vector<PartEntry>& entries,
                                                     const std::vector<const InstrumentTemplate*>& insertionTemplates,
                                                     const std::set<String>& renumberedIds);
    static void renumberInstruments(Transaction& tx, Score* score, const std::set<String>& instrumentIds);
    static void updateSoloist(Transaction& tx, Score* score, const std::vector<PartEntry>& entries);
    static void sortParts(Transaction& tx, Score* score, const std::vector<PartEntry>& entries);
    static void sortStaves(Transaction& tx, Score* score, const std::vector<Part*>& orderedParts);
    static void pushSortStaves(Transaction& tx, Score* score, const std::vector<staff_idx_t>& staffMapping);

    static void deleteExcerptsOfParts(Transaction& tx, MasterScore* master, const std::vector<Part*>& parts);
    static bool moveSystemObjects(Transaction& tx, Score* score, std::vector<std::pair<staff_idx_t, Staff*> > moves, bool belowBottomStaff);
};
}
