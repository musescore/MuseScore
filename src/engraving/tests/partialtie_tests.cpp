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

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <QMimeData>

#include "engraving/dom/chord.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/internal/qmimedataadapter.h"

#include "engraving/editing/editnote.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;
static const muse::io::path_t PARTIALTIE_DATA_DIR("partialtie_data/");

class Engraving_PartialTieTests : public ::testing::Test
{
protected:
    void TearDown() override
    {
        delete m_masterScore;
    }

    Note* getNoteAtTick(const Fraction& tick)
    {
        Segment* seg = m_masterScore->tick2segment(tick, false, SegmentType::ChordRest);
        if (!seg) {
            ADD_FAILURE() << "No ChordRest segment at tick " << tick.toString().toStdString();
            return nullptr;
        }

        EngravingItem* item = seg->element(0);
        if (!item || !item->isChord()) {
            ADD_FAILURE() << "No chord at tick " << tick.toString().toStdString();
            return nullptr;
        }

        Note* note = toChord(item)->upNote();
        EXPECT_TRUE(note);

        return note;
    }

    void testPartialTies(const muse::io::path_t& fileName, const Fraction& startPointLocation,
                         const std::vector<Fraction>& jumpPointLocations)
    {
        ASSERT_NO_FATAL_FAILURE(openScore(fileName, startPointLocation, jumpPointLocations));

        addTie();

        ASSERT_NO_FATAL_FAILURE(saveAndLoad(fileName, startPointLocation, jumpPointLocations));

        ASSERT_NO_FATAL_FAILURE(toggleJumpPoint());

        ASSERT_NO_FATAL_FAILURE(deleteJumpTie());

        ASSERT_NO_FATAL_FAILURE(deleteJumpNote());

        ASSERT_NO_FATAL_FAILURE(toggleFirstJumpPoint());

        ASSERT_NO_FATAL_FAILURE(deleteStartTie());
    }

    void openScore(const muse::io::path_t& fileName, const Fraction& startPointLocation, const std::vector<Fraction>& jumpPointLocations)
    {
        m_masterScore = ScoreRW::readScore(PARTIALTIE_DATA_DIR + fileName + ".mscx");

        ASSERT_TRUE(m_masterScore);

        // Find start note
        m_startNote = getNoteAtTick(startPointLocation);
        ASSERT_TRUE(m_startNote);
        // Find jump points
        for (const Fraction& jumpPointTick : jumpPointLocations) {
            Note* jumpPoint = getNoteAtTick(jumpPointTick);
            ASSERT_TRUE(jumpPoint);
            m_jumpPoints.push_back(jumpPoint);
        }
    }

    Tie* addTie()
    {
        // Add tie to start note
        // Expect tie to be added successfully and all jump points to have an incoming tie
        m_masterScore->select(m_startNote);
        Tie* t = EditTie::cmdToggleTie(m_masterScore); // calls startCmd/endCmd internally
        EXPECT_TRUE(t);

        for (const Note* note : m_jumpPoints) {
            EXPECT_TRUE(note->tieBack());
        }

        return t;
    }

    void toggleJumpPoint()
    {
        // Toggle the second jump point
        // Expect the second jump point to not have an incoming tie and all other jump points to have incoming ties
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();
        EXPECT_TRUE(jumpPointList->size() > 1);

        jumpPointList->toggleJumpPoint(u"jumpPoint1");

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            if (jumpPoint->id() == u"jumpPoint1") {
                EXPECT_FALSE(jumpPoint->endTie());
            } else {
                ASSERT_TRUE(jumpPoint->endTie());
            }
        }

        m_masterScore->undoRedo(true, 0);

        // Expect all jump points to have incoming ties

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            ASSERT_TRUE(jumpPoint->endTie());
        }
    }

    void deleteJumpTie()
    {
        // Delete the second jump tie
        // Expect the second jump point to not have an incoming tie and all other jump points to have incoming ties
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();
        EXPECT_TRUE(jumpPointList->size() > 1);
        ASSERT_TRUE(m_jumpPoints.at(1)->tieBack()->frontSegment());

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(m_jumpPoints.at(1)->tieBack()->frontSegment());
        m_masterScore->endCmd();

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            if (jumpPoint->id() == u"jumpPoint1") {
                EXPECT_FALSE(jumpPoint->endTie());
            } else {
                ASSERT_TRUE(jumpPoint->endTie());
            }
        }

        m_masterScore->undoRedo(true, 0);

        // Expect all jumpPoints to have incoming ties

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            ASSERT_TRUE(jumpPoint->endTie());
        }
    }

    void deleteJumpNote()
    {
        // Delete the second jump point note
        // Expect the second jump point to note have in incoming tie and all other jump points to have incoming ties
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();
        EXPECT_TRUE(jumpPointList->size() > 1);
        ASSERT_TRUE(m_jumpPoints.at(1)->chord());

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(m_jumpPoints.at(1)->chord());
        m_masterScore->endCmd();

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            if (jumpPoint->id() == u"jumpPoint1") {
                EXPECT_FALSE(jumpPoint->endTie());
            } else {
                ASSERT_TRUE(jumpPoint->endTie());
            }
        }

        m_masterScore->undoRedo(true, 0);

        // Expect all jump points to have incoming ties

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            ASSERT_TRUE(jumpPoint->endTie());
        }
    }

    void toggleFirstJumpPoint()
    {
        // Toggle the first jump point
        // Expect the first jump point to not have an incoming tie
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();

        Tie* startTie = jumpPointList->startTie();

        jumpPointList->toggleJumpPoint(u"jumpPoint0"); // calls startCmd/endCmd internally

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            if (jumpPoint->id() == u"jumpPoint0") {
                EXPECT_FALSE(jumpPoint->endTie());
            } else {
                ASSERT_TRUE(jumpPoint->endTie());
            }
        }

        // Expect the start (full) tie to be replaced with a partial tie
        Tie* newStartTie = jumpPointList->startTie();

        EXPECT_NE(startTie, newStartTie);
        EXPECT_TRUE(newStartTie->isPartialTie());

        // Expect all jump points to have incoming ties

        m_masterScore->undoRedo(true, 0);

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            ASSERT_TRUE(jumpPoint->endTie());
        }

        // Expect the start (partial) tie to be replaced with a full tie

        startTie = jumpPointList->startTie();
        EXPECT_NE(startTie, newStartTie);
        EXPECT_FALSE(startTie->isPartialTie());
    }

    void deleteStartTie()
    {
        // Delete the start tie
        // Expect no jump points to have incoming ties
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();
        ASSERT_TRUE(m_startNote->tieFor()->frontSegment());

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(m_startNote->tieFor()->frontSegment());
        m_masterScore->endCmd();

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            EXPECT_FALSE(jumpPoint->endTie());
            EXPECT_FALSE(jumpPoint->active());
        }
    }

    void testSegnoPartialTieFirst(Fraction tickBeforeSegno, Fraction tickAfterSegno)
    {
        // Add a partial tie to the note following a segno, then add a full tie to the note preceding the segno
        addTie();

        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();

        Note* noteAfterSegno = getNoteAtTick(tickAfterSegno);
        ASSERT_TRUE(noteAfterSegno);
        Tie* initialTie = noteAfterSegno->tieBack();
        ASSERT_TRUE(initialTie);
        EXPECT_TRUE(initialTie->isPartialTie());

        Note* noteBeforeSegno = getNoteAtTick(tickBeforeSegno);
        ASSERT_TRUE(noteBeforeSegno);
        m_masterScore->select(noteBeforeSegno);
        Tie* tieBeforeSegno = EditTie::cmdToggleTie(m_masterScore); // calls startCmd/endCmd internally

        bool newTieFound = false;
        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            EXPECT_NE(jumpPoint->endTie(), initialTie);
            newTieFound |= jumpPoint->endTie() == tieBeforeSegno;
        }

        EXPECT_TRUE(newTieFound);

        ASSERT_TRUE(tieBeforeSegno);
        EXPECT_FALSE(tieBeforeSegno->isPartialTie());
        EXPECT_NE(tieBeforeSegno, initialTie);

        EXPECT_EQ(tieBeforeSegno->tieJumpPoints()->size(), 0);
        EXPECT_EQ(jumpPointList->size(), 1);

        // Delete the start tie
        // Expect segno tie to still have a tie but no jump point
        ASSERT_TRUE(m_startNote->tieFor()->frontSegment());

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(m_startNote->tieFor()->frontSegment());
        m_masterScore->endCmd();

        ASSERT_TRUE(tieBeforeSegno);
        EXPECT_FALSE(tieBeforeSegno->jumpPoint());
    }

    void testSegnoPartialTieAfter(Fraction tickBeforeSegno)
    {
        // Add a full tie to the note preceding a segno, then add a tie to the D.S which should add the previous tie to the list of jump points
        Note* noteBeforeSegno = getNoteAtTick(tickBeforeSegno);
        ASSERT_TRUE(noteBeforeSegno);
        m_masterScore->select(noteBeforeSegno);
        Tie* tieBeforeSegno = EditTie::cmdToggleTie(m_masterScore); // calls startCmd/endCmd internally
        ASSERT_TRUE(tieBeforeSegno);

        Tie* startTie = addTie();
        ASSERT_TRUE(startTie);

        EXPECT_EQ(startTie->tieJumpPoints()->size(), 1);

        // Delete the start tie
        // Expect segno tie to still have a tie but no jump point
        ASSERT_TRUE(m_startNote->tieFor()->frontSegment());

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(m_startNote->tieFor()->frontSegment());
        m_masterScore->endCmd();

        ASSERT_TRUE(tieBeforeSegno);
        EXPECT_FALSE(tieBeforeSegno->jumpPoint());
    }

    void saveAndLoad(const muse::io::path_t& fileName, const Fraction& startPointLocation, const std::vector<Fraction>& jumpPointLocations)
    {
        // Save score
        const muse::io::path_t savePath = fileName + ".mscx";
        EXPECT_TRUE(ScoreComp::saveCompareScore(m_masterScore, savePath, PARTIALTIE_DATA_DIR + fileName + "-ref.mscx"));
        delete m_masterScore;
        m_masterScore = nullptr;
        m_startNote = nullptr;
        m_jumpPoints.clear();

        // Load
        ASSERT_NO_FATAL_FAILURE(openScore(fileName + "-ref", startPointLocation, jumpPointLocations));

        // Expect start tie has jumpPoints
        // Expect each jumpPoint to have an incoming tie
        TieJumpPointList* jumpPointList = m_startNote->tieJumpPoints();
        ASSERT_TRUE(jumpPointList);

        EXPECT_EQ(jumpPointLocations.size(), jumpPointList->size());

        for (TieJumpPoint* jumpPoint : *jumpPointList) {
            EXPECT_EQ(jumpPoint->endTie()->startTie(), m_startNote->tieFor());
        }

        for (const Note* note : m_jumpPoints) {
            ASSERT_TRUE(note->tieBack());
        }
    }

    void testPartialTieListSelection(const muse::io::path_t& fileName, const Fraction& startPointLocation,
                                     const Fraction& secondNoteLocation,
                                     const std::vector<Fraction>& jumpPointLocations)
    {
        ASSERT_NO_FATAL_FAILURE(openScore(fileName, startPointLocation, jumpPointLocations));

        Note* secondTieNote = getNoteAtTick(secondNoteLocation);
        ASSERT_TRUE(secondTieNote);

        // Add tie to start note
        // Expect tie to be added successfully and all jump points to have an incoming tie
        m_masterScore->select(m_startNote);
        m_masterScore->select(secondTieNote, SelectType::ADD);
        Tie* t = EditTie::cmdToggleTie(m_masterScore); // calls startCmd/endCmd internally
        ASSERT_TRUE(t);

        for (const Note* note : m_jumpPoints) {
            ASSERT_TRUE(note->tieBack());
        }

        ASSERT_NO_FATAL_FAILURE(saveAndLoad(fileName, startPointLocation, jumpPointLocations));

        ASSERT_NO_FATAL_FAILURE(toggleJumpPoint());

        ASSERT_NO_FATAL_FAILURE(deleteJumpTie());

        ASSERT_NO_FATAL_FAILURE(deleteJumpNote());

        ASSERT_NO_FATAL_FAILURE(toggleFirstJumpPoint());

        ASSERT_NO_FATAL_FAILURE(deleteStartTie());
    }

    //! Opens one of the segno scores, whose notes are all the same pitch: note 1 is before the segno, note 2 is after it,
    //! note 3 is before the D.S. and note 4 (segno_shared_destination only) is in the measure after the D.S.
    void openSegnoScore(const String& score, size_t noteCount)
    {
        static const std::vector<Fraction> NOTE_TICKS = { Fraction(3, 4), Fraction(4, 4), Fraction(11, 4), Fraction(12, 4) };

        ASSERT_LE(noteCount, NOTE_TICKS.size());

        m_masterScore = ScoreRW::readScore(PARTIALTIE_DATA_DIR + score + u".mscx");
        ASSERT_TRUE(m_masterScore);

        m_segnoNotes.clear();

        for (size_t i = 0; i < noteCount; ++i) {
            Note* note = getNoteAtTick(NOTE_TICKS.at(i));
            ASSERT_TRUE(note);
            m_segnoNotes.push_back(note);
        }
    }

    void tieSegnoNote(size_t noteNumber)
    {
        m_masterScore->select(m_segnoNotes.at(noteNumber - 1));
        ASSERT_TRUE(EditTie::cmdToggleTie(m_masterScore)); // calls startCmd/endCmd internally
    }

    void raiseSegnoNotePitch(size_t noteNumber, bool up = true)
    {
        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->select(m_segnoNotes.at(noteNumber - 1));
        EditNote::upDown(m_masterScore, up, UpDownMode::CHROMATIC);
        m_masterScore->endCmd();
    }

    void lowerSegnoNotePitch(size_t noteNumber)
    {
        raiseSegnoNotePitch(noteNumber, false);
    }

    //! Saves and reopens the 4 note segno score
    void reloadSegnoScore()
    {
        const String fileName = u"segno_shared_destination_reloaded.mscx";

        ASSERT_TRUE(ScoreRW::saveScore(m_masterScore, fileName));
        delete m_masterScore;

        m_masterScore = ScoreRW::readScore(fileName, true);
        ASSERT_TRUE(m_masterScore);

        static const std::vector<Fraction> NOTE_TICKS = { Fraction(3, 4), Fraction(4, 4), Fraction(11, 4), Fraction(12, 4) };

        m_segnoNotes.clear();

        for (const Fraction& tick : NOTE_TICKS) {
            Note* note = getNoteAtTick(tick);
            ASSERT_TRUE(note);
            m_segnoNotes.push_back(note);
        }
    }

    //! Once the tie 3 -> 2 is broken by a pitch change, it stays broken when the pitches match again, also after
    //! the score is reloaded, until it's tied again from the partial tie menu
    void testChangePitchBackKeepsSegnoTieBroken(size_t changedNoteNumber)
    {
        ASSERT_NO_FATAL_FAILURE(openSegnoScore(u"segno_shared_destination", 4));
        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(3));
        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(1));
        ASSERT_NO_FATAL_FAILURE(expectSegnoTie(true));

        const std::vector<int> originalPitches(4, m_segnoNotes.at(0)->pitch());

        raiseSegnoNotePitch(changedNoteNumber);
        expectSegnoTie(false);

        lowerSegnoNotePitch(changedNoteNumber);
        expectSegnoPitches(originalPitches);
        expectSegnoTie(false);
        expectSegnoFullTies();

        // Jump points are rebuilt from the notes, eg. when the score is loaded
        m_segnoNotes.at(2)->tieFor()->updatePossibleJumpPoints();
        expectSegnoTie(false);

        ASSERT_NO_FATAL_FAILURE(reloadSegnoScore());
        expectSegnoPitches(originalPitches);
        expectSegnoTie(false);
        expectSegnoFullTies();

        // Tie it again from the partial tie menu
        TieJumpPoint* jumpPoint = segnoJumpPoint();
        ASSERT_TRUE(jumpPoint);
        m_segnoNotes.at(2)->tieJumpPoints()->toggleJumpPoint(jumpPoint->id());
        expectSegnoTie(true);
        EXPECT_FALSE(m_segnoNotes.at(1)->tieBack()->jumpPointInactive());

        m_masterScore->undoRedo(true, nullptr);
        expectSegnoTie(false);

        m_masterScore->undoRedo(false, nullptr);
        expectSegnoTie(true);

        ASSERT_NO_FATAL_FAILURE(reloadSegnoScore());
        expectSegnoTie(true);
    }

    void expectSegnoPitches(const std::vector<int>& pitches)
    {
        ASSERT_EQ(m_segnoNotes.size(), pitches.size());

        for (size_t i = 0; i < pitches.size(); ++i) {
            EXPECT_EQ(m_segnoNotes.at(i)->pitch(), pitches.at(i)) << "note " << i + 1;
        }
    }

    //! The jump point from note 3 back across the D.S. to note 2
    TieJumpPoint* segnoJumpPoint() const
    {
        Note* noteBeforeDS = m_segnoNotes.at(2);

        if (!noteBeforeDS->tieFor()) {
            return nullptr;
        }

        for (TieJumpPoint* jumpPoint : *noteBeforeDS->tieJumpPoints()) {
            if (jumpPoint->note() == m_segnoNotes.at(1)) {
                return jumpPoint;
            }
        }

        return nullptr;
    }

    void expectSegnoTie(bool tied)
    {
        TieJumpPoint* jumpPoint = segnoJumpPoint();
        Tie* tieAfterSegno = m_segnoNotes.at(1)->tieBack();

        if (tied) {
            ASSERT_TRUE(jumpPoint);
            EXPECT_TRUE(jumpPoint->active());
            ASSERT_TRUE(tieAfterSegno);
            EXPECT_EQ(tieAfterSegno->jumpPoint(), jumpPoint);
        } else {
            EXPECT_TRUE(!jumpPoint || !jumpPoint->active());
        }
    }

    void expectSegnoFullTies()
    {
        // 1 -> 2
        Tie* tieAfterSegno = m_segnoNotes.at(1)->tieBack();
        ASSERT_TRUE(tieAfterSegno);
        EXPECT_FALSE(tieAfterSegno->isPartialTie());
        EXPECT_EQ(tieAfterSegno->startNote(), m_segnoNotes.at(0));

        // 3 -> 4
        if (m_segnoNotes.size() > 3) {
            Tie* tieAfterDS = m_segnoNotes.at(3)->tieBack();
            ASSERT_TRUE(tieAfterDS);
            EXPECT_EQ(tieAfterDS->startNote(), m_segnoNotes.at(2));
        }
    }

    //! Ties 3 -> 2 across the D.S. (and 3 -> 4 if present) and 1 -> 2, so note 2 is tied from two places.
    //! Changing the pitch of any note should change only the notes in its own chain of ties and break the tie 3 -> 2
    void testChangePitchWithSharedSegnoTie(const String& score,
                                           size_t noteCount,
                                           size_t changedNoteNumber,
                                           const std::vector<int>& expectedPitches,
                                           bool tieBeforeSegnoFirst = false)
    {
        ASSERT_NO_FATAL_FAILURE(openSegnoScore(score, noteCount));

        if (tieBeforeSegnoFirst) {
            ASSERT_NO_FATAL_FAILURE(tieSegnoNote(1));
            ASSERT_NO_FATAL_FAILURE(tieSegnoNote(3));
        } else {
            ASSERT_NO_FATAL_FAILURE(tieSegnoNote(3));
            ASSERT_NO_FATAL_FAILURE(tieSegnoNote(1));
        }

        ASSERT_NO_FATAL_FAILURE(expectSegnoTie(true));
        ASSERT_NO_FATAL_FAILURE(expectSegnoFullTies());

        const std::vector<int> originalPitches(noteCount, m_segnoNotes.at(0)->pitch());

        raiseSegnoNotePitch(changedNoteNumber);

        expectSegnoPitches(expectedPitches);
        expectSegnoTie(false);
        expectSegnoFullTies();

        // An outgoing partial tie which no longer leads anywhere is removed
        if (noteCount == 3) {
            EXPECT_FALSE(m_segnoNotes.at(2)->tieFor());
        }

        m_masterScore->undoRedo(true, nullptr);

        expectSegnoPitches(originalPitches);
        expectSegnoTie(true);
        expectSegnoFullTies();

        m_masterScore->undoRedo(false, nullptr);

        expectSegnoPitches(expectedPitches);
        expectSegnoTie(false);
        expectSegnoFullTies();

        // Jump points are rebuilt from the notes' pitches, eg. when the score is loaded. The tie should stay broken
        if (m_segnoNotes.at(2)->tieFor()) {
            m_segnoNotes.at(2)->tieFor()->updatePossibleJumpPoints();
            expectSegnoTie(false);
        }
    }

    void testRetieKeepsSegnoTieBroken()
    {
        ASSERT_NO_FATAL_FAILURE(openSegnoScore(u"segno_shared_destination", 4));
        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(3));
        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(1));

        raiseSegnoNotePitch(3);
        lowerSegnoNotePitch(3);
        expectSegnoTie(false);

        // Toggling the tie off returns no tie
        m_masterScore->select(m_segnoNotes.at(0));
        EditTie::cmdToggleTie(m_masterScore);
        ASSERT_FALSE(m_segnoNotes.at(1)->tieBack());

        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(1));
        expectSegnoFullTies();
        expectSegnoTie(false);

        m_segnoNotes.at(2)->tieFor()->updatePossibleJumpPoints();
        expectSegnoTie(false);
    }

    //! Note A before the D.S. al Coda is tied across the D.S. to note B after the segno, which is also the last note before
    //! the To Coda and is tied across that jump to note C in the coda. All three are partial ties, so changing the pitch
    //! of A should also change B and C
    void testChangePitchChainedJumpTies()
    {
        m_masterScore = ScoreRW::readScore(PARTIALTIE_DATA_DIR + u"coda_chain.mscx");
        ASSERT_TRUE(m_masterScore);

        Note* noteAfterSegno = getNoteAtTick(Fraction(4, 4));
        Note* noteBeforeDS = getNoteAtTick(Fraction(11, 4));
        Note* noteInCoda = getNoteAtTick(Fraction(12, 4));
        ASSERT_TRUE(noteAfterSegno && noteBeforeDS && noteInCoda);

        // A -> B across the D.S.
        m_masterScore->select(noteBeforeDS);
        ASSERT_TRUE(EditTie::cmdToggleTie(m_masterScore));

        // B -> C across the To Coda
        m_masterScore->select(noteAfterSegno);
        ASSERT_TRUE(EditTie::cmdToggleTie(m_masterScore));

        ASSERT_TRUE(noteBeforeDS->tieFor() && noteBeforeDS->tieFor()->isPartialTie());
        ASSERT_TRUE(noteAfterSegno->tieBack() && noteAfterSegno->tieBack()->isPartialTie());
        ASSERT_TRUE(noteAfterSegno->tieFor() && noteAfterSegno->tieFor()->isPartialTie());
        ASSERT_TRUE(noteInCoda->tieBack() && noteInCoda->tieBack()->isPartialTie());

        const int pitch = noteBeforeDS->pitch();

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->select(noteBeforeDS);
        EditNote::upDown(m_masterScore, true, UpDownMode::CHROMATIC);
        m_masterScore->endCmd();

        EXPECT_EQ(noteBeforeDS->pitch(), pitch + 1);
        EXPECT_EQ(noteAfterSegno->pitch(), pitch + 1);
        EXPECT_EQ(noteInCoda->pitch(), pitch + 1);
    }

    //! Opens segno_volta_coda, which has one whole note per measure, all the same pitch:
    //! R (m1), S (m2, segno, To Coda), U (m3), V (m4, 1st ending, end repeat), W (m5, 2nd ending), X (m6, D.S. al Coda),
    //! Y (m7, never played) and Z (m8, coda). Playback order: R S U V | R S U W X | S Z
    void openSegnoVoltaCodaScore()
    {
        m_masterScore = ScoreRW::readScore(PARTIALTIE_DATA_DIR + u"segno_volta_coda.mscx");
        ASSERT_TRUE(m_masterScore);

        const std::string names = "RSUVWXYZ";

        m_voltaCodaNotes.clear();

        for (size_t i = 0; i < names.size(); ++i) {
            Note* note = getNoteAtTick(Fraction(static_cast<int>(i), 1));
            ASSERT_TRUE(note);
            m_voltaCodaNotes[names.at(i)] = note;
        }
    }

    Note* voltaCodaNote(char name) const
    {
        return m_voltaCodaNotes.at(name);
    }

    void tieVoltaCodaNote(char name)
    {
        m_masterScore->select(m_voltaCodaNotes.at(name));
        ASSERT_TRUE(EditTie::cmdToggleTie(m_masterScore)); // calls startCmd/endCmd internally
    }

    //! Runs the tie command on a note and returns its result, which is null when it removes the tie
    Tie* runTieCommandOnVoltaCodaNote(char name)
    {
        m_masterScore->select(m_voltaCodaNotes.at(name));
        return EditTie::cmdToggleTie(m_masterScore); // calls startCmd/endCmd internally
    }

    //! Finds the tied notes of every note, which must include the note itself
    void expectVoltaCodaTiedNotesFound() const
    {
        for (const auto& [name, note] : m_voltaCodaNotes) {
            const std::vector<Note*> tiedNotes = note->tiedNotes();
            EXPECT_TRUE(std::ranges::find(tiedNotes, note) != tiedNotes.end()) << name;
        }
    }

    void raiseVoltaCodaNotePitch(char name)
    {
        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->select(m_voltaCodaNotes.at(name));
        EditNote::upDown(m_masterScore, true, UpDownMode::CHROMATIC);
        m_masterScore->endCmd();
    }

    //! The jump point of the tie from one note across a jump to another
    TieJumpPoint* voltaCodaJumpPoint(char from, char to) const
    {
        Note* fromNote = m_voltaCodaNotes.at(from);

        if (!fromNote->tieFor()) {
            return nullptr;
        }

        for (TieJumpPoint* jumpPoint : *fromNote->tieJumpPoints()) {
            if (!jumpPoint->followingNote() && (jumpPoint->note() == m_voltaCodaNotes.at(to))) {
                return jumpPoint;
            }
        }

        return nullptr;
    }

    //! Deletes the outgoing tie of a note, like selecting the tie and pressing Delete
    void deleteVoltaCodaTie(char from)
    {
        Tie* tie = m_voltaCodaNotes.at(from)->tieFor();
        ASSERT_TRUE(tie) << from;
        ASSERT_FALSE(tie->segmentsEmpty()) << from;

        m_masterScore->startCmd(TranslatableString::untranslatable("Partial tie tests"));
        m_masterScore->deleteItem(tie->frontSegment());
        m_masterScore->endCmd();
    }

    void undoVoltaCodaEdit()
    {
        m_masterScore->undoRedo(true, nullptr);
    }

    void redoVoltaCodaEdit()
    {
        m_masterScore->undoRedo(false, nullptr);
    }

    //! Expects the tie from one note across a jump to another, whose own incoming tie is a partial tie for it
    void expectPartialJumpTie(char from, char to)
    {
        TieJumpPoint* jumpPoint = voltaCodaJumpPoint(from, to);
        ASSERT_TRUE(jumpPoint) << from << " -> " << to;
        EXPECT_TRUE(jumpPoint->active()) << from << " -> " << to;

        Tie* tieBack = m_voltaCodaNotes.at(to)->tieBack();
        ASSERT_TRUE(tieBack) << to;
        EXPECT_TRUE(tieBack->isPartialTie()) << to;
        EXPECT_EQ(tieBack->jumpPoint(), jumpPoint) << from << " -> " << to;
    }

    //! Expects the tie from one note across a jump to another, whose own incoming tie is a full tie from the note before it
    void expectSharedJumpTie(char from, char to, char fullTieFrom)
    {
        TieJumpPoint* jumpPoint = voltaCodaJumpPoint(from, to);
        ASSERT_TRUE(jumpPoint) << from << " -> " << to;
        EXPECT_TRUE(jumpPoint->active()) << from << " -> " << to;

        Tie* tieBack = m_voltaCodaNotes.at(to)->tieBack();
        ASSERT_TRUE(tieBack) << to;
        EXPECT_FALSE(tieBack->isPartialTie()) << to;
        EXPECT_EQ(tieBack->startNote(), m_voltaCodaNotes.at(fullTieFrom)) << to;
        EXPECT_EQ(tieBack->jumpPoint(), jumpPoint) << from << " -> " << to;
    }

    //! Ties only 3 -> 2 across the D.S., so note 2 has just the incoming partial tie.
    //! Changing the pitch of either note should change both and keep the tie
    void testChangePitchWithPartialSegnoTie(size_t changedNoteNumber)
    {
        ASSERT_NO_FATAL_FAILURE(openSegnoScore(u"segno", 3));

        ASSERT_NO_FATAL_FAILURE(tieSegnoNote(3));

        Tie* incomingPartialTie = m_segnoNotes.at(1)->tieBack();
        ASSERT_TRUE(incomingPartialTie);
        ASSERT_TRUE(incomingPartialTie->isPartialTie());

        const int pitch = m_segnoNotes.at(0)->pitch();

        raiseSegnoNotePitch(changedNoteNumber);

        expectSegnoPitches({ pitch, pitch + 1, pitch + 1 });
        EXPECT_EQ(m_segnoNotes.at(1)->tieBack(), incomingPartialTie);

        TieJumpPoint* jumpPoint = segnoJumpPoint();
        ASSERT_TRUE(jumpPoint);
        EXPECT_TRUE(jumpPoint->active());
    }

private:
    MasterScore* m_masterScore = nullptr;
    Note* m_startNote = nullptr;
    std::vector<Note*> m_jumpPoints;
    std::vector<Note*> m_segnoNotes;
    std::map<char, Note*> m_voltaCodaNotes;
};

TEST_F(Engraving_PartialTieTests, repeatBarlines)
{
    const muse::io::path_t test("repeat_barlines");

    const Fraction startPointTick = Fraction(7, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(8, 4), Fraction(0, 4) };

    ASSERT_NO_FATAL_FAILURE(testPartialTies(test, startPointTick, jumpPoints));
}

TEST_F(Engraving_PartialTieTests, voltaCoda)
{
    const muse::io::path_t test("volta_coda");

    const Fraction startPointTick = Fraction(3, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(4, 4), Fraction(8, 4), Fraction(12, 4), Fraction(16, 4) };

    ASSERT_NO_FATAL_FAILURE(testPartialTies(test, startPointTick, jumpPoints));
}

TEST_F(Engraving_PartialTieTests, coda)
{
    const muse::io::path_t test("coda");

    const Fraction startPointTick = Fraction(3, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(4, 4), Fraction(8, 4) };

    ASSERT_NO_FATAL_FAILURE(testPartialTies(test, startPointTick, jumpPoints));
}

TEST_F(Engraving_PartialTieTests, segnoBefore)
{
    const muse::io::path_t test("segno");

    const Fraction startPointTick = Fraction(11, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(4, 4) };

    ASSERT_NO_FATAL_FAILURE(openScore(test, startPointTick, jumpPoints));

    // Add tie to 3,4.  Replace incoming partial tie at 4,4 with full tie
    testSegnoPartialTieFirst(Fraction(3, 4), Fraction(4, 4));
}

//---------------------------------------------------------
//   changePitchSharedSegno
//   Note 2 (after the segno) is tied from note 1 (before the segno) and across the D.S. from note 3.
//   Changing a pitch moves only its own chain of ties and breaks the tie 3 -> 2. See issue #35598
//---------------------------------------------------------

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoNote1)
{
    testChangePitchWithSharedSegnoTie(u"segno", 3, 1, { 75, 75, 74 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoNote2)
{
    testChangePitchWithSharedSegnoTie(u"segno", 3, 2, { 75, 75, 74 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoNote3)
{
    testChangePitchWithSharedSegnoTie(u"segno", 3, 3, { 74, 74, 75 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoWithFollowingNote1)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 1, { 75, 75, 74, 74 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoWithFollowingNote2)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 2, { 75, 75, 74, 74 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoWithFollowingNote3)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 3, { 74, 74, 75, 75 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoWithFollowingNote4)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 4, { 74, 74, 75, 75 });
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoTiedBeforeSegnoFirst1)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 1, { 75, 75, 74, 74 }, true);
}

TEST_F(Engraving_PartialTieTests, changePitchSharedSegnoTiedBeforeSegnoFirst3)
{
    testChangePitchWithSharedSegnoTie(u"segno_shared_destination", 4, 3, { 74, 74, 75, 75 }, true);
}

//---------------------------------------------------------
//   changePitchBackSharedSegno
//   Changing the pitch back doesn't tie 3 -> 2 again, only the partial tie menu does
//---------------------------------------------------------

TEST_F(Engraving_PartialTieTests, changePitchBackSharedSegnoNote1)
{
    testChangePitchBackKeepsSegnoTieBroken(1);
}

TEST_F(Engraving_PartialTieTests, changePitchBackSharedSegnoNote2)
{
    testChangePitchBackKeepsSegnoTieBroken(2);
}

TEST_F(Engraving_PartialTieTests, changePitchBackSharedSegnoNote3)
{
    testChangePitchBackKeepsSegnoTieBroken(3);
}

TEST_F(Engraving_PartialTieTests, changePitchBackSharedSegnoNote4)
{
    testChangePitchBackKeepsSegnoTieBroken(4);
}

//! Deleting the tie 1 -> 2 and adding it again doesn't tie 3 -> 2 again either
TEST_F(Engraving_PartialTieTests, retieSharedSegnoKeepsTieBroken)
{
    testRetieKeepsSegnoTieBroken();
}

//! A chain of partial ties across two jumps: D.S. al Coda back to the segno, then To Coda to the coda
TEST_F(Engraving_PartialTieTests, changePitchChainedJumpTies)
{
    testChangePitchChainedJumpTies();
}

//---------------------------------------------------------
//   segnoVoltaCoda
//   See openSegnoVoltaCodaScore for the score
//---------------------------------------------------------

//! X -> S across the D.S. when R -> S is already tied
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaTieAcrossDSAfterFullTie)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('R'));
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('X'));

    expectSharedJumpTie('X', 'S', 'R');
}

//! X -> S across the D.S., then R -> S
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaTieAcrossDSBeforeFullTie)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('X'));
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('R'));

    expectSharedJumpTie('X', 'S', 'R');

    // Changing the pitch of X breaks X -> S and changes nothing else
    raiseVoltaCodaNotePitch('X');

    const int pitch = voltaCodaNote('R')->pitch();

    EXPECT_EQ(voltaCodaNote('X')->pitch(), pitch + 1);
    EXPECT_EQ(voltaCodaNote('S')->pitch(), pitch);

    TieJumpPoint* jumpPoint = voltaCodaJumpPoint('X', 'S');
    EXPECT_TRUE(!jumpPoint || !jumpPoint->active());
}

//! X -> S across the D.S., then R -> S, then untie R -> S with the tie command: X -> S keeps going with a partial tie
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaUntieFullTieKeepsTieAcrossDS)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('X'));
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('R'));

    EXPECT_FALSE(runTieCommandOnVoltaCodaNote('R'));
    EXPECT_FALSE(voltaCodaNote('R')->tieFor());
    ASSERT_NO_FATAL_FAILURE(expectPartialJumpTie('X', 'S'));

    undoVoltaCodaEdit();
    ASSERT_NO_FATAL_FAILURE(expectSharedJumpTie('X', 'S', 'R'));

    redoVoltaCodaEdit();
    EXPECT_FALSE(voltaCodaNote('R')->tieFor());
    ASSERT_NO_FATAL_FAILURE(expectPartialJumpTie('X', 'S'));
}

//! The same, deleting R -> S instead
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaDeleteFullTieKeepsTieAcrossDS)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('X'));
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('R'));

    ASSERT_NO_FATAL_FAILURE(deleteVoltaCodaTie('R'));
    EXPECT_FALSE(voltaCodaNote('R')->tieFor());
    ASSERT_NO_FATAL_FAILURE(expectPartialJumpTie('X', 'S'));

    undoVoltaCodaEdit();
    ASSERT_NO_FATAL_FAILURE(expectSharedJumpTie('X', 'S', 'R'));

    redoVoltaCodaEdit();
    EXPECT_FALSE(voltaCodaNote('R')->tieFor());
    ASSERT_NO_FATAL_FAILURE(expectPartialJumpTie('X', 'S'));
}

//! Y -> Z when S -> Z is already tied across the To Coda keeps S -> Z
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaFullTieAfterTieAcrossToCoda)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());
    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('S'));

    TieJumpPoint* jumpPoint = voltaCodaJumpPoint('S', 'Z');
    ASSERT_TRUE(jumpPoint);
    ASSERT_TRUE(jumpPoint->active());

    ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote('Y'));

    expectSharedJumpTie('S', 'Z', 'Y');
}

//! Tie every note from R to Y with the tie command, then remove the tie from R again. Ties around the repeat and
//! across the D.S. form a cycle (R -> S -> U -> V -> R), which used to make finding the tied notes recurse forever
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaUntieFirstNoteAfterTyingAll)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());

    for (char name : std::string("RSUVWXY")) {
        ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote(name));
    }

    ASSERT_NO_FATAL_FAILURE(expectVoltaCodaTiedNotesFound());

    EXPECT_FALSE(runTieCommandOnVoltaCodaNote('R'));
    EXPECT_FALSE(voltaCodaNote('R')->tieFor());

    // X -> S across the D.S., which R -> S stood in for, keeps going
    ASSERT_NO_FATAL_FAILURE(expectPartialJumpTie('X', 'S'));

    ASSERT_NO_FATAL_FAILURE(expectVoltaCodaTiedNotesFound());
}

//! Tie everything except R -> S and W -> X, then add W -> X with the tie command. This used to recurse forever too
TEST_F(Engraving_PartialTieTests, segnoVoltaCodaTieWToXAfterTyingAllOthers)
{
    ASSERT_NO_FATAL_FAILURE(openSegnoVoltaCodaScore());

    for (char name : std::string("SUVXY")) {
        ASSERT_NO_FATAL_FAILURE(tieVoltaCodaNote(name));
    }

    ASSERT_NO_FATAL_FAILURE(expectVoltaCodaTiedNotesFound());

    ASSERT_TRUE(runTieCommandOnVoltaCodaNote('W'));
    ASSERT_TRUE(voltaCodaNote('X')->tieBack());
    EXPECT_EQ(voltaCodaNote('X')->tieBack()->startNote(), voltaCodaNote('W'));

    ASSERT_NO_FATAL_FAILURE(expectVoltaCodaTiedNotesFound());
}

//---------------------------------------------------------
//   changePitchPartialSegno
//   Note 2 (after the segno) is tied only across the D.S. from note 3, so both change pitch together
//---------------------------------------------------------

TEST_F(Engraving_PartialTieTests, changePitchPartialSegnoNote2)
{
    testChangePitchWithPartialSegnoTie(2);
}

TEST_F(Engraving_PartialTieTests, changePitchPartialSegnoNote3)
{
    testChangePitchWithPartialSegnoTie(3);
}

TEST_F(Engraving_PartialTieTests, segnoAfter)
{
    const muse::io::path_t test("segno");

    const Fraction startPointTick = Fraction(11, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(4, 4) };

    ASSERT_NO_FATAL_FAILURE(openScore(test, startPointTick, jumpPoints));

    testSegnoPartialTieAfter(Fraction(3, 4));
}

TEST_F(Engraving_PartialTieTests, copyPartialTiesAndSlurs)
{
    Score* score = ScoreRW::readScore(PARTIALTIE_DATA_DIR + "copyPastePartials.mscx");
    ASSERT_TRUE(score);
    Measure* m1 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);
    Measure* m4 = m3->nextMeasure();
    ASSERT_TRUE(m4);
    // Copy staff 0, m1

    score->select(m1, SelectType::SINGLE, 0);
    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    QByteArray ba = score->selection().mimeData().toQByteArray();
    mimeData->setData(mimeType, ba);

    // Paste staff 1, m1
    ASSERT_TRUE(m1->first(SegmentType::ChordRest)->element(4));
    score->select(m1->first(SegmentType::ChordRest)->element(4));
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copyPastePartials01.mscx",
                                            PARTIALTIE_DATA_DIR + "copyPastePartials01-ref.mscx"));

    // Paste staff 0, m3
    ASSERT_TRUE(m3->first(SegmentType::ChordRest)->element(0));
    score->select(m3->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copyPastePartials02.mscx",
                                            PARTIALTIE_DATA_DIR + "copyPastePartials02-ref.mscx"));

    // Paste staff 0, m4
    ASSERT_TRUE(m4->first(SegmentType::ChordRest)->element(0));
    score->select(m4->first(SegmentType::ChordRest)->element(0));
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copyPastePartials03.mscx",
                                            PARTIALTIE_DATA_DIR + "copyPastePartials03-ref.mscx"));

    // Paste staff 1, m4
    ASSERT_TRUE(m4->first(SegmentType::ChordRest)->element(4));
    score->select(m4->first(SegmentType::ChordRest)->element(4));
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "copyPastePartials04.mscx",
                                            PARTIALTIE_DATA_DIR + "copyPastePartials04-ref.mscx"));
}

TEST_F(Engraving_PartialTieTests, partialTieListSelection)
{
    // Test list selection of non-adjacent notes
    const muse::io::path_t test("partialTieList");

    const Fraction startPointTick = Fraction(2, 4);
    const Fraction secondTieNoteTick = Fraction(5, 4);
    const std::vector<Fraction> jumpPoints = { Fraction(5, 4), Fraction(2, 1) };

    ASSERT_NO_FATAL_FAILURE(testPartialTieListSelection(test, startPointTick, secondTieNoteTick, jumpPoints));
}

TEST_F(Engraving_PartialTieTests, toggleTiePartialThenRestore)
{
    const muse::io::path_t test("toggle_delete");

    Score* score = ScoreRW::readScore(PARTIALTIE_DATA_DIR + test + ".mscx");
    ASSERT_TRUE(score);

    const Fraction tieFromTick = Fraction(3, 4);
    const Fraction tieToTick = Fraction(4, 4);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Segment* tieFromSegment = m1->findSegment(SegmentType::ChordRest, tieFromTick);
    ASSERT_TRUE(tieFromSegment);
    Segment* tieToSegment = m2->findSegment(SegmentType::ChordRest, tieToTick);
    ASSERT_TRUE(tieToSegment);

    const int pitchC = 42;

    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    score->inputState().setTrack(0);
    score->inputState().setSegment(tieToSegment);
    score->inputState().setDuration(DurationType::V_WHOLE);
    score->inputState().setNoteEntryMode(true);

    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, pitchC, false, false);
    score->endCmd();

    Chord* tieToChord = m2->findChord(Fraction(4, 4), 0);
    Note* tieToNote = tieToChord ? tieToChord->upNote() : nullptr;
    ASSERT_TRUE(tieToChord);
    ASSERT_TRUE(tieToNote);

    Chord* tieFromChord = toChord(tieFromSegment->element(0));
    Note* tieFromNote = tieFromChord ? tieFromChord->upNote() : nullptr;
    ASSERT_TRUE(tieFromNote);

    // Toggle tie at 4/4
    score->select(tieFromNote);
    EditTie::cmdToggleTie(score); // calls startCmd/endCmd internally

    // Clear the second measure

    score->select(m2, SelectType::SINGLE, 0);
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    score->cmdDeleteSelection();
    score->endCmd();

    // Verify the tie is now partial
    Tie* tie = tieFromNote->tieFor();
    ASSERT_TRUE(tie);
    EXPECT_TRUE(tie->isPartialTie());

    // Undo
    score->undoRedo(true, nullptr); // undo clear
    score->undoRedo(true, nullptr); // undo toggle tie
    score->undoRedo(true, nullptr); // undo add note

    tieToSegment = m2->findSegment(SegmentType::ChordRest, tieToTick);
    ASSERT_TRUE(tieToSegment);

    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    score->inputState().setTrack(0);
    score->inputState().setSegment(tieToSegment);
    score->inputState().setDuration(DurationType::V_WHOLE);
    score->inputState().setNoteEntryMode(true);

    NoteInput::addPitch(score->transactionManager()->currentOrDummyTransaction(), score, pitchC, false, false);
    score->endCmd();

    Chord* newTieToChord = m2->findChord(Fraction(4, 4), 0);
    Note* newTieToNote = newTieToChord ? newTieToChord->upNote() : nullptr;
    ASSERT_TRUE(newTieToChord);
    ASSERT_TRUE(newTieToNote);

    // Toggle tie again at 4/4
    score->select(tieFromNote);
    EditTie::cmdToggleTie(score); // calls startCmd/endCmd internally

    // Verify the tie is now full
    Tie* newTie = tieFromNote->tieFor();
    ASSERT_TRUE(newTie);
    EXPECT_FALSE(newTie->isPartialTie());
    EXPECT_EQ(newTie->endNote(), newTieToNote);
}

static void deleteScoreWithPartialTies(const muse::io::path_t& fileName)
{
    // Load score
    Score* score = ScoreRW::readScore(PARTIALTIE_DATA_DIR + fileName + ".mscx");
    ASSERT_TRUE(score);

    // Make sure there are some measures to delete
    Measure* firstMeasure = score->firstMeasure();
    ASSERT_TRUE(firstMeasure);
    Measure* lastMeasure = score->lastMeasure();
    ASSERT_TRUE(lastMeasure);
    EXPECT_NE(firstMeasure, lastMeasure);

    // Select all measures
    score->select(firstMeasure, SelectType::RANGE, 0);
    score->select(lastMeasure, SelectType::RANGE, score->nstaves() - 1);

    // Delete selected measures
    score->startCmd(TranslatableString::untranslatable("Partial tie tests"));
    score->cmdDeleteSelection();
    score->endCmd();
}

TEST_F(Engraving_PartialTieTests, deleteAllMeasures)
{
    const muse::io::path_t test1("delete_measure_test1");
    const muse::io::path_t test2("delete_measure_test2");

    deleteScoreWithPartialTies(test1);
    deleteScoreWithPartialTies(test2);
}

TEST_F(Engraving_PartialTieTests, copyPasteRemoveInvalidPartialTies)
{
    Score* score = ScoreRW::readScore(PARTIALTIE_DATA_DIR + "copyPastePartials05.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);
    Measure* m2 = m1->nextMeasure();
    ASSERT_TRUE(m2);
    Measure* m3 = m2->nextMeasure();
    ASSERT_TRUE(m3);
    Measure* m4 = m3->nextMeasure();
    ASSERT_TRUE(m4);

    // Select measures 1 and 2
    score->select(m1, SelectType::RANGE, 0);
    score->select(m2, SelectType::RANGE, 0);

    EXPECT_TRUE(score->selection().canCopy());
    String mimeType = score->selection().mimeType();
    EXPECT_TRUE(!mimeType.isEmpty());
    QMimeData* mimeData = new QMimeData;
    QByteArray ba = score->selection().mimeData().toQByteArray();
    mimeData->setData(mimeType, ba);

    // Paste at measure 4
    ASSERT_TRUE(m4->first(SegmentType::ChordRest)->element(0));
    score->select(m4->first(SegmentType::ChordRest)->element(0));
    score->transactionManager()->transaction(TranslatableString::untranslatable("Partial tie tests"), [&](Transaction& tx) {
        QMimeDataAdapter ma(mimeData);
        Paste::paste(tx, score, &ma, 0);
    });
    score->doLayout();

    // Measure 4 beat 1 — no ties expected
    const Fraction tick1 = Fraction(3, 1);
    Segment* seg1 = score->tick2segment(tick1, false, SegmentType::ChordRest);
    ASSERT_TRUE(seg1);
    ASSERT_TRUE(seg1->element(0));
    ASSERT_TRUE(seg1->element(0)->isChord());
    Note* note1 = toChord(seg1->element(0))->upNote();
    ASSERT_TRUE(note1);
    EXPECT_FALSE(note1->tieBack());
    EXPECT_FALSE(note1->tieFor());

    // Measure 5 beat 4 — no ties expected
    const Fraction tick2 = Fraction(19, 4);
    Segment* seg2 = score->tick2segment(tick2, false, SegmentType::ChordRest);
    ASSERT_TRUE(seg2);
    ASSERT_TRUE(seg2->element(0));
    ASSERT_TRUE(seg2->element(0)->isChord());
    Note* note2 = toChord(seg2->element(0))->upNote();
    ASSERT_TRUE(note2);
    EXPECT_FALSE(note2->tieBack());
    EXPECT_FALSE(note2->tieFor());

    delete score;
}
