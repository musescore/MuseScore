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

#include "io/fileinfo.h"

#include "engraving/dom/beam.h"
#include "engraving/dom/breath.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/image.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurerepeat.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteline.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stem.h"

#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/editvisibility.h"
#include "engraving/editing/editvoice.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;

static const muse::io::path_t PARTS_DATA_DIR("parts_data/");

class Engraving_PartsTests : public ::testing::Test
{
public:
    void testPartCreation(const muse::io::path_t& test);
    void createLinkedStaff(MasterScore* score);

    MasterScore* doAddBreath();
    MasterScore* doRemoveBreath();
    MasterScore* doAddFingering();
    MasterScore* doRemoveFingering();
    MasterScore* doAddSymbol();
    MasterScore* doRemoveSymbol();
    MasterScore* doAddChordline();
    MasterScore* doRemoveChordline();
    MasterScore* doAddMeasureRepeat();
    MasterScore* doRemoveMeasureRepeat();
    MasterScore* doAddImage();
    MasterScore* doRemoveImage();
};

void Engraving_PartsTests::createLinkedStaff(MasterScore* masterScore)
{
    masterScore->startCmd(TranslatableString::untranslatable("Engraving parts tests"));
    Staff* sourceStaff = masterScore->staff(0);
    ASSERT_TRUE(sourceStaff);
    Staff* linkedStaff = Factory::createStaff(sourceStaff->part());
    linkedStaff->setPart(sourceStaff->part());
    masterScore->undoInsertStaff(linkedStaff, 1, false);
    Excerpt::cloneStaff(sourceStaff, linkedStaff);
    masterScore->endCmd();
    ASSERT_TRUE(masterScore->staff(1));
}

//---------------------------------------------------------
//   voicesExcerpt
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, voicesExcerpt)
{
    MasterScore* masterScore = ScoreRW::readScore(PARTS_DATA_DIR + "voices.mscx");
    ASSERT_TRUE(masterScore);

    //
    // create first part
    //
    std::vector<Part*> parts;

    parts.push_back(masterScore->parts().at(0));
    Score* nscore = masterScore->createScore();
    ASSERT_TRUE(nscore);

    Excerpt* ex = new Excerpt(masterScore);
    ex->setExcerptScore(nscore);
    nscore->setExcerpt(ex);
    masterScore->excerpts().push_back(ex);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);
    Excerpt::createExcerpt(ex);
    ex->setVoiceVisible(nscore->staff(0), 0, false);

    //nscore->setName(parts.front()->partName());

    //
    // create second part
    //
    parts.clear();
    parts.push_back(masterScore->parts().at(1));
    nscore = masterScore->createScore();
    ASSERT_TRUE(nscore);

    ex = new Excerpt(masterScore);
    ex->setExcerptScore(nscore);
    nscore->setExcerpt(ex);
    masterScore->excerpts().push_back(ex);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);
    Excerpt::createExcerpt(ex);
    ex->setVoiceVisible(nscore->staff(0), 0, false);
    ex->setVoiceVisible(nscore->staff(0), 1, false);
    ex->setVoiceVisible(nscore->staff(0), 2, false);

    //
    // create second part
    //
    parts.clear();
    parts.push_back(masterScore->parts().at(1));
    nscore = masterScore->createScore();
    ASSERT_TRUE(nscore);

    ex = new Excerpt(masterScore);
    ex->setExcerptScore(nscore);
    nscore->setExcerpt(ex);
    masterScore->excerpts().push_back(ex);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);
    Excerpt::createExcerpt(ex);
    ex->setVoiceVisible(nscore->staff(0), 1, false);
    ex->setVoiceVisible(nscore->staff(0), 2, false);
    ex->setVoiceVisible(nscore->staff(0), 3, false);

    //nscore->setName(parts.front()->partName());

    masterScore->setExcerptsChanged(true);

    EXPECT_TRUE(ScoreComp::saveCompareScore(masterScore, "voices.mscx", PARTS_DATA_DIR + "voices-ref.mscx"));

    delete masterScore;
}

//---------------------------------------------------------
//   testPartCreation
//---------------------------------------------------------

void Engraving_PartsTests::testPartCreation(const muse::io::path_t& test)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + test + ".mscx");
    ASSERT_TRUE(score);

    if (muse::io::FileInfo(ScoreRW::rootPath().appendingComponent(PARTS_DATA_DIR) + test + "-ref.mscx").exists()) {
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-1.mscx", PARTS_DATA_DIR + test + "-ref.mscx"));
    } else {
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-1.mscx", PARTS_DATA_DIR + test + ".mscx"));
    }

    TestUtils::createParts(score, 2);

    if (muse::io::FileInfo(ScoreRW::rootPath().appendingComponent(PARTS_DATA_DIR) + test + "-parts-ref.mscx").exists()) {
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-parts.mscx", PARTS_DATA_DIR + test + "-parts-ref.mscx"));
    } else {
        EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-parts.mscx", PARTS_DATA_DIR + test + "-parts.mscx"));
    }

    delete score;
}

//---------------------------------------------------------
//   testAppendMeasure
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, appendMeasure)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-all.mscx");
    ASSERT_TRUE(score);

    TestUtils::createParts(score, 2);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-all-appendmeasures-before.mscx"));

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, 0);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-all-appendmeasures.mscx", PARTS_DATA_DIR + "part-all-appendmeasures.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-all-uappendmeasures.mscx", "part-all-appendmeasures-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   testInsertMeasure
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, insertMeasure)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-all.mscx");
    ASSERT_TRUE(score);

    TestUtils::createParts(score, 2);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-all-insertmeasures-before.mscx"));

    Measure* m = score->firstMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->insertMeasure(tx, m);
    });

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-all-insertmeasures.mscx", PARTS_DATA_DIR + "part-all-insertmeasures.mscx"));

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-all-uinsertmeasures.mscx", "part-all-insertmeasures-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   styleScore
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, styleScore)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "partStyle.mscx");
    ASSERT_TRUE(score);

    TestUtils::createParts(score, 2);
    score->style().set(Sid::clefLeftMargin, 4.0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "partStyle-score-test.mscx", PARTS_DATA_DIR + "partStyle-score-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   styleScoreReload
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, styleScoreReload)
{
    MasterScore* partScore = ScoreRW::readScore(PARTS_DATA_DIR + "partStyle-score-reload.mscx");
    ASSERT_TRUE(partScore);

    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partStyle-score-reload-test.mscx",
                                            PARTS_DATA_DIR + "partStyle-score-reload-ref.mscx"));
    delete partScore;
}

#if 0
//---------------------------------------------------------
//   stylePartDefault
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, stylePartDefault)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "partStyle.mscx");
    ASSERT_TRUE(score);

    // TODO: set defaultStyleForParts
    MScore::_defaultStyleForParts = new MStyle();
    QFile f(PARTS_DATA_DIR + u"style_test.mss");
    EXPECT_TRUE(f.open(QIODevice::ReadOnly));
    MStyle* s = new MStyle(*defaultStyle());
    EXPECT_TRUE(s->load(&f));
    MScore::_defaultStyleForParts = s;
    createParts(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "partStyle-part-default-test.mscx",
                                            PARTS_DATA_DIR + "partStyle-part-default-ref.mscx"));
}

//---------------------------------------------------------
//   styleScoreDefault
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, styleScoreDefault)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "partStyle.mscx");
    ASSERT_TRUE(score);

    // TODO: set defaultStyle
    createParts(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "partStyle-score-default-test.mscx",
                                            PARTS_DATA_DIR + "partStyle-score-default-ref.mscx"));
}

#endif

//---------------------------------------------------------
//   test part creation
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPart1)
{
    testPartCreation("part-empty");
}

TEST_F(Engraving_PartsTests, createEmptyPart)
{
    String sourceFileName = u"part-empty";
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + sourceFileName + ".mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, sourceFileName + "-1.mscx", PARTS_DATA_DIR + sourceFileName + ".mscx"));

    TestUtils::createEmptyPart(score);

    // Check that measures have correct ticks set
    for (Excerpt* excerpt : score->excerpts()) {
        Score* excerptScore = excerpt->excerptScore();
        ASSERT_TRUE(excerptScore);
        for (MeasureBase* mb = excerptScore->first(); mb; mb = mb->next()) {
            if (mb->isMeasure()) {
                EXPECT_GT(mb->ticks(), Fraction(0, 1));
            }
            if (mb->prev()) {
                EXPECT_EQ(mb->prev()->endTick(), mb->tick());
            }
        }
    }
}

TEST_F(Engraving_PartsTests, createPart2)
{
    testPartCreation("part-all");
}

TEST_F(Engraving_PartsTests, createPart3)
{
    // second part has system text on empty chordrest segment
    testPartCreation("part-54346");
}

//---------------------------------------------------------
//    Breath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartBreath)
{
    testPartCreation("part-breath");
}

//---------------------------------------------------------
//    doAddBreath
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddBreath()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-breath-add-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->tick2segment(Fraction(1, 4));
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EditData dd(0);
    Breath* b = Factory::createBreath(score->dummy());
    b->setSymId(SymId::breathMarkComma);
    dd.dropElement = b;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        note->drop(tx, dd);
    }); // does layout

    return score;
}

//---------------------------------------------------------
//   addBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addBreath)
{
    MasterScore* score = doAddBreath();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-add.mscx", PARTS_DATA_DIR + "part-breath-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddBreath)
{
    MasterScore* score = doAddBreath();
    ASSERT_TRUE(score);

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-uadd.mscx", "part-breath-add-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddBreath)
{
    MasterScore* score = doAddBreath();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-breath-add-after.mscx"));

    score->undoRedo(true, 0);
    score->undoRedo(false, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-uradd.mscx", "part-breath-add-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveBreath
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveBreath()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-breath-add.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-breath-del-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->first()->next(SegmentType::Breath);
    Breath* b    = toBreath(s->element(0));

    score->select(b);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeBreath)
{
    MasterScore* score = doRemoveBreath();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-del.mscx", PARTS_DATA_DIR + "part-breath-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveBreath)
{
    MasterScore* score = doRemoveBreath();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-udel.mscx", "part-breath-del-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveBreath
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveBreath)
{
    MasterScore* score = doRemoveBreath();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-breath-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-breath-urdel.mscx", "part-breath-del-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   Fingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartFingering)
{
    testPartCreation("part-fingering");
}

//---------------------------------------------------------
//   doAddFingering
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddFingering()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-fingering-add-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->tick2segment(Fraction(1, 4));
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EditData dd(0);
    Fingering* b = Factory::createFingering(note);
    b->setXmlText("3");
    dd.dropElement = b;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        note->drop(tx, dd);
    }); // does layout
    return score;
}

//---------------------------------------------------------
//   addFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addFingering)
{
    MasterScore* score = doAddFingering();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-add.mscx", PARTS_DATA_DIR + "part-fingering-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddFingering)
{
    MasterScore* score = doAddFingering();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-uadd.mscx", "part-fingering-add-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddFingering)
{
    MasterScore* score = doAddFingering();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-fingering-add-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-uradd.mscx", "part-fingering-add-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveFingering
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveFingering()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-fingering-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-fingering-del-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->first()->next(SegmentType::ChordRest);
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EngravingItem* fingering = 0;
    for (EngravingItem* e : note->el()) {
        if (e->isFingering()) {
            fingering = e;
            break;
        }
    }
    score->select(fingering);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeFingering)
{
    MasterScore* score = doRemoveFingering();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-del.mscx", PARTS_DATA_DIR + "part-fingering-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveFingering)
{
    MasterScore* score = doRemoveFingering();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-udel.mscx", "part-fingering-del-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveFingering
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveFingering)
{
    MasterScore* score = doRemoveFingering();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-fingering-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-fingering-urdel.mscx", "part-fingering-del-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   Symbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartSymbol)
{
    testPartCreation("part-symbol");
}

//---------------------------------------------------------
//   doAddSymbol
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddSymbol()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-symbol-add-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->tick2segment(Fraction(1, 4));
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EditData dd(0);
    Symbol* b  = new Symbol(note);
    b->setSym(SymId::gClef);
    dd.dropElement = b;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        note->drop(tx, dd);
    }); // does layout
    return score;
}

//---------------------------------------------------------
//   addSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addSymbol)
{
    MasterScore* score = doAddSymbol();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-add.mscx", PARTS_DATA_DIR + "part-symbol-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddSymbol)
{
    MasterScore* score = doAddSymbol();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-uadd.mscx", "part-symbol-add-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddSymbol)
{
    MasterScore* score = doAddSymbol();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-symbol-add-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-uradd.mscx", "part-symbol-add-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveSymbol
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveSymbol()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-symbol-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-symbol-del-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->first()->next(SegmentType::ChordRest);
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EngravingItem* se = 0;
    for (EngravingItem* e : note->el()) {
        if (e->isSymbol()) {
            se = e;
            break;
        }
    }
    score->select(se);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeSymbol)
{
    MasterScore* score = doRemoveSymbol();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-del.mscx", PARTS_DATA_DIR + "part-symbol-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveSymbol)
{
    MasterScore* score = doRemoveSymbol();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-udel.mscx", "part-symbol-del-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveSymbol
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveSymbol)
{
    MasterScore* score = doRemoveSymbol();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-symbol-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-symbol-urdel.mscx", "part-symbol-del-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   Chordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartChordline)
{
    testPartCreation("part-chordline");
}

//---------------------------------------------------------
//   doAddChordline
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddChordline()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-chordline-add-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->tick2segment(Fraction(1, 4));
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EditData dd(0);
    ChordLine* b  = Factory::createChordLine(chord);
    b->setChordLineType(ChordLineType::FALL);
    dd.dropElement = b;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        note->drop(tx, dd);
    }); // does layout
    return score;
}

//---------------------------------------------------------
//   addChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addChordline)
{
    MasterScore* score = doAddChordline();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-add.mscx", PARTS_DATA_DIR + "part-chordline-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddChordline)
{
    MasterScore* score = doAddChordline();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-uadd.mscx", "part-chordline-add-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddChordline)
{
    MasterScore* score = doAddChordline();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-chordline-add-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-uradd.mscx", "part-chordline-add-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveChordline
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveChordline()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-chordline-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-chordline-del-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->first()->next(SegmentType::ChordRest);
    Chord* chord = toChord(s->element(0));

    EngravingItem* se = 0;
    for (EngravingItem* e : chord->el()) {
        if (e->isChordLine()) {
            se = e;
            break;
        }
    }
    score->select(se);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeChordline)
{
    MasterScore* score = doRemoveChordline();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-del.mscx", PARTS_DATA_DIR + "part-chordline-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveChordline)
{
    MasterScore* score = doRemoveChordline();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-udel.mscx", "part-chordline-del-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveChordline
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveChordline)
{
    MasterScore* score = doRemoveChordline();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-chordline-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-chordline-urdel.mscx", "part-chordline-del-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   MeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartMeasureRepeat)
{
    testPartCreation("part-measure-repeat");
}

//---------------------------------------------------------
//   doAddMeasureRepeat
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddMeasureRepeat()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-measure-repeat-add-before.mscx"));

    Measure* m = score->firstMeasure()->nextMeasure();

    score->startCmd(TranslatableString::untranslatable("Engraving parts tests"));
    EditMeasureRepeat::addMeasureRepeat(score->transactionManager()->currentOrDummyTransaction(), score, m, 4, 0); // test with 4-measure repeat in first staff
    score->setLayoutAll();
    score->endCmd();

    return score;
}

//---------------------------------------------------------
//   addMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addMeasureRepeat)
{
    MasterScore* score = doAddMeasureRepeat();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-add.mscx", PARTS_DATA_DIR + "part-measure-repeat-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddMeasureRepeat)
{
    MasterScore* score = doAddMeasureRepeat();
    ASSERT_TRUE(score);

    score->undoRedo(true, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-uadd.mscx", "part-measure-repeat-add-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddMeasureRepeat)
{
    MasterScore* score = doAddMeasureRepeat();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-measure-repeat-add-after.mscx"));

    score->undoRedo(true, 0);
    score->undoRedo(false, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-uradd.mscx", "part-measure-repeat-add-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveMeasureRepeat
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveMeasureRepeat()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-measure-repeat-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-measure-repeat-del-before.mscx"));

    Measure* m = score->firstMeasure()->nextMeasure()->nextMeasure();
    MeasureRepeat* mr = m->measureRepeatElement(0);
    score->select(mr);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeMeasureRepeat)
{
    MasterScore* score = doRemoveMeasureRepeat();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-del.mscx", PARTS_DATA_DIR + "part-measure-repeat-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveMeasureRepeat)
{
    MasterScore* score = doRemoveMeasureRepeat();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-udel.mscx", "part-measure-repeat-del-before.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveMeasureRepeat
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveMeasureRepeat)
{
    MasterScore* score = doRemoveMeasureRepeat();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-measure-repeat-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-measure-repeat-urdel.mscx", "part-measure-repeat-del-after.mscx",
                                            /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   Image
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartImage)
{
    testPartCreation("part-image");
}

//---------------------------------------------------------
//   doAddImage
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doAddImage()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-empty-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-image-add-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->tick2segment(Fraction(1, 4));
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EditData dd(0);
    Image* b = Factory::createImage(note);
    b->loadFromFile(PARTS_DATA_DIR + u"schnee.png");
    dd.dropElement = b;

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        note->drop(tx, dd);
    }); // does layout
    return score;
}

//---------------------------------------------------------
//   addImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addImage)
{
    MasterScore* score = doAddImage();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-add.mscx", PARTS_DATA_DIR + "part-image-add.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoAddImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoAddImage)
{
    MasterScore* score = doAddImage();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-uadd.mscx", "part-image-add-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoAddImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoAddImage)
{
    MasterScore* score = doAddImage();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-image-add-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-uradd.mscx", "part-image-add-after.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   doRemoveImage
//---------------------------------------------------------

MasterScore* Engraving_PartsTests::doRemoveImage()
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-image-parts.mscx");
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-image-del-before.mscx"));

    Measure* m   = score->firstMeasure();
    Segment* s   = m->first()->next(SegmentType::ChordRest);
    Chord* chord = toChord(s->element(0));
    Note* note   = chord->upNote();
    EngravingItem* fingering = 0;
    for (EngravingItem* e : note->el()) {
        if (e->isImage()) {
            fingering = e;
            break;
        }
    }
    score->select(fingering);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        score->cmdDeleteSelection(tx);
        score->setLayoutAll();
    });
    return score;
}

//---------------------------------------------------------
//   removeImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeImage)
{
    MasterScore* score = doRemoveImage();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-del.mscx", PARTS_DATA_DIR + "part-image-del.mscx"));
    delete score;
}

//---------------------------------------------------------
//   undoRemoveImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRemoveImage)
{
    MasterScore* score = doRemoveImage();
    ASSERT_TRUE(score);
    score->undoRedo(true, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-udel.mscx", "part-image-del-before.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   undoRedoRemoveImage
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, undoRedoRemoveImage)
{
    MasterScore* score = doRemoveImage();
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreRW::saveScore(score, "part-image-del-after.mscx"));
    score->undoRedo(true, 0);
    score->undoRedo(false, 0);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-image-urdel.mscx", "part-image-del-after.mscx", /*compareWithSavedFile*/ true));
    delete score;
}

//---------------------------------------------------------
//   Stemless
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, createPartStemless)
{
    testPartCreation("part-stemless");
}

TEST_F(Engraving_PartsTests, partExclusion)
{
    MasterScore* masterScore = ScoreRW::readScore(PARTS_DATA_DIR + "partExclusion.mscx");

    ASSERT_TRUE(masterScore);

    Score* partScore = TestUtils::createPart(masterScore);
    ASSERT_TRUE(partScore);

    ScoreRW::saveScore(masterScore, "partExclusion.mscx");
    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partExclusion-part-0.mscx", PARTS_DATA_DIR + "partExclusion-part-0.mscx"));

    // Collect the relevant items
    std::vector<EngravingItem*> itemsToExclude;
    for (MeasureBase* mb = masterScore->first(); mb; mb = mb->next()) {
        if (!mb->isMeasure()) {
            itemsToExclude.push_back(mb);
            continue;
        }
        for (Segment& segment : toMeasure(mb)->segments()) {
            EngravingItem* item = segment.element(0);
            if (item && item->isClef() && !item->generated()) {
                itemsToExclude.push_back(item);
            }
            for (EngravingItem* annotation : segment.annotations()) {
                if (annotation->isTextBase()) {
                    itemsToExclude.push_back(annotation);
                }
            }
        }
    }
    for (auto pair : masterScore->spanner()) {
        Spanner* spanner = pair.second;
        if (spanner && spanner->isOttava()) {
            itemsToExclude.push_back(spanner);
        }
    }

    // Invert exclusion property
    for (EngravingItem* item : itemsToExclude) {
        masterScore->select(item);
        bool exclude = item->getProperty(Pid::EXCLUDE_FROM_OTHER_PARTS).toBool();
        item->undoChangeProperty(Pid::EXCLUDE_FROM_OTHER_PARTS, !exclude);
    }

    // Excluded items are not in the part anymore and viceversa
    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partExclusion-part-1.mscx", PARTS_DATA_DIR + "partExclusion-part-1.mscx"));

    // Revert again and check it is equal to the initial file again
    for (EngravingItem* item : itemsToExclude) {
        masterScore->select(item);
        bool exclude = item->getProperty(Pid::EXCLUDE_FROM_OTHER_PARTS).toBool();
        item->undoChangeProperty(Pid::EXCLUDE_FROM_OTHER_PARTS, !exclude);
    }

    // Not applicable anymore because creating new elements creates new EIDs too
    //EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partExclusion-part-0.mscx", PARTS_DATA_DIR + "partExclusion-part-0.mscx"));
}

TEST_F(Engraving_PartsTests, partPropertyLinking)
{
    MasterScore* masterScore = ScoreRW::readScore(PARTS_DATA_DIR + "partPropertyLinking.mscx");

    ASSERT_TRUE(masterScore);

    Score* partScore = TestUtils::createPart(masterScore);
    ASSERT_TRUE(partScore);

    ScoreRW::saveScore(masterScore, "partPropertyLinking.mscx");
    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partPropertyLinking-part-0.mscx",
                                            PARTS_DATA_DIR + "partPropertyLinking-part-0.mscx"));

    Dynamic* dynamic = nullptr;
    Measure* measure = masterScore->firstMeasure();
    for (Segment& segment : measure->segments()) {
        for (EngravingItem* annotation : segment.annotations()) {
            if (annotation->isDynamic()) {
                dynamic = toDynamic(annotation);
                break;
            }
        }
    }
    Dynamic* testItem = toDynamic(dynamic->findLinkedInScore(partScore));
    ASSERT_TRUE(testItem);

    testItem->undoChangeProperty(Pid::PLACEMENT, PropertyValue::fromValue(PlacementV::ABOVE), PropertyFlags::NOSTYLE);
    testItem->undoChangeProperty(Pid::MUSICAL_SYMBOLS_SCALE, PropertyValue::fromValue(1.2), PropertyFlags::NOSTYLE);
    EXPECT_FALSE(testItem->isPositionLinkedToMaster());
    EXPECT_FALSE(testItem->isAppearanceLinkedToMaster());

    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partPropertyLinking-part-1.mscx",
                                            PARTS_DATA_DIR + "partPropertyLinking-part-1.mscx"));

    testItem->undoChangeProperty(Pid::POSITION_LINKED_TO_MASTER, true, PropertyFlags::NOSTYLE);
    testItem->undoChangeProperty(Pid::APPEARANCE_LINKED_TO_MASTER, true, PropertyFlags::NOSTYLE);
    EXPECT_TRUE(ScoreComp::saveCompareScore(partScore, "partPropertyLinking-part-0.mscx",
                                            PARTS_DATA_DIR + "partPropertyLinking-part-0.mscx"));
}

TEST_F(Engraving_PartsTests, partSpanners)
{
    testPartCreation("part-spanners");
}

TEST_F(Engraving_PartsTests, partTies) {
    const String test = u"linked-ties";
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + test + ".mscx");
    ASSERT_TRUE(score);
    createLinkedStaff(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-1.mscx", PARTS_DATA_DIR + test + "-1.mscx"));
    TestUtils::createPart(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, test + "-parts.mscx", PARTS_DATA_DIR + test + "-parts.mscx"));
    delete score;
}

TEST_F(Engraving_PartsTests, partVisibleTracks) {
    Score* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-visible-tracks.mscx");
    ASSERT_TRUE(score);

    Score* part = nullptr;
    for (Score* s : score->scoreList()) {
        if (!s->isMaster()) {
            part = s;
            break;
        }
    }
    ASSERT_TRUE(part);
    Measure* m = part->firstMeasure();
    ASSERT_TRUE(m);
    Chord* c = m->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(c);
    Note* n = c->downNote();
    ASSERT_TRUE(n);

    part->startCmd(TranslatableString::untranslatable("Engraving parts tests"));
    part->select(n);
    EditVoice::changeSelectedElementsVoice(part->transactionManager()->currentOrDummyTransaction(), part, 1);
    part->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "part-visible-tracks-score.mscx",
                                            PARTS_DATA_DIR + "part-visible-tracks-score-ref.mscx"));

    EXPECT_TRUE(ScoreComp::saveCompareScore(part, "part-visible-tracks-part.mscx",
                                            PARTS_DATA_DIR + "part-visible-tracks-part-ref.mscx"));
}

TEST_F(Engraving_PartsTests, inputFromParts) {
    // Enter notes *in parts* and check that they are correctly cloned to the score.

    Score* score = ScoreRW::readScore(PARTS_DATA_DIR + "input-from-parts.mscz");
    ASSERT_TRUE(score);
    staff_idx_t fluteStaff = 0;
    staff_idx_t oboeStaff = 1;
    staff_idx_t clarinetStaff = 2;
    staff_idx_t bassoonStaff = 3;

    Score* flutePart = nullptr;
    Score* oboePart = nullptr;
    Score* clarinetPart = nullptr;
    Score* bassoonPart = nullptr;
    for (Score* part : score->scoreList()) {
        String partName = part->name();
        if (partName == u"Flute") {
            flutePart = part;
        } else if (partName == u"Oboe") {
            oboePart = part;
        } else if (partName == u"Clarinet in B♭") {
            clarinetPart = part;
        } else if (partName == u"Bassoon") {
            bassoonPart = part;
        }
    }
    ASSERT_TRUE(flutePart);
    ASSERT_TRUE(oboePart);
    ASSERT_TRUE(clarinetPart);
    ASSERT_TRUE(bassoonPart);

    track_idx_t voice = 3;
    Segment* partSegment = flutePart->firstMeasure()->findFirstR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(partSegment);
    flutePart->setNoteRest(partSegment, voice, NoteVal(60), Fraction(1, 1));
    Segment* scoreSegment = score->tick2segment(partSegment->tick(), true, SegmentType::ChordRest);
    ASSERT_TRUE(scoreSegment);
    Chord* chord = toChord(scoreSegment->element(staff2track(fluteStaff) + voice));
    ASSERT_TRUE(chord);

    voice = 2;
    partSegment = oboePart->firstMeasure()->nextMeasure()->findFirstR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(partSegment);
    oboePart->setNoteRest(partSegment, voice, NoteVal(60), Fraction(1, 1));
    scoreSegment = score->tick2segment(partSegment->tick(), true, SegmentType::ChordRest);
    ASSERT_TRUE(scoreSegment);
    chord = toChord(scoreSegment->element(staff2track(oboeStaff) + voice));
    ASSERT_TRUE(chord);

    voice = 1;
    partSegment = clarinetPart->firstMeasure()->nextMeasure()->nextMeasure()->findFirstR(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(partSegment);
    clarinetPart->setNoteRest(partSegment, voice, NoteVal(60), Fraction(1, 1));
    scoreSegment = score->tick2segment(partSegment->tick(), true, SegmentType::ChordRest);
    ASSERT_TRUE(scoreSegment);
    chord = toChord(scoreSegment->element(staff2track(clarinetStaff) + voice));
    ASSERT_TRUE(chord);

    voice = 0;
    partSegment = bassoonPart->firstMeasure()->nextMeasure()->nextMeasure()->nextMeasure()->findFirstR(SegmentType::ChordRest, Fraction(0,
                                                                                                                                        1));
    ASSERT_TRUE(partSegment);
    bassoonPart->setNoteRest(partSegment, voice, NoteVal(60), Fraction(1, 1));
    scoreSegment = score->tick2segment(partSegment->tick(), true, SegmentType::ChordRest);
    ASSERT_TRUE(scoreSegment);
    chord = toChord(scoreSegment->element(staff2track(bassoonStaff) + voice));
    ASSERT_TRUE(chord);
}

//---------------------------------------------------------
//   noteVisibilityBeams
//   stems and beams follow each score's own note visibility (#31928)
//---------------------------------------------------------

static std::vector<Chord*> firstMeasureChords(Score* score, track_idx_t track)
{
    std::vector<Chord*> chords;
    for (Segment* s = score->firstMeasure()->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        if (s->element(track) && s->element(track)->isChord()) {
            chords.push_back(toChord(s->element(track)));
        }
    }
    return chords;
}

static void setNoteVisibility(Score* score, track_idx_t track, bool visible)
{
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
        for (Chord* chord : firstMeasureChords(score, track)) {
            for (Note* note : chord->notes()) {
                EditVisibility::undoChangeVisible(tx, note, visible);
            }
        }
    });
}

static void expectBeamedChordsVisible(Score* score, track_idx_t track, bool visible)
{
    const std::vector<Chord*> chords = firstMeasureChords(score, track);
    ASSERT_EQ(chords.size(), 4u);
    for (const Chord* chord : chords) {
        EXPECT_EQ(chord->notes().front()->visible(), visible);
        ASSERT_TRUE(chord->stem());
        EXPECT_EQ(chord->stem()->visible(), visible);
        ASSERT_TRUE(chord->beam());
        EXPECT_EQ(chord->beam()->visible(), visible);
    }
}

TEST_F(Engraving_PartsTests, noteVisibilityBeams)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-visibility-beams.mscx");
    ASSERT_TRUE(score);
    Score* part = TestUtils::createPart(score);
    ASSERT_TRUE(part);

    // hide the notes in the score, then show them in the part
    setNoteVisibility(score, 0, false);
    setNoteVisibility(part, 0, true);
    expectBeamedChordsVisible(score, 0, false);
    expectBeamedChordsVisible(part, 0, true);

    // hiding them in the score again leaves the part's stems and beams visible
    setNoteVisibility(score, 0, false);
    expectBeamedChordsVisible(score, 0, false);
    expectBeamedChordsVisible(part, 0, true);

    delete score;
}

TEST_F(Engraving_PartsTests, noteVisibilityBeamsTwoParts)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-visibility-beams.mscx");
    ASSERT_TRUE(score);
    Score* part1 = TestUtils::createPart(score);
    Score* part2 = TestUtils::createPart(score);
    ASSERT_TRUE(part1 && part2);

    // showing the notes in one part leaves the other part alone
    setNoteVisibility(score, 0, false);
    setNoteVisibility(part1, 0, true);
    expectBeamedChordsVisible(score, 0, false);
    expectBeamedChordsVisible(part1, 0, true);
    expectBeamedChordsVisible(part2, 0, false);

    // and so does hiding them again
    setNoteVisibility(part2, 0, true);
    setNoteVisibility(part1, 0, false);
    expectBeamedChordsVisible(score, 0, false);
    expectBeamedChordsVisible(part1, 0, false);
    expectBeamedChordsVisible(part2, 0, true);

    delete score;
}

TEST_F(Engraving_PartsTests, noteVisibilityBeamsVoiceParts)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part-visibility-beams.mscx");
    ASSERT_TRUE(score);
    Score* voice1Part = TestUtils::createPart(score);
    Score* voice2Part = TestUtils::createPart(score);
    ASSERT_TRUE(voice1Part && voice2Part);

    // one part per voice
    score->startCmd(TranslatableString::untranslatable("Engraving parts tests"));
    score->excerpts().at(0)->setVoiceVisible(voice1Part->staff(0), 1, false);
    score->excerpts().at(1)->setVoiceVisible(voice2Part->staff(0), 0, false);
    score->endCmd();
    voice1Part->doLayout();
    voice2Part->doLayout();
    ASSERT_TRUE(firstMeasureChords(voice1Part, 1).empty());
    ASSERT_EQ(firstMeasureChords(voice2Part, 0).at(0)->notes().front()->pitch(), 67);

    // hide voice 2 in the score, then show it in its own part
    setNoteVisibility(score, 1, false);
    setNoteVisibility(voice2Part, 0, true);
    expectBeamedChordsVisible(score, 0, true);
    expectBeamedChordsVisible(score, 1, false);
    expectBeamedChordsVisible(voice1Part, 0, true);
    expectBeamedChordsVisible(voice2Part, 0, true);

    // hide voice 2 in the score again
    setNoteVisibility(score, 1, false);
    expectBeamedChordsVisible(score, 1, false);
    expectBeamedChordsVisible(voice2Part, 0, true);

    delete score;
}

//---------------------------------------------------------
//   staffStyles
//---------------------------------------------------------

#if 0
TEST_F(Engraving_PartsTests, staffStyles)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "part1.mscx");
    ASSERT_TRUE(score);

    //int numOfStaffTypes = score->staffTypes().count();
    createParts(score);
    // check the number of staff styles did not change
    //EXPECT_EQ(numOfStaffTypes, score->staffTypes().count());
    // modify a staff type
    int numOfLines = score->staffType(0)->lines() - 1;
    StaffType* newStaffType = score->staffType(0)->clone();
    newStaffType->setLines(numOfLines);
    score->addStaffType(0, newStaffType);
    // check the number of staff lines is correctly updated in root score and in parts
    EXPECT_EQ(score->staff(0)->lines(), numOfLines);
    Excerpt* part = score->excerpts().at(0);
    EXPECT_EQ(part->excerptScore()->staff(0)->lines(), numOfLines);
    part = score->excerpts().at(1);
    EXPECT_EQ(part->excerptScore()->staff(0)->lines(), numOfLines);
    delete score;
}

#endif

TEST_F(Engraving_PartsTests, noteLinePlacement)
{
    auto noteLines = [](Score* score) {
        std::vector<NoteLine*> lines;
        for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
            for (Segment& segment : measure->segments()) {
                for (EngravingItem* item : segment.elist()) {
                    if (!item || !item->isChord()) {
                        continue;
                    }
                    for (Note* note : toChord(item)->notes()) {
                        for (Spanner* spanner : note->spannerFor()) {
                            if (spanner->isNoteLine()) {
                                lines.push_back(toNoteLine(spanner));
                            }
                        }
                    }
                }
            }
        }
        return lines;
    };

    for (bool resetPlacement : { false, true }) {
        SCOPED_TRACE(resetPlacement);
        MasterScore* score = ScoreRW::readScore(u"../../../vtest/scores/note-line.mscz");
        ASSERT_TRUE(score);
        const auto lines = noteLines(score);
        ASSERT_EQ(lines.size(), 4);
        const NoteLineEndPlacement expected = resetPlacement ? NoteLineEndPlacement::OFFSET_ENDS : NoteLineEndPlacement::LEFT_EDGE;
        for (NoteLine* line : lines) {
            ASSERT_EQ(line->lineEndPlacement(), NoteLineEndPlacement::LEFT_EDGE);
            if (resetPlacement) {
                line->resetProperty(Pid::NOTELINE_PLACEMENT);
            }
            EXPECT_EQ(line->lineEndPlacement(), expected);
            NoteLine* cloned = line->clone();
            EXPECT_EQ(cloned->lineEndPlacement(), expected);
            delete cloned;
        }

        Score* part = TestUtils::createPart(score);
        ASSERT_TRUE(part);
        const auto partLines = noteLines(part);
        ASSERT_EQ(partLines.size(), 4);
        for (NoteLine* line : partLines) {
            EXPECT_EQ(line->lineEndPlacement(), expected);
        }

        const String filename(u"noteLinePlacement.mscx");
        ASSERT_TRUE(ScoreRW::saveScore(score, filename));
        delete score;
        score = ScoreRW::readScore(filename, true);
        ASSERT_TRUE(score);
        ASSERT_EQ(score->excerpts().size(), 1);
        for (Score* restored : score->scoreList()) {
            const auto restoredLines = noteLines(restored);
            ASSERT_EQ(restoredLines.size(), 4);
            for (NoteLine* line : restoredLines) {
                EXPECT_EQ(line->lineEndPlacement(), expected);
            }
        }
        delete score;
    }
}

TEST_F(Engraving_PartsTests, deleteLinkedRestsRemovesEmptySegments)
{
    for (bool fromPart : { false, true }) {
        SCOPED_TRACE(fromPart);
        MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + "delete-linked-rests.mscx");
        ASSERT_TRUE(score);
        Score* part = TestUtils::createPart(score);
        ASSERT_TRUE(part);
        auto check = [&](size_t expected) {
            for (Score* s : { static_cast<Score*>(score), part }) {
                size_t count = 0;
                for (Segment* segment = s->firstMeasure()->first(SegmentType::ChordRest); segment;
                     segment = segment->next(SegmentType::ChordRest)) {
                    EXPECT_FALSE(segment->empty());
                    EngravingItem* item = segment->element(0);
                    EXPECT_TRUE(item && item->isRest());
                    if (item && item->isRest()) {
                        EXPECT_EQ(toRest(item)->ticks(), expected == 1 ? Fraction(1, 1) : Fraction(1, 4));
                    }
                    ++count;
                }
                EXPECT_EQ(count, expected);
            }
        };
        check(4);
        Score* owner = fromPart ? part : score;
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving parts tests"), [&](Transaction& tx) {
            owner->select(owner->firstMeasure(), SelectType::SINGLE, 0);
            owner->cmdDeleteSelection(tx);
        });
        check(1);
        score->undoRedo(true, nullptr);
        check(4);
        score->undoRedo(false, nullptr);
        check(1);
        ASSERT_TRUE(ScoreRW::saveScore(score, "delete-linked-rests-test.mscx"));
        delete score;
        score = ScoreRW::readScore("delete-linked-rests-test.mscx", true);
        ASSERT_TRUE(score);
        ASSERT_EQ(score->excerpts().size(), 1u);
        part = score->excerpts().front()->excerptScore();
        check(1);
        delete score;
    }
}

TEST_F(Engraving_PartsTests, crossMeasureUpwardGlissExcerpt)
{
    MasterScore* master = ScoreRW::readScore(PARTS_DATA_DIR + "cross-measure-gliss.mscx");
    ASSERT_TRUE(master);
    const Note* original = toChord(master->firstMeasure()->firstChordRest(4))->upNote();
    ASSERT_EQ(original->pitch(), 48);
    ASSERT_EQ(original->spannerFor().size(), 1u);
    ASSERT_EQ(toNote(original->spannerFor().front()->endElement())->pitch(), 84);
    ASSERT_EQ(original->spannerFor().front()->endElement()->findMeasure(), master->firstMeasure()->nextMeasure());
    ASSERT_EQ(original->spannerFor().front()->endElement()->track(), 0u);
    Score* part = TestUtils::createPart(master, 0);
    ASSERT_TRUE(part);
    part->doLayout();
    const Note* cloned = toChord(part->firstMeasure()->firstChordRest(4))->upNote();
    ASSERT_EQ(cloned->spannerFor().size(), 1u);
    EXPECT_EQ(cloned->spannerFor().front()->endElement()->track(), 0u);
    EXPECT_EQ(cloned->pitch(), 48);
    EXPECT_EQ(cloned->spannerFor().front()->startElement(), cloned);
    EXPECT_EQ(cloned->spannerFor().front()->endElement()->score(), part);
    EXPECT_EQ(cloned->spannerFor().front()->endElement()->findMeasure(), part->firstMeasure()->nextMeasure());
    EXPECT_EQ(toNote(cloned->spannerFor().front()->endElement())->pitch(), 84);
    delete master;
}
