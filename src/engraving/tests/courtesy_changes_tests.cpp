/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "engraving/dom/barline.h"
#include "engraving/dom/measure.h"

#include "utils/scorerw.h"

using namespace mu::engraving;
static const String COURTESY_CHANGES_DATA(u"courtesy_changes_data/");

class Engraving_CourtesyChangesTests : public ::testing::Test
{
protected:
    void setStyle(MasterScore* score)
    {
        score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
        score->style().set(Sid::showCourtesiesRepeats, false);
        score->style().set(Sid::showCourtesiesOtherJumps, false);
        score->style().set(Sid::showCourtesiesAfterCancellingRepeats, false);
        score->style().set(Sid::showCourtesiesAfterCancellingOtherJumps, false);
        score->endCmd();
    }
};

TEST_F(Engraving_CourtesyChangesTests, toggleCourtesies) {
    // Open file with courtesies switched off
    String scoreName(u"courtesy-changes");
    MasterScore* score = ScoreRW::readScore(COURTESY_CHANGES_DATA + scoreName + ".mscx");

    ASSERT_TRUE(score);
    setStyle(score);
    // Toggle them and check correct segments exist and are enabled in the bar

    // Turn on "Show at repeats"
    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::showCourtesiesRepeats, true);
    score->endCmd();
    Measure* m2 = toMeasure(score->measureBaseAtIdx(2));
    ASSERT_TRUE(m2);
    Segment* m2ClefRepeat = m2->findSegmentR(SegmentType::ClefRepeatAnnounce, m2->ticks());
    Segment* m2KsRepeat = m2->findSegmentR(SegmentType::KeySigRepeatAnnounce, m2->ticks());
    Segment* m2TsRepeat = m2->findSegmentR(SegmentType::TimeSigRepeatAnnounce, m2->ticks());
    ASSERT_TRUE(m2ClefRepeat);
    EXPECT_TRUE(m2ClefRepeat->enabled());
    ASSERT_TRUE(m2KsRepeat);
    EXPECT_TRUE(m2KsRepeat->enabled());
    ASSERT_TRUE(m2TsRepeat);
    EXPECT_TRUE(m2TsRepeat->enabled());

    // Turn on "Show at all other jumps"
    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::showCourtesiesOtherJumps, true);
    score->endCmd();
    Measure* m4 = toMeasure(score->measureBaseAtIdx(4));
    ASSERT_TRUE(m4);
    Segment* m4KsRepeat = m4->findSegmentR(SegmentType::KeySigRepeatAnnounce, m4->ticks());
    Segment* m4TsRepeat = m4->findSegmentR(SegmentType::TimeSigRepeatAnnounce, m4->ticks());
    ASSERT_TRUE(m4KsRepeat);
    EXPECT_TRUE(m4KsRepeat->enabled());
    ASSERT_TRUE(m4TsRepeat);
    EXPECT_TRUE(m4TsRepeat->enabled());

    Measure* m5 = toMeasure(score->measureBaseAtIdx(5));
    ASSERT_TRUE(m5);
    Segment* m5ClefRepeat = m5->findSegmentR(SegmentType::ClefRepeatAnnounce, m5->ticks());
    Segment* m5KsRepeat = m5->findSegmentR(SegmentType::KeySigRepeatAnnounce, m5->ticks());
    Segment* m5TsRepeat = m5->findSegmentR(SegmentType::TimeSigRepeatAnnounce, m5->ticks());
    ASSERT_TRUE(m5ClefRepeat);
    EXPECT_TRUE(m5ClefRepeat->enabled());
    ASSERT_TRUE(m5KsRepeat);
    EXPECT_TRUE(m5KsRepeat->enabled());
    ASSERT_TRUE(m5TsRepeat);
    EXPECT_TRUE(m5TsRepeat->enabled());

    // Turn on "Show when cancelling a change before repeats"
    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::showCourtesiesAfterCancellingRepeats, true);
    score->endCmd();
    Measure* m3 = toMeasure(score->measureBaseAtIdx(3));
    ASSERT_TRUE(m3);
    Segment* m3ClefRepeat = m3->findSegmentR(SegmentType::ClefStartRepeatAnnounce, Fraction(0, 1));
    Segment* m3KsRepeat = m3->findSegmentR(SegmentType::KeySigStartRepeatAnnounce, Fraction(0, 1));
    Segment* m3TsRepeat = m3->findSegmentR(SegmentType::TimeSigStartRepeatAnnounce, Fraction(0, 1));
    ASSERT_TRUE(m3ClefRepeat);
    EXPECT_TRUE(m3ClefRepeat->enabled());
    ASSERT_TRUE(m3KsRepeat);
    EXPECT_TRUE(m3KsRepeat->enabled());
    ASSERT_TRUE(m3TsRepeat);
    EXPECT_TRUE(m3TsRepeat->enabled());

    // Turn on "Show when cancelling a change before all other jumps"
    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::showCourtesiesAfterCancellingOtherJumps, true);
    score->endCmd();
    Segment* m5TsRepeatStart = m5->findSegmentR(SegmentType::TimeSigStartRepeatAnnounce, Fraction(0, 1));
    ASSERT_TRUE(m5TsRepeatStart);
    EXPECT_TRUE(m5TsRepeatStart->enabled());

    Measure* m6 = toMeasure(score->measureBaseAtIdx(6));
    ASSERT_TRUE(m6);
    Segment* m6ClefRepeat = m6->findSegmentR(SegmentType::ClefStartRepeatAnnounce, Fraction(0, 1));
    Segment* m6KsRepeat = m6->findSegmentR(SegmentType::KeySigStartRepeatAnnounce, Fraction(0, 1));
    Segment* m6TsRepeat = m6->findSegmentR(SegmentType::TimeSigStartRepeatAnnounce, Fraction(0, 1));
    ASSERT_TRUE(m6ClefRepeat);
    EXPECT_TRUE(m6ClefRepeat->enabled());
    ASSERT_TRUE(m6KsRepeat);
    EXPECT_TRUE(m6KsRepeat->enabled());
    ASSERT_TRUE(m6TsRepeat);
    EXPECT_TRUE(m6TsRepeat->enabled());
}

TEST_F(Engraving_CourtesyChangesTests, placementBetweenRepeats) {
    String scoreName(u"changes-inside-repeats");
    MasterScore* score = ScoreRW::readScore(COURTESY_CHANGES_DATA + scoreName + ".mscx");

    ASSERT_TRUE(score);

    Measure* m0 = toMeasure(score->measureBaseAtIdx(0));
    ASSERT_TRUE(m0);
    Measure* m1 = toMeasure(score->measureBaseAtIdx(1));
    ASSERT_TRUE(m1);

    EXPECT_FALSE(m0->findSegmentR(SegmentType::Clef, m0->ticks()));
    EXPECT_FALSE(m0->findSegmentR(SegmentType::KeySig, m0->ticks()));
    EXPECT_FALSE(m0->findSegmentR(SegmentType::TimeSig, m0->ticks()));

    auto checkSegOrder = [](Measure* m, std::array<SegmentType, 4>& segTypes) -> void {
        size_t idx = 0;
        Segment* seg = m->first();
        while (idx < segTypes.size()) {
            ASSERT_TRUE(seg);
            EXPECT_TRUE(seg->segmentType() == segTypes.at(idx));
            idx++;
            seg = seg->next();
        }
    };

    std::array<SegmentType, 4> segTypes = { SegmentType::Clef, SegmentType::KeySig, SegmentType::TimeSig, SegmentType::StartRepeatBarLine };
    checkSegOrder(m1, segTypes);

    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::changesBetweenEndStartRepeat, false);
    score->endCmd();
    score->setLayoutAll();
    score->doLayout();

    segTypes = { SegmentType::StartRepeatBarLine, SegmentType::Clef, SegmentType::KeySig, SegmentType::TimeSig };
    checkSegOrder(m1, segTypes);

    score->startCmd(TranslatableString::untranslatable("Courtesy changes"));
    score->style().set(Sid::placeClefsBeforeRepeats, true);
    score->endCmd();
    score->setLayoutAll();
    score->doLayout();

    Segment* clefSeg = m0->findSegmentR(SegmentType::Clef, m0->ticks());
    ASSERT_TRUE(clefSeg);
    ASSERT_TRUE(clefSeg->next());
    EXPECT_EQ(clefSeg->next()->segmentType(), SegmentType::EndBarLine);
    EXPECT_FALSE(m1->findSegmentR(SegmentType::Clef, Fraction(0, 1)));
}
