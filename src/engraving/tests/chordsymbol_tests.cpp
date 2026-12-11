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

#include <memory>
#include <set>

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

//---------------------------------------------------------
//   Regression tests for Jazz realization of 11th chords
//---------------------------------------------------------
static std::set<int> realizedPitchClasses(Harmony* harmony, bool literal)
{
    const RealizedHarmony::PitchMap notes = harmony->realizedHarmony().generateNotes(
        harmony->rootTpc(), Tpc::TPC_INVALID, literal, Voicing::CLOSE, 0);

    std::set<int> result;
    for (const auto& note : notes) {
        result.insert(note.first % 12);
    }
    return result;
}

static std::vector<Harmony*> collectChordSymbols(MasterScore* score)
{
    std::vector<Harmony*> result;
    for (Segment* segment = score->firstSegment(SegmentType::ChordRest); segment; segment = segment->next1()) {
        EngravingItem* item = segment->findAnnotation(ElementType::HARMONY, 0, score->ntracks());
        if (item && item->isHarmony()) {
            result.push_back(toHarmony(item));
        }
    }
    return result;
}

TEST_F(Engraving_ChordSymbolTests, testRealizeJazzAndLiteral11ths)
{
    // Both measures contain chord symbols and rests, not pre-realized notes.
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize-11ths.mscx"));
    ASSERT_NE(score, nullptr);
    score->doLayout();

    const std::vector<Harmony*> symbols = collectChordSymbols(score.get());
    ASSERT_EQ(symbols.size(), 2u);

    // Jazz keeps the 11th (F for C11; C-flat for G-flat 11) and omits the third.
    EXPECT_EQ(realizedPitchClasses(symbols[0], false), (std::set<int> { 0, 2, 5, 7, 10 }));
    EXPECT_EQ(realizedPitchClasses(symbols[1], false), (std::set<int> { 1, 4, 6, 8, 11 }));

    // Literal includes both the third and the 11th.
    EXPECT_EQ(realizedPitchClasses(symbols[0], true), (std::set<int> { 0, 2, 4, 5, 7, 10 }));
    EXPECT_EQ(realizedPitchClasses(symbols[1], true), (std::set<int> { 1, 4, 6, 8, 10, 11 }));
}

TEST_F(Engraving_ChordSymbolTests, testRealizeThirteenthChordControls)
{
    // A 13th chord falls through the same switch case as an 11th chord.
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize-13ths.mscx"));
    ASSERT_NE(score, nullptr);
    score->doLayout();

    const std::vector<Harmony*> symbols = collectChordSymbols(score.get());
    ASSERT_EQ(symbols.size(), 2u);

    // Jazz C13 and G-flat 13 retain their thirds and 13ths, without the 11th.
    EXPECT_EQ(realizedPitchClasses(symbols[0], false), (std::set<int> { 0, 2, 4, 7, 9, 10 }));
    EXPECT_EQ(realizedPitchClasses(symbols[1], false), (std::set<int> { 1, 3, 4, 6, 8, 10 }));

    // Literal 13ths retain the 11th as well.
    EXPECT_EQ(realizedPitchClasses(symbols[0], true), (std::set<int> { 0, 2, 4, 5, 7, 9, 10 }));
    EXPECT_EQ(realizedPitchClasses(symbols[1], true), (std::set<int> { 1, 3, 4, 6, 8, 10, 11 }));
}

TEST_F(Engraving_ChordSymbolTests, testRealizeMinor11PreservesThird)
{
    // A minor third is a whole step below the natural 11th, so it may remain.
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(CHORDSYMBOL_DATA_DIR + u"realize-minor11ths.mscx"));
    ASSERT_NE(score, nullptr);
    score->doLayout();

    const std::vector<Harmony*> symbols = collectChordSymbols(score.get());
    ASSERT_EQ(symbols.size(), 2u);

    // In both modes, Cm11 contains E-flat and F; G-flat minor 11 contains A and C-flat.
    const std::set<int> cMinor11 = { 0, 2, 3, 5, 7, 10 };
    const std::set<int> gFlatMinor11 = { 1, 4, 6, 8, 9, 11 };
    EXPECT_EQ(realizedPitchClasses(symbols[0], false), cMinor11);
    EXPECT_EQ(realizedPitchClasses(symbols[1], false), gFlatMinor11);
    EXPECT_EQ(realizedPitchClasses(symbols[0], true), cMinor11);
    EXPECT_EQ(realizedPitchClasses(symbols[1], true), gFlatMinor11);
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
