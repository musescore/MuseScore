/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

#include "engraving/dom/accidental.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/timesig.h"

#include "engraving/editing/editparentheses.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const String PAREN_DATA(u"paren_data/");

class Engraving_ParenthesesTests : public ::testing::Test
{
protected:
    static void toggleSingleNoteParen(MasterScore* score, Note* note)
    {
        score->select(note);

        score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses tests"), [&](Transaction& tx) {
            EditParentheses::toggleParentheses(tx, score);
        });
    }

    static void toggleMultipleNoteParen(MasterScore* score, std::vector<Note*>& notes)
    {
        std::vector<EngravingItem*> items(notes.begin(), notes.end());
        score->select(items, SelectType::ADD);

        score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses tests"), [&](Transaction& tx) {
            EditParentheses::toggleParentheses(tx, score);
        });
    }

    static MasterScore* loadScore(const muse::io::path_t& filename)
    {
        MasterScore* score = ScoreRW::readScore(PAREN_DATA + filename);
        return score;
    }

    static Chord* findChordInMeasure(Measure* m, Fraction time, staff_idx_t staff)
    {
        Chord* chord = m->findChord(time, staff);
        return chord;
    }

    static void checkChordHasNoParens(Chord* chord)
    {
        EXPECT_TRUE(chord->noteParentheses().empty());
    }

    static void checkChordHasParens(Chord* chord, size_t count)
    {
        EXPECT_EQ(chord->noteParentheses().size(), count);
    }

    static void checkAllNotesHaveParenInfo(const std::vector<Note*>& notes)
    {
        for (const Note* note : notes) {
            EXPECT_TRUE(note->parenthesisInfo());
        }
    }

    static void checkNoNotesHaveParenInfo(const std::vector<Note*>& notes)
    {
        for (const Note* note : notes) {
            EXPECT_FALSE(note->parenthesisInfo());
        }
    }

    static void undoAndCheckRemoved(MasterScore* score, Chord* chord)
    {
        score->undoRedo(true, 0);
        checkChordHasNoParens(chord);
    }

    static void undoAndCheckRemovedLinked(MasterScore* score, Chord* chordStd, Chord* chordTab)
    {
        score->undoRedo(true, 0);
        checkChordHasNoParens(chordStd);
        checkChordHasNoParens(chordTab);
    }

    static void checkParenGroupsSplit(Chord* chord)
    {
        Note* n0 = chord->notes().at(0);
        Note* n1 = chord->notes().at(1);
        Note* n3 = chord->notes().at(3);
        Note* n4 = chord->notes().at(4);

        EXPECT_TRUE(n0->parenthesisInfo() == n1->parenthesisInfo());
        EXPECT_TRUE(n3->parenthesisInfo() == n4->parenthesisInfo());
        EXPECT_FALSE(n0->parenthesisInfo() == n4->parenthesisInfo());
    }
};

TEST_F(Engraving_ParenthesesTests, addParen)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    // Find note
    Measure* m1 = score->firstMeasure();
    Chord* singleNoteChord = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(singleNoteChord);
    ASSERT_FALSE(singleNoteChord->notes().empty());
    Note* note = singleNoteChord->notes().front();
    ASSERT_TRUE(note);

    checkChordHasNoParens(singleNoteChord);

    // Toggle parentheses
    toggleSingleNoteParen(score, note);

    checkChordHasParens(singleNoteChord, 1);

    // Check that paren info has been created
    ASSERT_TRUE(note->parenthesisInfo());

    undoAndCheckRemoved(score, singleNoteChord);

    // Check that paren info has been removed
    EXPECT_FALSE(note->parenthesisInfo());
}

TEST_F(Engraving_ParenthesesTests, addParenLinkedStaff)
{
    MasterScore* score = loadScore("linked_staff.mscx");
    ASSERT_TRUE(score);

    // Find notes
    Measure* m1 = score->firstMeasure();
    Chord* singleNoteChordStd = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(singleNoteChordStd);
    ASSERT_FALSE(singleNoteChordStd->notes().empty());
    Chord* singleNoteChordTab = findChordInMeasure(m1, Fraction(0, 1), 4);
    ASSERT_TRUE(singleNoteChordTab);
    Note* noteStd = singleNoteChordStd->notes().front();
    ASSERT_TRUE(noteStd);
    Note* noteTab = singleNoteChordTab->notes().front();
    ASSERT_TRUE(noteTab);

    checkChordHasNoParens(singleNoteChordStd);

    toggleSingleNoteParen(score, noteStd);

    checkChordHasParens(singleNoteChordStd, 1);
    checkChordHasParens(singleNoteChordTab, 1);

    ASSERT_TRUE(noteStd->parenthesisInfo());
    ASSERT_TRUE(noteTab->parenthesisInfo());

    EXPECT_TRUE(noteStd->parenthesisInfo()->leftParen()->isLinked(noteTab->parenthesisInfo()->leftParen()));
    EXPECT_TRUE(noteStd->parenthesisInfo()->rightParen()->isLinked(noteTab->parenthesisInfo()->rightParen()));

    undoAndCheckRemovedLinked(score, singleNoteChordStd, singleNoteChordTab);

    // Check that paren info has been removed
    EXPECT_FALSE(noteStd->parenthesisInfo());
    EXPECT_FALSE(noteTab->parenthesisInfo());
}

TEST_F(Engraving_ParenthesesTests, addParensManyNotes)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    // Find note
    Measure* m2 = score->firstMeasure()->nextMeasure();
    Chord* chord = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(chord);
    checkChordHasNoParens(chord);

    // Toggle parentheses
    toggleMultipleNoteParen(score, chord->notes());

    checkChordHasParens(chord, 1);

    // Check that paren info has been created
    checkAllNotesHaveParenInfo(chord->notes());

    undoAndCheckRemoved(score, chord);

    // Check that paren info has been removed
    checkNoNotesHaveParenInfo(chord->notes());
}

TEST_F(Engraving_ParenthesesTests, removeParensBottomNotes)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    // Find chord in second measure
    Measure* m2 = score->firstMeasure()->nextMeasure();
    Chord* chord = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(chord);
    checkChordHasNoParens(chord);

    // Toggle parentheses for all notes
    toggleMultipleNoteParen(score, chord->notes());
    checkChordHasParens(chord, 1);
    checkAllNotesHaveParenInfo(chord->notes());

    // Remove parentheses from bottom 2 notes
    std::vector<Note*> notes = chord->notes();
    std::vector<EngravingItem*> bottomNotes{ notes.at(notes.size() - 2), notes.at(notes.size() - 1) };
    score->select(bottomNotes, SelectType::ADD);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses tests remove bottom notes"),
                                             [&](Transaction& tx) {
        EditParentheses::removeParenthesesFromNotes(tx, score);
    });

    // Assert that these 2 notes have no paren info
    EXPECT_FALSE(notes.at(notes.size() - 2)->parenthesisInfo());
    EXPECT_FALSE(notes.at(notes.size() - 1)->parenthesisInfo());
}

TEST_F(Engraving_ParenthesesTests, addParensManyNotesLinkedStaff)
{
    MasterScore* score = loadScore("linked_staff.mscx");
    ASSERT_TRUE(score);

    // Find note
    Measure* m2 = score->firstMeasure()->nextMeasure();
    Chord* chordStd = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(chordStd);
    checkChordHasNoParens(chordStd);
    Chord* chordTab = findChordInMeasure(m2, Fraction(1, 1), 4);
    ASSERT_TRUE(chordTab);
    checkChordHasNoParens(chordTab);

    // Toggle parentheses
    toggleMultipleNoteParen(score, chordStd->notes());

    checkChordHasParens(chordStd, 1);
    checkChordHasParens(chordTab, 1);

    // Check that paren info has been created
    checkAllNotesHaveParenInfo(chordStd->notes());
    checkAllNotesHaveParenInfo(chordTab->notes());

    undoAndCheckRemovedLinked(score, chordStd, chordTab);

    // Check that paren info has been removed
    checkNoNotesHaveParenInfo(chordStd->notes());
    checkNoNotesHaveParenInfo(chordTab->notes());
}

TEST_F(Engraving_ParenthesesTests, breakParenGroup)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    // Find note
    Measure* m2 = score->firstMeasure()->nextMeasure();
    Chord* chord = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(chord);
    checkChordHasNoParens(chord);

    // Toggle parentheses
    toggleMultipleNoteParen(score, chord->notes());

    checkChordHasParens(chord, 1);

    Note* middleNote = chord->notes().at(2);

    // Break parenthesis group in the middle
    toggleSingleNoteParen(score, middleNote);

    checkChordHasParens(chord, 2);
    EXPECT_FALSE(middleNote->parenthesisInfo());

    Note* n0 = chord->notes().at(0);
    Note* n1 = chord->notes().at(1);
    Note* n3 = chord->notes().at(3);
    Note* n4 = chord->notes().at(4);

    EXPECT_TRUE(n0->parenthesisInfo() == n1->parenthesisInfo());
    EXPECT_TRUE(n3->parenthesisInfo() == n4->parenthesisInfo());
    EXPECT_FALSE(n0->parenthesisInfo() == n4->parenthesisInfo());

    // Undo, should have 1 parenthesis group again
    score->undoRedo(true, 0);

    checkChordHasParens(chord, 1);
    checkAllNotesHaveParenInfo(chord->notes());
}

TEST_F(Engraving_ParenthesesTests, breakParenGroupLinkedStaff)
{
    MasterScore* score = loadScore("linked_staff.mscx");
    ASSERT_TRUE(score);

    // Find chords
    Measure* m2 = score->firstMeasure()->nextMeasure();
    Chord* chordStd = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(chordStd);
    checkChordHasNoParens(chordStd);
    Chord* chordTab = findChordInMeasure(m2, Fraction(1, 1), 4);
    ASSERT_TRUE(chordTab);
    checkChordHasNoParens(chordTab);

    // Toggle parentheses for standard staff
    toggleMultipleNoteParen(score, chordStd->notes());

    checkChordHasParens(chordStd, 1);
    checkChordHasParens(chordTab, 1);

    // Check that paren info has been created for both staves
    checkAllNotesHaveParenInfo(chordStd->notes());
    checkAllNotesHaveParenInfo(chordTab->notes());

    Note* middleNoteStd = chordStd->notes().at(2);

    // Break parenthesis group in the middle of standard staff
    toggleSingleNoteParen(score, middleNoteStd);

    checkChordHasParens(chordStd, 2);
    checkChordHasParens(chordTab, 2);
    EXPECT_FALSE(middleNoteStd->parenthesisInfo());

    Note* middleNoteTab = chordTab->notes().at(2);
    EXPECT_FALSE(middleNoteTab->parenthesisInfo());

    checkParenGroupsSplit(chordStd);
    checkParenGroupsSplit(chordTab);

    // Undo, should have 1 parenthesis group again in both staves
    score->undoRedo(true, 0);

    checkChordHasParens(chordStd, 1);
    checkChordHasParens(chordTab, 1);
    checkAllNotesHaveParenInfo(chordStd->notes());
    checkAllNotesHaveParenInfo(chordTab->notes());
}

TEST_F(Engraving_ParenthesesTests, noteParenthesesAccessibleInfo)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* singleNoteChord = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(singleNoteChord);
    ASSERT_FALSE(singleNoteChord->notes().empty());
    Note* note = singleNoteChord->notes().front();
    ASSERT_TRUE(note);

    EXPECT_FALSE(note->hasParentheses());
    EXPECT_FALSE(note->screenReaderInfo().contains(u"in parentheses"));
    EXPECT_FALSE(note->accessibleInfo().contains(u"in parentheses"));

    toggleSingleNoteParen(score, note);

    EXPECT_TRUE(note->hasParentheses());
    EXPECT_TRUE(note->screenReaderInfo().contains(u"in parentheses"));
    EXPECT_TRUE(note->accessibleInfo().contains(u"in parentheses"));

    const NoteParenthesisInfo* singleInfo = note->parenthesisInfo();
    ASSERT_TRUE(singleInfo);
    ASSERT_TRUE(singleInfo->leftParen());
    EXPECT_EQ(singleInfo->leftParen()->screenReaderInfo(), u"Parentheses around note");

    // Toggle off removes parenthesis speech
    toggleSingleNoteParen(score, note);

    EXPECT_FALSE(note->hasParentheses());
    EXPECT_FALSE(note->screenReaderInfo().contains(u"in parentheses"));
    EXPECT_FALSE(note->accessibleInfo().contains(u"in parentheses"));

    // Multi-note chord parentheses report plural description
    Measure* m2 = m1->nextMeasure();
    Chord* multiChord = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(multiChord);
    ASSERT_GT(multiChord->notes().size(), 1u);

    toggleMultipleNoteParen(score, multiChord->notes());

    const NoteParenthesisInfo* multiInfo = multiChord->notes().front()->parenthesisInfo();
    ASSERT_TRUE(multiInfo);
    ASSERT_TRUE(multiInfo->leftParen());
    EXPECT_EQ(multiInfo->leftParen()->screenReaderInfo(), u"Parentheses around notes");

    delete score;
}

TEST_F(Engraving_ParenthesesTests, accidentalBracketAccessibleInfo)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chord = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    ASSERT_FALSE(chord->notes().empty());
    Note* note = chord->notes().front();
    ASSERT_TRUE(note);

    Accidental* acc = Factory::createAccidental(note);
    acc->setAccidentalType(AccidentalType::FLAT);
    acc->setTrack(note->track());
    note->add(acc);

    const String baseInfo = acc->screenReaderInfo();
    EXPECT_TRUE(baseInfo.contains(u"Accidental"));
    EXPECT_TRUE(baseInfo.contains(u"Flat"));
    EXPECT_FALSE(baseInfo.contains(u"parentheses"));
    EXPECT_FALSE(baseInfo.contains(u"brackets"));
    EXPECT_FALSE(baseInfo.contains(u"braces"));
    EXPECT_FALSE(note->screenReaderInfo().contains(u"in parentheses"));
    EXPECT_TRUE(note->accessibleExtraInfo().contains(baseInfo));

    acc->setBracket(AccidentalBracket::PARENTHESIS);
    EXPECT_EQ(acc->screenReaderInfo().toStdString(), (baseInfo + u" in parentheses").toStdString());
    EXPECT_FALSE(note->screenReaderInfo().contains(u"in parentheses"));
    EXPECT_TRUE(note->accessibleExtraInfo().contains(baseInfo + u" in parentheses"));

    acc->setBracket(AccidentalBracket::BRACKET);
    EXPECT_EQ(acc->screenReaderInfo().toStdString(), (baseInfo + u" in brackets").toStdString());
    EXPECT_TRUE(note->accessibleExtraInfo().contains(baseInfo + u" in brackets"));

    acc->setBracket(AccidentalBracket::BRACE);
    EXPECT_EQ(acc->screenReaderInfo().toStdString(), (baseInfo + u" in braces").toStdString());
    EXPECT_TRUE(note->accessibleExtraInfo().contains(baseInfo + u" in braces"));

    delete score;
}

TEST_F(Engraving_ParenthesesTests, elementParenthesesAccessibleInfo)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ASSERT_TRUE(m1);

    Chord* firstChord = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(firstChord);
    Segment* chordSeg = firstChord->segment();
    ASSERT_TRUE(chordSeg);

    // Harmony (chord symbol) parentheses are laid out and drawn
    Harmony* harmony = Factory::createHarmony(chordSeg);
    harmony->setTrack(0);
    chordSeg->add(harmony);
    harmony->setHarmony(u"Cmaj7");
    score->doLayout();
    EXPECT_FALSE(harmony->screenReaderInfo().contains(u"parenthes"));

    harmony->setHarmony(u"(Cmaj7)");
    score->doLayout();
    EXPECT_TRUE(harmony->screenReaderInfo().contains(u"in parentheses"));
    ASSERT_TRUE(harmony->leftParen());
    EXPECT_TRUE(harmony->leftParen()->screenReaderInfo().contains(u"around"));

    harmony->setHarmony(u"(Cmaj7");
    score->doLayout();
    EXPECT_TRUE(harmony->screenReaderInfo().contains(u"with opening parenthesis"));

    harmony->setHarmony(u"Cmaj7)");
    score->doLayout();
    EXPECT_TRUE(harmony->screenReaderInfo().contains(u"with closing parenthesis"));

    // Unrendered StaffText parentheses (e.g. Shift+9) must not be announced
    StaffText* staffText = Factory::createStaffText(chordSeg);
    staffText->setTrack(0);
    staffText->setXmlText(u"Allegro");
    chordSeg->add(staffText);
    score->doLayout();

    score->select(staffText);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses staff text test"), [&](Transaction& tx) {
        EditParentheses::toggleParentheses(tx, score);
    });
    ASSERT_TRUE(staffText->leftParen());
    ASSERT_TRUE(staffText->rightParen());
    EXPECT_TRUE(staffText->parenthesesInfo().empty());
    EXPECT_FALSE(staffText->screenReaderInfo().contains(u"parenthes"));

    // Non-courtesy HeaderClef does not lay out Parenthesis children either
    Segment* clefSeg = m1->findSegment(SegmentType::HeaderClef, Fraction(0, 1));
    ASSERT_TRUE(clefSeg);
    Clef* clef = toClef(clefSeg->element(0));
    ASSERT_TRUE(clef);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Parentheses clef test"), [&](Transaction&) {
        clef->setParenthesesMode(ParenthesesMode::BOTH);
    });
    ASSERT_TRUE(clef->leftParen());
    ASSERT_TRUE(clef->rightParen());
    EXPECT_TRUE(clef->parenthesesInfo().empty());
    EXPECT_FALSE(clef->screenReaderInfo().contains(u"parenthes"));

    // Laid-out repeat courtesy Clef / TimeSig parentheses are announced
    MasterScore* courtesyScore = ScoreRW::readScore("courtesy_changes_data/courtesy-changes.mscx");
    ASSERT_TRUE(courtesyScore);
    courtesyScore->startCmd(TranslatableString::untranslatable("Courtesy parens test"));
    courtesyScore->style().set(Sid::showCourtesiesRepeats, true);
    courtesyScore->style().set(Sid::useParensRepeatCourtesies, true);
    courtesyScore->endCmd();

    Measure* cm2 = toMeasure(courtesyScore->measure(2));
    ASSERT_TRUE(cm2);
    Segment* cm2ClefRepeat = cm2->findSegmentR(SegmentType::ClefRepeatAnnounce, cm2->ticks());
    Segment* cm2TsRepeat = cm2->findSegmentR(SegmentType::TimeSigRepeatAnnounce, cm2->ticks());
    ASSERT_TRUE(cm2ClefRepeat && cm2ClefRepeat->element(0));
    ASSERT_TRUE(cm2TsRepeat && cm2TsRepeat->element(0));
    EXPECT_TRUE(cm2ClefRepeat->element(0)->screenReaderInfo().contains(u"with opening parenthesis"));
    EXPECT_TRUE(cm2TsRepeat->element(0)->screenReaderInfo().contains(u"with closing parenthesis"));
    delete courtesyScore;

    // TimeSig::largeParentheses is also announced without duplication
    Segment* tsSeg = m1->findSegment(SegmentType::TimeSig, Fraction(0, 1));
    ASSERT_TRUE(tsSeg);
    TimeSig* ts = toTimeSig(tsSeg->element(0));
    ASSERT_TRUE(ts);

    EXPECT_FALSE(ts->screenReaderInfo().contains(u"in parentheses"));
    ts->setLargeParentheses(true);
    EXPECT_TRUE(ts->screenReaderInfo().contains(u"in parentheses"));

    delete score;
}

TEST_F(Engraving_ParenthesesTests, navigateNoteParentheses)
{
    MasterScore* score = loadScore("single_staff.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    Chord* chord = findChordInMeasure(m1, Fraction(0, 1), 0);
    ASSERT_TRUE(chord);
    ASSERT_FALSE(chord->notes().empty());
    Note* note = chord->notes().front();
    ASSERT_TRUE(note);

    // Record the element that follows this note before adding parentheses
    score->select(note);
    EngravingItem* elementAfterNote = score->nextElement();
    ASSERT_TRUE(elementAfterNote);
    ASSERT_NE(elementAfterNote, note);

    // Add parentheses to the single note
    toggleSingleNoteParen(score, note);
    const NoteParenthesisInfo* info = note->parenthesisInfo();
    ASSERT_TRUE(info);
    Parenthesis* leftParen = info->leftParen();
    Parenthesis* rightParen = info->rightParen();
    ASSERT_TRUE(leftParen);
    ASSERT_TRUE(rightParen);

    // Forward: note -> leftParen (single stop) -> elementAfterNote
    score->select(note);
    EXPECT_EQ(score->nextElement(), leftParen);

    score->select(leftParen);
    EXPECT_EQ(score->nextElement(), elementAfterNote);

    // Backward: elementAfterNote -> leftParen -> note
    score->select(elementAfterNote);
    EXPECT_EQ(score->prevElement(), leftParen);

    score->select(leftParen);
    EXPECT_EQ(score->prevElement(), note);

    // Clicking rightParen directly still navigates cleanly forward and backward
    score->select(rightParen);
    EXPECT_EQ(score->nextElement(), elementAfterNote);
    EXPECT_EQ(score->prevElement(), note);

    // Multi-group chord: split parentheses into 2 groups and verify forward/backward traversal
    Measure* m2 = m1->nextMeasure();
    Chord* multiChord = findChordInMeasure(m2, Fraction(1, 1), 0);
    ASSERT_TRUE(multiChord);
    ASSERT_GE(multiChord->notes().size(), 5u);

    toggleMultipleNoteParen(score, multiChord->notes());
    toggleSingleNoteParen(score, multiChord->notes().at(2));
    ASSERT_EQ(multiChord->noteParentheses().size(), 2u);

    Parenthesis* group0Paren = multiChord->noteParentheses().at(0)->leftParen();
    Parenthesis* group1Paren = multiChord->noteParentheses().at(1)->leftParen();
    ASSERT_TRUE(group0Paren);
    ASSERT_TRUE(group1Paren);

    Note* bottomNote = multiChord->notes().front();
    score->select(bottomNote);
    EXPECT_EQ(score->nextElement(), group0Paren);

    score->select(group0Paren);
    EXPECT_EQ(score->nextElement(), group1Paren);

    score->select(group1Paren);
    EngravingItem* afterMultiChord = score->nextElement();
    ASSERT_TRUE(afterMultiChord);
    EXPECT_NE(afterMultiChord, group1Paren);
    EXPECT_EQ(score->prevElement(), group0Paren);

    score->select(group0Paren);
    EXPECT_EQ(score->prevElement(), bottomNote);

    score->select(afterMultiChord);
    EXPECT_EQ(score->prevElement(), group1Paren);

    delete score;
}
