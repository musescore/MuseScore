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
#include <memory>
#include <vector>

#include <QMimeData>

#include "global/containers.h"

#include "engraving/compat/engravingcompat.h"
#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurerepeat.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/system.h"

#include "engraving/editing/editkeysig.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/editstavesharing.h"
#include "engraving/editing/editsystemlocks.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/internal/qmimedataadapter.h"

#include "utils/scorerw.h"

using namespace mu::engraving;
using namespace muse;

static const io::path_t MEASUREREPEAT_KEEPTOGETHER_DATA_DIR("measurerepeatkeeptogether_data/");

// Layout keeps the measures of 2- and 4-measure repeats on the same system, unless something explicit splits them
class Engraving_MeasureRepeatKeepTogetherTests : public ::testing::Test
{
protected:
    static constexpr int NUM_MEASURES = 8;
    // The repeats go on the second instrument: the first one's measure rests keep the measures as wide as before
    static constexpr staff_idx_t GROUP_STAFF = 1;

    // Two single-staff instruments, four measures to a system
    void SetUp() override
    {
        m_score.reset(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
        for (int i = 0; i < 2; ++i) {
            Part* part = new Part(m_score.get());
            m_score->appendPart(part);
            m_score->appendStaff(Factory::createStaff(part));
        }
        ASSERT_TRUE(edit([&](Transaction& tx) {
            m_score->appendMeasures(tx, NUM_MEASURES);
            setPageWidth(m_score.get());
        }));
        ASSERT_EQ(system(1), system(4));
        ASSERT_NE(system(4), system(5));
    }

    // Wide enough for four measures, so that the systems break after measure 4
    static void setPageWidth(Score* score)
    {
        score->undoChangeStyleVal(Sid::pageWidth, 125.0 / INCH);
        score->undoChangeStyleVal(Sid::pagePrintableWidth, 95.0 / INCH);
    }

    Measure* measure(int number, const Score* score = nullptr) const
    {
        return (score ? score : m_score.get())->measureAtIdx(number - 1);
    }

    System* system(int measureNumber, const Score* score = nullptr) const
    {
        return measure(measureNumber, score)->system();
    }

    Ret edit(const std::function<void(Transaction&)>& func)
    {
        return m_score->transactionManager()->transaction(TranslatableString::untranslatable("Measure repeat keep together tests"), func);
    }

    Ret addRepeat(int firstMeasureNumber, int numMeasures)
    {
        return edit([&](Transaction& tx) {
            EditMeasureRepeat::addMeasureRepeat(tx, m_score.get(), measure(firstMeasureNumber), numMeasures, GROUP_STAFF);
        });
    }

    Ret deleteRepeat(int measureNumber)
    {
        return edit([&](Transaction&) {
            m_score->deleteItem(measure(measureNumber)->measureRepeatElement(GROUP_STAFF));
        });
    }

    // Open, as in a tab: parts that are not open are not laid out
    Score* createPart(const std::vector<Part*>& parts)
    {
        Score* part = m_score->createScore();
        Excerpt* excerpt = new Excerpt(m_score.get());
        excerpt->setExcerptScore(part);
        excerpt->setParts(parts);
        excerpt->setName(parts.front()->partName());
        EXPECT_TRUE(edit([&](Transaction&) {
            Excerpt::createExcerpt(excerpt);
            m_score->excerpts().push_back(excerpt);
            part->setIsOpen(true);
            setPageWidth(part);
        }));
        return part;
    }

    Ret setBreak(int measureNumber, LayoutBreakType type, bool set, Score* score = nullptr)
    {
        return edit([&](Transaction&) {
            measure(measureNumber, score)->undoSetBreak(set, type);
        });
    }

    Ret setLineBreak(int measureNumber, bool lineBreak)
    {
        return setBreak(measureNumber, LayoutBreakType::LINE, lineBreak);
    }

    Ret lockSystem(int measureNumber)
    {
        return edit([&](Transaction& tx) {
            EditSystemLocks::makeIntoSystem(tx, m_score.get(), measure(measureNumber), measure(measureNumber));
        });
    }

    Ret unlockSystem(int measureNumber)
    {
        return edit([&](Transaction& tx) {
            EditSystemLocks::undoRemoveSystemLock(tx, measure(measureNumber)->systemLock());
        });
    }

    // Copies measures `first` to `last` of the repeats' staff and pastes them at measure `target`
    Ret pasteMeasures(int first, int last, int target)
    {
        m_score->select(measure(first), SelectType::RANGE, GROUP_STAFF);
        m_score->select(measure(last), SelectType::RANGE, GROUP_STAFF);
        QMimeData mimeData;
        mimeData.setData(m_score->selection().mimeType(), m_score->selection().mimeData().toQByteArray());
        QMimeDataAdapter mimeDataAdapter(&mimeData);

        m_score->select(measure(target)->first(SegmentType::ChordRest)->element(staff2track(GROUP_STAFF)));
        return edit([&](Transaction& tx) {
            Paste::paste(tx, m_score.get(), &mimeDataAdapter, nullptr);
        });
    }

    // On the first instrument, not the repeats' one
    Ret addKeyChange(int measureNumber)
    {
        KeySigEvent key;
        key.setConcertKey(Key::D);
        return edit([&](Transaction& tx) {
            EditKeySig::undoChangeKeySig(tx, m_score.get(), m_score->staff(0), measure(measureNumber)->tick(), key);
        });
    }

    // Lays out again from that measure on, as an edit there does, without changing its width
    Ret relayoutFrom(int measureNumber)
    {
        return edit([&](Transaction&) {
            measure(measureNumber)->triggerLayout();
        });
    }

    // Both instruments become flutes, which can share a staff
    Ret combineOntoSharedStaff()
    {
        const Instrument flute = Instrument::fromTemplate(searchTemplate(u"flute"));
        return edit([&](Transaction& tx) {
            for (Part* part : m_score->parts()) {
                EditPart::replacePartInstrument(tx, m_score.get(), part, flute);
            }
            EditStaveSharing::toggleStaveSharing(tx, m_score.get(), true);
        });
    }

    Ret setSecondInstrumentVisible(bool visible)
    {
        return edit([&](Transaction& tx) {
            EditPart::setPartVisible(tx, m_score.get(), m_score->parts().back(), visible);
        });
    }

    std::unique_ptr<MasterScore> m_score;
};

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, Added_HasNoNoBreak)
{
    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_FALSE(measure(4)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, Group_StaysOnOneSystem)
{
    ASSERT_TRUE(addRepeat(3, 4));

    EXPECT_EQ(system(3), system(4));
    EXPECT_EQ(system(3), system(5));
    EXPECT_EQ(system(3), system(6));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, Deleted_MeasuresBreakAgain)
{
    ASSERT_TRUE(addRepeat(4, 2));

    ASSERT_TRUE(deleteRepeat(4));

    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, Deleted_KeepsNoBreak)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(setBreak(4, LayoutBreakType::NOBREAK, true));

    ASSERT_TRUE(deleteRepeat(4));

    EXPECT_TRUE(measure(4)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, LineBreakInsideGroup_SplitsIt)
{
    ASSERT_TRUE(addRepeat(4, 2));

    ASSERT_TRUE(setLineBreak(4, true));

    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, LineBreaksInsideGroup_EditEarlierKeepsCourtesyKeySignature)
{
    ASSERT_TRUE(addRepeat(4, 4));
    ASSERT_TRUE(setLineBreak(4, true));
    ASSERT_TRUE(setLineBreak(5, true));
    ASSERT_TRUE(addKeyChange(6));

    ASSERT_TRUE(relayoutFrom(1));

    const Segment* courtesy = measure(5)->findSegmentR(SegmentType::KeySigAnnounce, measure(5)->ticks());
    ASSERT_TRUE(courtesy);
    EXPECT_TRUE(courtesy->enabled());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, LineBreakInsideGroupRemoved_JoinsIt)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(setLineBreak(4, true));

    ASSERT_TRUE(setLineBreak(4, false));

    EXPECT_EQ(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossLineBreak_RemovesIt)
{
    ASSERT_TRUE(setLineBreak(4, true));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_FALSE(measure(4)->lineBreak());
    EXPECT_EQ(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossLineBreak_UndoRestoresIt)
{
    ASSERT_TRUE(setLineBreak(4, true));
    ASSERT_TRUE(addRepeat(4, 2));

    m_score->undoRedo(true, nullptr);

    EXPECT_FALSE(measure(4)->isMeasureRepeatGroup(GROUP_STAFF));
    EXPECT_TRUE(measure(4)->lineBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossPageBreak_RemovesIt)
{
    ASSERT_TRUE(setBreak(4, LayoutBreakType::PAGE, true));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_FALSE(measure(4)->pageBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossSectionBreak_KeepsIt)
{
    ASSERT_TRUE(setBreak(4, LayoutBreakType::SECTION, true));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_TRUE(measure(4)->isMeasureRepeatGroupWithNextM(GROUP_STAFF));
    EXPECT_TRUE(measure(4)->sectionBreak());
    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossSystemLock_KeepsIt)
{
    ASSERT_TRUE(lockSystem(4));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_TRUE(measure(4)->isMeasureRepeatGroupWithNextM(GROUP_STAFF));
    EXPECT_TRUE(measure(4)->isEndOfSystemLock());
    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedAcrossNoBreak_KeepsIt)
{
    ASSERT_TRUE(setBreak(4, LayoutBreakType::NOBREAK, true));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_TRUE(measure(4)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedInMainScore_RemovesLineBreakInPart)
{
    Score* part = createPart({ m_score->parts().back() });
    ASSERT_TRUE(setBreak(4, LayoutBreakType::LINE, true, part));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_FALSE(measure(4, part)->lineBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, AddedInMainScore_KeepsLineBreakInPartWithoutTheInstrument)
{
    Score* part = createPart({ m_score->parts().front() });
    ASSERT_TRUE(setBreak(4, LayoutBreakType::LINE, true, part));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_TRUE(measure(4, part)->lineBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, PastedAcrossLineBreak_RemovesIt)
{
    ASSERT_TRUE(addRepeat(1, 2));
    ASSERT_TRUE(setLineBreak(4, true));

    ASSERT_TRUE(pasteMeasures(1, 2, 4));

    EXPECT_FALSE(measure(4)->lineBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, PastedAcrossPageBreak_RemovesIt)
{
    ASSERT_TRUE(addRepeat(1, 2));
    ASSERT_TRUE(setBreak(4, LayoutBreakType::PAGE, true));

    ASSERT_TRUE(pasteMeasures(1, 2, 4));

    EXPECT_FALSE(measure(4)->pageBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, PastedInMainScore_RemovesLineBreakInPart)
{
    Score* part = createPart({ m_score->parts().back() });
    ASSERT_TRUE(addRepeat(1, 2));
    ASSERT_TRUE(setBreak(4, LayoutBreakType::LINE, true, part));

    ASSERT_TRUE(pasteMeasures(1, 2, 4));

    EXPECT_FALSE(measure(4, part)->lineBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, PastedAcrossSectionBreak_KeepsIt)
{
    ASSERT_TRUE(addRepeat(1, 2));
    ASSERT_TRUE(setBreak(4, LayoutBreakType::SECTION, true));

    ASSERT_TRUE(pasteMeasures(1, 2, 4));

    EXPECT_TRUE(measure(4)->sectionBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, PastedAcrossSystemLock_KeepsIt)
{
    ASSERT_TRUE(addRepeat(1, 2));
    ASSERT_TRUE(lockSystem(4));

    ASSERT_TRUE(pasteMeasures(1, 2, 4));

    EXPECT_TRUE(measure(4)->isEndOfSystemLock());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, SystemLockEndingInsideGroup_SplitsIt)
{
    ASSERT_TRUE(addRepeat(4, 2));

    ASSERT_TRUE(lockSystem(4));

    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, SystemLocksOnBothSidesOfJoin_OneRemoved_KeepsSplit)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(lockSystem(4));
    ASSERT_TRUE(lockSystem(5));

    ASSERT_TRUE(unlockSystem(4));

    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, SystemLockStartingInsideGroup_EditEarlierKeepsHeader)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(lockSystem(5));

    ASSERT_TRUE(relayoutFrom(1));

    EXPECT_TRUE(measure(5)->header());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, SystemLocksOnBothSidesOfJoin_BothRemoved_JoinsGroup)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(lockSystem(4));
    ASSERT_TRUE(lockSystem(5));

    ASSERT_TRUE(unlockSystem(4));
    ASSERT_TRUE(unlockSystem(5));

    EXPECT_EQ(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, HiddenInstrument_DoesNotKeepMeasuresTogether)
{
    ASSERT_TRUE(addRepeat(4, 2));

    ASSERT_TRUE(setSecondInstrumentVisible(false));

    EXPECT_NE(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, InstrumentsOnSharedStaff_KeepMeasuresTogether)
{
    ASSERT_TRUE(addRepeat(4, 2));

    ASSERT_TRUE(combineOntoSharedStaff());

    ASSERT_TRUE(m_score->parts().back()->sharedPart());
    EXPECT_EQ(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, HiddenInstrumentShownAgain_KeepsMeasuresTogether)
{
    ASSERT_TRUE(addRepeat(4, 2));
    ASSERT_TRUE(setSecondInstrumentVisible(false));

    ASSERT_TRUE(setSecondInstrumentVisible(true));

    EXPECT_EQ(system(4), system(5));
}

TEST_F(Engraving_MeasureRepeatKeepTogetherTests, Part_GroupStaysOnOneSystem)
{
    Score* part = createPart(m_score->parts());
    ASSERT_NE(system(4, part), system(5, part));

    ASSERT_TRUE(addRepeat(4, 2));

    EXPECT_EQ(system(4, part), system(5, part));
}

// keeptogether-478.mscz, made in 4.7.8, where adding a repeat added no-breaks to keep its measures together.
// Flute: bars 1-2 untouched, 3-4 line break after bar 3, 5-6 no-break removed, 7-10 untouched, 11-12 system lock of
// bar 11 alone, 13 one-measure repeat, 14-15 section break after bar 14, 16-17 system lock of bar 17 alone.
// Oboe: no repeats. Flute part and Oboe part: no no-breaks, line break after bar 1
class Engraving_MeasureRepeatKeepTogetherCompatTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score.reset(ScoreRW::readScore(MEASUREREPEAT_KEEPTOGETHER_DATA_DIR + "keeptogether-478.mscz"));
        ASSERT_TRUE(m_score);
        ASSERT_EQ(m_score->parts().size(), 2u);
        for (Excerpt* excerpt : m_score->excerpts()) {
            if (excerpt->name() == u"Flute") {
                m_flutePart = excerpt->excerptScore();
            } else if (excerpt->name() == u"Oboe") {
                m_oboePart = excerpt->excerptScore();
            }
        }
        ASSERT_TRUE(m_flutePart);
        ASSERT_TRUE(m_oboePart);
    }

    // As on opening
    void doCompat()
    {
        compat::EngravingCompat::doPreLayoutCompatIfNeeded(m_score.get());
        m_score->setLayoutAll();
        m_score->doLayout();
    }

    Measure* measure(int number, const Score* score = nullptr) const
    {
        Measure* m = m_score->measureAtIdx(number - 1);
        return score ? score->tick2measure(m->tick()) : m;
    }

    // The index of each measure's system
    std::vector<size_t> systemIndices() const
    {
        std::vector<size_t> indices;
        for (const Measure* m = m_score->firstMeasure(); m; m = m->nextMeasure()) {
            indices.push_back(muse::indexOf(m_score->systems(), m->system()));
        }
        return indices;
    }

    Ret addNoBreak(int measureNumber, Score* score)
    {
        return score->transactionManager()->transaction(TranslatableString::untranslatable("Measure repeat keep together tests"),
                                                        [&](Transaction&) {
            measure(measureNumber, score)->undoSetBreak(true, LayoutBreakType::NOBREAK);
        });
    }

    std::unique_ptr<MasterScore> m_score;
    Score* m_flutePart = nullptr;
    Score* m_oboePart = nullptr;
};

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, NoBreaksInsideGroups_Removed)
{
    ASSERT_TRUE(measure(1)->noBreak());
    ASSERT_TRUE(measure(7)->noBreak());

    doCompat();

    EXPECT_FALSE(measure(1)->noBreak());
    EXPECT_FALSE(measure(7)->noBreak());
    EXPECT_FALSE(measure(8)->noBreak());
    EXPECT_FALSE(measure(9)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, LayoutUnchanged)
{
    m_score->setLayoutAll();
    m_score->doLayout();
    const std::vector<size_t> systemsBefore = systemIndices();

    doCompat();

    EXPECT_EQ(systemIndices(), systemsBefore);
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, NoBreakBeforeLock_Removed_GroupStaysSplit)
{
    ASSERT_TRUE(measure(16)->noBreak());

    doCompat();

    EXPECT_FALSE(measure(16)->noBreak());
    EXPECT_NE(measure(16)->system(), measure(17)->system());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, BreaksInsideGroups_Kept)
{
    doCompat();

    EXPECT_TRUE(measure(3)->lineBreak());
    EXPECT_NE(measure(3)->system(), measure(4)->system());
    EXPECT_TRUE(measure(14)->sectionBreak());
    EXPECT_NE(measure(14)->system(), measure(15)->system());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, HiddenInstrument_NoBreakKept)
{
    m_score->parts().front()->setShow(false);

    doCompat();

    EXPECT_TRUE(measure(1)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, NoBreakOutsideGroups_Kept)
{
    ASSERT_TRUE(addNoBreak(12, m_score.get()));

    doCompat();

    EXPECT_TRUE(measure(12)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, Part_NoBreakInsideGroup_Removed)
{
    ASSERT_TRUE(addNoBreak(7, m_flutePart));

    doCompat();

    EXPECT_FALSE(measure(7, m_flutePart)->noBreak());
}

TEST_F(Engraving_MeasureRepeatKeepTogetherCompatTests, PartWithoutTheRepeats_NoBreakKept)
{
    ASSERT_TRUE(addNoBreak(7, m_oboePart));

    doCompat();

    EXPECT_TRUE(measure(7, m_oboePart)->noBreak());
}
