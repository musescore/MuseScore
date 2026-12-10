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

#include <optional>
#include <vector>

#include "io/path.h"
#include "uicomponents/qml/Muse/UiComponents/polylineplot.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"
#include "engraving/tests/utils/scorerw.h"

#include "notationscene/qml/MuseScore/NotationScene/automation/notationautomationnavigation.h"
#include "notationscene/qml/MuseScore/NotationScene/automation/notationautomationtypes.h"

using namespace mu::notation;
using namespace mu::engraving;
using muse::uicomponents::PolylinePlot;

class NotationScene_NotationAutomationNavigationTests : public ::testing::Test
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

    void TearDown() override
    {
        for (auto& [key, data] : m_polylinesMap) {
            delete data.polyline;
        }
        m_polylinesMap.clear();
    }

protected:
    static MasterScore* s_score;

    void addPolyline(const PolylineKey& key, const std::vector<int>& ticks)
    {
        std::vector<PointData> points;
        for (size_t i = 0; i < ticks.size(); ++i) {
            points.emplace_back(static_cast<int>(i), ticks.at(i), muse::PointF(), PointData::PointType::BOTH);
        }

        m_polylinesMap.emplace(key, PolylineData(new PolylinePlot(), points, nullptr, nullptr));
    }

    std::optional<NotationAutomationNavigation::Target> findTarget(const std::vector<NotationAutomationNavigation::Target>& sel,
                                                                   MoveDirection direction, bool toTopBottom = false) const
    {
        return NotationAutomationNavigation::findTarget(m_polylinesMap, sel, direction, toTopBottom);
    }

    static void expectTarget(const std::optional<NotationAutomationNavigation::Target>& actual, const PolylineKey& key, int pointIdx)
    {
        ASSERT_TRUE(actual.has_value());
        EXPECT_EQ(actual->key.system, key.system);
        EXPECT_EQ(actual->key.staffIdx, key.staffIdx);
        EXPECT_EQ(actual->key.startTick, key.startTick);
        EXPECT_EQ(actual->pointIdx, pointIdx);
    }

private:
    PolylineMap m_polylinesMap;
};

MasterScore* NotationScene_NotationAutomationNavigationTests::s_score = nullptr;

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NoSelection)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] Polylines on two staves, nothing is selected
    addPolyline(firstStaff, { 0, 480 });
    addPolyline(secondStaff, { 0 });
    const std::vector<NotationAutomationNavigation::Target> sel;

    for (const MoveDirection direction : { MoveDirection::Left, MoveDirection::Right, MoveDirection::Up, MoveDirection::Down }) {
        for (const bool toTopBottom : { false, true }) {
            //! [WHEN] Looking for the target
            const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, direction, toTopBottom);

            //! [THEN] It is the first point of the first polyline
            expectTarget(result, firstStaff, 0);
        }
    }
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NextPoint)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey key(system, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [GIVEN] A polyline with three points, the first one is selected
    addPolyline(key, { 0, 480, 960 });
    const NotationAutomationNavigation::Target from { key, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving right
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Right);

    //! [THEN] The second point is the target
    expectTarget(result, key, 1);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_PrevPoint)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey key(system, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [GIVEN] A polyline with three points, the last one is selected
    addPolyline(key, { 0, 480, 960 });
    const NotationAutomationNavigation::Target from { key, /*pointIdx*/ 2 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving left
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Left);

    //! [THEN] The second point is the target
    expectTarget(result, key, 1);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NextSystem)
{
    const System* currentSystem = s_score->systems().at(0);
    const System* nextSystem = s_score->systems().at(1);
    ASSERT_TRUE(currentSystem && nextSystem);

    const PolylineKey current(currentSystem, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey next(nextSystem, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [GIVEN] A polyline on each of two systems, the last point of the first one is selected
    addPolyline(current, { 0, 480 });
    addPolyline(next, { 3840, 4320 });
    const NotationAutomationNavigation::Target from { current, /*pointIdx*/ 1 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving right
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Right);

    //! [THEN] The first point on the next system is the target
    expectTarget(result, next, 0);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_PrevSystem)
{
    const System* previousSystem = s_score->systems().at(0);
    const System* currentSystem = s_score->systems().at(1);
    ASSERT_TRUE(previousSystem && currentSystem);

    const PolylineKey previous(previousSystem, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey current(currentSystem, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [GIVEN] A polyline on each of two systems, the first point of the second one is selected
    addPolyline(previous, { 0, 480 });
    addPolyline(current, { 3840, 4320 });
    const NotationAutomationNavigation::Target from { current, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving left
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Left);

    //! [THEN] The last point on the previous system is the target
    expectTarget(result, previous, 1);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NextRegion)
{
    const System* system = s_score->systems().at(0);
    const Measure* measure = s_score->measureAtIdx(0);
    ASSERT_TRUE(system && measure);

    const int barTicks = measure->ticks().ticks();
    const PolylineKey firstRegion(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondRegion(system, /*staffIdx*/ 0, barTicks);

    //! [GIVEN] Two polylines on the same staff and system, which cover different regions
    addPolyline(firstRegion, { 0 });
    addPolyline(secondRegion, { barTicks + 480 });
    const NotationAutomationNavigation::Target from { firstRegion, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving right from the point of the first one
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Right);

    //! [THEN] The point of the second one is the target
    expectTarget(result, secondRegion, 0);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_PrevRegion)
{
    const System* system = s_score->systems().at(0);
    const Measure* measure = s_score->measureAtIdx(0);
    ASSERT_TRUE(system && measure);

    const int barTicks = measure->ticks().ticks();
    const PolylineKey firstRegion(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondRegion(system, /*staffIdx*/ 0, barTicks);

    //! [GIVEN] Two polylines on the same staff and system, which cover different regions
    addPolyline(firstRegion, { 0 });
    addPolyline(secondRegion, { barTicks + 480 });
    const NotationAutomationNavigation::Target from { secondRegion, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving left from the point of the second one
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Left);

    //! [THEN] The point of the first one is the target
    expectTarget(result, firstRegion, 0);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NoNextInStaff)
{
    const System* system = s_score->systems().at(0);
    const System* nextSystem = s_score->systems().at(1);
    ASSERT_TRUE(system && nextSystem);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);
    const PolylineKey nextSystemSecondStaff(nextSystem, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] A polyline on the first staff, and polylines on the second staff that come after it
    addPolyline(firstStaff, { 0 });
    addPolyline(secondStaff, { 0 });
    addPolyline(nextSystemSecondStaff, { 3840 });
    const NotationAutomationNavigation::Target from { firstStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving right from the point on the first staff
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Right);

    //! [THEN] There is no target
    EXPECT_FALSE(result.has_value());
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NoPrevInStaff)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] A polyline on the first staff, and a polyline on the second staff that comes after it
    addPolyline(firstStaff, { 0, 480 });
    addPolyline(secondStaff, { 0 });
    const NotationAutomationNavigation::Target from { secondStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving left from the point on the second staff
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Left);

    //! [THEN] There is no target
    EXPECT_FALSE(result.has_value());
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_UpClosest)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] A point on the second staff is selected, the first staff has points at different distances from it
    addPolyline(firstStaff, { 0, 900, 1500 });
    addPolyline(secondStaff, { 0, 960 });
    const NotationAutomationNavigation::Target from { secondStaff, /*pointIdx*/ 1 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving up
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Up);

    //! [THEN] The point of the first staff with the closest tick is the target
    expectTarget(result, firstStaff, 1);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_DownClosest)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] A point on the first staff is selected, the second staff has points at different distances from it
    addPolyline(firstStaff, { 0, 960 });
    addPolyline(secondStaff, { 0, 1000, 1500 });
    const NotationAutomationNavigation::Target from { firstStaff, /*pointIdx*/ 1 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving down
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Down);

    //! [THEN] The point of the second staff with the closest tick is the target
    expectTarget(result, secondStaff, 1);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_UpToTop)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);
    const PolylineKey thirdStaff(system, /*staffIdx*/ 2, /*startTick*/ 0);
    const PolylineKey fourthStaff(system, /*staffIdx*/ 3, /*startTick*/ 0);

    //! [GIVEN] A point on the last of four staves is selected
    addPolyline(firstStaff, { 0, 480 });
    addPolyline(secondStaff, { 0 });
    addPolyline(thirdStaff, { 0 });
    addPolyline(fourthStaff, { 0 });
    const NotationAutomationNavigation::Target from { fourthStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving up to the top
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Up, /*toTopBottom*/ true);

    //! [THEN] The target is on the first staff
    expectTarget(result, firstStaff, 0);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_DownToBottom)
{
    const System* system = s_score->systems().at(0);
    ASSERT_TRUE(system);

    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);
    const PolylineKey thirdStaff(system, /*staffIdx*/ 2, /*startTick*/ 0);
    const PolylineKey fourthStaff(system, /*staffIdx*/ 3, /*startTick*/ 0);

    //! [GIVEN] A point on the first of four staves is selected
    addPolyline(firstStaff, { 0 });
    addPolyline(secondStaff, { 0 });
    addPolyline(thirdStaff, { 0 });
    addPolyline(fourthStaff, { 0, 480 });
    const NotationAutomationNavigation::Target from { firstStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving down to the bottom
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Down, /*toTopBottom*/ true);

    //! [THEN] The target is on the last staff
    expectTarget(result, fourthStaff, 0);
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NoUpInRegion)
{
    const System* system = s_score->systems().at(0);
    const System* nextSystem = s_score->systems().at(1);
    const Measure* measure = s_score->measureAtIdx(0);
    ASSERT_TRUE(system && nextSystem && measure);

    const int barTicks = measure->ticks().ticks();
    const PolylineKey secondStaff(system, /*staffIdx*/ 1, /*startTick*/ 0);
    const PolylineKey otherRegion(system, /*staffIdx*/ 0, barTicks);
    const PolylineKey otherSystem(nextSystem, /*staffIdx*/ 0, /*startTick*/ 0);

    //! [GIVEN] A point on the second staff is selected, the polylines above it are in another region and on another system
    addPolyline(secondStaff, { 0 });
    addPolyline(otherRegion, { barTicks + 480 });
    addPolyline(otherSystem, { 3840 });
    const NotationAutomationNavigation::Target from { secondStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving up
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Up);

    //! [THEN] There is no target
    EXPECT_FALSE(result.has_value());
}

TEST_F(NotationScene_NotationAutomationNavigationTests, Navigate_NoDownInRegion)
{
    const System* system = s_score->systems().at(0);
    const System* nextSystem = s_score->systems().at(1);
    const Measure* measure = s_score->measureAtIdx(0);
    ASSERT_TRUE(system && nextSystem && measure);

    const int barTicks = measure->ticks().ticks();
    const PolylineKey firstStaff(system, /*staffIdx*/ 0, /*startTick*/ 0);
    const PolylineKey otherRegion(system, /*staffIdx*/ 1, barTicks);
    const PolylineKey otherSystem(nextSystem, /*staffIdx*/ 1, /*startTick*/ 0);

    //! [GIVEN] A point on the first staff is selected, the polylines below it are in another region and on another system
    addPolyline(firstStaff, { 0 });
    addPolyline(otherRegion, { barTicks + 480 });
    addPolyline(otherSystem, { 3840 });
    const NotationAutomationNavigation::Target from { firstStaff, /*pointIdx*/ 0 };
    const std::vector<NotationAutomationNavigation::Target> sel = { from };

    //! [WHEN] Moving down
    const std::optional<NotationAutomationNavigation::Target> result = findTarget(sel, MoveDirection::Down);

    //! [THEN] There is no target
    EXPECT_FALSE(result.has_value());
}
