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

#include "practice/practicetiming.h"
#include "engraving/dom/sig.h"
#include "engraving/types/bps.h"

namespace mu::practice {
TEST(PracticeTimingTest, MeterAndTempoDetermineCountInDuration)
{
    engraving::TimeSigFrac meter4(4, 4);
    EXPECT_DOUBLE_EQ(practiceCountInDurationSeconds(meter4, engraving::BeatsPerSecond(2.0), 2), 4.0);

    engraving::TimeSigFrac meter38(3, 8);
    EXPECT_DOUBLE_EQ(practiceCountInDurationSeconds(meter38, engraving::BeatsPerSecond(4.0), 2), 0.75);
}

TEST(PracticeTimingTest, InvalidCountInInputsReturnZero)
{
    engraving::TimeSigFrac meter(4, 4);
    EXPECT_DOUBLE_EQ(practiceCountInDurationSeconds(meter, engraving::BeatsPerSecond(0.0), 2), 0.0);
    EXPECT_DOUBLE_EQ(practiceCountInDurationSeconds(meter, engraving::BeatsPerSecond(2.0), 0), 0.0);
}

TEST(PracticeTimingTest, CompoundMeterUsesDottedBeatForCountInClicks)
{
    engraving::TimeSigFrac meter(6, 8);
    EXPECT_DOUBLE_EQ(practiceCountInDurationSeconds(meter, engraving::BeatsPerSecond(2.0), 2), 3.0);
}
}
