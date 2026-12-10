/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */

#include <gtest/gtest.h>

#include <limits>
#include <vector>

#include "practice/internal/accompanimentscheduler.h"

namespace mu::practice {
TEST(AccompanimentSchedulerTest, SortsAndReleasesOnlyBeforeExclusiveStop)
{
    AccompanimentScheduler scheduler;
    ASSERT_TRUE(scheduler.setEvents({ { 2.0, 20 }, { 1.0, 10 }, { 2.0, 21 }, { 3.0, 30 } }));

    EXPECT_EQ(scheduler.releaseBefore(2.0), (std::vector<std::size_t> { 10 }));
    EXPECT_EQ(scheduler.releaseBefore(3.0), (std::vector<std::size_t> { 20, 21 }));
    EXPECT_FALSE(scheduler.empty());
    EXPECT_EQ(scheduler.releaseBefore(4.0), (std::vector<std::size_t> { 30 }));
    EXPECT_TRUE(scheduler.empty());
}

TEST(AccompanimentSchedulerTest, KeepsEventsAtAndAfterNextTargetForNextRelease)
{
    AccompanimentScheduler scheduler;
    ASSERT_TRUE(scheduler.setEvents({ { 1.0, 1 }, { 2.0, 2 }, { 2.001, 3 } }));

    EXPECT_EQ(scheduler.releaseBefore(2.0), (std::vector<std::size_t> { 1 }));
    EXPECT_EQ(scheduler.releaseBefore(3.0), (std::vector<std::size_t> { 2, 3 }));
}

TEST(AccompanimentSchedulerTest, RejectsInvalidEventTimesWithoutReplacingSchedule)
{
    AccompanimentScheduler scheduler;
    ASSERT_TRUE(scheduler.setEvents({ { 1.0, 1 } }));

    EXPECT_FALSE(scheduler.setEvents({ { std::numeric_limits<double>::quiet_NaN(), 2 } }));
    EXPECT_EQ(scheduler.releaseBefore(2.0), (std::vector<std::size_t> { 1 }));
}

TEST(AccompanimentSchedulerTest, ResetMakesReleasedEventsAvailableAgain)
{
    AccompanimentScheduler scheduler;
    ASSERT_TRUE(scheduler.setEvents({ { 1.0, 1 } }));
    EXPECT_EQ(scheduler.releaseBefore(2.0), (std::vector<std::size_t> { 1 }));
    scheduler.reset();
    EXPECT_EQ(scheduler.releaseBefore(2.0), (std::vector<std::size_t> { 1 }));
}
}
