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

#include <gtest/gtest.h>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/input.h"
#include "engraving/dom/jianpudurationline.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/editlyrics.h"
#include "engraving/editing/editnote.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/types/types.h"
#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t NOTE_DATA_DIR("note_data/");

class Engraving_NoteTests : public ::testing::Test
{
};

static ChordRest* chordRestAtTick(Score* score, const Fraction& tick, track_idx_t track)
{
    Segment* segment = score->tick2segment(tick, false, SegmentType::ChordRest);
    return segment ? toChordRest(segment->element(track)) : nullptr;
}

static track_idx_t findTabTrack(Score* score, const Fraction& tick, voice_idx_t voice = 0)
{
    track_idx_t track = muse::nidx;

    for (staff_idx_t i = 0; i < score->nstaves(); i++) {
        if (score->staff(i)->isTabStaff(tick)) {
            track = i * VOICES + voice;
        }
    }

    return track;
}

// returns nullptr if note wasn't found
static Note* firstNoteAtTick(Score* score, const Fraction& tick, track_idx_t track)
{
    ChordRest* cr = chordRestAtTick(score, tick, track);
    if (cr != nullptr && cr->isChord()) {
        Chord* chord = toChord(cr);
        if (chord->notes().empty()) {
            ADD_FAILURE() << "Chord at tick " << tick.toString().toStdString() << " doesn't have any notes";
            return nullptr;
        }

        Note* note = chord->notes()[0];

        return note;
    }
    ADD_FAILURE() << "No chord at tick " << tick.toString().toStdString();
    return nullptr;
}

static void setInputStateForFretEntry(Score* score, Note* note)
{
    track_idx_t track = note->track();

    score->inputState().setTrack(track);
    score->inputState().setSegment(note->chord()->segment());
    score->inputState().setString(note->string());
    score->inputState().setDuration(note->chord()->durationType());
    score->inputState().setNoteEntryMode(true);
}

static Note* linkedNoteOnOtherStaff(Note* note)
{
    for (EngravingObject* e : note->linkList()) {
        if (e->isNote() && toNote(e)->staffIdx() != note->staffIdx()) {
            return toNote(e);
        }
    }
    return nullptr;
}

static void testTabChangePitchTiedNote(const Fraction& tick)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "TabChangePitchTiedNotes.mscx");
    ASSERT_TRUE(score);

    track_idx_t track = findTabTrack(score, tick);
    ASSERT_NE(track, muse::nidx);

    Note* note = firstNoteAtTick(score, tick, track);
    ASSERT_TRUE(note);

    setInputStateForFretEntry(score, note);

    // change fret selected from 5 to 3
    NoteInput::addFret(score->transactionManager()->currentOrDummyTransaction(), score, 3);

    Note* linkedNote = linkedNoteOnOtherStaff(note);
    ASSERT_TRUE(linkedNote);

    score->doLayout();

    // changing string 3 from fret 5 to 3, where pitch is 55 and 53 respectively
    for (Note* n : note->tiedNotes()) {
        EXPECT_EQ(n->fret(), 3);
        EXPECT_EQ(n->pitch(), 53);
    }
    for (Note* n : linkedNote->tiedNotes()) {
        EXPECT_EQ(n->fret(), 3);
        EXPECT_EQ(n->pitch(), 53);
    }
    delete score;
}

static void testTabChangePitchTiedNotesKeyChange(const Fraction& tick)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "TabChangePitchTiedNotes.mscx");
    ASSERT_TRUE(score);

    // add key-change to existing score's first and second measures
    KeySigEvent sharps;
    sharps.setConcertKey(Key::A);
    KeySigEvent flats;
    flats.setConcertKey(Key::A_B);
    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    EditKeySig::undoChangeKeySig(score->transactionManager()->currentOrDummyTransaction(), score, score->staff(0), Fraction(0, 1), sharps);
    EditKeySig::undoChangeKeySig(score->transactionManager()->currentOrDummyTransaction(), score, score->staff(0), Fraction(1, 1), flats);
    score->endCmd();

    // staff 0 is the standard staff in this score
    Note* standardNote = firstNoteAtTick(score, tick, 0);
    ASSERT_TRUE(standardNote);

    track_idx_t tabTrack = findTabTrack(score, tick);
    ASSERT_NE(tabTrack, muse::nidx);

    Note* tabNote = firstNoteAtTick(score, tick, tabTrack);
    ASSERT_TRUE(tabNote);

    setInputStateForFretEntry(score, tabNote);

    // string 3 fret 6 is pitch 56: G# in A major (first note), but Ab in Ab major
    NoteInput::addFret(score->transactionManager()->currentOrDummyTransaction(), score, 6);
    score->doLayout();

    // every note in the tie chain, on both staves, must be spelled as G#
    for (Note* n : standardNote->tiedNotes()) {
        EXPECT_EQ(n->pitch(), 56);
        EXPECT_EQ(n->tpc1(), Tpc::TPC_G_S);
        EXPECT_EQ(n->tpc2(), Tpc::TPC_G_S);
    }
    for (Note* n : tabNote->tiedNotes()) {
        EXPECT_EQ(n->pitch(), 56);
        EXPECT_EQ(n->tpc1(), Tpc::TPC_G_S);
        EXPECT_EQ(n->tpc2(), Tpc::TPC_G_S);
    }

    delete score;
}

//---------------------------------------------------------
///   note
///   read/write test of note
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, note)
{
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    Chord* chord = Factory::createChord(score->dummy());
    Note* note = Factory::createNote(chord);
    chord->add(note);

    // pitch
    note->setPitch(33);
    note->setTpcFromPitch();
    Note* n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->pitch(), 33);
    delete n;

    // tpc
    note->setTpc1(22);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc1(), 22);
    delete n;

    note->setTpc1(23);
    note->setTpc2(23);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc2(), 23);
    delete n;

    // small
    note->setSmall(true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->isSmall());
    delete n;

    // mirror
    note->setUserMirror(DirectionH::LEFT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::LEFT);
    delete n;

    note->setUserMirror(DirectionH::RIGHT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::RIGHT);
    delete n;

    note->setUserMirror(DirectionH::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::AUTO);
    delete n;

    // dot position
    note->setUserDotPosition(DirectionV::UP);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::UP));
    delete n;

    note->setUserDotPosition(DirectionV::DOWN);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::DOWN));
    delete n;

    note->setUserDotPosition(DirectionV::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::AUTO));
    delete n;
    // headGroup
    for (int i = 0; i < int(NoteHeadGroup::HEAD_GROUPS); ++i) {
        note->setHeadGroup(NoteHeadGroup(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headGroup()), i);
        delete n;
    }

    // headType
    for (int i = 0; i < int(NoteHeadType::HEAD_TYPES); ++i) {
        note->setHeadType(NoteHeadType(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headType()), i);
        delete n;
    }

    // user velocity
    note->setUserVelocity(71);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userVelocity(), 71);
    delete n;

    // tuning
    note->setTuning(1.3);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tuning(), 1.3);
    delete n;

    // fret
    note->setFret(9);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->fret(), 9);
    delete n;

    // string
    note->setString(3);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->string(), 3);
    delete n;

    // ghost
    note->setGhost(true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->ghost());
    delete n;

    //================================================
    //   test setProperty(int, QVariant)
    //================================================

    // pitch
    note->setProperty(Pid::PITCH, 32);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->pitch(), 32);
    delete n;

    // tpc
    note->setProperty(Pid::TPC1, 21);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc1(), 21);
    delete n;

    note->setProperty(Pid::TPC1, 22);
    note->setProperty(Pid::TPC2, 22);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc2(), 22);
    delete n;

    // small
    note->setProperty(Pid::SMALL, false);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(!n->isSmall());
    delete n;

    note->setProperty(Pid::SMALL, true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->isSmall());
    delete n;

    // mirror
    note->setProperty(Pid::MIRROR_HEAD, DirectionH::LEFT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::LEFT);
    delete n;

    note->setProperty(Pid::MIRROR_HEAD, DirectionH::RIGHT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::RIGHT);
    delete n;

    note->setProperty(Pid::MIRROR_HEAD, DirectionH::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::AUTO);
    delete n;

    // dot position
    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::UP));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::UP);
    delete n;

    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::DOWN));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::DOWN);
    delete n;

    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::AUTO));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::AUTO);
    delete n;

    // headGroup
    for (int i = 0; i < int(NoteHeadGroup::HEAD_GROUPS); ++i) {
        note->setProperty(Pid::HEAD_GROUP, static_cast<NoteHeadGroup>(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headGroup()), i);
        delete n;
    }

    // headType
    for (int i = 0; i < int(NoteHeadType::HEAD_TYPES); ++i) {
        note->setProperty(Pid::HEAD_TYPE, static_cast<NoteHeadType>(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headType()), i);
        delete n;
    }

    // user velocity
    note->setProperty(Pid::USER_VELOCITY, 38);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userVelocity(), 38);
    delete n;

    // tuning
    note->setProperty(Pid::TUNING, 2.4);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tuning(), 2.4);
    delete n;

    // fret
    note->setProperty(Pid::FRET, 7);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->fret(), 7);
    delete n;

    // string
    note->setProperty(Pid::STRING, 4);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->string(), 4);
    delete n;

    // ghost
    note->setProperty(Pid::GHOST, false);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(!n->ghost());
    delete n;

    note->setProperty(Pid::GHOST, true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->ghost());
    delete n;

    delete chord;

    delete score;
}

//---------------------------------------------------------
///   grace
///   read/write test of grace notes
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, grace)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "grace.mscx");
    score->doLayout();
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Note* note = chord->upNote();

    // create
    score->setGraceNote(chord, note->pitch(), NoteType::APPOGGIATURA, Constants::DIVISION / 2);
    Chord* gc = chord->graceNotes().front();
    Note* gn = gc->notes().front();
//      Note* n = toNote(ScoreRW::writeReadElement(gn));
//      QCOMPARE(n->noteType(), NoteType::APPOGGIATURA);
//      delete n;

    // tie
    score->select(gn);
    EditTie::cmdAddTie(score);
//      n = toNote(ScoreRW::writeReadElement(gn));
//      QVERIFY(n->tieFor() != 0);
//      delete n;

    // tremolo
    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    TremoloSingleChord* tr = Factory::createTremoloSingleChord(gc);
    tr->setTremoloType(TremoloType::R16);
    tr->setTrack(gc->track());
    score->undoAddElement(tr);
    score->endCmd();
//      Chord* c = toChord(ScoreRW::writeReadElement(gc));
//      QVERIFY(c->tremolo() != 0);
//      delete c;

    // articulation
    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    Articulation* ar = Factory::createArticulation(gc);
    ar->setSymId(SymId::articAccentAbove);
    ar->setTrack(gc->track());
    score->undoAddElement(ar);
    score->endCmd();
//      c = toChord(ScoreRW::writeReadElement(gc));
//      QVERIFY(c->articulations().size() == 1);
//      delete c;

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "grace-test.mscx", NOTE_DATA_DIR + "grace-ref.mscx"));
}

//---------------------------------------------------------
///   graceSlashSave
///   read/write test of grace notes
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, graceAfterSlashSave)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "grace.mscx");
    score->doLayout();
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Note* note = chord->upNote();

    // create
    score->setGraceNote(chord, note->pitch(), NoteType::GRACE8_AFTER, Constants::DIVISION / 2);
    Chord* gc = chord->graceNotes().front();
    gc->undoChangeProperty(Pid::SHOW_STEM_SLASH, true);

    EXPECT_TRUE(gc->showStemSlash());

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "graceAfterSlashSave-test.mscx", NOTE_DATA_DIR + "graceAfterSlashSave-ref.mscx"));
}

TEST_F(Engraving_NoteTests, graceIndicesMatchPositionsAfterAddAndRemove)
{
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    Chord* chord = Factory::createChord(score->dummy());

    Chord* g1 = Factory::createChord(score->dummy());
    g1->setNoteType(NoteType::ACCIACCATURA);
    g1->setGraceIndex(0);
    chord->add(g1);

    Chord* g2 = Factory::createChord(score->dummy());
    g2->setNoteType(NoteType::ACCIACCATURA);
    g2->setGraceIndex(0);
    chord->add(g2);

    EXPECT_EQ(chord->graceNotes(), std::vector<Chord*>({ g2, g1 }));
    EXPECT_EQ(g2->graceIndex(), 0u);
    EXPECT_EQ(g1->graceIndex(), 1u);

    chord->remove(g2);

    EXPECT_EQ(chord->graceNotes(), std::vector<Chord*>({ g1 }));
    EXPECT_EQ(g1->graceIndex(), 0u);

    delete g2;
    delete chord;
    delete score;
}

//---------------------------------------------------------
///   tpc
///   test of note tpc values
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpc)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "tpc.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);
    int octave = 5 * 7;
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 1, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 2, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 3, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 4, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 5, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 6, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 7, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 8, false, false);

    score->cmdConcertPitchChanged(true);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "tpc-test.mscx", NOTE_DATA_DIR + "tpc-ref.mscx"));
}

//---------------------------------------------------------
///   tpcTranspose
///   test of note tpc values & transposition
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpcTranspose)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "tpc-transpose.mscx");

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    Measure* m = score->firstMeasure();
    score->select(m, SelectType::SINGLE, 0);
    EditNote::changeAccidental(score, AccidentalType::FLAT);
    score->endCmd();

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    m = m->nextMeasure();
    score->select(m, SelectType::SINGLE, 0);
    EditNote::upDown(score, false, UpDownMode::CHROMATIC);
    score->endCmd();

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->cmdConcertPitchChanged(true);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "tpc-transpose-test.mscx", NOTE_DATA_DIR + "tpc-transpose-ref.mscx"));
}

//---------------------------------------------------------
///   tpcTranspose2
///   more tests of note tpc values & transposition
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpcTranspose2)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "tpc-transpose2.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);
    int octave = 5 * 7;
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, octave + 3, false, false);

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->cmdConcertPitchChanged(true);
    score->endCmd();

    printf("================\n");

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "tpc-transpose2-test.mscx", NOTE_DATA_DIR + "tpc-transpose2-ref.mscx"));
}

//---------------------------------------------------------
///   noteLimits
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, noteLimits)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);

    // over 127 shouldn't crash
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 140, false, false);
    // below 0 shouldn't crash
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, -40, false, false);

    // stack chords
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 42, false, false);
    for (int i = 1; i < 20; i++) {
        NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 42 + i * 7, true, false);
    }

    // interval below
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 42, false, false);
    for (int i = 0; i < 20; i++) {
        std::vector<Note*> nl = score->selection().noteList();
        score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
        score->addInterval(-8, nl);
        score->endCmd();
    }

    // interval above
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 42, false, false);
    for (int i = 0; i < 20; i++) {
        std::vector<Note*> nl = score->selection().noteList();
        score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
        score->addInterval(8, nl);
        score->endCmd();
    }
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "notelimits-test.mscx", NOTE_DATA_DIR + "notelimits-ref.mscx"));
}

TEST_F(Engraving_NoteTests, tpcDegrees)
{
    EXPECT_EQ(tpc2degree(Tpc::TPC_C,   Key::C),   0);
    //QCOMPARE(tpc2degree(Tpc::TPC_E_S, Key::C),   3);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B,   Key::C),   6);
    EXPECT_EQ(tpc2degree(Tpc::TPC_F_S, Key::C_S), 3);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B,   Key::C_S), 6);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B_B, Key::C_S), 6);
    //QCOMPARE(tpc2degree(Tpc::TPC_B_S, Key::C_S), 7);
}

TEST_F(Engraving_NoteTests, jianpuChordNotesAlignHorizontally)
{
    MasterScore* score = ScoreRW::readScore("beam_data/jianpuBeam.mscx");
    ASSERT_TRUE(score);
    ChordRest* chordRest = chordRestAtTick(score, Fraction(0, 1), 0);
    ASSERT_TRUE(chordRest);
    ASSERT_TRUE(chordRest->isChord());
    Chord* chord = toChord(chordRest);
    ASSERT_TRUE(chord->onJianpuStaff());
    ASSERT_EQ(chord->notes().size(), 1);

    Note* firstNote = chord->notes().front();
    firstNote->setPitch(60);
    firstNote->setTpcFromPitch();
    for (int pitch : { 62, 64 }) {
        Note* note = Factory::createNote(chord);
        note->setPitch(pitch);
        note->setTpcFromPitch();
        chord->add(note);
    }

    for (DirectionV direction : { DirectionV::UP, DirectionV::DOWN }) {
        chord->setStemDirection(direction);
        score->doLayout();
        for (const Note* note : chord->notes()) {
            EXPECT_DOUBLE_EQ(note->x(), firstNote->x());
            if (note != firstNote) {
                EXPECT_LT(note->y(), firstNote->y());
            }
        }
    }

    chord->staff()->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::STANDARD));
    ASSERT_FALSE(chord->onJianpuStaff());
    for (DirectionV direction : { DirectionV::UP, DirectionV::DOWN }) {
        chord->setStemDirection(direction);
        score->doLayout();
        EXPECT_NE(chord->notes()[0]->x(), chord->notes()[1]->x());
    }

    delete score;
}

TEST_F(Engraving_NoteTests, jianpuDurationLinesReserveSpace)
{
    MasterScore* score = ScoreRW::readScore("beam_data/jianpuBeam.mscx");
    ASSERT_TRUE(score);
    ChordRest* chordRest = chordRestAtTick(score, Fraction(0, 1), 0);
    ASSERT_TRUE(chordRest);
    ASSERT_TRUE(chordRest->isChord());
    Chord* chord = toChord(chordRest);

    for (DurationType duration : { DurationType::V_HALF, DurationType::V_WHOLE, DurationType::V_BREVE }) {
        chord->setDurationType(TDuration(duration));
        score->doLayout();
        ASSERT_FALSE(chord->jianpuDurationLines().empty());
        for (const JianpuDurationLine* line : chord->jianpuDurationLines()) {
            const double right = line->pos().x() + line->ldata()->bbox().right();
            const Shape chordShape = chord->shape();
            EXPECT_GE(chordShape.right(), right);
            EXPECT_GE(chord->segment()->staffShape(chord->vStaffIdx()).right(), chord->pos().x() + right);

            bool found = false;
            for (const ShapeElement& element : chordShape.elements()) {
                if (element.item() == line) {
                    found = true;
                    break;
                }
            }
            EXPECT_TRUE(found);
        }
    }

    delete score;
}

TEST_F(Engraving_NoteTests, jianpuOctave)
{
    EXPECT_EQ(pitch2JianpuOctave(48, Tpc::TPC_C, Key::C, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(60, Tpc::TPC_C, Key::C, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(72, Tpc::TPC_C, Key::C, KeyMode::MAJOR), 1);
    EXPECT_EQ(pitch2JianpuOctave(84, Tpc::TPC_C, Key::C, KeyMode::MAJOR), 2);

    EXPECT_EQ(pitch2JianpuOctave(48, Tpc::TPC_C, Key::C, KeyMode::MAJOR, -1), 0);
    EXPECT_EQ(pitch2JianpuOctave(72, Tpc::TPC_C, Key::C, KeyMode::MAJOR, +1), 0);

    EXPECT_EQ(pitch2JianpuOctave(55, Tpc::TPC_G, Key::G, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(60, Tpc::TPC_C, Key::G, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(67, Tpc::TPC_G, Key::G, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(72, Tpc::TPC_C, Key::G, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(78, Tpc::TPC_F_S, Key::G, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(79, Tpc::TPC_G, Key::G, KeyMode::MAJOR), 1);
    EXPECT_EQ(pitch2JianpuOctave(91, Tpc::TPC_G, Key::G, KeyMode::MAJOR), 2);

    EXPECT_EQ(pitch2JianpuOctave(57, Tpc::TPC_A, Key::A, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(69, Tpc::TPC_A, Key::A, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(81, Tpc::TPC_A, Key::A, KeyMode::MAJOR), 1);

    EXPECT_EQ(pitch2JianpuOctave(46, Tpc::TPC_B_B, Key::B_B, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(58, Tpc::TPC_B_B, Key::B_B, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(70, Tpc::TPC_B_B, Key::B_B, KeyMode::MAJOR), 1);

    EXPECT_EQ(pitch2JianpuOctave(47, Tpc::TPC_B, Key::B, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(59, Tpc::TPC_B, Key::B, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_B, Key::B, KeyMode::MAJOR), 1);

    EXPECT_EQ(pitch2JianpuOctave(47, Tpc::TPC_C_B, Key::C_B, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(59, Tpc::TPC_C_B, Key::C_B, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_C_B, Key::C_B, KeyMode::MAJOR), 1);
    EXPECT_EQ(pitch2JianpuOctave(47, Tpc::TPC_C_B, Key::C_B, KeyMode::MAJOR, -1), 0);
    EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_C_B, Key::C_B, KeyMode::MAJOR, +1), 0);
    EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_B, Key::C_B, KeyMode::MAJOR), 0);

    EXPECT_EQ(pitch2JianpuOctave(58, Tpc::TPC_C_BB, Tpc::TPC_C_BB, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(57, Tpc::TPC_C_BBB, Tpc::TPC_C_BBB, KeyMode::MAJOR), -1);
    EXPECT_EQ(pitch2JianpuOctave(69, Tpc::TPC_C_BBB, Tpc::TPC_C_BBB, KeyMode::MAJOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(60, Tpc::TPC_B_S, Tpc::TPC_B_S, KeyMode::MAJOR), 0);

    // B♯ at pitch 0 is written in the octave below C at pitch 0, so it needs one more low dot.
    EXPECT_EQ(pitch2JianpuOctave(0, Tpc::TPC_C, Key::C, KeyMode::MAJOR), -5);
    EXPECT_EQ(pitch2JianpuOctave(0, Tpc::TPC_B_S, Key::C, KeyMode::MAJOR), -6);
}

TEST_F(Engraving_NoteTests, jianpuModeMapping)
{
    String accidental;
    String degree;

    EXPECT_EQ(jianpuTonicTpc(Key::B_B, KeyMode::DORIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::A_B, KeyMode::PHRYGIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::G, KeyMode::LYDIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::F, KeyMode::MIXOLYDIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::E_B, KeyMode::AEOLIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::C, KeyMode::IONIAN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::D_B, KeyMode::LOCRIAN), Tpc::TPC_C);

    EXPECT_EQ(jianpuTonicTpc(Key::E_B, KeyMode::MINOR), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::C, KeyMode::MAJOR), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::C, KeyMode::UNKNOWN), Tpc::TPC_C);
    EXPECT_EQ(jianpuTonicTpc(Key::C, KeyMode::NONE), Tpc::TPC_C);

    const int cDorianTonic = jianpuTonicTpc(Key::B_B, KeyMode::DORIAN);
    tpc2Jianpu(Tpc::TPC_C, cDorianTonic, KeyMode::DORIAN, accidental, degree);
    EXPECT_EQ(degree, u"2");
    EXPECT_TRUE(accidental.empty());

    tpc2Jianpu(Tpc::TPC_E_B, cDorianTonic, KeyMode::DORIAN, accidental, degree);
    EXPECT_EQ(degree, u"4");
    EXPECT_TRUE(accidental.empty());

    tpc2Jianpu(Tpc::TPC_E, cDorianTonic, KeyMode::DORIAN, accidental, degree);
    EXPECT_EQ(degree, u"4");
    EXPECT_EQ(accidental, u"#");

    const int cMajorTonic = key2Tpc(Key::C);
    tpc2Jianpu(Tpc::TPC_F_S, cMajorTonic, KeyMode::MAJOR, accidental, degree);
    EXPECT_EQ(degree, u"4");
    EXPECT_EQ(accidental, u"#");
    tpc2Jianpu(Tpc::TPC_G_B, cMajorTonic, KeyMode::MAJOR, accidental, degree);
    EXPECT_EQ(degree, u"5");
    EXPECT_EQ(accidental, u"b");

    const int aMinorTonic = jianpuTonicTpc(Key::C, KeyMode::MINOR);
    EXPECT_EQ(aMinorTonic, Tpc::TPC_A);
    tpc2Jianpu(Tpc::TPC_A, aMinorTonic, KeyMode::MINOR, accidental, degree);
    EXPECT_EQ(degree, u"6");
    EXPECT_TRUE(accidental.empty());
    tpc2Jianpu(Tpc::TPC_C, aMinorTonic, KeyMode::MINOR, accidental, degree);
    EXPECT_EQ(degree, u"1");
    EXPECT_TRUE(accidental.empty());

    EXPECT_EQ(pitch2JianpuOctave(58, Tpc::TPC_B_B, cDorianTonic, KeyMode::DORIAN), 0);
    EXPECT_EQ(pitch2JianpuOctave(70, Tpc::TPC_B_B, cDorianTonic, KeyMode::DORIAN), 1);
    EXPECT_EQ(pitch2JianpuOctave(60, Tpc::TPC_C, cDorianTonic, KeyMode::DORIAN), 0);
    EXPECT_EQ(pitch2JianpuOctave(72, Tpc::TPC_C, cDorianTonic, KeyMode::DORIAN), 1);
    EXPECT_EQ(pitch2JianpuOctave(60, Tpc::TPC_C, aMinorTonic, KeyMode::MINOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(69, Tpc::TPC_A, aMinorTonic, KeyMode::MINOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_B, aMinorTonic, KeyMode::MINOR), 0);
    EXPECT_EQ(pitch2JianpuOctave(72, Tpc::TPC_C, aMinorTonic, KeyMode::MINOR), 1);
    EXPECT_EQ(pitch2JianpuOctave(81, Tpc::TPC_A, aMinorTonic, KeyMode::MINOR), 1);
    EXPECT_EQ(pitch2JianpuOctave(84, Tpc::TPC_C, aMinorTonic, KeyMode::MINOR), 2);

    const struct {
        Key relativeMajor;
        int tonicPitch;
        int tonicTpc;
    } relativeMinorCases[] = {
        { Key::B_B, 58, Tpc::TPC_B_B },
        { Key::C, 60, Tpc::TPC_C },
        { Key::D, 62, Tpc::TPC_D },
        { Key::F, 65, Tpc::TPC_F },
        { Key::G, 67, Tpc::TPC_G },
        { Key::B, 59, Tpc::TPC_B },
    };
    for (const auto& testCase : relativeMinorCases) {
        const int minorTonic = jianpuTonicTpc(testCase.relativeMajor, KeyMode::MINOR);
        EXPECT_EQ(pitch2JianpuOctave(testCase.tonicPitch, testCase.tonicTpc, testCase.relativeMajor, KeyMode::MAJOR), 0);
        EXPECT_EQ(pitch2JianpuOctave(testCase.tonicPitch, testCase.tonicTpc, minorTonic, KeyMode::MINOR), 0);
    }

    for (KeyMode mode : { KeyMode::MAJOR, KeyMode::MINOR, KeyMode::DORIAN, KeyMode::PHRYGIAN,
                          KeyMode::LYDIAN, KeyMode::MIXOLYDIAN, KeyMode::AEOLIAN, KeyMode::LOCRIAN }) {
        const int tonic = jianpuTonicTpc(Key::C_B, mode);
        EXPECT_EQ(pitch2JianpuOctave(47, Tpc::TPC_C_B, tonic, mode), -1);
        EXPECT_EQ(pitch2JianpuOctave(59, Tpc::TPC_C_B, tonic, mode), 0);
        EXPECT_EQ(pitch2JianpuOctave(71, Tpc::TPC_C_B, tonic, mode), 1);
    }
}

// KeyMode::UNKNOWN is the mode stored for any ordinary key signature that never had an
// explicit mode assigned (i.e. almost every major/minor key signature in real scores,
// since the "mode" XML tag is only written when it differs from UNKNOWN). It must be
// treated the same as KeyMode::MAJOR so that FOLLOW_SCORE_KEY tracks the actual key.
TEST_F(Engraving_NoteTests, jianpuUnknownModeTracksScoreKey)
{
    EXPECT_EQ(jianpuTonicTpc(Key::G, KeyMode::UNKNOWN), jianpuTonicTpc(Key::G, KeyMode::MAJOR));
    EXPECT_EQ(jianpuTonicTpc(Key::G, KeyMode::UNKNOWN), Tpc::TPC_G);
    EXPECT_EQ(jianpuTonicTpc(Key::E_B, KeyMode::UNKNOWN), jianpuTonicTpc(Key::E_B, KeyMode::MAJOR));
    EXPECT_EQ(jianpuTonicTpc(Key::E_B, KeyMode::UNKNOWN), Tpc::TPC_E_B);

    // Atonal (custom) key signatures have no key to derive a tonic from.
    EXPECT_EQ(jianpuTonicTpc(Key::C, KeyMode::NONE), Tpc::TPC_C);
}

TEST_F(Engraving_NoteTests, alteredUnison)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "altered-unison.mscx");
    Measure* m = score->firstMeasure();
    Chord* c = m->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(c->downNote()->accidental());
    EXPECT_EQ(c->downNote()->accidental()->accidentalType(), AccidentalType::FLAT);
    ASSERT_TRUE(c->upNote()->accidental());
    EXPECT_EQ(c->upNote()->accidental()->accidentalType(), AccidentalType::NATURAL);
    c = m->findChord(Fraction(1, 4), 0);
    ASSERT_TRUE(c->downNote()->accidental());
    EXPECT_EQ(c->downNote()->accidental()->accidentalType(), AccidentalType::NATURAL);
    ASSERT_TRUE(c->upNote()->accidental());
    EXPECT_EQ(c->upNote()->accidental()->accidentalType(), AccidentalType::SHARP);
}

//---------------------------------------------------------
///   LongNoteAfterShort_183746
///    Put a small 128th rest
///    Then put a long Breve note
///    This breve will get spread out across multiple measures
///    Verifies that the resulting notes are tied over at least 3 times (to span 3 measures) and have total duration the same as a breve,
///    regardless of how the breve was divided up.
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, LongNoteAfterShort_183746)
{
    Score* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    score->doLayout();

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_128TH);
    score->inputState().setNoteEntryMode(true);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving note tests"), [&](Transaction& tx) {
        score->cmdEnterRest(tx, DurationType::V_128TH);
    });

    score->inputState().setDuration(DurationType::V_BREVE);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 47, 0, 0);

    Segment* s = score->tick2segment(TDuration(DurationType::V_128TH).ticks());
    ASSERT_TRUE(s);
    EXPECT_EQ(s->segmentType(), SegmentType::ChordRest);
    EXPECT_TRUE(s->tick() == Fraction(1, 128));

    EngravingItem* e = s->firstElementForNavigation(0);
    ASSERT_TRUE(e);
    ASSERT_TRUE(e->isNote());

    std::vector<Note*> nl = toNote(e)->tiedNotes();
    EXPECT_TRUE(nl.size() >= 3);   // the breve must be divided across at least 3 measures
    Fraction totalTicks = Fraction(0, 1);
    for (Note* n : nl) {
        totalTicks += n->chord()->durationTypeTicks();
    }
    Fraction breveTicks = TDuration(DurationType::V_BREVE).ticks();
    EXPECT_TRUE(totalTicks == breveTicks);   // total duration same as a breve
}

//---------------------------------------------------------
///   addTieVoice2FillsMeasure_34692
///    adding a tie in voice 2 that fills the measure must leave the input cursor
///    at the start of the next measure, not at the next voice-2 element further on
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, addTieVoice2FillsMeasure_34692)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    InputState& is = score->inputState();
    is.setTrack(1);
    is.setNoteEntryMode(true);

    // a voice-2 note far away, in measure 9
    is.setSegment(score->tick2segment(Fraction(8, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 35, false, false);

    // a voice-2 half note at the start of measure 1
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_HALF);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 35, false, false);

    // tie it to a second half note, which fills measure 1
    Note* note = firstNoteAtTick(score, Fraction(0, 1), 1);
    ASSERT_TRUE(note);
    score->select(note);
    EditTie::cmdAddTie(score);

    EXPECT_TRUE(note->tieFor());
    EXPECT_EQ(is.tick(), Fraction(1, 1));
    EXPECT_EQ(is.track(), 1u);

    delete score;
}

//---------------------------------------------------------
///   addTieVoice2RepitchMode_34692
///    in re-pitch mode, adding a tie in voice 2 still moves the input cursor
///    to the next chord, even when it is several measures later
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, addTieVoice2RepitchMode_34692)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    InputState& is = score->inputState();
    is.setTrack(1);
    is.setNoteEntryMode(true);

    // a voice-2 note far away, in measure 9
    is.setSegment(score->tick2segment(Fraction(8, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 35, false, false);

    // two voice-2 half notes filling measure 1
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_HALF);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 35, false, false);
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 35, false, false);

    // re-pitch the first half note, then tie it: the tie re-pitches the second half note
    is.setNoteEntryMethod(NoteEntryMethod::REPITCH);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, 37, false, false);
    Note* note = firstNoteAtTick(score, Fraction(0, 1), 1);
    ASSERT_TRUE(note);
    score->select(note);
    EditTie::cmdAddTie(score);

    EXPECT_TRUE(note->tieFor());
    EXPECT_EQ(is.tick(), Fraction(8, 1));
    EXPECT_EQ(is.track(), 1u);

    delete score;
}

TEST_F(Engraving_NoteTests, PreserveLyricsOnRepitch)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    // create a note, attach a lyric, then repitch to another note
    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    EditLyrics::addLyrics(score, tick, 0, u"la");

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");

    score->setNoteRest(cr->segment(), 0, NoteVal(62), duration, DirectionV::AUTO);

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");

    delete score;
}

TEST_F(Engraving_NoteTests, RepitchDoesNotDuplicateLyrics)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    EditLyrics::addLyrics(score, tick, 0, u"la");

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());

    score->setNoteRest(cr->segment(), 0, NoteVal(62), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());

    score->setNoteRest(cr->segment(), 0, NoteVal(64), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());

    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");

    delete score;
}

TEST_F(Engraving_NoteTests, ReplacingNoteWithRestDoesNotPreserveLyrics)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    EditLyrics::addLyrics(score, tick, 0, u"la");

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);

    score->setNoteRest(cr->segment(), 0, NoteVal(), duration, DirectionV::AUTO);

    cr = chordRestAtTick(score, tick, 0);
    // replacing with a rest intentionally drops attached lyrics
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isRest());
    EXPECT_TRUE(cr->lyrics().empty());

    delete score;
}

TEST_F(Engraving_NoteTests, RepitchWithoutLyricsStaysEmpty)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    // edge case: no lyrics on source note
    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    EXPECT_TRUE(cr->lyrics().empty());

    score->setNoteRest(cr->segment(), 0, NoteVal(62), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    EXPECT_TRUE(cr->lyrics().empty());

    delete score;
}

TEST_F(Engraving_NoteTests, RepitchPreservesMultipleLyricsAndFormatting)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    score->setNoteRest(cr->segment(), 0, NoteVal(62), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());

    // edge case: multiple lyrics and formatted text
    EditLyrics::addLyrics(score, tick, 0, u"do");
    Lyrics* lyricVerse1 = Factory::createLyrics(cr);
    lyricVerse1->setVerse(1);
    lyricVerse1->setXmlText(u"re &amp; <i>mi</i>");
    cr->add(lyricVerse1);

    // preserve expected visible text and verse identity before repitch
    auto verse0TextExpected = cr->lyrics(0)->xmlText();
    auto verse1PlainTextExpected = cr->lyrics(1)->plainText();

    score->setNoteRest(cr->segment(), 0, NoteVal(65), duration, DirectionV::AUTO);

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 2u);

    Lyrics* verse0 = cr->lyrics(0);
    Lyrics* verse1 = cr->lyrics(1);
    ASSERT_TRUE(verse0);
    ASSERT_TRUE(verse1);
    EXPECT_EQ(verse0->xmlText(), verse0TextExpected);
    EXPECT_EQ(verse1->verse(), 1);
    EXPECT_EQ(verse1->plainText(), verse1PlainTextExpected);
    EXPECT_FALSE(verse1->xmlText().isEmpty());

    delete score;
}

TEST_F(Engraving_NoteTests, RepitchLyricsUndoRedoPreservesLyrics)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    EditLyrics::addLyrics(score, tick, 0, u"la");
    score->endCmd();

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 60);

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->setNoteRest(cr->segment(), 0, NoteVal(67), duration, DirectionV::AUTO);
    score->endCmd();

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 67);

    score->undoRedo(true, nullptr);

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 60);

    // redo should reapply the repitch without duplicating/dropping lyrics
    score->undoRedo(false, nullptr);

    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());
    ASSERT_EQ(cr->lyrics().size(), 1u);
    EXPECT_EQ(cr->lyrics().front()->xmlText(), u"la");
    EXPECT_EQ(toChord(cr)->upNote()->pitch(), 67);

    delete score;
}

TEST_F(Engraving_NoteTests, RepeatedRepitchWithTwoLyricsPreservesBoth)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    Fraction duration = cr->ticks();

    score->setNoteRest(cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(cr);
    ASSERT_TRUE(cr->isChord());

    EditLyrics::addLyrics(score, tick, 0, u"do");
    Lyrics* lyricVerse1 = Factory::createLyrics(cr);
    lyricVerse1->setVerse(1);
    lyricVerse1->setXmlText(u"re &amp; <i>mi</i>");
    cr->add(lyricVerse1);

    auto verse0TextExpected = cr->lyrics(0)->xmlText();
    auto verse1PlainTextExpected = cr->lyrics(1)->plainText();

    // stress multiple note replacements on the same segment
    const int pitches[] = { 62, 64, 65, 67, 69 };
    for (int pitch : pitches) {
        score->setNoteRest(cr->segment(), 0, NoteVal(pitch), duration, DirectionV::AUTO);
        cr = chordRestAtTick(score, tick, 0);
        ASSERT_TRUE(cr);
        ASSERT_TRUE(cr->isChord());
        ASSERT_EQ(cr->lyrics().size(), 2u);

        Lyrics* verse0 = cr->lyrics(0);
        Lyrics* verse1 = cr->lyrics(1);
        ASSERT_TRUE(verse0);
        ASSERT_TRUE(verse1);
        EXPECT_EQ(verse0->xmlText(), verse0TextExpected);
        EXPECT_EQ(verse1->verse(), 1);
        EXPECT_EQ(verse1->plainText(), verse1PlainTextExpected);
    }

    delete score;
}

TEST_F(Engraving_NoteTests, RepitchInVoiceTwoDoesNotAffectVoiceOneLyrics)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Fraction tick(0, 1);
    ChordRest* voice1Cr = chordRestAtTick(score, tick, 0);
    ASSERT_TRUE(voice1Cr);
    Fraction duration = voice1Cr->ticks();

    score->setNoteRest(voice1Cr->segment(), 0, NoteVal(60), duration, DirectionV::AUTO);
    EditLyrics::addLyrics(score, tick, 0, u"solo");

    Segment* segment = voice1Cr->segment();
    // add and repitch voice 2 independently from voice 1
    score->setNoteRest(segment, 1, NoteVal(55), duration, DirectionV::AUTO);

    ChordRest* voice2Cr = chordRestAtTick(score, tick, 1);
    ASSERT_TRUE(voice2Cr);
    ASSERT_TRUE(voice2Cr->isChord());
    EXPECT_TRUE(voice2Cr->lyrics().empty());

    score->setNoteRest(voice2Cr->segment(), 1, NoteVal(57), duration, DirectionV::AUTO);

    voice1Cr = chordRestAtTick(score, tick, 0);
    voice2Cr = chordRestAtTick(score, tick, 1);
    ASSERT_TRUE(voice1Cr);
    ASSERT_TRUE(voice1Cr->isChord());
    ASSERT_TRUE(voice2Cr);
    ASSERT_TRUE(voice2Cr->isChord());

    ASSERT_EQ(voice1Cr->lyrics().size(), 1u);
    EXPECT_EQ(voice1Cr->lyrics().front()->xmlText(), u"solo");
    EXPECT_EQ(toChord(voice2Cr)->upNote()->pitch(), 57);
    EXPECT_TRUE(voice2Cr->lyrics().empty());

    delete score;
}

TEST_F(Engraving_NoteTests, TabChangePitchFirstTiedNote)
{
    testTabChangePitchTiedNote(Fraction(1, 2));
}

TEST_F(Engraving_NoteTests, TabChangePitchLastTiedNote)
{
    testTabChangePitchTiedNote(Fraction(1, 1));
}

TEST_F(Engraving_NoteTests, StandardChangePitchTiedNotesUpdatesTab)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "TabChangePitchTiedNotes.mscx");
    ASSERT_TRUE(score);

    Fraction tick(1, 2);

    // staff 0 is the standard staff in this score
    Note* standardNote = firstNoteAtTick(score, tick, 0);
    ASSERT_TRUE(standardNote);

    track_idx_t tabTrack = findTabTrack(score, tick);
    ASSERT_NE(tabTrack, muse::nidx);

    Note* tabNote = firstNoteAtTick(score, tick, tabTrack);
    ASSERT_TRUE(tabNote);

    // move the standard staff note down a semitone: pitch 55 -> 54
    score->select(standardNote);
    EditNote::upDown(score, false, UpDownMode::CHROMATIC);
    score->doLayout();

    for (Note* n : standardNote->tiedNotes()) {
        EXPECT_EQ(n->pitch(), 54);
    }
    for (Note* n : tabNote->tiedNotes()) {
        EXPECT_EQ(n->pitch(), 54);
        EXPECT_EQ(n->fret(), 4);
    }

    delete score;
}

TEST_F(Engraving_NoteTests, TabChangePitchTiedNotesKeyChangeFirstNote)
{
    testTabChangePitchTiedNotesKeyChange(Fraction(1, 2));
}

TEST_F(Engraving_NoteTests, TabChangePitchTiedNotesKeyChangeLastNote)
{
    testTabChangePitchTiedNotesKeyChange(Fraction(1, 1));
}

static constexpr int C4_STEP = 5 * 7;

// a letter key in note input, or Shift+letter to add to the chord
static void enterPitch(Score* score, int step, bool addToChord = false)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving note tests"), [&](Transaction& tx) {
        NoteInput::addPitch(tx, score, step, addToChord, false);
    });
}

// a click in note input
static void click(Score* score, const Position& pos)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving note tests"), [&](Transaction& tx) {
        NoteInput::putNote(tx, score, pos, false);
    });
}

// a click in note input at the pitch of `step` on staff 0
static void clickPitch(Score* score, Segment* segment, int step)
{
    Position pos;
    pos.segment = segment;
    pos.staffIdx = 0;
    pos.line = relStep(step, score->staff(0)->clef(segment->tick()));
    click(score, pos);
}

static void pressDurationKey(Score* score, DurationType duration)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving note tests"), [&](Transaction& tx) {
        NoteInput::setDuration(tx, score, duration);
    });
}

// bar 1 entered as quarters by note name, one note per step: the last note is selected
static MasterScore* scoreWithQuarters(const std::vector<int>& steps)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    for (int step : steps) {
        enterPitch(score, step);
    }
    return score;
}

TEST_F(Engraving_NoteTests, clickOnNoteSelectsIt)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_NOTE_NAME, NoteEntryMethod::BY_DURATION }) {
        SCOPED_TRACE(method == NoteEntryMethod::BY_NOTE_NAME ? "By note name" : "By duration");

        MasterScore* score = scoreWithQuarters({ C4_STEP, C4_STEP + 1, C4_STEP + 2, C4_STEP + 3 });
        ASSERT_TRUE(score);
        score->inputState().setNoteEntryMethod(method);

        Note* e = firstNoteAtTick(score, Fraction(1, 2), 0);
        ASSERT_TRUE(e);
        Note* f = firstNoteAtTick(score, Fraction(3, 4), 0);
        ASSERT_TRUE(f);
        ASSERT_EQ(score->selection().element(), f);

        // click the E at its own pitch
        clickPitch(score, e->chord()->segment(), C4_STEP + 2);

        ASSERT_EQ(score->selection().element(), e);

        // T ties the E, not the F
        EditTie::cmdAddTie(score);
        ASSERT_TRUE(e->tieFor());
        EXPECT_EQ(e->tieFor()->endNote()->tick(), Fraction(3, 4));

        delete score;
    }
}

TEST_F(Engraving_NoteTests, durationOnSameNoteSelectsIt)
{
    for (NoteEntryMethod method : { NoteEntryMethod::BY_DURATION, NoteEntryMethod::RHYTHM }) {
        SCOPED_TRACE(method == NoteEntryMethod::BY_DURATION ? "By duration" : "Rhythm");

        MasterScore* score = scoreWithQuarters({ C4_STEP, C4_STEP });
        ASSERT_TRUE(score);
        InputState& is = score->inputState();
        is.setNoteEntryMethod(method);

        Note* firstC = firstNoteAtTick(score, Fraction(0, 1), 0);
        ASSERT_TRUE(firstC);
        Note* secondC = firstNoteAtTick(score, Fraction(1, 4), 0);
        ASSERT_TRUE(secondC);

        // note input started on the first C; By duration takes C as the typed pitch, Rhythm from the selected note
        score->select(firstC, SelectType::SINGLE, 0);
        is.setSegment(firstC->chord()->segment());
        if (method == NoteEntryMethod::BY_DURATION) {
            is.setNotes({ firstC->noteVal() });
        }

        // over the first C, then over the second
        pressDurationKey(score, DurationType::V_QUARTER);
        pressDurationKey(score, DurationType::V_QUARTER);

        ASSERT_EQ(score->selection().element(), secondC);
        EXPECT_EQ(is.tick(), Fraction(1, 2));

        // T ties the second C
        EditTie::cmdAddTie(score);
        ASSERT_TRUE(secondC->tieFor());
        EXPECT_EQ(secondC->tieFor()->endNote()->tick(), Fraction(1, 2));

        delete score;
    }
}

TEST_F(Engraving_NoteTests, durationAfterClickOnNoteKeepsChord)
{
    MasterScore* score = scoreWithQuarters({ C4_STEP, C4_STEP + 1, C4_STEP + 2, C4_STEP + 3 });
    ASSERT_TRUE(score);
    InputState& is = score->inputState();
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);

    Note* e = firstNoteAtTick(score, Fraction(1, 2), 0);
    ASSERT_TRUE(e);
    const Chord* chord = e->chord();

    clickPitch(score, chord->segment(), C4_STEP + 2);

    // after a click, the input pitch is the selected note's
    const EngravingItem* selected = score->selection().element();
    ASSERT_TRUE(selected && selected->isNote());
    is.setNotes({ toNote(selected)->noteVal() });

    pressDurationKey(score, DurationType::V_QUARTER);

    EXPECT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(is.tick(), Fraction(3, 4));

    delete score;
}

TEST_F(Engraving_NoteTests, durationWithPitchesAlreadyInChordMovesOnce)
{
    // C-E-G on beat 1, then D E F
    MasterScore* score = scoreWithQuarters({ C4_STEP });
    ASSERT_TRUE(score);
    enterPitch(score, C4_STEP + 2, true);
    enterPitch(score, C4_STEP + 4, true);
    for (int step : { C4_STEP + 1, C4_STEP + 2, C4_STEP + 3 }) {
        enterPitch(score, step);
    }
    ChordRest* cr = chordRestAtTick(score, Fraction(0, 1), 0);
    ASSERT_TRUE(cr && cr->isChord());
    Chord* chord = toChord(cr);
    ASSERT_EQ(chord->notes().size(), 3u);

    // the input position on the chord, with its pitches, as from a MIDI keyboard
    InputState& is = score->inputState();
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
    is.setSegment(chord->segment());
    NoteValList pitches;
    for (const Note* n : chord->notes()) {
        pitches.push_back(n->noteVal());
    }
    is.setNotes(pitches);

    pressDurationKey(score, DurationType::V_QUARTER);

    EXPECT_EQ(is.tick(), Fraction(1, 4));
    EXPECT_EQ(chord->notes().size(), 3u);

    delete score;
}

TEST_F(Engraving_NoteTests, clickOnTabNoteSelectsIt)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "TabChangePitchTiedNotes.mscx");
    ASSERT_TRUE(score);

    const Fraction tick(1, 2);
    track_idx_t tabTrack = findTabTrack(score, tick);
    ASSERT_NE(tabTrack, muse::nidx);

    Note* tabNote = firstNoteAtTick(score, tick, tabTrack);
    ASSERT_TRUE(tabNote);
    Note* standardNote = firstNoteAtTick(score, tick, 0);
    ASSERT_TRUE(standardNote);

    // in note input with the standard staff's note selected, click the TAB note on its string
    score->select(standardNote, SelectType::SINGLE, 0);
    setInputStateForFretEntry(score, tabNote);

    Position pos;
    pos.segment = tabNote->chord()->segment();
    pos.staffIdx = tabNote->staffIdx();
    pos.line = tabNote->staff()->staffType(tick)->physStringToVisual(tabNote->string());
    click(score, pos);

    EXPECT_EQ(score->selection().element(), tabNote);

    delete score;
}

// the drum set, four quarter snares, and real-time input on the first
static MasterScore* realtimeDrumScore()
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + "drums.mscx");
    if (!score) {
        return nullptr;
    }
    InputState& is = score->inputState();
    is.setTrack(0);
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setDuration(DurationType::V_QUARTER);
    is.setNoteEntryMode(true);
    for (int i = 0; i < 4; ++i) {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Note tests"), [&](Transaction& tx) {
            NoteInput::addMidiPitch(tx, score, 38, false, false);
        });
    }
    is.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    is.setNoteEntryMethod(NoteEntryMethod::REALTIME_MANUAL);
    return score;
}

static int unmappedDrumPitch(const Score* score)
{
    int pitch = 0;
    while (score->inputState().drumset()->isValid(pitch)) {
        ++pitch;
    }
    return pitch;
}

static void realtimeAdvance(Score* score, const std::vector<int>& heldPitches)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Note tests"), [&](Transaction& tx) {
        NoteInput::realtimeAdvance(tx, score, false, heldPitches);
    });
}

TEST_F(Engraving_NoteTests, RealtimeUnmappedDrumHeld)
{
    // [GIVEN] Real-time input on the first of four snares
    MasterScore* score = realtimeDrumScore();
    ASSERT_TRUE(score);

    // [WHEN] The input advances with a key held that the drum set doesn't map
    realtimeAdvance(score, { unmappedDrumPitch(score) });

    // [THEN] The key is ignored: a rest replaces the second snare
    EXPECT_TRUE(score->sanityCheck());
    EXPECT_EQ(score->inputState().tick(), Fraction(1, 4));
    const ChordRest* cr = chordRestAtTick(score, Fraction(1, 4), 0);
    ASSERT_TRUE(cr);
    EXPECT_TRUE(cr->isRest());

    delete score;
}

TEST_F(Engraving_NoteTests, RealtimeUnmappedDrumHeldWithSnare)
{
    // [GIVEN] Real-time input on the first of four snares
    MasterScore* score = realtimeDrumScore();
    ASSERT_TRUE(score);

    // [WHEN] The input advances with a key held that the drum set doesn't map, then the snare
    realtimeAdvance(score, { unmappedDrumPitch(score), 38 });

    // [THEN] The snare is entered at the new position, tied from the first snare
    EXPECT_TRUE(score->sanityCheck());
    const ChordRest* first = chordRestAtTick(score, Fraction(0, 1), 0);
    ASSERT_TRUE(first);
    ASSERT_TRUE(first->isChord());
    EXPECT_EQ(toChord(first)->notes().size(), 1u);
    const ChordRest* second = chordRestAtTick(score, Fraction(1, 4), 0);
    ASSERT_TRUE(second);
    ASSERT_TRUE(second->isChord());
    ASSERT_EQ(toChord(second)->notes().size(), 1u);
    EXPECT_EQ(toChord(second)->upNote()->pitch(), 38);
    EXPECT_TRUE(toChord(second)->upNote()->tieBack());

    delete score;
}
