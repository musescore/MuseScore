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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <gtest/gtest.h>

#include "io/path.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"
#include "engraving/tests/utils/scorerw.h"

#include "notationscene/qml/MuseScore/NotationScene/automation/notationautomationtypes.h"
#include "notationscene/qml/MuseScore/NotationScene/automation/notationautomationutils.h"

using namespace mu::notation;
using namespace mu::engraving;

class NotationScene_NotationAutomationTests : public ::testing::Test
{
public:
    static void SetUpTestSuite()
    {
        s_score = ScoreRW::readScore(muse::io::path_t("data/automation.mscx"));
        ASSERT_TRUE(s_score);
    }

    static void TearDownTestSuite()
    {
        delete s_score;
        s_score = nullptr;
    }

protected:
    static MasterScore* s_score;

    static int tickAt(const Measure* first, const Measure* last, double x)
    {
        const PolylineKey key(first->system(), /*staffIdx*/ 0, first->tick().ticks());
        const PolylineData data(nullptr, {}, first, last);

        return NotationAutomationUtils::tickFromXInPolyline(key, data, x);
    }

    static constexpr double LAYOUT_TOLERANCE = 1e-6;
};

MasterScore* NotationScene_NotationAutomationTests::s_score = nullptr;

TEST_F(NotationScene_NotationAutomationTests, PolylineKey_Validity)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    //! [WHEN] Creating a key with a system, a staff and a start tick
    const PolylineKey key(system, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [THEN] It is valid
    EXPECT_TRUE(key.isValid());
}

TEST_F(NotationScene_NotationAutomationTests, PolylineKey_Ordering)
{
    const System* system = s_score->systems().at(0);
    const Measure* measure = s_score->crMeasure(0);
    ASSERT_TRUE(system && measure);

    const int barTicks = measure->ticks().ticks();

    //! [WHEN] Creating a key on an earlier staff with a later start tick, and a key on a later staff
    const PolylineKey earlier(system, /*staffIdx*/ 0, barTicks);
    const PolylineKey later(system, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [THEN] The one on the earlier staff is less than the other one
    EXPECT_TRUE(earlier < later);
    EXPECT_FALSE(later < earlier);
}

TEST_F(NotationScene_NotationAutomationTests, RegionCanvasRect_Width)
{
    const System* system = s_score->systems().at(0);
    const Measure* first = s_score->crMeasure(0);
    const Measure* last = s_score->crMeasure(1);
    ASSERT_TRUE(system && first && last);

    //! [WHEN] Getting the rect of a region of two measures
    const muse::RectF rect = NotationAutomationUtils::regionCanvasRect(system, /*staffIdx*/ 0, first, last);

    //! [THEN] It starts where the first measure starts, and ends where the last measure ends
    EXPECT_TRUE(rect.isValid());
    EXPECT_NEAR(rect.left(), first->canvasX(), LAYOUT_TOLERANCE);
    EXPECT_NEAR(rect.right(), last->canvasX() + last->width(), LAYOUT_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, RegionCanvasRect_Height)
{
    const System* system = s_score->systems().at(0);
    const SysStaff* sysStaff = system ? system->staff(0) : nullptr;
    const Measure* first = s_score->crMeasure(0);
    const Measure* last = s_score->crMeasure(1);
    ASSERT_TRUE(system && sysStaff && first && last);

    const muse::RectF staffRect = sysStaff->bbox().translated(system->canvasPos());

    //! [WHEN] Getting the rect of a region
    const muse::RectF rect = NotationAutomationUtils::regionCanvasRect(system, /*staffIdx*/ 0, first, last);

    //! [THEN] It has the same vertical position and height
    EXPECT_GT(rect.height(), 0.0);
    EXPECT_NEAR(rect.top(), staffRect.top(), LAYOUT_TOLERANCE);
    EXPECT_NEAR(rect.height(), staffRect.height(), LAYOUT_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, TickFromX_LeftEdge)
{
    const Measure* firstMeasure = s_score->crMeasure(0);
    const Measure* secondMeasure = s_score->crMeasure(1);
    const Measure* thirdMeasure = s_score->crMeasure(2);
    const Measure* fourthMeasure = s_score->crMeasure(3);
    const Measure* fifthMeasure = s_score->crMeasure(4);
    const Measure* sixthMeasure = s_score->crMeasure(5);
    ASSERT_TRUE(firstMeasure && secondMeasure && thirdMeasure && fourthMeasure && fifthMeasure && sixthMeasure);

    const int barTicks = firstMeasure->ticks().ticks();

    //! [WHEN] Getting the tick at the left edge of each system's region
    //! [THEN] It is the start of the region
    EXPECT_EQ(tickAt(firstMeasure, secondMeasure, /*x*/ 0.0), 0);
    EXPECT_EQ(tickAt(thirdMeasure, fourthMeasure, /*x*/ 0.0), 2 * barTicks);
    EXPECT_EQ(tickAt(fifthMeasure, sixthMeasure, /*x*/ 0.0), 4 * barTicks);
}

TEST_F(NotationScene_NotationAutomationTests, TickFromX_RightEdge)
{
    const Measure* firstMeasure = s_score->crMeasure(0);
    const Measure* secondMeasure = s_score->crMeasure(1);
    const Measure* thirdMeasure = s_score->crMeasure(2);
    const Measure* fourthMeasure = s_score->crMeasure(3);
    const Measure* fifthMeasure = s_score->crMeasure(4);
    const Measure* sixthMeasure = s_score->crMeasure(5);
    ASSERT_TRUE(firstMeasure && secondMeasure && thirdMeasure && fourthMeasure && fifthMeasure && sixthMeasure);

    const int barTicks = firstMeasure->ticks().ticks();

    //! [WHEN] Getting the tick at the right edge of each system's region
    //! [THEN] It is the last tick of the region: the tick before the next region, or the end of the score
    EXPECT_EQ(tickAt(firstMeasure, secondMeasure, /*x*/ 1.0), 2 * barTicks - 1);
    EXPECT_EQ(tickAt(thirdMeasure, fourthMeasure, /*x*/ 1.0), 4 * barTicks - 1);
    EXPECT_EQ(tickAt(fifthMeasure, sixthMeasure, /*x*/ 1.0), 6 * barTicks);
}
