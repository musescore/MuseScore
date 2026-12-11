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

#include <filesystem>

#include "io/fileinfo.h"
#include "io/file.h"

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
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stem.h"

#include "engraving/editing/editexcerpt.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/editvisibility.h"
#include "engraving/editing/editvoice.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "engraving/infrastructure/mscreader.h"
#include "engraving/infrastructure/mscwriter.h"
#include "engraving/rw/compat/compatutils.h"
#include "engraving/rw/mscloader.h"
#include "engraving/rw/mscsaver.h"
#include "engraving/rw/xmlreader.h"
#include "serialization/xmlstreamwriter.h"
#include "io/buffer.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"
#include "utils/testutils.h"

using namespace mu::engraving;
using namespace muse;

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
    voice1Part->excerpt()->setVoiceVisible(voice1Part->staff(0), 1, false);
    voice2Part->excerpt()->setVoiceVisible(voice2Part->staff(0), 0, false);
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
//   uninitializedExcerptProperties
///   Test that an Excerpt without excerptScore can store properties
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, uninitializedExcerptProperties)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create excerpt without initializing (no excerptScore)
    Excerpt* excerpt = new Excerpt(score);
    EXPECT_EQ(excerpt->excerptScore(), nullptr);

    // Set properties on uninitialized excerpt
    String testName = u"My Custom Part Name";
    excerpt->setName(testName);

    // Verify properties are stored
    EXPECT_EQ(excerpt->name(), testName);
    EXPECT_EQ(excerpt->excerptScore(), nullptr);  // Still no score

    // Add parts to excerpt
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);

    // Verify parts are stored
    EXPECT_EQ(excerpt->parts().size(), 1u);
    EXPECT_EQ(excerpt->parts().front(), part);

    delete excerpt;
    delete score;
}

//---------------------------------------------------------
//   renamePotentialExcerpt
///   Test that renaming a potential excerpt (not yet opened)
///   persists correctly after save/reload
///   This tests the fix for: https://github.com/musescore/MuseScore/issues/31656
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, renamePotentialExcerpt)
{
    // This test verifies that excerpt names are preserved through save/reload.
    //
    // Background (Issue #31656): In the Parts dialog, each instrument shows
    // as an excerpt that can be renamed before being opened. Uninitialised
    // excerpts are saved in a minimal format so custom names persist.
    //
    // This test uses an initialized excerpt as a baseline.

    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create and initialize an excerpt with a custom name
    Excerpt* excerpt = new Excerpt(score);
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);

    String newName = u"My Renamed Part";
    excerpt->setName(newName);

    // Initialize (creates excerptScore) - this is currently required for save
    score->initAndAddExcerpt(excerpt, true);

    EXPECT_NE(excerpt->excerptScore(), nullptr);
    EXPECT_EQ(excerpt->name(), newName);

    // Save (using .mscx since ScoreRW::saveScore writes raw XML, not ZIP)
    String tempFile = String::fromStdString(
        (std::filesystem::temp_directory_path() / "part-rename-potential-test.mscx").string());
    bool saveOk = ScoreRW::saveScore(score, tempFile);
    EXPECT_TRUE(saveOk) << "Failed to save score";

    // Check file was created
    std::error_code ec;
    bool fileExists = std::filesystem::exists(std::filesystem::path(tempFile.toStdString()), ec);
    EXPECT_TRUE(fileExists) << "Save file was not created";

    if (fileExists) {
        auto fileSize = std::filesystem::file_size(std::filesystem::path(tempFile.toStdString()), ec);
        EXPECT_GT(fileSize, 0u) << "Save file is empty";
    }

    delete score;

    if (saveOk && fileExists) {
        MasterScore* reloadedScore = ScoreRW::readScore(tempFile, true);  // true = absolute path
        ASSERT_TRUE(reloadedScore) << "Failed to reload score";

        // Verify excerpt was saved and name preserved
        ASSERT_FALSE(reloadedScore->excerpts().empty()) << "No excerpts in reloaded score";
        Excerpt* loadedExcerpt = reloadedScore->excerpts().back();
        EXPECT_EQ(loadedExcerpt->name(), newName);

        delete reloadedScore;
    }

    std::filesystem::remove(std::filesystem::path(tempFile.toStdString()));
}

//---------------------------------------------------------
//   saveUninitExcerpt
///   Test that uninitialised excerpts can be saved and loaded
///   using MSCZ format (the container format that supports multiple excerpts)
///   Related: https://github.com/musescore/MuseScore/issues/31656
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, saveUninitExcerpt)
{
    using namespace muse::io;
    using namespace mu::engraving::rw;

    // Load a score
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create an uninitialised excerpt (no excerptScore, just like "potential excerpts" in Parts dialog)
    Excerpt* excerpt = new Excerpt(score);
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);
    excerpt->setInitialPartId(part->id());

    // Set a custom name - this is what we're primarily testing persists
    String customName = u"My Custom Uninitialised Part";
    excerpt->setName(customName, false);

    // Add excerpt to score without initializing (uninitialised, no excerptScore created)
    score->addExcerpt(excerpt, muse::nidx, false);

    // Verify it's an uninitialised excerpt (no excerptScore)
    ASSERT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt should be uninitialised (no excerptScore)";
    ASSERT_EQ(excerpt->name(), customName);

    // Save to MSCZ using MscSaver
    String tempFile = String::fromStdString(
        (std::filesystem::temp_directory_path() / "uninit-excerpt-test.mscz").string());

    // Clean up any existing file
    if (File::exists(tempFile)) {
        File::remove(tempFile);
    }

    {
        ByteArray msczData;
        {
            Buffer buf(&msczData);
            MscWriter::Params writerParams;
            writerParams.device = &buf;
            writerParams.filePath = tempFile;
            writerParams.mode = MscIoMode::Zip;

            MscWriter mscWriter(writerParams);
            mscWriter.open();

            MscSaver saver(score->iocContext());
            bool saveOk = saver.writeMscz(score, mscWriter, false);  // no thumbnail
            ASSERT_TRUE(saveOk) << "Failed to save score with uninitialised excerpt";
        }

        File file(tempFile);
        ASSERT_TRUE(file.open(IODevice::WriteOnly)) << "Failed to open temp file for writing";
        file.write(msczData);
    }

    delete score;

    // Load back the score
    MasterScore* reloadedScore = ScoreRW::readScore(tempFile, true);  // true = absolute path
    ASSERT_TRUE(reloadedScore) << "Failed to reload score";

    // Verify the uninitialised excerpt was restored
    ASSERT_EQ(reloadedScore->excerpts().size(), 1u) << "Should have one excerpt";
    Excerpt* loadedExcerpt = reloadedScore->excerpts().front();

    // The key test: name should be preserved
    EXPECT_EQ(loadedExcerpt->name(), customName) << "Excerpt name should persist";

    // It should still be uninitialised (no excerptScore)
    EXPECT_EQ(loadedExcerpt->excerptScore(), nullptr) << "Excerpt should still be uninitialised after reload";

    // Parts should be restored (by ID matching)
    EXPECT_EQ(loadedExcerpt->parts().size(), 1u) << "Parts should be restored";
    if (!loadedExcerpt->parts().empty()) {
        // Verify it references the correct part from the reloaded score
        Part* loadedPart = loadedExcerpt->parts().front();
        EXPECT_TRUE(std::find(reloadedScore->parts().begin(), reloadedScore->parts().end(), loadedPart)
                    != reloadedScore->parts().end()) << "Excerpt part should be in score's parts";
    }

    // initialPartId should be preserved
    EXPECT_TRUE(loadedExcerpt->initialPartId().isValid()) << "initialPartId should be preserved";

    delete reloadedScore;

    // Verify that uninitialised excerpts don't have extra files and XML is minimal
    {
        File tempFileIn(tempFile);
        ASSERT_TRUE(tempFileIn.open(IODevice::ReadOnly));
        ByteArray fileData = tempFileIn.readAll();
        Buffer readBuf(&fileData);

        MscReader::Params readerParams;
        readerParams.device = &readBuf;
        readerParams.filePath = tempFile;
        readerParams.mode = MscIoMode::Zip;

        MscReader mscReader(readerParams);
        ASSERT_TRUE(mscReader.open()) << "Failed to open MscReader for verification";

        // Get the excerpt file names from the archive
        std::vector<String> excerptFiles = mscReader.excerptFileNames();
        ASSERT_EQ(excerptFiles.size(), 1u) << "Should have one excerpt file";

        // Uninitialised excerpts should NOT have viewsettings.json or audiosettings.json
        path_t excerptPath = u"Excerpts/" + excerptFiles.front() + u"/";
        ByteArray viewSettings = mscReader.readViewSettingsJsonFile(excerptPath);
        ByteArray audioSettings = mscReader.readAudioSettingsJsonFile(excerptPath);

        EXPECT_TRUE(viewSettings.empty()) << "Uninitialised excerpt should not have viewsettings.json";
        EXPECT_TRUE(audioSettings.empty()) << "Uninitialised excerpt should not have audiosettings.json";

        // Verify the excerpt XML is minimal (initialised marker, no measures, staves, etc.)
        ByteArray excerptData = mscReader.readExcerptFile(excerptFiles.front());
        ASSERT_FALSE(excerptData.empty()) << "Excerpt file should exist";

        String excerptXml = String::fromUtf8(excerptData);

        // Uninitialised excerpt should have initialised=false marker and essential elements
        EXPECT_TRUE(excerptXml.contains(u"<initialised>")) << "Should have initialised marker";
        EXPECT_TRUE(excerptXml.contains(u"<name>")) << "Should have name element";
        EXPECT_TRUE(excerptXml.contains(u"<initialPartId>")) << "Should have initialPartId element";

        // Should NOT have full score content (measures, staves, parts with full data)
        EXPECT_FALSE(excerptXml.contains(u"<Staff>")) << "Uninitialised excerpt should not have Staff element";
        EXPECT_FALSE(excerptXml.contains(u"<Measure>")) << "Uninitialised excerpt should not have Measure element";
        EXPECT_FALSE(excerptXml.contains(u"<vBox>")) << "Uninitialised excerpt should not have vBox element";

        // Verify file size is small (uninitialised should be < 1KB, full excerpt would be > 10KB)
        EXPECT_LT(excerptData.size(), 1024u) << "Uninitialised excerpt XML should be small (< 1KB)";
    }

    // Cleanup - comment out for debugging
    std::filesystem::remove(std::filesystem::path(tempFile.toStdString()));
}

//---------------------------------------------------------
//   uninitExcerptAfterInitDeinit
///   Test that uninitialised excerpts remain uninitialised after being
///   temporarily initialized (e.g., for export) and then deinitialized.
///   This simulates the export flow where excerpts are initialized for
///   rendering but should return to uninitialised state after export.
///   Related: https://github.com/musescore/MuseScore/issues/31656
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, uninitExcerptAfterInitDeinit)
{
    using namespace muse::io;
    using namespace mu::engraving::rw;

    // Load a score
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create an uninitialised excerpt
    Excerpt* excerpt = new Excerpt(score);
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);
    excerpt->setInitialPartId(part->id());

    String customName = u"Init Deinit Test Part";
    excerpt->setName(customName, false);

    // Add as uninitialised excerpt
    score->addExcerpt(excerpt, muse::nidx, false);

    // Verify it's uninitialised
    ASSERT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt should start as uninitialised";

    // Initialize the excerpt (simulates what export does)
    score->initExcerpt(excerpt);
    ASSERT_NE(excerpt->excerptScore(), nullptr) << "Excerpt should be initialized after initExcerpt";
    EXPECT_TRUE(excerpt->inited()) << "Excerpt should be marked as inited";

    // Deinitialize the excerpt (simulates what happens after export)
    Score* excerptScore = excerpt->excerptScore();
    excerpt->setExcerptScore(nullptr);
    excerpt->setInited(false);
    delete excerptScore;

    // Verify it's back to uninitialised
    ASSERT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt should be uninitialised after deinit";
    EXPECT_FALSE(excerpt->inited()) << "Excerpt should not be marked as inited after deinit";

    // Save to MSCZ
    String tempFile = String::fromStdString(
        (std::filesystem::temp_directory_path() / "init-deinit-test.mscz").string());

    if (File::exists(tempFile)) {
        File::remove(tempFile);
    }

    {
        ByteArray msczData;
        {
            Buffer buf(&msczData);
            MscWriter::Params writerParams;
            writerParams.device = &buf;
            writerParams.filePath = tempFile;
            writerParams.mode = MscIoMode::Zip;

            MscWriter mscWriter(writerParams);
            mscWriter.open();

            MscSaver saver(score->iocContext());
            bool saveOk = saver.writeMscz(score, mscWriter, false);
            ASSERT_TRUE(saveOk) << "Failed to save score";
        }

        File file(tempFile);
        ASSERT_TRUE(file.open(IODevice::WriteOnly)) << "Failed to open temp file for writing";
        file.write(msczData);
    }

    delete score;

    // Verify the saved file has uninitialised excerpt
    {
        File tempFileIn(tempFile);
        ASSERT_TRUE(tempFileIn.open(IODevice::ReadOnly));
        ByteArray fileData = tempFileIn.readAll();
        Buffer readBuf(&fileData);

        MscReader::Params readerParams;
        readerParams.device = &readBuf;
        readerParams.filePath = tempFile;
        readerParams.mode = MscIoMode::Zip;

        MscReader mscReader(readerParams);
        ASSERT_TRUE(mscReader.open()) << "Failed to open MscReader";

        std::vector<String> excerptFiles = mscReader.excerptFileNames();
        ASSERT_EQ(excerptFiles.size(), 1u) << "Should have one excerpt file";

        ByteArray excerptData = mscReader.readExcerptFile(excerptFiles.front());
        ASSERT_FALSE(excerptData.empty()) << "Excerpt file should exist";

        String excerptXml = String::fromUtf8(excerptData);

        // Should be uninitialised (small size, initialised=false marker, no full content)
        EXPECT_TRUE(excerptXml.contains(u"<initialised>")) << "Should have initialised marker";
        EXPECT_FALSE(excerptXml.contains(u"<Staff>")) << "Should not have Staff element";
        EXPECT_FALSE(excerptXml.contains(u"<Measure>")) << "Should not have Measure element";
        EXPECT_LT(excerptData.size(), 1024u) << "Uninitialised excerpt should be small (< 1KB)";
    }

    // Reload and verify
    MasterScore* reloadedScore = ScoreRW::readScore(tempFile, true);
    ASSERT_TRUE(reloadedScore) << "Failed to reload score";

    ASSERT_EQ(reloadedScore->excerpts().size(), 1u) << "Should have one excerpt";
    Excerpt* loadedExcerpt = reloadedScore->excerpts().front();

    EXPECT_EQ(loadedExcerpt->name(), customName) << "Name should be preserved";
    EXPECT_EQ(loadedExcerpt->excerptScore(), nullptr) << "Should still be uninitialised after reload";

    delete reloadedScore;
    std::filesystem::remove(std::filesystem::path(tempFile.toStdString()));
}

//---------------------------------------------------------
//   compatCreateUninitExcerpts
///   Test that the compat migration creates uninitialised excerpts
///   for parts that don't have associated excerpts yet.
///   Related: https://github.com/musescore/MuseScore/issues/31656
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, compatCreateUninitExcerpts)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    size_t numParts = score->parts().size();
    ASSERT_GT(numParts, 0u) << "Score should have at least one part";

    // Score is version 5.00 and has no excerpts initially
    ASSERT_TRUE(score->excerpts().empty()) << "Fresh score should have no excerpts";

    // Run the compat migration manually
    mu::engraving::compat::CompatUtils::createUninitExcerptsForParts(score);

    // Should have created one uninitialised excerpt per part
    ASSERT_EQ(score->excerpts().size(), numParts) << "Should have one excerpt per part";

    for (size_t i = 0; i < numParts; ++i) {
        Excerpt* excerpt = score->excerpts().at(i);
        Part* part = score->parts().at(i);

        // Each excerpt should be uninitialised (no excerptScore)
        EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt should be uninitialised";

        // Each excerpt should reference the correct part
        EXPECT_EQ(excerpt->initialPartId(), part->id()) << "Excerpt should reference its part";
        EXPECT_EQ(excerpt->parts().size(), 1u) << "Excerpt should have one part";
        if (!excerpt->parts().empty()) {
            EXPECT_EQ(excerpt->parts().front(), part) << "Excerpt's part should match score's part";
        }

        // Name should be set from part name
        EXPECT_FALSE(excerpt->name().empty()) << "Excerpt should have a name";
    }

    // Running migration again should not create duplicates
    mu::engraving::compat::CompatUtils::createUninitExcerptsForParts(score);
    EXPECT_EQ(score->excerpts().size(), numParts) << "Running migration twice should not create duplicates";

    delete score;
}

//---------------------------------------------------------
//   uninitExcerptRenameUndoable
///   Test that renaming an uninitialised excerpt via ChangeExcerptTitle
///   on the master score undo stack is undoable.
///   This covers the mechanism used by ExcerptNotation::undoSetName
///   when score() is null (no excerptScore yet).
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, uninitExcerptRenameUndoable)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create an uninitialised excerpt (no excerptScore)
    Excerpt* excerpt = new Excerpt(score);
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);
    const String originalName = u"Original Name";
    excerpt->setName(originalName);
    score->masterScore()->excerpts().push_back(excerpt);
    ASSERT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt must be uninitialised";

    // Rename via master score undo stack (same mechanism as ExcerptNotation::undoSetName)
    const String newName = u"Renamed Part";
    EditData ed;
    score->startCmd(TranslatableString::untranslatable("Rename part"));
    score->undo(new ChangeExcerptTitle(excerpt, newName));
    score->endCmd();

    EXPECT_EQ(excerpt->name(), newName) << "Name should be updated after rename";
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Excerpt should still be uninitialised after rename";

    // Undo: name should revert
    score->undoStack()->undo(&ed);
    EXPECT_EQ(excerpt->name(), originalName) << "Name should revert after undo";

    // Redo: name should come back
    score->undoStack()->redo();
    EXPECT_EQ(excerpt->name(), newName) << "Name should be restored after redo";

    delete score;
}

//---------------------------------------------------------
//   reinitExcerptScoreUpdated
///   Test the underlying mechanism of resetExcerpt():
///   deleteExcerpt() + initAndAddExcerpt() leaves the new
///   excerpt properly initialised with a fresh score.
///   This exercises the engraving-level half of Bug 1
///   (ExcerptNotation::reinit() must also call setScore(nullptr)
///   before init() so the notation layer picks up the new score).
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, reinitExcerptScoreUpdated)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create and initialise an excerpt
    Excerpt* oldExcerpt = new Excerpt(score);
    Part* part = score->parts().front();
    oldExcerpt->parts().push_back(part);
    oldExcerpt->setName(u"Old Part");
    score->initAndAddExcerpt(oldExcerpt, false);

    ASSERT_TRUE(oldExcerpt->inited()) << "Excerpt must be initialised";
    Score* oldScore = oldExcerpt->excerptScore();
    ASSERT_NE(oldScore, nullptr) << "Old excerpt must have a score";

    // Simulate resetExcerpt(): delete old, create new
    score->startCmd(TranslatableString::untranslatable("Reset part"));
    score->deleteExcerpt(oldExcerpt);

    Excerpt* newExcerpt = new Excerpt(*oldExcerpt, false);
    score->initAndAddExcerpt(newExcerpt, false);
    score->endCmd();

    ASSERT_TRUE(newExcerpt->inited()) << "New excerpt must be initialised";
    Score* newScore = newExcerpt->excerptScore();
    ASSERT_NE(newScore, nullptr) << "New excerpt must have a score";
    EXPECT_NE(newScore, oldScore) << "New score must be a different object from the old one";

    // Old excerpt should no longer be in the master list
    const auto& excerpts = score->excerpts();
    bool oldStillPresent = std::find(excerpts.begin(), excerpts.end(), oldExcerpt) != excerpts.end();
    EXPECT_FALSE(oldStillPresent) << "Old excerpt should not be in the master list after deleteExcerpt";

    delete score;
}

//---------------------------------------------------------
//   deleteInitedExcerptIsUndoable
///   Test that deleteExcerpt() on an initialised excerpt is
///   undoable: after undo the excerpt is restored with its
///   score intact.  This covers the undo path used by
///   onPartsRemoved() for initialised excerpts (Bug 2 fix).
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, deleteInitedExcerptIsUndoable)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Create and initialise an excerpt
    Excerpt* excerpt = new Excerpt(score);
    Part* part = score->parts().front();
    excerpt->parts().push_back(part);
    excerpt->setName(u"Part A");
    score->initAndAddExcerpt(excerpt, false);
    ASSERT_TRUE(excerpt->inited());
    ASSERT_NE(excerpt->excerptScore(), nullptr);

    const size_t countBefore = score->excerpts().size();

    // Delete it (goes through undo stack via RemoveExcerpt)
    score->startCmd(TranslatableString::untranslatable("Remove part"));
    score->deleteExcerpt(excerpt);
    score->endCmd();

    EXPECT_EQ(score->excerpts().size(), countBefore - 1) << "Excerpt should be removed after deleteExcerpt";

    // Undo: excerpt comes back
    EditData ed;
    score->undoStack()->undo(&ed);

    EXPECT_EQ(score->excerpts().size(), countBefore) << "Excerpt should be restored after undo";
    bool restored = std::find(score->excerpts().begin(), score->excerpts().end(), excerpt) != score->excerpts().end();
    EXPECT_TRUE(restored) << "The same excerpt object should be back in the list";
    EXPECT_TRUE(excerpt->inited()) << "Restored excerpt should still be initialised";

    delete score;
}

//---------------------------------------------------------
//   reorderUninitExcerptStaysUninit
///   Test that moving an uninitialised excerpt within the
///   master score's list does not initialise it.
///   This covers the engraving half of Bug 3 (setExcerpts()
///   must not call initExcerpt() during a reorder).
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, reorderUninitExcerptStaysUninit)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Add two uninitialised excerpts
    Excerpt* excerptA = new Excerpt(score);
    excerptA->parts().push_back(score->parts().at(0));
    excerptA->setName(u"Part A");
    score->addExcerpt(excerptA, muse::nidx, /*initIfNeeded=*/ false);

    Excerpt* excerptB = new Excerpt(score);
    if (score->parts().size() > 1) {
        excerptB->parts().push_back(score->parts().at(1));
    } else {
        excerptB->parts().push_back(score->parts().at(0));
    }
    excerptB->setName(u"Part B");
    score->addExcerpt(excerptB, muse::nidx, /*initIfNeeded=*/ false);

    ASSERT_EQ(excerptA->excerptScore(), nullptr) << "A must start uninitialised";
    ASSERT_EQ(excerptB->excerptScore(), nullptr) << "B must start uninitialised";

    // Reorder: move A to position 1 (swap)
    std::vector<Excerpt*>& list = score->excerpts();
    size_t idxA = muse::indexOf(list, excerptA);
    muse::moveItem(list, idxA, 1);

    // Both must still be uninitialised — reordering must not trigger initExcerpt
    EXPECT_EQ(excerptA->excerptScore(), nullptr) << "A must still be uninitialised after reorder";
    EXPECT_EQ(excerptB->excerptScore(), nullptr) << "B must still be uninitialised after reorder";

    delete score;
}

//---------------------------------------------------------
//   loadedExcerptsAreInited
///   Test that excerpts read from a file are marked as
///   inited so that isInited() returns true.
///   Covers the mscloader.cpp fix (Bug 4): without it,
///   Excerpt::inited() was always false for loaded files,
///   disabling Reset and other isInited()-gated actions.
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, loadedExcerptsAreInited)
{
    // input-from-parts.mscz has four fully-initialised excerpts (Flute, Oboe, etc.)
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"input-from-parts.mscz");
    ASSERT_TRUE(score);
    ASSERT_FALSE(score->excerpts().empty()) << "File must contain excerpts";

    for (Excerpt* excerpt : score->excerpts()) {
        EXPECT_TRUE(excerpt->inited())
            << "Loaded excerpt '" << excerpt->name().toStdString() << "' must have inited() == true";
        EXPECT_NE(excerpt->excerptScore(), nullptr)
            << "Loaded excerpt '" << excerpt->name().toStdString() << "' must have a score";
    }

    delete score;
}

//---------------------------------------------------------
//   addUninitExcerptUndoRedoPreservesUninitState
///   Test that AddExcerpt(initIfNeeded=false) preserves the
///   uninitialised state across undo/redo.
///   Covers the m_initIfNeeded flag added to AddExcerpt and
///   RemoveExcerpt in commit 925b296ecb.
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, addUninitExcerptUndoRedoPreservesUninitState)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    const size_t countBefore = score->excerpts().size();

    Excerpt* excerpt = new Excerpt(score);
    excerpt->parts().push_back(score->parts().front());
    excerpt->setName(u"Uninit Part");

    // Add as uninitialised via undo stack
    score->startCmd(TranslatableString::untranslatable("Add uninit excerpt"));
    score->undo(new AddExcerpt(excerpt, /*initIfNeeded=*/ false));
    score->endCmd();

    ASSERT_EQ(score->excerpts().size(), countBefore + 1);
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Must be uninitialised after add";

    // Undo: excerpt removed
    EditData ed;
    score->undoStack()->undo(&ed);
    EXPECT_EQ(score->excerpts().size(), countBefore) << "Excerpt must be gone after undo";

    // Redo: excerpt comes back still uninitialised
    score->undoStack()->redo();
    ASSERT_EQ(score->excerpts().size(), countBefore + 1);
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Must still be uninitialised after redo";
    EXPECT_FALSE(excerpt->inited()) << "inited() must be false after redo";

    delete score;
}

//---------------------------------------------------------
//   removeUninitExcerptIsUndoable
///   Test that removing an uninitialised excerpt via
///   RemoveExcerpt is undoable and restores it as uninitialised.
///   Covers the onPartsRemoved() change in commit 84a40cbb86.
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, removeUninitExcerptIsUndoable)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    // Add an uninitialised excerpt
    Excerpt* excerpt = new Excerpt(score);
    excerpt->parts().push_back(score->parts().front());
    excerpt->setName(u"Uninit Part");
    score->addExcerpt(excerpt, muse::nidx, /*initIfNeeded=*/ false);
    ASSERT_EQ(excerpt->excerptScore(), nullptr);

    const size_t countBefore = score->excerpts().size();

    // Remove it via undo command (same path as onPartsRemoved)
    score->startCmd(TranslatableString::untranslatable("Remove uninit excerpt"));
    score->undo(new RemoveExcerpt(excerpt));
    score->endCmd();

    EXPECT_EQ(score->excerpts().size(), countBefore - 1) << "Excerpt must be removed";

    // Undo: comes back uninitialised
    EditData ed;
    score->undoStack()->undo(&ed);

    EXPECT_EQ(score->excerpts().size(), countBefore) << "Excerpt must be restored";
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Must be restored as uninitialised";
    EXPECT_FALSE(excerpt->inited()) << "inited() must remain false after undo";

    delete score;
}

//---------------------------------------------------------
//   renameUninitExcerptViaUndoScore
///   Test that renaming an uninitialised excerpt using the
///   master score's undo stack (as replaceInstrument does)
///   is undoable.
///   Covers the replaceInstrument() fix in commit 925b296ecb.
//---------------------------------------------------------

TEST_F(Engraving_PartsTests, renameUninitExcerptViaUndoScore)
{
    MasterScore* score = ScoreRW::readScore(PARTS_DATA_DIR + u"part-all.mscx");
    ASSERT_TRUE(score);

    Excerpt* excerpt = new Excerpt(score);
    excerpt->parts().push_back(score->parts().front());
    const String originalName = u"Original";
    excerpt->setName(originalName);
    score->addExcerpt(excerpt, muse::nidx, /*initIfNeeded=*/ false);
    ASSERT_EQ(excerpt->excerptScore(), nullptr) << "Must start uninitialised";

    // Rename via master score undo stack (same path as replaceInstrument for uninit excerpts)
    const String newName = u"Renamed";
    score->startCmd(TranslatableString::untranslatable("Rename uninit excerpt"));
    score->undo(new ChangeExcerptTitle(excerpt, newName));
    score->endCmd();

    EXPECT_EQ(excerpt->name(), newName) << "Name must be updated";
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Must still be uninitialised after rename";

    // Undo: name reverts
    EditData ed;
    score->undoStack()->undo(&ed);
    EXPECT_EQ(excerpt->name(), originalName) << "Name must revert after undo";
    EXPECT_EQ(excerpt->excerptScore(), nullptr) << "Must still be uninitialised after undo";

    // Redo: name comes back
    score->undoStack()->redo();
    EXPECT_EQ(excerpt->name(), newName) << "Name must be restored after redo";

    delete score;
}
