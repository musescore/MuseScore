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

#include <algorithm>
#include <gtest/gtest.h>
#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/editinstrumentchange.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/compat/midi/midipatch.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/stafftype.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t INSTRUMENTCHANGE_DATA_DIR("instrumentchange_data/");

class Engraving_InstrumentChangeTests : public ::testing::Test
{
public:
    MasterScore* test_pre(const muse::io::path_t& fileName);
    void test_post(MasterScore* score, const muse::io::path_t& fileName);
};

MasterScore* Engraving_InstrumentChangeTests::test_pre(const muse::io::path_t& fileName)
{
    MasterScore* score = ScoreRW::readScore(INSTRUMENTCHANGE_DATA_DIR + fileName + ".mscx");
    EXPECT_TRUE(score);
    return score;
}

void Engraving_InstrumentChangeTests::test_post(MasterScore* score, const muse::io::path_t& fileName)
{
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, fileName + "-test.mscx", INSTRUMENTCHANGE_DATA_DIR + fileName + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_InstrumentChangeTests, testAdd)
{
    MasterScore* score = test_pre("add");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = new InstrumentChange(s);
    ic->setTrack(0);
    ic->setXmlText("Instrument");
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    score->undoAddElement(ic);
    score->endCmd();
    test_post(score, "add");
}

TEST_F(Engraving_InstrumentChangeTests, testDelete)
{
    MasterScore* score = test_pre("delete");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    score->deleteItem(ic);
    score->doLayout();
    test_post(score, "delete");
}

TEST_F(Engraving_InstrumentChangeTests, testChange)
{
    MasterScore* score   = test_pre("change");
    ASSERT_TRUE(score);
    Measure* m           = score->firstMeasure()->nextMeasure();
    Segment* s           = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    Instrument* ni       = score->staff(1)->part()->instrument();
    ic->setInstrument(new Instrument(*ni));
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    ic->setXmlText("Instrument Oboe");
    score->undo(new ChangeInstrument(ic, ic->instrument()));
    score->endCmd();
    score->doLayout();
    test_post(score, "change");
}

TEST_F(Engraving_InstrumentChangeTests, testMixer)
{
    MasterScore* score = test_pre("mixer");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = static_cast<InstrumentChange*>(s->annotations()[0]);
    int idx = score->staff(0)->channel(s->tick(), 0);
    InstrChannel* c = score->staff(0)->part()->instrument(s->tick())->channel(idx);
    MidiPatch mp;
    mp.bank = 0;
    mp.drum = false;
    mp.name = "Viola";
    mp.prog = 41;
    mp.synti = "Fluid";
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    ic->setXmlText("Mixer Viola");
    score->undo(new ChangePatch(score, c, mp));
    score->endCmd();
    score->doLayout();
    test_post(score, "mixer");
}

TEST_F(Engraving_InstrumentChangeTests, testCopy)
{
    MasterScore* score = test_pre("copy");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = static_cast<InstrumentChange*>(s->annotations()[0]);
    m = m->nextMeasure();
    s = m->first(SegmentType::ChordRest);
    InstrumentChange* nic = new InstrumentChange(*ic);
    nic->setOwnershipParent(s);
    nic->setTrack(4);
    score->undoAddElement(nic);
    score->doLayout();
    test_post(score, "copy");
}

TEST_F(Engraving_InstrumentChangeTests, testPasteKeepsCustomText)
{
    MasterScore* score = test_pre("copy");
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    ic->setInit(true);
    ic->setXmlText(u"Custom label");

    score->select(ic);
    ASSERT_TRUE(score->selection().canCopy());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());

    Measure* target = m->nextMeasure()->nextMeasure();
    Segment* targetSeg = target->first(SegmentType::ChordRest);
    score->select(targetSeg->element(0));

    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EngravingItem* pasted = targetSeg->findAnnotation(ElementType::INSTRUMENT_CHANGE, 0, 0);
    ASSERT_TRUE(pasted);
    InstrumentChange* nic = toInstrumentChange(pasted);
    EXPECT_EQ(nic->plainText(), u"Custom label");
    EXPECT_EQ(nic->instrument()->id(), ic->instrument()->id());

    delete score;
}

//---------------------------------------------------------
//   Undo of a deleted instrument change, with and without a linked staff
//---------------------------------------------------------

struct Snapshot35145 {
    std::vector<std::string> elements;
    int clefs = 0;
    int keySigs = 0;
};

// Lists the elements of the score and its parts. Fails if a segment list is broken.
static Snapshot35145 snapshot35145(Score* score)
{
    constexpr int MAX_SEGMENTS = 100; // stops on a looped list
    Snapshot35145 result;
    int scoreIdx = 0;
    for (Score* s : score->scoreList()) {
        int measureIdx = 0;
        for (Measure* m = s->firstMeasure(); m; m = m->nextMeasure()) {
            Segment* prev = nullptr;
            int count = 0;
            for (Segment* seg = m->first(); seg; seg = seg->next()) {
                if (++count > MAX_SEGMENTS || seg->prev() != prev || seg->measure() != m || (prev && seg->rtick() < prev->rtick())) {
                    ADD_FAILURE() << "broken segment list, score " << scoreIdx << " measure " << measureIdx;
                    return result;
                }
                prev = seg;

                const std::string where = std::to_string(scoreIdx) + " " + std::to_string(measureIdx) + " "
                                          + std::to_string(seg->tick().ticks()) + " " + std::to_string(int(seg->segmentType()));
                for (track_idx_t track = 0; track < s->ntracks(); ++track) {
                    EngravingItem* e = seg->element(track);
                    if (!e || e->generated()) {
                        continue;
                    }
                    int value = 0;
                    bool forInstChange = false;
                    if (e->isClef()) {
                        value = int(toClef(e)->clefType());
                        forInstChange = toClef(e)->forInstrumentChange();
                        ++result.clefs;
                    } else if (e->isKeySig()) {
                        value = int(toKeySig(e)->key());
                        forInstChange = toKeySig(e)->forInstrumentChange();
                        ++result.keySigs;
                    }
                    result.elements.push_back(where + " " + std::to_string(track) + " " + e->typeName() + " " + std::to_string(value)
                                              + (forInstChange ? " ic" : ""));
                }
                // Undo does not keep the order of linked annotations, so compare them as a multiset
                std::vector<std::string> annotations;
                for (EngravingItem* a : seg->annotations()) {
                    annotations.push_back(where + " " + std::to_string(a->track()) + " " + a->typeName());
                }
                std::sort(annotations.begin(), annotations.end());
                result.elements.insert(result.elements.end(), annotations.begin(), annotations.end());
            }
            EXPECT_EQ(m->last(), prev) << "score " << scoreIdx << " measure " << measureIdx;
            ++measureIdx;
        }
        ++scoreIdx;
    }
    return result;
}

enum class ListDelete35145 {
    None, IcThenClef, ClefThenIc
};

struct Setup35145 {
    bool linkStaff = true;
    bool toTab = true;
    bool withExcerpt = false;
    bool withNotes = false;
    staff_idx_t icStaffIdx = 0;
    const char16_t* toId = u"glockenspiel";
    bool changesClef = true;
    bool changesKeySig = false;
    const char16_t* thenToId = nullptr; // set up the same instrument change once more
    ListDelete35145 listDelete = ListDelete35145::None;
};

static void run35145(MasterScore* score, const Setup35145& setup)
{
    ASSERT_TRUE(score);
    auto edit = [score](const std::function<void(Transaction&)>& f) {
        score->startCmd(TranslatableString::untranslatable("35145"));
        f(score->transactionManager()->currentOrDummyTransaction());
        score->endCmd();
    };

    Part* part = score->parts().front();
    if (setup.withExcerpt) {
        std::vector<Excerpt*> excerpts = Excerpt::createExcerptsFromParts({ part }, score);
        ASSERT_EQ(excerpts.size(), 1u);
        edit([&](Transaction&) { score->initAndAddExcerpt(excerpts.front(), false); });
        excerpts.front()->excerptScore()->setIsOpen(true);
    }

    if (setup.withNotes) {
        edit([&](Transaction&) {
            for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
                NoteVal nval(60);
                score->setNoteRest(m->first(SegmentType::ChordRest), 0, nval, Fraction(1, 4));
            }
        });
    }

    // [GIVEN] possibly a linked staff, changed to tablature
    if (setup.linkStaff) {
        Staff* linked = nullptr;
        edit([&](Transaction& tx) { linked = EditPart::appendLinkedStaff(tx, score, part->staff(0), part); });
        ASSERT_TRUE(linked);
        if (setup.toTab) {
            edit([&](Transaction& tx) { EditPart::setStaffType(tx, score, linked, StaffTypes::TAB_6COMMON); });
            ASSERT_TRUE(linked->isTabStaff(Fraction(0, 1)));
        }
    }
    const Snapshot35145 original = snapshot35145(score);

    // [WHEN] an instrument change is added on measure 2 ...
    Measure* m2 = score->firstMeasure()->nextMeasure();
    ChordRest* cr = toChordRest(m2->first(SegmentType::ChordRest)->element(setup.icStaffIdx * VOICES));
    ASSERT_TRUE(cr);
    InstrumentChange* ic = nullptr;
    const Instrument instrument = Instrument::fromTemplate(searchTemplate(setup.toId));
    edit([&](Transaction&) {
        ic = toInstrumentChange(score->addText(TextStyleType::INSTRUMENT_CHANGE, cr));
        ASSERT_TRUE(ic);
        ic->setInit(true);
        ic->setupInstrument(&instrument);
    });
    Snapshot35145 added = snapshot35145(score);
    if (setup.changesClef) {
        ASSERT_GT(added.clefs, original.clefs);
    }
    if (setup.changesKeySig) {
        ASSERT_GT(added.keySigs, original.keySigs);
    }

    auto undoRedo = [score](bool undo) {
        score->undoRedo(undo, nullptr);
        score->doLayout();
    };

    // ... possibly changed to another instrument, the way NotationInteraction::setupInstrumentChange does it
    if (setup.thenToId) {
        const Instrument other = Instrument::fromTemplate(searchTemplate(setup.thenToId));
        edit([&](Transaction&) {
            ic->setInit(true);
            ic->setupInstrument(&other);
        });
        const Snapshot35145 changed = snapshot35145(score);
        EXPECT_EQ(ic->keySigs().size(), part->nstaves());
        undoRedo(true);
        EXPECT_EQ(snapshot35145(score).elements, added.elements);
        undoRedo(false);
        EXPECT_EQ(snapshot35145(score).elements, changed.elements);
        added = changed;
    }

    // ... and deleted
    if (setup.listDelete == ListDelete35145::None) {
        edit([&](Transaction&) { score->deleteItem(ic); });
    } else {
        const std::vector<Clef*> clefs = ic->clefs();
        ASSERT_GT(clefs.size(), setup.icStaffIdx);
        EngravingItem* first = ic;
        EngravingItem* second = clefs.at(setup.icStaffIdx);
        if (setup.listDelete == ListDelete35145::ClefThenIc) {
            std::swap(first, second);
        }
        score->select(first, SelectType::SINGLE);
        score->select(second, SelectType::ADD);
        ASSERT_TRUE(score->selection().isList());
        ASSERT_EQ(score->selection().elements().size(), 2u);
        edit([&](Transaction& tx) { score->cmdDeleteSelection(tx); });
    }
    const Snapshot35145 deleted = snapshot35145(score);

    // [THEN] The deletion removes the clefs and key signatures, and survives undo and redo
    EXPECT_EQ(deleted.clefs, original.clefs);
    EXPECT_EQ(deleted.keySigs, original.keySigs);

    undoRedo(true);
    EXPECT_EQ(snapshot35145(score).elements, added.elements);
    undoRedo(false);
    EXPECT_EQ(snapshot35145(score).elements, deleted.elements);
    undoRedo(true);
    EXPECT_EQ(snapshot35145(score).elements, added.elements);

    delete score;
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_onStandardStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), {});
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_onTabStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .icStaffIdx = 1 });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_onStandardStaff_notes)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .withNotes = true });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_onTabStaff_notes)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .withNotes = true, .icStaffIdx = 1 });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_excerpt_onStandardStaff_notes)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .withExcerpt = true, .withNotes = true });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_excerpt_onTabStaff_notes)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"),
             { .withExcerpt = true, .withNotes = true, .icStaffIdx = 1 });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_singleStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .linkStaff = false });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_linkedPitchedStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .toTab = false });
}

// flute -> clarinet keeps the clef, only the key signature changes
TEST_F(Engraving_InstrumentChangeTests, bug35145_linkedKeySigOnly)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-flute.mscx"),
             { .toTab = false, .toId = u"bb-clarinet", .changesClef = false, .changesKeySig = true });
}

// flute -> clarinet -> alto sax on the same instrument change: the key signature stays marked
TEST_F(Engraving_InstrumentChangeTests, bug35145_setUpAgain_linkedStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-flute.mscx"),
             { .toTab = false, .toId = u"bb-clarinet", .changesClef = false, .changesKeySig = true, .thenToId = u"alto-saxophone" });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_setUpAgain_singleStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-flute.mscx"),
             { .linkStaff = false, .toId = u"bb-clarinet", .changesClef = false, .changesKeySig = true, .thenToId = u"alto-saxophone" });
}

// A file can have an explicit key signature on only one of two linked staves, editing keeps them in sync
static void runDesyncedKeySig35145(staff_idx_t keySigStaffIdx)
{
    MasterScore* score = ScoreRW::readScore("instrumentchange_data/bug35145-flute.mscx");
    ASSERT_TRUE(score);
    auto edit = [score](const std::function<void(Transaction&)>& f) {
        score->startCmd(TranslatableString::untranslatable("35145"));
        f(score->transactionManager()->currentOrDummyTransaction());
        score->endCmd();
    };

    // [GIVEN] two linked staves, one of them with a key signature on measure 2
    Part* part = score->parts().front();
    edit([&](Transaction& tx) { EditPart::appendLinkedStaff(tx, score, part->staff(0), part); });
    ASSERT_EQ(part->nstaves(), 2u);
    ASSERT_TRUE(part->staff(0)->isLinked(part->staff(1)));

    Measure* m2 = score->firstMeasure()->nextMeasure();
    const Fraction tick = m2->tick();
    Segment* keySigSeg = m2->getSegment(SegmentType::KeySig, tick);
    KeySig* explicitKeySig = Factory::createKeySig(keySigSeg);
    explicitKeySig->setTrack(keySigStaffIdx * VOICES);
    KeySigEvent ks;
    ks.setConcertKey(Key::D);
    explicitKeySig->setKeySigEvent(ks);
    keySigSeg->add(explicitKeySig);
    part->staff(keySigStaffIdx)->setKey(tick, ks);
    score->doLayout();

    ASSERT_EQ(keySigSeg->element(keySigStaffIdx * VOICES), explicitKeySig);
    ASSERT_FALSE(keySigSeg->element((1 - keySigStaffIdx) * VOICES));
    const Snapshot35145 original = snapshot35145(score);

    // [WHEN] an instrument change is added on measure 2 ...
    ChordRest* cr = toChordRest(m2->first(SegmentType::ChordRest)->element(0));
    ASSERT_TRUE(cr);
    InstrumentChange* ic = nullptr;
    const Instrument instrument = Instrument::fromTemplate(searchTemplate(u"bb-clarinet"));
    edit([&](Transaction&) {
        ic = toInstrumentChange(score->addText(TextStyleType::INSTRUMENT_CHANGE, cr));
        ASSERT_TRUE(ic);
        ic->setInit(true);
        ic->setupInstrument(&instrument);
    });
    const Snapshot35145 added = snapshot35145(score);

    // With the key signature on the second staff, adding the instrument change overwrites its key,
    // so the key is only checked when it is on the first staff
    auto checkKey = [&]() {
        if (keySigStaffIdx == 0) {
            EXPECT_EQ(part->staff(0)->concertKey(tick), Key::D);
            EXPECT_EQ(part->staff(1)->concertKey(tick), Key::D);
        }
    };

    // [THEN] The key signature element is unmarked and the instrument change holds no key signature
    EXPECT_FALSE(explicitKeySig->forInstrumentChange());
    EXPECT_TRUE(ic->keySigs().empty());
    checkKey();

    // ... and deleted
    edit([&](Transaction&) { score->deleteItem(ic); });
    const Snapshot35145 deleted = snapshot35145(score);

    // [THEN] The key signature element is kept and unmarked, also after undo and redo
    auto checkKeySig = [&]() {
        EXPECT_EQ(keySigSeg->element(keySigStaffIdx * VOICES), explicitKeySig);
        EXPECT_FALSE(explicitKeySig->forInstrumentChange());
    };
    auto undoRedo = [score](bool undo) {
        score->undoRedo(undo, nullptr);
        score->doLayout();
    };
    checkKeySig();
    checkKey();
    undoRedo(true);
    EXPECT_EQ(snapshot35145(score).elements, added.elements);
    checkKeySig();
    checkKey();
    undoRedo(true);
    EXPECT_EQ(snapshot35145(score).elements, original.elements);
    checkKeySig();
    undoRedo(false);
    EXPECT_EQ(snapshot35145(score).elements, added.elements);
    checkKey();
    undoRedo(false);
    EXPECT_EQ(snapshot35145(score).elements, deleted.elements);
    checkKeySig();
    checkKey();

    delete score;
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_keySigOnOneLinkedStaff)
{
    runDesyncedKeySig35145(0);
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_keySigOnOtherLinkedStaff)
{
    runDesyncedKeySig35145(1);
}

// guitar -> glockenspiel changes the clef; the instrument change and its clef are deleted as a list selection
static Setup35145 singleStaffList(ListDelete35145 order)
{
    return { .linkStaff = false, .listDelete = order };
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_listIcThenClef)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), singleStaffList(ListDelete35145::IcThenClef));
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_listClefThenIc)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), singleStaffList(ListDelete35145::ClefThenIc));
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_listIcThenClef_linkedStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .listDelete = ListDelete35145::IcThenClef });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_listIcThenOtherClef_linkedStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"),
             { .icStaffIdx = 1, .listDelete = ListDelete35145::IcThenClef });
}

TEST_F(Engraving_InstrumentChangeTests, bug35145_listClefThenIc_linkedStaff)
{
    run35145(ScoreRW::readScore("instrumentchange_data/bug35145-guitar.mscx"), { .listDelete = ListDelete35145::ClefThenIc });
}
