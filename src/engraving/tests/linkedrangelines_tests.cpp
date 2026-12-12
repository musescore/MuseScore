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

#include <functional>
#include <set>

#include "engraving/dom/boxline.h"
#include "engraving/dom/capo.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fermata.h"
#include "engraving/dom/figuredbass.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/harmonicmark.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/harppedaldiagram.h"
#include "engraving/dom/letring.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mcursor.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/palmmute.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/pickscrape.h"
#include "engraving/dom/playtechannotation.h"
#include "engraving/dom/rasgueado.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/sticking.h"
#include "engraving/dom/symbol.h"
#include "engraving/dom/textline.h"
#include "engraving/dom/textlinebase.h"
#include "engraving/dom/tremolobar.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/vibrato.h"
#include "engraving/dom/whammybar.h"
#include "engraving/editing/edithairpin.h"
#include "engraving/editing/editspanner.h"
#include "engraving/editing/transaction/transaction.h"

#include "mocks/engravingconfigurationmock.h"
#include "utils/testutils.h"

using namespace mu::engraving;

//---------------------------------------------------------
//   Lines added over a range that covers a staff and its same-score linked staff
//   (e.g. standard + TAB) must end up once per staff, not twice.
//   staff 0 = original, staff 1 = linked to it, staff 2 = unrelated.
//---------------------------------------------------------

//! Two one-staff "voice" parts, four 4/4 measures of whole notes
static MasterScore* createTwoPartScore()
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"voice");
    c.addPart(u"voice");
    for (int track : { 0, 4 }) {
        c.move(track, Fraction(0, 1));
        if (track == 0) {
            c.addTimeSig(Fraction(4, 4));
        }
        for (int i = 0; i < 4; ++i) {
            c.addChord(60, TDuration(DurationType::V_WHOLE));
        }
    }
    MasterScore* score = c.score();
    score->doLayout();
    return score;
}

//! Inserts at staffIdx a staff of the same part, linked to `staff`
static void addLinkedStaff(MasterScore* score, Staff* staff, staff_idx_t staffIdx, bool tab)
{
    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    Staff* linkedStaff = Factory::createStaff(staff->part());
    linkedStaff->setPart(staff->part());
    score->undoInsertStaff(linkedStaff, staffIdx - staff->part()->staff(0)->idx(), false);
    Excerpt::cloneStaff(staff, linkedStaff);
    if (tab) {
        linkedStaff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::TAB_6COMMON));
    }
    score->endCmd();
}

//! Adds quarter notes in voice 2 of the first measure of staff 0
static void addSecondVoiceQuarters(MasterScore* score)
{
    MCursor c(score);
    c.move(1, Fraction(0, 1));
    for (int i = 0; i < 4; ++i) {
        c.addChord(67, TDuration(DurationType::V_QUARTER));
    }
    score->doLayout();
}

static void selectFirstTwoMeasures(Score* score, staff_idx_t staffStart, staff_idx_t staffEnd)
{
    score->selection().setRangeTicks(Fraction(0, 1), Fraction(2, 1), staffStart, staffEnd);
    score->selection().updateSelectedElements();
}

class Engraving_LinkedRangeLinesTests : public ::testing::TestWithParam<bool> // true: linked staff is TAB
{
protected:
    void SetUp() override
    {
        m_score = createTwoPartScore();
        addLinkedStaff(m_score, m_score->staff(0), 1, GetParam());
        ASSERT_EQ(m_score->nstaves(), 3);
        ASSERT_EQ(m_score->staff(0)->linkList().size(), 2u);
        ASSERT_TRUE(m_score->staff(1)->isLinked());

        // Measures 1-2 of the linked pair are range-selected
        selectFirstTwoMeasures(m_score, 0, 2);
    }

    void TearDown() override
    {
        delete m_score;
    }

    size_t countOn(ElementType type, staff_idx_t staffIdx) const
    {
        size_t count = 0;
        for (const auto& pair : m_score->spanner()) {
            if (pair.second->type() == type && pair.second->staffIdx() == staffIdx) {
                ++count;
            }
        }
        return count;
    }

    size_t countTotal(ElementType type) const
    {
        size_t count = 0;
        for (const auto& pair : m_score->spanner()) {
            if (pair.second->type() == type) {
                ++count;
            }
        }
        return count;
    }

    // Mirrors the loop of NotationInteraction::applyPaletteElementToRange for SLines
    // (the notation layer is not reachable from engraving tests)
    void addPaletteLineToRange(Spanner* prototype, bool ctrlModifier = false)
    {
        const Selection& sel = m_score->selection();
        m_score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
        bool firstStaffOnly = isSystemTextLine(prototype) && !ctrlModifier;
        const std::vector<staff_idx_t> staffIdxs = firstStaffOnly
                                                   ? std::vector<staff_idx_t> { 0 }
        : sel.staffIdxsToAddElement(prototype->type(), isSystemTextLine(prototype),
                                    ctrlModifier);
        for (staff_idx_t i : staffIdxs) {
            Spanner* spanner = toSpanner(prototype->clone());
            spanner->setScore(m_score);
            spanner->styleChanged();
            if (spanner->hasVoiceAssignmentProperties()) {
                spanner->setInitialTrackAndVoiceAssignment(staff2track(i), ctrlModifier);
            }
            EditSpanner::addSpanner(m_score->transactionManager()->currentOrDummyTransaction(), m_score, spanner, i,
                                    sel.startSegment(), sel.endSegment(), ctrlModifier);
        }
        m_score->endCmd();
        delete prototype;
    }

    void addHairpinsToSelection()
    {
        m_score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
        EditHairpin::addHairpins(m_score->transactionManager()->currentOrDummyTransaction(), m_score, HairpinType::CRESC_HAIRPIN);
        m_score->endCmd();
    }

    void expectOnePerLinkedStaff(ElementType type) const
    {
        EXPECT_EQ(countOn(type, 0), 1);
        EXPECT_EQ(countOn(type, 1), 1);
        EXPECT_EQ(countOn(type, 2), 0);
        EXPECT_EQ(countTotal(type), 2);
    }

    void expectCurrentVoiceOnlyHairpins(size_t expectedCount) const
    {
        size_t count = 0;
        for (const auto& pair : m_score->spanner()) {
            if (pair.second->isHairpin()) {
                EXPECT_EQ(toHairpin(pair.second)->voiceAssignment(), VoiceAssignment::CURRENT_VOICE_ONLY)
                    << "staff " << pair.second->staffIdx();
                ++count;
            }
        }
        EXPECT_EQ(count, expectedCount);
    }

    MasterScore* m_score = nullptr;
};

// the linked staff must not get a second hairpin
TEST_P(Engraving_LinkedRangeLinesTests, hairpinOnePerStaff)
{
    addHairpinsToSelection();

    expectOnePerLinkedStaff(ElementType::HAIRPIN);
}

TEST_P(Engraving_LinkedRangeLinesTests, ottavaOnePerStaff)
{
    m_score->cmdAddOttava(OttavaType::OTTAVA_8VA);

    expectOnePerLinkedStaff(ElementType::OTTAVA);
}

// palette pedal line through the EditSpanner::addSpanner range loop
TEST_P(Engraving_LinkedRangeLinesTests, paletteLineOnePerStaff)
{
    addPaletteLineToRange(Factory::createPedal(m_score->dummy()));

    expectOnePerLinkedStaff(ElementType::PEDAL);
}

// undoAddElement does not copy a whammy bar to a linked staff with another rstaff,
// so the range loop must add one to each staff
TEST_P(Engraving_LinkedRangeLinesTests, whammyBarKeepsOnePerStaff)
{
    addPaletteLineToRange(Factory::createWhammyBar(m_score->dummy()));

    expectOnePerLinkedStaff(ElementType::WHAMMY_BAR);
}

// a range with only the linked staff still gives one line on each staff of the pair
TEST_P(Engraving_LinkedRangeLinesTests, hairpinFromLinkedStaffRange)
{
    selectFirstTwoMeasures(m_score, 1, 2);

    addHairpinsToSelection();

    expectOnePerLinkedStaff(ElementType::HAIRPIN);
}

TEST_P(Engraving_LinkedRangeLinesTests, ottavaFromLinkedStaffRange)
{
    selectFirstTwoMeasures(m_score, 1, 2);

    m_score->cmdAddOttava(OttavaType::OTTAVA_8VA);

    expectOnePerLinkedStaff(ElementType::OTTAVA);
}

TEST_P(Engraving_LinkedRangeLinesTests, paletteLineFromLinkedStaffRange)
{
    selectFirstTwoMeasures(m_score, 1, 2);

    addPaletteLineToRange(Factory::createPedal(m_score->dummy()));

    expectOnePerLinkedStaff(ElementType::PEDAL);
}

// with Ctrl, a system text line goes to the staff and its linked staves only
TEST_P(Engraving_LinkedRangeLinesTests, ctrlSystemLineOnePerStaff)
{
    TextLine* textLine = Factory::createTextLine(m_score->dummy());
    textLine->setSystemFlag(true);

    addPaletteLineToRange(textLine, /*ctrlModifier*/ true);

    expectOnePerLinkedStaff(ElementType::TEXTLINE);
}

// the linked copy gets the same voice assignment as the original
// (the test configuration has dynamicsApplyToAllVoices off)
TEST_P(Engraving_LinkedRangeLinesTests, hairpinVoiceAssignmentOnLinkedStaff)
{
    addHairpinsToSelection();

    expectCurrentVoiceOnlyHairpins(2);
}

// same through the single-staff path, where no duplicate is involved
TEST_P(Engraving_LinkedRangeLinesTests, hairpinVoiceAssignmentFromSingleStaffRange)
{
    selectFirstTwoMeasures(m_score, 0, 1);

    addHairpinsToSelection();

    expectCurrentVoiceOnlyHairpins(2);
}

// a part with staves A, B and the linked copy of A below B
TEST(Engraving_LinkedRangeLinesNonContiguousTests, nonContiguousLinkGroup)
{
    MasterScore* score = createTwoPartScore();
    Staff* a = score->staff(0);

    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    Staff* b = Factory::createStaff(a->part());
    b->setPart(a->part());
    score->undoInsertStaff(b, 1, true);
    score->endCmd();
    addLinkedStaff(score, a, 2, false);

    ASSERT_EQ(score->nstaves(), 4);
    ASSERT_EQ(a->linkList().size(), 2u);
    ASSERT_TRUE(score->staff(2)->isLinked());
    ASSERT_FALSE(score->staff(1)->isLinked());

    selectFirstTwoMeasures(score, 0, 3);
    EXPECT_EQ(score->selection().staffIdxsToAddElement(ElementType::HAIRPIN), (std::vector<staff_idx_t> { 0, 1 }));

    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    EditHairpin::addHairpins(score->transactionManager()->currentOrDummyTransaction(), score, HairpinType::CRESC_HAIRPIN);
    score->endCmd();

    std::vector<size_t> hairpinsPerStaff(score->nstaves(), 0);
    for (const auto& pair : score->spanner()) {
        if (pair.second->isHairpin()) {
            ++hairpinsPerStaff.at(pair.second->staffIdx());
        }
    }
    EXPECT_EQ(hairpinsPerStaff, (std::vector<size_t> { 1, 1, 1, 0 }));

    delete score;
}

// same in a part score, and undo/redo takes all copies at once
TEST(Engraving_LinkedRangeLinesPartTests, hairpinInPartScore)
{
    MasterScore* score = createTwoPartScore();
    addLinkedStaff(score, score->staff(0), 1, true);
    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    Score* part = TestUtils::createPart(score, 0);
    score->endCmd();
    ASSERT_TRUE(part);
    ASSERT_EQ(part->nstaves(), 2);

    const auto hairpinsPerStaff = [](const Score* s) {
        std::vector<size_t> counts(s->nstaves(), 0);
        for (const auto& pair : s->spanner()) {
            if (pair.second->isHairpin()) {
                ++counts.at(pair.second->staffIdx());
            }
        }
        return counts;
    };

    selectFirstTwoMeasures(part, 0, 2);
    part->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    EditHairpin::addHairpins(part->transactionManager()->currentOrDummyTransaction(), part, HairpinType::CRESC_HAIRPIN);
    part->endCmd();

    EXPECT_EQ(hairpinsPerStaff(part), (std::vector<size_t> { 1, 1 }));
    EXPECT_EQ(hairpinsPerStaff(score), (std::vector<size_t> { 1, 1, 0 }));

    score->undoRedo(true, nullptr);
    EXPECT_EQ(hairpinsPerStaff(part), (std::vector<size_t> { 0, 0 }));
    EXPECT_EQ(hairpinsPerStaff(score), (std::vector<size_t> { 0, 0, 0 }));

    score->undoRedo(false, nullptr);
    EXPECT_EQ(hairpinsPerStaff(part), (std::vector<size_t> { 1, 1 }));
    EXPECT_EQ(hairpinsPerStaff(score), (std::vector<size_t> { 1, 1, 0 }));

    delete score;
}

// Each staff of a part shows its own voices. A staff with no chord starting in the range
// must not stop its linked staff from getting the ottava
TEST(Engraving_LinkedRangeLinesPartTests, ottavaWithOtherVoicesOnLinkedStaff)
{
    MasterScore* score = createTwoPartScore();
    addSecondVoiceQuarters(score);
    addLinkedStaff(score, score->staff(0), 1, true);
    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    Score* part = TestUtils::createPart(score, 0);
    score->endCmd();
    ASSERT_TRUE(part);

    // upper staff: the whole note only, lower staff: the quarters only
    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    score->excerpts().at(0)->setVoiceVisible(part->staff(0), 1, false);
    score->excerpts().at(0)->setVoiceVisible(part->staff(1), 0, false);
    score->endCmd();
    part->doLayout();
    ASSERT_EQ(part->nstaves(), 2);

    // beats 3 and 4, where the whole note does not start
    part->selection().setRangeTicks(Fraction(1, 2), Fraction(1, 1), 0, 2);
    part->selection().updateSelectedElements();
    ASSERT_FALSE(part->selection().firstChordRest(0));
    ASSERT_TRUE(part->selection().firstChordRest(VOICES));

    part->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    part->cmdAddOttava(OttavaType::OTTAVA_8VA);
    part->endCmd();

    std::vector<size_t> ottavasPerStaff(part->nstaves(), 0);
    for (const auto& pair : part->spanner()) {
        if (pair.second->isOttava()) {
            ++ottavasPerStaff.at(pair.second->staffIdx());
        }
    }
    EXPECT_EQ(ottavasPerStaff, (std::vector<size_t> { 1, 1 }));

    delete score;
}

// a hairpin added with Ctrl stays on the voice of its chord, and so do the linked copies
TEST(Engraving_LinkedRangeLinesVoiceTests, currentVoiceOverrideReachesLinkedStaff)
{
    using ECMock = ::testing::NiceMock<EngravingConfigurationMock>;
    auto configuration = muse::modularity::globalIoc()->resolve<IEngravingConfiguration>("utests");
    ECMock* mock = dynamic_cast<ECMock*>(configuration.get());
    ASSERT_TRUE(mock);

    MasterScore* score = createTwoPartScore();
    addSecondVoiceQuarters(score);
    addLinkedStaff(score, score->staff(0), 1, true);

    Segment* segment = score->firstMeasure()->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment);
    ChordRest* cr = toChordRest(segment->element(1));
    ASSERT_TRUE(cr);

    // without the override, the hairpin would apply to all voices
    ON_CALL(*mock, dynamicsApplyToAllVoices()).WillByDefault(::testing::Return(true));

    Hairpin* hairpin = Factory::createHairpin(score->dummy());
    score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
    EditHairpin::addHairpin(score->transactionManager()->currentOrDummyTransaction(), score, hairpin, cr, cr,
                            /*curVoiceOnlyOverride*/ true);
    score->endCmd();

    ON_CALL(*mock, dynamicsApplyToAllVoices()).WillByDefault(::testing::Return(false));

    EXPECT_EQ(hairpin->linkList().size(), 2u);
    for (EngravingObject* linked : hairpin->linkList()) {
        const Hairpin* copy = toHairpin(toEngravingItem(linked));
        EXPECT_EQ(copy->voice(), 1) << "staff " << copy->staffIdx();
        EXPECT_EQ(copy->voiceAssignment(), VoiceAssignment::CURRENT_VOICE_ONLY) << "staff " << copy->staffIdx();
    }

    delete score;
}

INSTANTIATE_TEST_SUITE_P(LinkedStaffKinds, Engraving_LinkedRangeLinesTests, ::testing::Bool(),
                         [](const ::testing::TestParamInfo<bool>& info) { return info.param ? "LinkedTab" : "LinkedStandard"; });

//---------------------------------------------------------
//   stavesForUndoAddElement must name the staves undoAddElement really puts an element on
//---------------------------------------------------------

namespace {
enum class Linking {
    LinkedStandard,
    LinkedTab,
    PartOnly,          // no same-score link, staff 0 is linked to a part score
    LinkedTabAndPart,
};

std::string linkingName(const ::testing::TestParamInfo<Linking>& info)
{
    switch (info.param) {
    case Linking::LinkedStandard: return "LinkedStandard";
    case Linking::LinkedTab: return "LinkedTab";
    case Linking::PartOnly: return "PartOnly";
    case Linking::LinkedTabAndPart: return "LinkedTabAndPart";
    }
    return {};
}
}

class Engraving_ReplicationQueryTests : public ::testing::TestWithParam<Linking>
{
protected:
    void SetUp() override
    {
        m_score = createTwoPartScore();
        const Linking linking = GetParam();
        if (linking != Linking::PartOnly) {
            addLinkedStaff(m_score, m_score->staff(0), 1, linking != Linking::LinkedStandard);
        }
        if (linking == Linking::PartOnly || linking == Linking::LinkedTabAndPart) {
            m_score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
            TestUtils::createPart(m_score, 0);
            m_score->endCmd();
            ASSERT_EQ(m_score->scoreList().size(), 2u);
        }
        selectFirstTwoMeasures(m_score, 0, 2);
    }

    void TearDown() override
    {
        delete m_score;
    }

    void expectQueryMatches(EngravingItem* element, bool ctrlModifier = false)
    {
        SCOPED_TRACE(std::string(element->typeName()) + (ctrlModifier ? " +ctrl" : ""));

        const ElementType type = element->type();
        const bool isSystemLine = isSystemTextLine(element);
        Staff* staff = m_score->staff(0);
        const std::vector<Staff*> queried = m_score->stavesForUndoAddElement(type, isSystemLine, staff, true, ctrlModifier);

        m_score->startCmd(TranslatableString::untranslatable("Linked range lines tests"));
        if (element->isSpanner()) {
            EditSpanner::addSpanner(m_score->transactionManager()->currentOrDummyTransaction(), m_score, toSpanner(element), 0,
                                    m_score->selection().startSegment(), m_score->selection().endSegment(), ctrlModifier);
        } else {
            m_score->undoAddElement(element, true, ctrlModifier);
        }
        m_score->endCmd();

        std::set<Staff*> actual;
        for (EngravingObject* linked : element->linkList()) {
            actual.insert(toEngravingItem(linked)->staff());
        }
        EXPECT_EQ(std::set<Staff*>(queried.begin(), queried.end()), actual);

        selectFirstTwoMeasures(m_score, 0, 2);
        const std::vector<staff_idx_t> expected = muse::contains(actual, m_score->staff(1))
                                                  ? std::vector<staff_idx_t> { 0 }
        : std::vector<staff_idx_t> { 0, 1 };
        EXPECT_EQ(m_score->selection().staffIdxsToAddElement(type, isSystemLine, ctrlModifier), expected);
    }

    MasterScore* m_score = nullptr;
};

// covers the per-type cloning in undoAddElement, not the note- and chord-anchored types
TEST_P(Engraving_ReplicationQueryTests, queryMatchesUndoAddElement)
{
    DummyParent* dummy = m_score->dummy();
    expectQueryMatches(Factory::createHairpin(dummy));
    expectQueryMatches(Factory::createOttava(dummy));
    Trill* trill = Factory::createTrill(dummy);
    trill->setTrillType(TrillType::TRILL_LINE); // creates the ornament that linkedClone copies
    expectQueryMatches(trill);
    expectQueryMatches(Factory::createVibrato(dummy));
    expectQueryMatches(Factory::createTextLine(dummy));
    expectQueryMatches(Factory::createBoxLine(dummy));
    expectQueryMatches(Factory::createPedal(dummy));
    expectQueryMatches(Factory::createLetRing(dummy));
    expectQueryMatches(Factory::createPalmMute(dummy));
    expectQueryMatches(Factory::createWhammyBar(dummy));
    expectQueryMatches(Factory::createRasgueado(dummy));
    expectQueryMatches(Factory::createHarmonicMark(dummy));
    expectQueryMatches(Factory::createPickScrape(dummy));

    Segment* segment = m_score->firstMeasure()->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    ASSERT_TRUE(segment);
    const std::vector<std::function<EngravingItem* ()> > segmentItems {
        [&]() { return Factory::createDynamic(segment); },
        [&]() { return Factory::createExpression(segment); },
        [&]() { return Factory::createStaffText(segment); },
        [&]() { return Factory::createSticking(segment); },
        [&]() { return Factory::createHarmony(segment); },
        [&]() { return Factory::createFermata(segment); },
        [&]() { return Factory::createCapo(segment); },
        [&]() { return Factory::createPlayTechAnnotation(segment, PlayingTechniqueType::Pizzicato, TextStyleType::STAFF); },
        [&]() { return Factory::createHarpPedalDiagram(segment); },
        [&]() { return Factory::createFiguredBass(segment); },
        [&]() { return Factory::createSymbol(segment); },
        [&]() { return Factory::createTremoloBar(segment); },
    };
    for (const auto& create : segmentItems) {
        EngravingItem* item = create();
        item->setTrack(0);
        item->setOwnershipParent(segment);
        expectQueryMatches(item);
    }

    for (bool ctrlModifier : { false, true }) {
        TextLine* systemLine = Factory::createTextLine(dummy);
        systemLine->setSystemFlag(true);
        expectQueryMatches(systemLine, ctrlModifier);
    }
}

INSTANTIATE_TEST_SUITE_P(Linkings, Engraving_ReplicationQueryTests,
                         ::testing::Values(Linking::LinkedStandard, Linking::LinkedTab, Linking::PartOnly, Linking::LinkedTabAndPart),
                         linkingName);
