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

#include <optional>
#include <vector>

#include "engraving/automation/automationregion.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t AUTOMATION_DATA_DIR("automation/data/");

// automation.mscx: a single staff with 6 measures of 4/4, laid out as 3 systems of 2 measures
class AutomationRegion_Tests : public ::testing::Test
{
public:
    static void SetUpTestSuite()
    {
        s_score = ScoreRW::readScore(AUTOMATION_DATA_DIR + "automation.mscx");
        ASSERT_TRUE(s_score);
    }

    static void TearDownTestSuite()
    {
        delete s_score;
        s_score = nullptr;
    }

protected:
    static AutomationRegion regionOfSystem(int systemIdx)
    {
        return AutomationRegion { s_score->systems().at(systemIdx), s_score->crMeasure(2 * systemIdx),
                                  s_score->crMeasure(2 * systemIdx + 1) };
    }

    static utick_t tickAtX(const AutomationRegion& region, double x)
    {
        return region.tickAtX(x).value_or(-1);
    }

    static int barTicks()
    {
        return s_score->firstMeasure()->ticks().ticks();
    }

    static constexpr double LAYOUT_TOLERANCE = 1e-6;

    static MasterScore* s_score;
};

MasterScore* AutomationRegion_Tests::s_score = nullptr;

// Without horizontal boxes, each system is a single region covering all of its measures
TEST_F(AutomationRegion_Tests, Regions_OnePerSystem)
{
    // [GIVEN] 3 systems of 2 measures, without horizontal boxes
    ASSERT_EQ(s_score->systems().size(), 3u);

    for (int systemIdx = 0; systemIdx < 3; ++systemIdx) {
        // [WHEN] Getting the regions of a system
        const std::vector<AutomationRegion> regions = AutomationRegion::regions(s_score->systems().at(systemIdx));

        // [THEN] There is one, from the system's first measure to its last
        ASSERT_EQ(regions.size(), 1u);
        EXPECT_EQ(regions.front().startMeasure, s_score->crMeasure(2 * systemIdx));
        EXPECT_EQ(regions.front().endMeasure, s_score->crMeasure(2 * systemIdx + 1));
    }
}

// The canvas rect of a region spans its measures horizontally
TEST_F(AutomationRegion_Tests, CanvasRect_Width)
{
    const AutomationRegion region = regionOfSystem(0);
    ASSERT_TRUE(region.isValid());

    // [WHEN] Getting the rect of a region of two measures
    const muse::RectF rect = region.canvasRect(/*staffIdx*/ 0);

    // [THEN] It starts where the first measure starts, and ends where the last measure ends
    EXPECT_TRUE(rect.isValid());
    EXPECT_NEAR(rect.left(), region.startMeasure->canvasX(), LAYOUT_TOLERANCE);
    EXPECT_NEAR(rect.right(), region.endMeasure->canvasX() + region.endMeasure->width(), LAYOUT_TOLERANCE);
}

// The canvas rect of a region spans its staff vertically
TEST_F(AutomationRegion_Tests, CanvasRect_Height)
{
    const AutomationRegion region = regionOfSystem(0);
    const SysStaff* sysStaff = region.system ? region.system->staff(0) : nullptr;
    ASSERT_TRUE(region.isValid() && sysStaff);

    const muse::RectF staffRect = sysStaff->bbox().translated(region.system->canvasPos());

    // [WHEN] Getting the rect of a region
    const muse::RectF rect = region.canvasRect(/*staffIdx*/ 0);

    // [THEN] It has the same vertical position and height as the staff
    EXPECT_GT(rect.height(), 0.0);
    EXPECT_NEAR(rect.top(), staffRect.top(), LAYOUT_TOLERANCE);
    EXPECT_NEAR(rect.height(), staffRect.height(), LAYOUT_TOLERANCE);
}

// The left edge of a region is at its start tick
TEST_F(AutomationRegion_Tests, TickAtX_LeftEdge)
{
    const int bar = barTicks();

    // [WHEN] Getting the tick at the left edge of each system's region
    // [THEN] It is the start of the region
    EXPECT_EQ(tickAtX(regionOfSystem(0), /*x*/ 0.0), 0);
    EXPECT_EQ(tickAtX(regionOfSystem(1), /*x*/ 0.0), 2 * bar);
    EXPECT_EQ(tickAtX(regionOfSystem(2), /*x*/ 0.0), 4 * bar);
}

// The right edge of a region is at its last tick
TEST_F(AutomationRegion_Tests, TickAtX_RightEdge)
{
    const int bar = barTicks();

    // [WHEN] Getting the tick at the right edge of each system's region
    // [THEN] It is the last tick of the region: the tick before the next region, or the end of the score
    EXPECT_EQ(tickAtX(regionOfSystem(0), /*x*/ 1.0), 2 * bar - 1);
    EXPECT_EQ(tickAtX(regionOfSystem(1), /*x*/ 1.0), 4 * bar - 1);
    EXPECT_EQ(tickAtX(regionOfSystem(2), /*x*/ 1.0), 6 * bar);
}

// A tick belongs to the region that contains it, and the end of the score belongs to the last region
TEST_F(AutomationRegion_Tests, RegionAt_Boundaries)
{
    const int bar = barTicks();

    // [WHEN] Getting the regions at the last tick of the first system, and at the first tick of the second
    const std::optional<AutomationRegion> lastOfFirst = AutomationRegion::regionAt(s_score, 2 * bar - 1);
    const std::optional<AutomationRegion> firstOfSecond = AutomationRegion::regionAt(s_score, 2 * bar);

    // [THEN] They are the regions of those systems
    ASSERT_TRUE(lastOfFirst && firstOfSecond);
    EXPECT_TRUE(*lastOfFirst == regionOfSystem(0));
    EXPECT_TRUE(*firstOfSecond == regionOfSystem(1));

    // [WHEN] Getting the regions at the end of the score, and after it
    const std::optional<AutomationRegion> endOfScore = AutomationRegion::regionAt(s_score, 6 * bar);
    const std::optional<AutomationRegion> afterEnd = AutomationRegion::regionAt(s_score, 6 * bar + 1);

    // [THEN] The end of the score is in the last region, and there is no region after it
    ASSERT_TRUE(endOfScore);
    EXPECT_TRUE(*endOfScore == regionOfSystem(2));
    EXPECT_FALSE(afterEnd);
}
