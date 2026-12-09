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

#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/sticking.h"
#include "engraving/dom/system.h"
#include "engraving/rendering/score/chordlayout.h"

#include "utils/scorerw.h"

using namespace mu::engraving;
using mu::engraving::rendering::score::ChordLayout;

static const String STICKING_DATA_DIR("sticking_data/");

static constexpr track_idx_t PERCUSSION_TRACK = 0;
static constexpr track_idx_t TAB_TRACK = VOICES;
static constexpr track_idx_t JIANPU_TRACK = 2 * VOICES;

class Engraving_StickingTests : public ::testing::Test
{
public:
    void SetUp() override
    {
        /* The score has three staves and two 4/4 measures. Each chord and rest in this list has a sticking:
         *
         *   percussion  m1: black head, circled dot head, ornate X head, quarter rest
         *               m2: full-measure rest
         *   tablature   m1: frets 0, 5 and 12
         *   jianpu      m1: half rest on beat 3 */
        m_score = ScoreRW::readScore(STICKING_DATA_DIR + u"sticking.mscx");
        ASSERT_TRUE(m_score);
    }

    void TearDown() override
    {
        delete m_score;
        m_score = nullptr;
    }

    Segment* segmentAt(const Fraction& tick) const
    {
        return m_score->tick2segment(tick, true, SegmentType::ChordRest);
    }

    double tolerance() const
    {
        return 1e-3 * m_score->style().spatium();
    }

    const EngravingItem* stickingAt(const Segment* segment, track_idx_t track) const
    {
        return segment->findAnnotation(ElementType::STICKING, track, track);
    }

    double centerX(const EngravingItem* item) const
    {
        return item->pagePos().x() + item->ldata()->bbox().center().x();
    }

    //! Gives the centre of a sticking when the layout uses only the width of a black notehead.
    double blackNoteheadCenterX(const Segment* segment, const EngravingItem* sticking) const
    {
        const double staffMag = sticking->staff()->staffMag(sticking);
        return segment->pagePos().x() + 0.5 * sticking->symWidth(SymId::noteheadBlack) * staffMag;
    }

    void expectCenteredOnChord(const Fraction& tick) const
    {
        SCOPED_TRACE(tick.toString().toStdString());
        const Segment* segment = segmentAt(tick);
        ASSERT_TRUE(segment);
        const EngravingItem* item = segment->element(PERCUSSION_TRACK);
        ASSERT_TRUE(item && item->isChord());
        const EngravingItem* sticking = stickingAt(segment, PERCUSSION_TRACK);
        ASSERT_TRUE(sticking);

        const double chordCenterX = item->pagePos().x() + ChordLayout::centerX(toChord(item));
        // The two centres must be different. Then the test shows that the sticking follows the chord.
        ASSERT_GT(std::abs(chordCenterX - blackNoteheadCenterX(segment, sticking)), 100 * tolerance());

        EXPECT_NEAR(centerX(sticking), chordCenterX, tolerance());
    }

    void expectCenteredOnRest(const Fraction& tick) const
    {
        SCOPED_TRACE(tick.toString().toStdString());
        const Segment* segment = segmentAt(tick);
        ASSERT_TRUE(segment);
        const EngravingItem* item = segment->element(PERCUSSION_TRACK);
        ASSERT_TRUE(item && item->isRest());
        const EngravingItem* sticking = stickingAt(segment, PERCUSSION_TRACK);
        ASSERT_TRUE(sticking);

        const double restCenterX = centerX(item);
        ASSERT_GT(std::abs(restCenterX - blackNoteheadCenterX(segment, sticking)), 100 * tolerance());

        EXPECT_NEAR(centerX(sticking), restCenterX, tolerance());
    }

    MasterScore* m_score = nullptr;
};

TEST_F(Engraving_StickingTests, centeredOnWideNoteheads)
{
    expectCenteredOnChord(Fraction(1, 4)); // circled dot
    expectCenteredOnChord(Fraction(2, 4)); // ornate X
}

TEST_F(Engraving_StickingTests, centeredOnRests)
{
    expectCenteredOnRest(Fraction(3, 4)); // quarter rest

    const Segment* segment = segmentAt(Fraction(4, 4));
    ASSERT_TRUE(segment);
    const EngravingItem* item = segment->element(PERCUSSION_TRACK);
    ASSERT_TRUE(item && item->isRest() && toRest(item)->isFullMeasureRest());
    expectCenteredOnRest(Fraction(4, 4));
}

//! A jianpu rest has no symbol. It is drawn as the digit 0, and its bbox is the box of that digit.
TEST_F(Engraving_StickingTests, centeredOnJianpuRest)
{
    const Segment* segment = segmentAt(Fraction(2, 4));
    ASSERT_TRUE(segment);
    const EngravingItem* item = segment->element(JIANPU_TRACK);
    ASSERT_TRUE(item && item->isRest() && toRest(item)->onJianpuStaff());
    ASSERT_EQ(toRest(item)->ldata()->sym(), SymId::noSym);
    const EngravingItem* sticking = stickingAt(segment, JIANPU_TRACK);
    ASSERT_TRUE(sticking);

    EXPECT_NEAR(centerX(sticking), centerX(item), tolerance());
}

//! A full-measure rest is centred in the measure after the spacing is done. A sticking on it that is as wide as
//! the measure must still be centred on the rest and stay inside the measure.
TEST_F(Engraving_StickingTests, wideStickingOnFullMeasureRestStaysInMeasure)
{
    const Segment* segment = segmentAt(Fraction(4, 4));
    ASSERT_TRUE(segment);
    const EngravingItem* item = segment->element(PERCUSSION_TRACK);
    ASSERT_TRUE(item && item->isRest() && toRest(item)->isFullMeasureRest());
    Sticking* sticking = toSticking(const_cast<EngravingItem*>(stickingAt(segment, PERCUSSION_TRACK)));
    ASSERT_TRUE(sticking);

    sticking->undoChangeProperty(Pid::TEXT, String(u"RLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRLRL"));
    m_score->doLayout();

    const Measure* measure = segment->measure();
    const double left = sticking->pagePos().x() + sticking->ldata()->bbox().left();
    const double right = sticking->pagePos().x() + sticking->ldata()->bbox().right();
    EXPECT_NEAR(centerX(sticking), centerX(item), tolerance());
    EXPECT_GE(left, measure->pagePos().x());
    EXPECT_LE(right, measure->pagePos().x() + measure->width());
}

TEST_F(Engraving_StickingTests, notMovedOnBlackNotehead)
{
    const Segment* segment = segmentAt(Fraction(0, 1));
    ASSERT_TRUE(segment);
    const EngravingItem* sticking = stickingAt(segment, PERCUSSION_TRACK);
    ASSERT_TRUE(sticking);

    EXPECT_NEAR(centerX(sticking), blackNoteheadCenterX(segment, sticking), tolerance());
}

TEST_F(Engraving_StickingTests, centeredOnTabFretMarks)
{
    for (const Fraction& tick : { Fraction(0, 4), Fraction(1, 4), Fraction(2, 4) }) {
        SCOPED_TRACE(tick.toString().toStdString());
        const Segment* segment = segmentAt(tick);
        ASSERT_TRUE(segment);
        const EngravingItem* item = segment->element(TAB_TRACK);
        ASSERT_TRUE(item && item->isChord());

        const EngravingItem* sticking = stickingAt(segment, TAB_TRACK);
        ASSERT_TRUE(sticking);

        EXPECT_NEAR(centerX(sticking), centerX(toChord(item)->upNote()), tolerance());
    }
}

TEST_F(Engraving_StickingTests, minimumGapBetweenAdjacentStickings)
{
    const Segment* first = segmentAt(Fraction(1, 4));
    const Segment* second = segmentAt(Fraction(2, 4));
    ASSERT_TRUE(first && second);
    Sticking* sticking = toSticking(const_cast<EngravingItem*>(stickingAt(first, PERCUSSION_TRACK)));
    ASSERT_TRUE(sticking);

    // Use a text that is wide enough to touch the next sticking.
    sticking->undoChangeProperty(Pid::TEXT, String(u"RRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRR"));
    m_score->doLayout();

    const EngravingItem* next = stickingAt(second, PERCUSSION_TRACK);
    ASSERT_TRUE(next);

    const double left = sticking->pagePos().x() + sticking->ldata()->bbox().right();
    const double right = next->pagePos().x() + next->ldata()->bbox().left();
    EXPECT_GE(right - left, 0.35 * m_score->style().spatium() - tolerance());
}

//! On the visual test score, two adjacent stickings must keep a minimum gap.
//! A system that does not fit is squeezed, and the padding is reduced by the squeeze factor. On this score
//! no system is squeezed below a factor of 0.6, so the minimum gap is 0.6 of 0.35sp. This limit applies only
//! to this score: other scores can be squeezed more.
TEST_F(Engraving_StickingTests, minimumGapOnVisualTestScore)
{
    const String path = String::fromUtf8(engraving_tests_DATA_ROOT) + u"/../../../vtest/scores/sticking-wide-heads.mscx";
    MasterScore* score = ScoreRW::readScore(path, true);
    ASSERT_TRUE(score);

    // The padding tables depend on the style (spatium). The application refreshes them when it opens a score.
    score->updatePaddingTables();
    score->doLayout();

    const double minGap = 0.6 * 0.35 * score->style().spatium();
    int pairsChecked = 0;

    for (const Page* page : score->pages()) {
        for (const System* system : page->systems()) {
            const Sticking* prev = nullptr;
            for (const MeasureBase* mb : system->measures()) {
                if (!mb->isMeasure()) {
                    continue;
                }
                for (const Segment* seg = toMeasure(mb)->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
                    const EngravingItem* item = stickingAt(seg, PERCUSSION_TRACK);
                    if (!item) {
                        continue;
                    }
                    if (prev) {
                        const double gap = (item->pagePos().x() + item->ldata()->bbox().left())
                                           - (prev->pagePos().x() + prev->ldata()->bbox().right());
                        EXPECT_GE(gap, minGap - tolerance()) << "at tick " << seg->tick().toString().toStdString();
                        ++pairsChecked;
                    }
                    prev = toSticking(item);
                }
            }
        }
    }

    EXPECT_GT(pairsChecked, 100);
    delete score;
}

//! A sticking with left or right position lines up with the edge of the wide notehead.
TEST_F(Engraving_StickingTests, alignedToNoteheadEdges)
{
    const Segment* segment = segmentAt(Fraction(1, 4));
    ASSERT_TRUE(segment);
    const EngravingItem* item = segment->element(PERCUSSION_TRACK);
    ASSERT_TRUE(item && item->isChord());
    const Note* note = toChord(item)->upNote();
    Sticking* sticking = toSticking(const_cast<EngravingItem*>(stickingAt(segment, PERCUSSION_TRACK)));
    ASSERT_TRUE(sticking);

    const double headLeft = note->pagePos().x() + note->ldata()->bbox().left();
    const double headRight = note->pagePos().x() + note->ldata()->bbox().right();

    sticking->undoChangeProperty(Pid::POSITION, AlignH::LEFT);
    m_score->doLayout();
    EXPECT_NEAR(sticking->pagePos().x() + sticking->ldata()->bbox().left(), headLeft, tolerance());

    sticking->undoChangeProperty(Pid::POSITION, AlignH::RIGHT);
    m_score->doLayout();
    EXPECT_NEAR(sticking->pagePos().x() + sticking->ldata()->bbox().right(), headRight, tolerance());
}

//! The sticking is centred on the box that holds all noteheads of the chord.
//! A chord with a second and a chord with noteheads of different widths are in measure 6 of the visual test score.
TEST_F(Engraving_StickingTests, centeredOnAllNoteheadsOfChord)
{
    const String path = String::fromUtf8(engraving_tests_DATA_ROOT) + u"/../../../vtest/scores/sticking-4.mscz";
    MasterScore* score = ScoreRW::readScore(path, true);
    ASSERT_TRUE(score);

    // The chord with a second has two noteheads that are one column apart. The chord with the x-head and the half note has different widths.
    for (const Fraction& tick : { Fraction(11, 2), Fraction(5, 1) }) {
        SCOPED_TRACE(tick.toString().toStdString());
        const Segment* segment = score->tick2segment(tick, true, SegmentType::ChordRest);
        ASSERT_TRUE(segment);
        const EngravingItem* item = segment->element(PERCUSSION_TRACK);
        ASSERT_TRUE(item && item->isChord());
        const Chord* chord = toChord(item);
        ASSERT_GT(chord->notes().size(), 1u);
        const EngravingItem* sticking = stickingAt(segment, PERCUSSION_TRACK);
        ASSERT_TRUE(sticking);

        double left = std::numeric_limits<double>::max();
        double right = std::numeric_limits<double>::lowest();
        for (const Note* note : chord->notes()) {
            left = std::min(left, note->pagePos().x() + note->ldata()->bbox().left());
            right = std::max(right, note->pagePos().x() + note->ldata()->bbox().right());
        }

        EXPECT_NEAR(centerX(sticking), 0.5 * (left + right), tolerance());
    }

    delete score;
}
