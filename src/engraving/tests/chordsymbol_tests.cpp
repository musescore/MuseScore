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
#include "engraving/dom/chordrest.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/realizechordsymbols.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transpose.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t CHORDSYMBOL_DATA_DIR("chordsymbol_data/");

class Engraving_ChordSymbolTests : public ::testing::Test
{
public:
    MasterScore* test_pre(const muse::io::path_t& filename);
    void test_post(MasterScore* score, const muse::io::path_t& filename);

    void selectAllChordSymbols(MasterScore* score);
    void realizeSelectionVoiced(MasterScore* score, Voicing voicing);
};

MasterScore* Engraving_ChordSymbolTests::test_pre(const muse::io::path_t& filename)
{
    muse::io::path_t p1 = CHORDSYMBOL_DATA_DIR + filename + ".mscx";
    MasterScore* score = ScoreRW::readScore(p1);
    if (!score) {
        ADD_FAILURE() << "score is null";
        return nullptr;
    }
    score->doLayout();
    return score;
}

void Engraving_ChordSymbolTests::test_post(MasterScore* score, const muse::io::path_t& filename)
{
    muse::io::path_t p1 = filename + "-test.mscx";
    muse::io::path_t p2 = CHORDSYMBOL_DATA_DIR + filename + "-ref.mscx";
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, p1, p2));
    delete score;
}

//---------------------------------------------------------
//   select all chord symbols within the specified score
//---------------------------------------------------------
void Engraving_ChordSymbolTests::selectAllChordSymbols(MasterScore* score)
{
    //find a chord symbol
    Segment* seg = score->firstSegment(SegmentType::ChordRest);
    EngravingItem* e = 0;
    while (seg) {
        e = seg->findAnnotation(ElementType::HARMONY,
                                0, score->ntracks());
        if (e) {
            break;
        }
        seg = seg->next1();
    }
    score->selectSimilar(e, false);
}

//---------------------------------------------------------
//   realize the current selection of the score using
//   the specified voicing
//---------------------------------------------------------
void Engraving_ChordSymbolTests::realizeSelectionVoiced(MasterScore* score, Voicing voicing)
{
    for (EngravingItem* e : score->selection().elements()) {
        if (e->isHarmony()) {
            e->setProperty(Pid::HARMONY_VOICING, int(voicing));
        }
    }
    score->startCmd(TranslatableString::untranslatable("Realize selection voiced"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
}

TEST_F(Engraving_ChordSymbolTests, testExtend)
{
    MasterScore* score = test_pre("extend");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    ChordRest* cr = s->cr(0);
    score->changeCRlen(cr, DurationType::V_WHOLE);
    score->doLayout();
    test_post(score, "extend");
}

TEST_F(Engraving_ChordSymbolTests, testClear)
{
    MasterScore* score = test_pre("clear");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure();
    score->select(m, SelectType::SINGLE, 0);
    score->cmdDeleteSelection(score->transactionManager()->currentOrDummyTransaction());
    score->doLayout();
    test_post(score, "clear");
}

TEST_F(Engraving_ChordSymbolTests, testAddLink)
{
    MasterScore* score = test_pre("add-link");
    ASSERT_TRUE(score);
    Segment* seg = score->firstSegment(SegmentType::ChordRest);
    ChordRest* cr = seg->cr(0);
    Harmony* harmony = new Harmony(cr->segment());
    harmony->setHarmony(u"C7");
    harmony->setTrack(cr->track());
    score->undoAddElement(harmony);
    score->doLayout();
    test_post(score, "add-link");
}

TEST_F(Engraving_ChordSymbolTests, editKeepsPosition)
{
    MasterScore* score = test_pre("add-link");
    ASSERT_TRUE(score);
    ChordRest* cr = score->firstSegment(SegmentType::ChordRest)->cr(0);

    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    Harmony* harmony = toHarmony(score->addText(TextStyleType::HARMONY_A, cr));
    score->endCmd();
    ASSERT_TRUE(harmony);

    const PointF pos = harmony->pos();

    // Starting and continuing an edit relayout the text in place, without a score layout
    EditData ed;
    harmony->startEdit(ed);
    EXPECT_EQ(harmony->pos(), pos);

    ed.s = u"C";
    harmony->edit(ed);
    EXPECT_EQ(harmony->pos(), pos);

    harmony->endEdit(ed);
    delete score;
}

TEST_F(Engraving_ChordSymbolTests, testAddPart)
{
    MasterScore* score = test_pre("add-part");
    ASSERT_TRUE(score);
    Segment* seg = score->firstSegment(SegmentType::ChordRest);
    ChordRest* cr = seg->cr(0);
    Harmony* harmony = new Harmony(cr->segment());
    harmony->setHarmony(u"C7");
    harmony->setTrack(cr->track());
    score->undoAddElement(harmony);
    score->doLayout();
    test_post(score, "add-part");
}

TEST_F(Engraving_ChordSymbolTests, testNoSystem)
{
    MasterScore* score = test_pre("no-system");
    ASSERT_TRUE(score);

    //
    // create first part
    //
    std::vector<Part*> parts;
    parts.push_back(score->parts().at(0));
    Score* nscore = score->createScore();

    Excerpt* ex = new Excerpt(score);
    ex->setExcerptScore(nscore);
    nscore->setExcerpt(ex);
    score->excerpts().push_back(ex);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);
    Excerpt::createExcerpt(ex);

//      nscore->setTitle(parts.front()->partName());
    nscore->style().set(Sid::createMultiMeasureRests, true);

    //
    // create second part
    //
    parts.clear();
    parts.push_back(score->parts().at(1));
    nscore = score->createScore();

    ex = new Excerpt(score);
    ex->setExcerptScore(nscore);
    nscore->setExcerpt(ex);
    score->excerpts().push_back(ex);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);
    Excerpt::createExcerpt(ex);

//      nscore->setTitle(parts.front()->partName());
    nscore->style().set(Sid::createMultiMeasureRests, true);

    score->setExcerptsChanged(true);
    score->doLayout();
    test_post(score, "no-system");
}

TEST_F(Engraving_ChordSymbolTests, testTranspose)
{
    MasterScore* score = test_pre("transpose");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving chord symbol tests"), [&](auto& tx) {
        score->cmdSelectAll();
        Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, TransposeDirection::UP, Key::C, 4, false, true, true);
    });
    test_post(score, "transpose");
}

TEST_F(Engraving_ChordSymbolTests, testTransposePart)
{
    MasterScore* score = test_pre("transpose-part");
    ASSERT_TRUE(score);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving chord symbol tests"), [&](auto& tx) {
        score->cmdSelectAll();
        Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, TransposeDirection::UP, Key::C, 4, false, true, true);
    });
    test_post(score, "transpose-part");
}

//---------------------------------------------------------
//   check close voicing algorithm
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeClose)
{
    MasterScore* score = test_pre("realize");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);
    realizeSelectionVoiced(score, Voicing::CLOSE);
    test_post(score, "realize-close");
}

//---------------------------------------------------------
//   check Drop 2 voicing algorithm
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeDrop2)
{
    MasterScore* score = test_pre("realize");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);
    realizeSelectionVoiced(score, Voicing::DROP_2);
    test_post(score, "realize-drop2");
}

//---------------------------------------------------------
//   check 3 note voicing algorithm
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealize3Note)
{
    MasterScore* score = test_pre("realize");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);
    realizeSelectionVoiced(score, Voicing::THREE_NOTE);
    test_post(score, "realize-3note");
}

//---------------------------------------------------------
//   check 4 note voicing algorithm
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealize4Note)
{
    MasterScore* score = test_pre("realize");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);
    realizeSelectionVoiced(score, Voicing::FOUR_NOTE);
    test_post(score, "realize-4note");
}

//---------------------------------------------------------
//   check 6 note voicing algorithm
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealize6Note)
{
    MasterScore* score = test_pre("realize");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);
    realizeSelectionVoiced(score, Voicing::SIX_NOTE);
    test_post(score, "realize-6note");
}

//---------------------------------------------------------
//   Check if the note pitches and tpcs are correct after realizing
//   chord symbols on transposed instruments.
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeConcertPitch)
{
    MasterScore* score = test_pre("realize-concert-pitch");
    ASSERT_TRUE(score);
    //concert pitch off
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    score->cmdConcertPitchChanged(false);
    score->endCmd();

    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    test_post(score, "realize-concert-pitch");
}

//---------------------------------------------------------
//   Check if the note pitches and tpcs are correct after
//   transposing the score
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeTransposed)
{
    MasterScore* score = test_pre("transpose");
    ASSERT_TRUE(score);
    //transpose
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving chord symbol tests"), [&](auto& tx) {
        score->cmdSelectAll();
        Transpose::transpose(tx, score, TransposeMode::BY_INTERVAL, TransposeDirection::UP, Key::C, 4, false, true, true);
    });

    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    test_post(score, "realize-transpose");
}

//---------------------------------------------------------
//   Check for correctness when using the override
//   feature for realizing chord symbols
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeOverrides)
{
    MasterScore* score = test_pre("realize-override");
    ASSERT_TRUE(score);
    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(
        score->transactionManager()->currentOrDummyTransaction(), score, true, Voicing::ROOT_ONLY, HDuration::SEGMENT_DURATION);
    score->endCmd();
    test_post(score, "realize-override");
}

//---------------------------------------------------------
//   Check for correctness when realizing chord symbols on triplets
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeTriplet)
{
    MasterScore* score = test_pre("realize-triplet");
    ASSERT_TRUE(score);
    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    test_post(score, "realize-triplet");
}

//---------------------------------------------------------
//   Check for correctness when realizing chord symbols
//   with different durations
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeDuration)
{
    MasterScore* score = test_pre("realize-duration");
    ASSERT_TRUE(score);
    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    test_post(score, "realize-duration");
}

//---------------------------------------------------------
//   Check for correctness when realizing chord symbols
//   with jazz mode
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, testRealizeJazz)
{
    MasterScore* score = test_pre("realize-jazz");
    ASSERT_TRUE(score);
    //realize all chord symbols
    selectAllChordSymbols(score);
    score->startCmd(TranslatableString::untranslatable("Engraving chord symbol tests"));
    RealizeChordSymbols::realizeChordSymbols(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    test_post(score, "realize-jazz");
}

TEST_F(Engraving_ChordSymbolTests, testNashvilleNumbers) {
    MasterScore* score = test_pre("nashville-numbers");
    ASSERT_TRUE(score);
    selectAllChordSymbols(score);

    static const std::array<std::pair<int, String>, 23> tpcAndExtension { {
        { 14, u"" },
        { 16, u"" },
        { 18, u"" },
        { 13, u"" },
        { 16, u"" },
        { 18, u"" },
        { 20, u"" },
        { 15, u"" },
        { 10, u"" },
        { 12, u"" },
        { 14, u"" },
        { 9, u"" },
        { 5, u"" },
        { 7, u"" },
        { 9, u"" },
        { 4, u"" },
        { 12, u"m" },
        { 14, u"o" },
        { 16, u"o7#11" },
        { 14, u"6" },
        { 14, u"69" },
        { 18, u"sus" },
        { 13, u"6" }
    } };

    size_t idx = 0;

    std::vector<EngravingItem*> els = score->selection().elements(ElementType::HARMONY);

    ASSERT_EQ(els.size(), tpcAndExtension.size());

    for (EngravingItem* e : els) {
        Harmony* h = toHarmony(e);
        EXPECT_FALSE(h->chords().empty());
        HarmonyInfo* info = h->chords().front();

        int tpc = tpcAndExtension.at(idx).first;
        String ext = tpcAndExtension.at(idx).second;

        EXPECT_EQ(tpc, info->rootTpc());
        EXPECT_EQ(ext, info->textName());

        idx++;
    }
}

TEST_F(Engraving_ChordSymbolTests, testParserSuffix)
{
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    StringList symbols = { u"Cno3rd", u"Domit1st", u"Cadd9th", u"Ebsus2nd" };

    // Expect these symbols to parse successfully
    ParsedChord* pc = new ParsedChord();
    for (const String& chord : symbols) {
        EXPECT_TRUE(pc->parse(chord, score->chordList()));
    }

    delete pc;
    delete score;
}

TEST_F(Engraving_ChordSymbolTests, testAddHarmonyToFretDiagram)
{
    MasterScore* score = ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + "add-to-fret" + ".mscz");
    ASSERT_TRUE(score);
    score->doLayout();

    Measure* firstMeasure = score->firstMeasure();
    Segment* firstSeg = firstMeasure->findFirstR(SegmentType::ChordRest, Fraction(0, 1));
    FretDiagram* fretDiag = toFretDiagram(firstSeg->findAnnotation(ElementType::FRET_DIAGRAM, 0, 0));
    ASSERT_TRUE(fretDiag);

    score->addText(TextStyleType::HARMONY_A, fretDiag);

    ASSERT_TRUE(fretDiag->harmony());

    delete score;
}

//---------------------------------------------------------
//   Test that capoChordDisplayMode and capoChordParenthesized
//   style properties round-trip correctly through save/load
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, capoDisplayModeRoundTrip)
{
    MasterScore* score = ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize.mscx");
    ASSERT_TRUE(score);

    // Set non-default values
    score->style().set(Sid::capoChordDisplayMode, int(CapoChordDisplayMode::STACKED));
    score->style().set(Sid::capoChordParenthesized, false);

    // Save (fatal: don't reload a possibly-stale file if the save failed)
    ASSERT_TRUE(ScoreRW::saveScore(score, u"capo-display-test.mscx"));

    // Reload (use isAbsolutePath=true since file is in CWD, not test data dir)
    MasterScore* reloaded = ScoreRW::readScore(u"capo-display-test.mscx", true);
    ASSERT_TRUE(reloaded);

    // Verify values
    EXPECT_EQ(reloaded->style().styleI(Sid::capoChordDisplayMode), int(CapoChordDisplayMode::STACKED));
    EXPECT_EQ(reloaded->style().styleB(Sid::capoChordParenthesized), false);

    delete score;
    delete reloaded;
}

//---------------------------------------------------------
//   Test that old scores without new style properties
//   get correct default values
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, capoDisplayModeDefaults)
{
    MasterScore* score = ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize.mscx");
    ASSERT_TRUE(score);

    // Scores without an explicit value should default to STACKED display with parentheses
    EXPECT_EQ(score->style().styleI(Sid::capoChordDisplayMode), int(CapoChordDisplayMode::STACKED));
    EXPECT_EQ(score->style().styleB(Sid::capoChordParenthesized), true);

    delete score;
}

//---------------------------------------------------------
//   Test that enhanced capo style properties round-trip
//   correctly through save/load (Phase 5 tests)
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, capoEnhancedStylesRoundTrip)
{
    MasterScore* score = ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize.mscx");
    ASSERT_TRUE(score);

    // Set non-default values for all enhanced capo style properties
    score->style().set(Sid::capoChordTextStyle, int(TextStyleType::HARMONY_A));
    score->style().set(Sid::capoChordStackedSpacing, Spatium(0.5));
    score->style().set(Sid::capoLabelVisible, false);
    score->style().set(Sid::capoLabelFormat, String(u"Capo: %1"));
    score->style().set(Sid::capoLabelTextStyle, int(TextStyleType::HARMONY_A));

    // Save (fatal: don't reload a possibly-stale file if the save failed)
    ASSERT_TRUE(ScoreRW::saveScore(score, u"capo-enhanced-test.mscx"));

    // Reload
    MasterScore* reloaded = ScoreRW::readScore(u"capo-enhanced-test.mscx", true);
    ASSERT_TRUE(reloaded);

    // Verify values
    EXPECT_EQ(reloaded->style().styleI(Sid::capoChordTextStyle), int(TextStyleType::HARMONY_A));
    EXPECT_DOUBLE_EQ(reloaded->style().styleS(Sid::capoChordStackedSpacing).val(), 0.5);
    EXPECT_EQ(reloaded->style().styleB(Sid::capoLabelVisible), false);
    EXPECT_EQ(reloaded->style().styleSt(Sid::capoLabelFormat), String(u"Capo: %1"));
    EXPECT_EQ(reloaded->style().styleI(Sid::capoLabelTextStyle), int(TextStyleType::HARMONY_A));

    delete score;
    delete reloaded;
}

//---------------------------------------------------------
//   Test that enhanced capo style properties have correct
//   default values
//---------------------------------------------------------
TEST_F(Engraving_ChordSymbolTests, capoEnhancedStylesDefaults)
{
    MasterScore* score = ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize.mscx");
    ASSERT_TRUE(score);

    // Verify defaults for enhanced capo style properties
    EXPECT_EQ(score->style().styleI(Sid::capoChordTextStyle), int(TextStyleType::HARMONY_B));
    EXPECT_DOUBLE_EQ(score->style().styleS(Sid::capoChordStackedSpacing).val(), 0.8);
    EXPECT_EQ(score->style().styleB(Sid::capoLabelVisible), true);
    EXPECT_EQ(score->style().styleSt(Sid::capoLabelFormat), String(u"Capo %1:"));
    EXPECT_EQ(score->style().styleI(Sid::capoLabelTextStyle), int(TextStyleType::HARMONY_B));

    delete score;
}
