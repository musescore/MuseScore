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
#include "engraving/dom/hairpin.h"
#include "engraving/dom/image.h"
#include "engraving/dom/input.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurerepeat.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/select.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stem.h"

#include "engraving/editing/editclef.h"
#include "engraving/editing/edithairpin.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/editslur.h"
#include "engraving/editing/editvisibility.h"
#include "engraving/editing/editvoice.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/rw/xmlreader.h"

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

//---------------------------------------------------------
//   undoRedoInParts
//---------------------------------------------------------

static const String EMPTY_SCORE(u"noteinput_data/empty.mscx");
static const TranslatableString TRANSACTION_NAME = TranslatableString::untranslatable("Engraving parts tests");

// The input position and the selection of a score, e.g. "input on, tick 480, track 0; selection: Rest@480/0"
static std::string inputAndSelection(const Score* score)
{
    const InputState& is = score->inputState();
    std::string result = std::string("input ") + (is.noteEntryMode() ? "on" : "off")
                         + ", tick " + std::to_string(is.tick().ticks())
                         + ", track " + std::to_string(is.track())
                         + "; selection:";
    for (const EngravingItem* item : score->selection().elements()) {
        result += std::string(" ") + item->typeName()
                  + "@" + std::to_string(item->tick().ticks())
                  + "/" + std::to_string(item->track());
    }
    return result;
}

static void addNote(Score* score, int pitch)
{
    score->startCmd(TRANSACTION_NAME);
    NoteVal nval(pitch);
    NoteInput::addPitch(*score->transactionManager()->currentTransaction(), score, nval, false);
    score->endCmd();
}

// Turns on note input at the start of the first measure
static void startNoteInput(Score* score, track_idx_t track, TDuration duration = DurationType::V_QUARTER)
{
    InputState& is = score->inputState();
    is.setTrack(track);
    is.setSegment(score->firstMeasure()->first(SegmentType::ChordRest));
    is.setDuration(duration);
    is.setNoteEntryMode(true);
    is.setNoteEntryMethod(NoteEntryMethod::BY_DURATION);
}

// Enters three quarter notes. Appends to `states` the input position and selection before the first and after each
static void enterNotes(Score* score, std::vector<std::string>& states)
{
    Segment* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EngravingItem* rest = segment->element(0);
    ASSERT_TRUE(rest && rest->isRest());
    score->select(rest);

    startNoteInput(score, 0);

    states.push_back(inputAndSelection(score));
    for (int pitch : { 60, 62, 64 }) {
        addNote(score, pitch);
        states.push_back(inputAndSelection(score));
        ASSERT_NE(states.back(), states.at(states.size() - 2));
    }
}

// `states` holds the expected input position and selection before the first step and after each step
static void checkUndoRedo(Score* score, const std::vector<std::string>& states, const char* step)
{
    for (size_t i = states.size() - 1; i > 0; --i) {
        score->undoRedo(true, 0);
        EXPECT_EQ(inputAndSelection(score), states.at(i - 1)) << "after undoing " << step << " " << i;
    }

    for (size_t i = 1; i < states.size(); ++i) {
        score->undoRedo(false, 0);
        EXPECT_EQ(inputAndSelection(score), states.at(i)) << "after redoing " << step << " " << i;
    }
}

static void testUndoRedoOfNoteInput(Score* score)
{
    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(score, states));

    checkUndoRedo(score, states, "note");
}

TEST_F(Engraving_PartsTests, undoRedoNoteInputInMasterScore)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    ASSERT_TRUE(TestUtils::createPart(masterScore, 0));

    ASSERT_NO_FATAL_FAILURE(testUndoRedoOfNoteInput(masterScore));

    delete masterScore;
}

TEST_F(Engraving_PartsTests, undoRedoNoteInputInPart)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    ASSERT_NO_FATAL_FAILURE(testUndoRedoOfNoteInput(partScore));

    delete masterScore;
}

TEST_F(Engraving_PartsTests, undoRedoNoteInputInPartAfterLeavingInputMode)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));

    // as pressing Esc twice: leave note input, then deselect
    partScore->inputState().setNoteEntryMode(false);
    partScore->deselectAll();
    // redo of the last note restores the state from before its undo
    states.back() = inputAndSelection(partScore);

    checkUndoRedo(partScore, states, "note");

    delete masterScore;
}

// A simplified version of the steps NotationInteraction::repeatSelection() takes for a range selection
static void repeatRangeSelection(Score* score)
{
    const Selection& selection = score->selection();
    ASSERT_TRUE(selection.isRange() && selection.canCopy());

    XmlReader xml(selection.mimeData());
    const staff_idx_t staffIdx = selection.staffStart();
    Segment* segment = selection.endSegment();
    if (segment && segment->segmentType() != SegmentType::ChordRest) {
        segment = segment->next1(SegmentType::ChordRest);
    }
    ASSERT_TRUE(segment && segment->element(staff2track(staffIdx)));

    score->startCmd(TRANSACTION_NAME);
    Paste::pasteStaff(*score->transactionManager()->currentTransaction(), score, xml, segment, staffIdx);
    score->endCmd();
}

TEST_F(Engraving_PartsTests, undoRedoRepeatMeasureInPart)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    std::vector<std::string> ignoredStates;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, ignoredStates));
    partScore->inputState().setNoteEntryMode(false);
    partScore->deselectAll();
    partScore->select(partScore->firstMeasure(), SelectType::RANGE, 0);

    std::vector<std::string> states { inputAndSelection(partScore) };
    for (int i = 0; i < 3; ++i) {
        ASSERT_NO_FATAL_FAILURE(repeatRangeSelection(partScore));
        states.push_back(inputAndSelection(partScore));
        ASSERT_NE(states.back(), states.at(states.size() - 2));
    }

    checkUndoRedo(partScore, states, "repeat");

    delete masterScore;
}

static EngravingItem* noteOrRestAt(Score* score, const Fraction& tick)
{
    Segment* segment = score->tick2segment(tick, true, SegmentType::ChordRest);
    EngravingItem* e = segment ? segment->element(0) : nullptr;
    return e && e->isChord() ? static_cast<EngravingItem*>(toChord(e)->upNote()) : e;
}

// Undo/redo of an edit in a part restores the master selection. It never selects removed elements
TEST_F(Engraving_PartsTests, undoRedoInPartRestoresMasterSelection)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));

    const Fraction lastNoteTick(1, 2);
    masterScore->select(noteOrRestAt(masterScore, lastNoteTick));
    EngravingItem* note = masterScore->selection().element();
    ASSERT_TRUE(note && note->isNote());

    // nothing was selected in the master score when the note was entered
    partScore->undoRedo(true, 0);
    EXPECT_TRUE(masterScore->selection().isNone());

    masterScore->select(noteOrRestAt(masterScore, lastNoteTick));
    ASSERT_TRUE(masterScore->selection().element() && masterScore->selection().element()->isRest());

    // redo selects the note again, as it was selected at the time of the undo
    partScore->undoRedo(false, 0);
    EXPECT_EQ(masterScore->selection().element(), note);

    // a range selection in measures that the undo removes
    partScore->startCmd(TRANSACTION_NAME);
    partScore->appendMeasures(1);
    partScore->endCmd();
    masterScore->select(masterScore->lastMeasure(), SelectType::RANGE, 0);
    ASSERT_TRUE(masterScore->selection().isRange());

    partScore->undoRedo(true, 0);
    EXPECT_EQ(masterScore->selection().element(), note);

    delete masterScore;
}

// An edit that does not touch the selected element keeps the master selection
TEST_F(Engraving_PartsTests, undoRedoInPartKeepsUntouchedMasterSelection)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    Measure* secondMeasure = masterScore->firstMeasure()->nextMeasure();
    ASSERT_TRUE(secondMeasure);
    EngravingItem* untouched = noteOrRestAt(masterScore, secondMeasure->tick());
    ASSERT_TRUE(untouched);
    masterScore->select(untouched);

    // edits the first measure only
    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));
    ASSERT_EQ(masterScore->selection().element(), untouched);

    partScore->undoRedo(true, 0);
    EXPECT_EQ(masterScore->selection().element(), untouched);
    partScore->undoRedo(false, 0);
    EXPECT_EQ(masterScore->selection().element(), untouched);

    delete masterScore;
}

// Undo that does nothing during a text edit keeps the master selection
TEST_F(Engraving_PartsTests, noOpUndoDuringTextEditKeepsMasterSelection)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    Segment* segment = masterScore->firstMeasure()->nextMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    StaffText* text = Factory::createStaffText(segment);
    text->setTrack(0);
    text->setXmlText(u"Text");
    masterScore->startCmd(TRANSACTION_NAME);
    masterScore->undoAddElement(text);
    masterScore->endCmd();

    // the last undo entry is a part edit
    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));

    masterScore->select(text);
    EditData editData(nullptr);
    editData.element = text;
    text->startEdit(editData);
    ASSERT_EQ(masterScore->selection().element(), text);

    const size_t undoIndex = masterScore->undoStack()->currentIndex();
    masterScore->undoRedo(true, &editData);
    ASSERT_EQ(masterScore->undoStack()->currentIndex(), undoIndex); // nothing was undone

    EXPECT_EQ(masterScore->selection().element(), text);
    EXPECT_TRUE(text->selected());

    text->endEdit(editData);
    delete masterScore;
}

// Undo/redo restores a master selection on a hidden staff
TEST_F(Engraving_PartsTests, undoRedoInPartRestoresMasterSelectionOnHiddenStaff)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    masterScore->parts().front()->setShow(false);
    masterScore->setLayoutAll();
    masterScore->update();
    ASSERT_FALSE(masterScore->staff(0)->show());

    Measure* secondMeasure = masterScore->firstMeasure()->nextMeasure();
    ASSERT_TRUE(secondMeasure);
    EngravingItem* untouched = noteOrRestAt(masterScore, secondMeasure->tick());
    ASSERT_TRUE(untouched);
    masterScore->select(untouched);

    // edits the first measure only
    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));

    partScore->undoRedo(true, 0);
    EXPECT_EQ(masterScore->selection().element(), untouched);
    partScore->undoRedo(false, 0);
    EXPECT_EQ(masterScore->selection().element(), untouched);

    // select the note which the next undo removes
    masterScore->select(noteOrRestAt(masterScore, Fraction(1, 2)));
    ASSERT_TRUE(masterScore->selection().element() && masterScore->selection().element()->isNote());

    partScore->undoRedo(true, 0);
    EXPECT_EQ(masterScore->selection().element(), untouched);

    delete masterScore;
}

// Compares pointers only, `segment` may be dangling
static bool isInScore(const Score* score, const Segment* segment)
{
    for (const Segment* s = score->firstMeasure()->first(); s; s = s->next1()) {
        if (s == segment) {
            return true;
        }
    }
    return false;
}

// Undo in a part must not leave the master input position on a removed measure
TEST_F(Engraving_PartsTests, undoRedoInPartRestoresMasterInputPosition)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    startNoteInput(masterScore, 0);

    partScore->startCmd(TRANSACTION_NAME);
    partScore->insertMeasure(*partScore->transactionManager()->currentTransaction(), ElementType::MEASURE, nullptr);
    partScore->endCmd();

    Segment* appended = masterScore->lastMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(appended);
    masterScore->inputState().setSegment(appended);

    partScore->undoRedo(true, 0);
    ASSERT_TRUE(isInScore(masterScore, masterScore->inputState().segment()));
    EXPECT_EQ(masterScore->inputState().tick(), Fraction(0, 1));

    partScore->undoRedo(false, 0);
    EXPECT_EQ(masterScore->inputState().segment(), appended);

    partScore->undoRedo(true, 0);

    // a new edit frees the redo stack, then type a pitch in the master score
    std::vector<std::string> states;
    ASSERT_NO_FATAL_FAILURE(enterNotes(partScore, states));
    addNote(masterScore, 67);
    EngravingItem* typed = noteOrRestAt(masterScore, Fraction(0, 1));
    ASSERT_TRUE(typed && typed->isNote());
    EXPECT_EQ(toNote(typed)->pitch(), 67);

    delete masterScore;
}

// The master input position needs a chord or rest on its own track, not only on another staff
TEST_F(Engraving_PartsTests, undoInPartRestoresMasterInputPositionOnItsTrack)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    masterScore->startCmd(TRANSACTION_NAME);
    masterScore->undoInsertStaff(Factory::createStaff(masterScore->parts().front()), 1, true);
    masterScore->endCmd();
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    // quarter notes on the second staff
    startNoteInput(masterScore, VOICES);
    for (int i = 0; i < 4; ++i) {
        addNote(masterScore, 60);
    }
    startNoteInput(masterScore, 0);

    // a dotted quarter in the part creates a segment which only the first staff uses
    TDuration dottedQuarter(DurationType::V_QUARTER);
    dottedQuarter.setDots(1);
    startNoteInput(partScore, 0, dottedQuarter);
    addNote(partScore, 60);

    Segment* created = masterScore->tick2segment(Fraction(3, 8), true, SegmentType::ChordRest);
    ASSERT_TRUE(created && created->element(0));
    masterScore->inputState().setSegment(created);

    partScore->undoRedo(true, 0);

    ASSERT_TRUE(masterScore->inputState().segment());
    EXPECT_TRUE(masterScore->inputState().cr());

    delete masterScore;
}

// Undo in a part removes the segment where the master range ends. The range must stay
TEST_F(Engraving_PartsTests, undoInPartKeepsMasterRangeWhenItsEndSegmentIsRemoved)
{
    MasterScore* masterScore = ScoreRW::readScore(EMPTY_SCORE);
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    startNoteInput(masterScore, 0);
    addNote(masterScore, 60);
    masterScore->inputState().setNoteEntryMode(false);

    masterScore->deselectAll();
    masterScore->select(noteOrRestAt(masterScore, Fraction(0, 1)), SelectType::RANGE, 0);
    ASSERT_TRUE(masterScore->selection().isRange());

    // a clef on the second beat
    EngravingItem* secondBeat = noteOrRestAt(partScore, Fraction(1, 4));
    ASSERT_TRUE(secondBeat && secondBeat->isRest());
    partScore->startCmd(TRANSACTION_NAME);
    EditClef::undoChangeClef(*partScore->transactionManager()->currentTransaction(), partScore,
                             partScore->staff(0), secondBeat, ClefType::F);
    partScore->endCmd();

    // the range now ends at the segment of the clef
    masterScore->deselectAll();
    masterScore->select(noteOrRestAt(masterScore, Fraction(0, 1)), SelectType::RANGE, 0);
    ASSERT_TRUE(masterScore->selection().endSegment());
    ASSERT_NE(masterScore->selection().endSegment()->segmentType(), SegmentType::ChordRest);
    const Fraction tickStart = masterScore->selection().tickStart();
    const Fraction tickEnd = masterScore->selection().tickEnd();

    partScore->undoRedo(true, 0);

    ASSERT_TRUE(masterScore->selection().isRange());
    EXPECT_EQ(masterScore->selection().tickStart(), tickStart);
    EXPECT_EQ(masterScore->selection().tickEnd(), tickEnd);

    delete masterScore;
}

// A selection which cannot be recorded, like a slur or a hairpin, survives undo and redo of an edit in a part
TEST_F(Engraving_PartsTests, undoRedoInPartKeepsUnrecordableSelectionAndSelectionAfterDeletion)
{
    MasterScore* masterScore = ScoreRW::readScore("slur_data/addSlurs.mscx");
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore, 0);
    ASSERT_TRUE(partScore);

    Segment* segment = partScore->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isChord());
    Chord* first = toChord(segment->element(0));
    Segment* nextSegment = segment->next1(SegmentType::ChordRest);
    ASSERT_TRUE(nextSegment && nextSegment->element(0) && nextSegment->element(0)->isChord());
    Chord* second = toChord(nextSegment->element(0));

    partScore->startCmd(TRANSACTION_NAME);
    Transaction& tx = *partScore->transactionManager()->currentTransaction();
    Slur* slur = EditSlur::addSlur(tx, partScore, first, second, nullptr).slur;
    Hairpin* hairpin = EditHairpin::addHairpin(tx, partScore, HairpinType::CRESC_HAIRPIN, first, second);
    partScore->endCmd();
    partScore->doLayout();
    ASSERT_TRUE(slur && !slur->spannerSegments().empty());
    ASSERT_TRUE(hairpin && !hairpin->spannerSegments().empty());

    for (Spanner* spanner : { static_cast<Spanner*>(slur), static_cast<Spanner*>(hairpin) }) {
        EngravingItem* selected = spanner->spannerSegments().front();
        partScore->deselectAll();
        partScore->select(selected);
        ASSERT_EQ(partScore->selection().element(), selected);

        partScore->startCmd(TRANSACTION_NAME);
        selected->undoChangeProperty(Pid::COLOR, PropertyValue::fromValue(muse::draw::Color::RED));
        partScore->endCmd();
        ASSERT_EQ(partScore->selection().element(), selected);

        partScore->undoRedo(true, 0);
        EXPECT_EQ(partScore->selection().element(), selected) << "after undo, " << selected->typeName();
        partScore->undoRedo(false, 0);
        EXPECT_EQ(partScore->selection().element(), selected) << "after redo, " << selected->typeName();

        // deleting it selects something else, which undo and redo leave selected
        partScore->startCmd(TRANSACTION_NAME);
        partScore->cmdDeleteSelection(*partScore->transactionManager()->currentTransaction());
        partScore->endCmd();
        EngravingItem* afterDelete = partScore->selection().element();
        ASSERT_TRUE(afterDelete);
        partScore->undoRedo(true, 0);
        EXPECT_EQ(partScore->selection().element(), afterDelete) << "after undoing the deletion";
        partScore->undoRedo(false, 0);
        EXPECT_EQ(partScore->selection().element(), afterDelete) << "after redoing the deletion";
    }

    delete masterScore;
}
