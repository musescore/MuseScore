/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */

#include <gtest/gtest.h>

#include <limits>

#include "practice/internal/practiceclock.h"

namespace mu::practice {
class PracticeClockTest : public ::testing::Test
{
protected:
    PracticeClock::TimePoint at(double seconds) const
    {
        return start
               + std::chrono::duration_cast<PracticeClock::TimePoint::duration>(
                   std::chrono::duration<double>(seconds));
    }

    PracticeClock::TimePoint start {};
    PracticeClock clock;
};

TEST_F(PracticeClockTest, AdvancesAndRemainsMonotonicAcrossTicks)
{
    clock.start(2.0, at(0.0));

    EXPECT_NEAR(clock.advance(at(0.005)), 2.005, 1e-9);
    EXPECT_NEAR(clock.advance(at(0.010)), 2.010, 1e-9);
    EXPECT_NEAR(clock.advance(at(0.009)), 2.010, 1e-9);
}

TEST_F(PracticeClockTest, MapsInputArrivalBetweenClockTicks)
{
    clock.start(1.0, at(0.0));
    clock.advance(at(0.010));

    EXPECT_NEAR(clock.positionAt(at(0.007)), 1.007, 1e-9);
    EXPECT_NEAR(clock.advance(at(0.007)), 1.010, 1e-9);
}

TEST_F(PracticeClockTest, HoldsAtBoundaryAndReleasesWithoutJump)
{
    clock.start(0.0, at(0.0));
    ASSERT_TRUE(clock.holdAt(0.5, at(1.0)));
    EXPECT_EQ(clock.state(), PracticeClock::State::Waiting);
    EXPECT_DOUBLE_EQ(clock.positionSeconds(), 0.5);
    EXPECT_DOUBLE_EQ(clock.advance(at(5.0)), 0.5);

    ASSERT_TRUE(clock.release(at(5.0)));
    EXPECT_NEAR(clock.advance(at(5.25)), 0.75, 1e-9);
}

TEST_F(PracticeClockTest, HoldsAtCurrentPositionWhenBoundaryIsAhead)
{
    clock.start(0.0, at(0.0));
    ASSERT_TRUE(clock.holdAt(2.0, at(0.5)));
    EXPECT_DOUBLE_EQ(clock.positionSeconds(), 0.5);
}

TEST_F(PracticeClockTest, PausingAndResumingWaitingPreservesWait)
{
    clock.start(0.0, at(0.0));
    ASSERT_TRUE(clock.holdAt(0.5, at(0.5)));
    ASSERT_TRUE(clock.pause(at(1.0)));
    ASSERT_TRUE(clock.resume(at(10.0)));

    EXPECT_EQ(clock.state(), PracticeClock::State::Waiting);
    EXPECT_DOUBLE_EQ(clock.advance(at(12.0)), 0.5);
    ASSERT_TRUE(clock.release(at(12.0)));
    EXPECT_NEAR(clock.advance(at(12.25)), 0.75, 1e-9);
}

TEST_F(PracticeClockTest, PauseAndResumeExcludePausedDuration)
{
    clock.start(1.0, at(0.0));
    ASSERT_TRUE(clock.pause(at(1.0)));
    EXPECT_DOUBLE_EQ(clock.positionSeconds(), 2.0);
    ASSERT_TRUE(clock.resume(at(10.0)));
    EXPECT_DOUBLE_EQ(clock.advance(at(10.5)), 2.5);
}

TEST_F(PracticeClockTest, TransportCanPauseAndResumeMultipleTimes)
{
    clock.start(1.0, at(0.0));
    ASSERT_TRUE(clock.pause(at(0.5)));
    ASSERT_TRUE(clock.resume(at(2.0)));
    EXPECT_DOUBLE_EQ(clock.advance(at(2.25)), 1.75);

    ASSERT_TRUE(clock.pause(at(2.25)));
    ASSERT_TRUE(clock.resume(at(5.0)));
    EXPECT_DOUBLE_EQ(clock.advance(at(5.5)), 2.25);
}

TEST_F(PracticeClockTest, SpeedChangePreservesPositionAndChangesRate)
{
    clock.start(0.0, at(0.0));
    ASSERT_TRUE(clock.setSpeed(2.0, at(1.0)));
    EXPECT_DOUBLE_EQ(clock.positionSeconds(), 1.0);
    EXPECT_DOUBLE_EQ(clock.advance(at(1.5)), 2.0);
}

TEST_F(PracticeClockTest, RejectsInvalidSpeedAndBoundary)
{
    EXPECT_FALSE(clock.start(-1.0, at(0.0)));
    clock.start(0.0, at(0.0));
    EXPECT_FALSE(clock.setSpeed(0.0, at(0.0)));
    EXPECT_FALSE(clock.setSpeed(std::numeric_limits<double>::quiet_NaN(), at(0.0)));
    EXPECT_FALSE(clock.holdAt(-1.0, at(0.0)));
    EXPECT_FALSE(clock.holdAt(std::numeric_limits<double>::infinity(), at(0.0)));
}

TEST_F(PracticeClockTest, StopResetsPosition)
{
    clock.start(3.0, at(0.0));
    ASSERT_TRUE(clock.stop());
    EXPECT_EQ(clock.state(), PracticeClock::State::Stopped);
    EXPECT_DOUBLE_EQ(clock.positionSeconds(), 0.0);
    EXPECT_DOUBLE_EQ(clock.advance(at(4.0)), 0.0);
}
}
