/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */

#include <gtest/gtest.h>

#include "practice/internal/practicematcher.h"

namespace mu::practice {
class PracticeMatcherTest : public ::testing::Test
{
protected:
    PracticeMatcher::TimePoint at(int milliseconds) const
    {
        return start + std::chrono::milliseconds(milliseconds);
    }

    PracticeMatcher::TimePoint start {};
    PracticeMatcher matcher;
};

TEST_F(PracticeMatcherTest, MatchesChordMembersWithinTickAndTimeWindows)
{
    matcher.setTarget({ 64, 60, 64 }, 90, 110, std::chrono::milliseconds(150));

    EXPECT_EQ(matcher.observe(60, 100, at(0)), PracticeMatcher::Result::Partial);
    EXPECT_EQ(matcher.observe(64, 100, at(149)), PracticeMatcher::Result::Complete);
    EXPECT_EQ(matcher.receivedPitches(), (std::vector<int> { 60, 64 }));
}

TEST_F(PracticeMatcherTest, RejectsNotesOutsideTickWindow)
{
    matcher.setTarget({ 60 }, 90, 110, std::chrono::milliseconds(150));

    EXPECT_EQ(matcher.observe(60, 89, at(0)), PracticeMatcher::Result::TooEarly);
    EXPECT_EQ(matcher.observe(60, 111, at(1)), PracticeMatcher::Result::TooLate);
    EXPECT_TRUE(matcher.receivedPitches().empty());
}

TEST_F(PracticeMatcherTest, UnexpectedAndDuplicatePitchesDoNotCompleteChord)
{
    matcher.setTarget({ 60, 64 }, 90, 110, std::chrono::milliseconds(150));

    EXPECT_EQ(matcher.observe(67, 100, at(0)), PracticeMatcher::Result::UnexpectedPitch);
    EXPECT_EQ(matcher.observe(60, 100, at(1)), PracticeMatcher::Result::Partial);
    EXPECT_EQ(matcher.observe(60, 100, at(2)), PracticeMatcher::Result::DuplicatePitch);
    EXPECT_EQ(matcher.observe(64, 100, at(3)), PracticeMatcher::Result::Complete);
}

TEST_F(PracticeMatcherTest, DiscardsPartialChordOutsideChordWindow)
{
    matcher.setTarget({ 60, 64 }, 90, 110, std::chrono::milliseconds(150));

    EXPECT_EQ(matcher.observe(60, 100, at(0)), PracticeMatcher::Result::Partial);
    EXPECT_EQ(matcher.observe(64, 100, at(151)), PracticeMatcher::Result::Partial);
    EXPECT_EQ(matcher.receivedPitches(), (std::vector<int> { 64 }));
}

TEST_F(PracticeMatcherTest, InvalidTargetIsReported)
{
    matcher.setTarget({}, 90, 110, std::chrono::milliseconds(150));
    EXPECT_EQ(matcher.observe(60, 100, at(0)), PracticeMatcher::Result::InvalidTarget);

    matcher.setTarget({ 60 }, 111, 110, std::chrono::milliseconds(150));
    EXPECT_EQ(matcher.observe(60, 110, at(0)), PracticeMatcher::Result::InvalidTarget);
}
}
