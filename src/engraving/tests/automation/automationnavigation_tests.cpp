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

#include <memory>
#include <optional>
#include <vector>

#include "engraving/automation/automationdata.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/navigation.h"

#include "utils/scorerw.h"
#include "automation/utils/automationtestutils.h"

using namespace mu::engraving;

static const muse::io::path_t AUTOMATION_DATA_DIR("automation/data/");

// automation.mscx: a single staff with 6 measures of 4/4 (1920 ticks each), laid out as 3 systems of 2 measures -
// so the systems start at ticks 0, 3840 and 7680, and the score ends at tick 11520
class AutomationNavigation_Tests : public ::testing::Test
{
public:
    static void SetUpTestSuite()
    {
        s_score = ScoreRW::readScore(AUTOMATION_DATA_DIR + "automation.mscx");
        ASSERT_TRUE(s_score);
        s_score->initAutomation();
    }

    static void TearDownTestSuite()
    {
        delete s_score;
        s_score = nullptr;
    }

protected:
    void SetUp() override
    {
        s_score->setAutomationData(std::make_shared<AutomationData>());

        const Part* part = s_score->staff(0)->part();
        m_key = AutomationCurveKey::instrument(AutomationType::Volume, InstrumentTrackId { part->id(), part->instrumentId() });
        m_staffCurveKeys = { m_key };
    }

    void addPoint(utick_t tick, double inValue, double outValue)
    {
        AutomationPointEdits edits { { tick, AutomationPointEdit::SetPoint { customPoint(inValue, outValue) } } };
        s_score->editAutomationPoints(m_key, edits, /*undoable*/ false);
    }

    void addBothPoint(utick_t tick)
    {
        addPoint(tick, 0.5, 0.5);
    }

    void addInOutPoint(utick_t tick)
    {
        addPoint(tick, 0.2, 0.8);
    }

    AutomationPointKey ref(utick_t tick, bool inValue = false) const
    {
        return AutomationPointKey { m_key, tick, inValue };
    }

    std::optional<AutomationPointKey> first() const
    {
        return Navigation::firstAutomationPoint(s_score, m_staffCurveKeys);
    }

    std::optional<AutomationPointKey> next(utick_t tick, bool inValue = false) const
    {
        return Navigation::nextAutomationPoint(s_score, m_staffCurveKeys, ref(tick, inValue));
    }

    std::optional<AutomationPointKey> prev(utick_t tick, bool inValue = false) const
    {
        return Navigation::prevAutomationPoint(s_score, m_staffCurveKeys, ref(tick, inValue));
    }

    void checkPoint(const std::optional<AutomationPointKey>& actual, utick_t tick, bool inValue = false) const
    {
        ASSERT_TRUE(actual.has_value());
        EXPECT_EQ(actual->curveKey, m_key);
        EXPECT_EQ(actual->tick, tick);
        EXPECT_EQ(actual->inValue, inValue);
    }

    static MasterScore* s_score;

    AutomationCurveKey m_key;
    AutomationCurveKeyList m_staffCurveKeys;
};

MasterScore* AutomationNavigation_Tests::s_score = nullptr;

// Without points there's nothing to navigate to
TEST_F(AutomationNavigation_Tests, First_NoPoints)
{
    // [GIVEN] The curve has no points

    // [WHEN] Getting the first point
    // [THEN] There is none
    EXPECT_FALSE(first());
}

// The first point is the earliest one
TEST_F(AutomationNavigation_Tests, First_Earliest)
{
    // [GIVEN] A point in the second system and one in the first
    addBothPoint(4320);
    addBothPoint(960);

    // [WHEN] Getting the first point
    // [THEN] It's the one in the first system
    checkPoint(first(), 960);
}

// A point that isn't a "both" point is reached on its in value first
TEST_F(AutomationNavigation_Tests, First_InOutPoint)
{
    // [GIVEN] A point with different in and out values
    addInOutPoint(960);

    // [WHEN] Getting the first point
    // [THEN] It's the in value of that point
    checkPoint(first(), 960, true);
}

// Next/previous move between the points of a system
TEST_F(AutomationNavigation_Tests, NextPrev_SameSystem)
{
    // [GIVEN] Two points in the first system
    addBothPoint(480);
    addBothPoint(1440);

    // [WHEN] Moving forwards from the first point, and backwards from the second
    // [THEN] They reach each other
    checkPoint(next(480), 1440);
    checkPoint(prev(1440), 480);
}

// Next/previous move between systems
TEST_F(AutomationNavigation_Tests, NextPrev_AcrossSystems)
{
    // [GIVEN] A point in the first system and one in the second
    addBothPoint(480);
    addBothPoint(4320);

    // [WHEN] Moving forwards from the first point, and backwards from the second
    // [THEN] They reach each other
    checkPoint(next(480), 4320);
    checkPoint(prev(4320), 480);
}

// There's nothing after the last point, or before the first one
TEST_F(AutomationNavigation_Tests, NextPrev_Ends)
{
    // [GIVEN] Two points
    addBothPoint(480);
    addBothPoint(1440);

    // [WHEN] Moving forwards from the last point, and backwards from the first
    // [THEN] There's nothing to move to
    EXPECT_FALSE(next(1440));
    EXPECT_FALSE(prev(480));
}

// The in and out values of a point that isn't a "both" point are navigated separately
TEST_F(AutomationNavigation_Tests, NextPrev_InOutPoint)
{
    // [GIVEN] A point with different in and out values between two "both" points
    addBothPoint(480);
    addInOutPoint(960);
    addBothPoint(1440);

    // [WHEN] Moving forwards through the points
    // [THEN] The in value of the middle point comes before its out value
    checkPoint(next(480), 960, true);
    checkPoint(next(960, true), 960, false);
    checkPoint(next(960, false), 1440);

    // [WHEN] Moving backwards through the points
    // [THEN] The out value of the middle point comes before its in value
    checkPoint(prev(1440), 960, false);
    checkPoint(prev(960, false), 960, true);
    checkPoint(prev(960, true), 480);
}

// A point at the end of the score is shown, but points after it aren't
TEST_F(AutomationNavigation_Tests, NextPrev_EndOfScore)
{
    // [GIVEN] A point at the end of the score and one after it
    addBothPoint(480);
    addBothPoint(11520);
    addBothPoint(12000);

    // [WHEN] Moving forwards
    // [THEN] The point at the end of the score is reached, but the one after it isn't
    checkPoint(next(480), 11520);
    EXPECT_FALSE(next(11520));
}

// Navigating from a tick without a point (e.g. one that was just deleted) moves to the points around it
TEST_F(AutomationNavigation_Tests, NextPrev_FromMissingPoint)
{
    // [GIVEN] Points either side of tick 960, but not at it
    addBothPoint(480);
    addBothPoint(1440);

    // [WHEN] Moving forwards and backwards from tick 960
    // [THEN] The points either side of it are reached
    checkPoint(next(960), 1440);
    checkPoint(prev(960), 480);
}

// A curve that isn't shown on any staff can't be navigated
TEST_F(AutomationNavigation_Tests, CurveNotShown)
{
    // [GIVEN] Points on a curve that isn't shown on the staff
    addBothPoint(480);
    addBothPoint(1440);
    m_staffCurveKeys = { AutomationCurveKey() };

    // [WHEN] Navigating
    // [THEN] There's nothing to navigate to
    EXPECT_FALSE(first());
    EXPECT_FALSE(next(480));
    EXPECT_FALSE(prev(1440));
}

// With a single staff there's nothing above or below
TEST_F(AutomationNavigation_Tests, AboveBelow_SingleStaff)
{
    // [GIVEN] A selected point on the only staff
    addBothPoint(480);
    const std::vector<AutomationPointKey> selection { ref(480) };

    // [WHEN] Moving up and down
    // [THEN] There's nothing to move to
    EXPECT_FALSE(Navigation::automationPointAbove(s_score, m_staffCurveKeys, selection));
    EXPECT_FALSE(Navigation::automationPointBelow(s_score, m_staffCurveKeys, selection));
}
