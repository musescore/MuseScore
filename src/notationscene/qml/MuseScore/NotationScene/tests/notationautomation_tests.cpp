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

using namespace mu::notation;
using namespace mu::engraving;

class NotationScene_NotationAutomationTests : public ::testing::Test
{
public:
    static void SetUpTestSuite()
    {
        s_score = ScoreRW::readScore(muse::io::path_t("data/test.mscx"));
        ASSERT_TRUE(s_score);
    }

    static void TearDownTestSuite()
    {
        delete s_score;
        s_score = nullptr;
    }

protected:
    static MasterScore* s_score;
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
