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

#include <memory>
#include <optional>

#include "io/path.h"

#include "engraving/automation/dynamicvalues.h"
#include "engraving/automation/tempovalues.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/system.h"
#include "engraving/tests/utils/scorerw.h"

#include "notationscene/qml/MuseScore/NotationScene/automation/notationautomationdisplaymapping.h"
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
    static constexpr double TOLERANCE = 1e-9;
    static constexpr double BPM_TOLERANCE = 1e-6;

    static constexpr double VOLUME_MIN_DB = -60.0;
    static constexpr double VOLUME_MAX_DB = 12.0;
    static constexpr double TEMPO_DISPLAY_CAP_BPM = 300.0;

    static double levelOf(DynamicType type)
    {
        return ORDINARY_DYNAMIC_VALUES.at(type).raw();
    }

    static double volumeValue(double db)
    {
        return (db - VOLUME_MIN_DB) / (VOLUME_MAX_DB - VOLUME_MIN_DB);
    }

    static double tempoValue(double bpm)
    {
        return normalizeTempo(BeatsPerSecond::fromBPM(bpm)).raw();
    }

    static double bpmOf(double normalizedTempo)
    {
        return denormalizeTempo(muse::real_t(normalizedTempo)).toBPM().val;
    }

    static double displayFor(AutomationType type, double value, bool isMuseSampler = false)
    {
        return NotationAutomationDisplayMapping::toDisplay(type, isMuseSampler, muse::real_t(value));
    }

    static double valueFor(AutomationType type, double displayValue, bool isMuseSampler = false,
                           std::optional<double> existingValue = std::nullopt)
    {
        std::optional<muse::real_t> existing;
        if (existingValue) {
            existing = muse::real_t(*existingValue);
        }

        return NotationAutomationDisplayMapping::fromDisplay(type, isMuseSampler, displayValue, existing).raw();
    }

    static double nudgedValue(AutomationType type, double value, int units)
    {
        return NotationAutomationDisplayMapping::nudged(type, /*isMuseSampler*/ false, muse::real_t(value), units).raw();
    }

    static double nudgedBpm(double bpm, int units)
    {
        return bpmOf(nudgedValue(AutomationType::Tempo, tempoValue(bpm), units));
    }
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
    const Measure* measure = s_score->measureAtIdx(0);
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
    const Measure* first = s_score->measureAtIdx(0);
    const Measure* last = s_score->measureAtIdx(1);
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
    const Measure* first = s_score->measureAtIdx(0);
    const Measure* last = s_score->measureAtIdx(1);
    ASSERT_TRUE(system && sysStaff && first && last);

    const muse::RectF staffRect = sysStaff->bbox().translated(system->canvasPos());

    //! [WHEN] Getting the rect of a region
    const muse::RectF rect = NotationAutomationUtils::regionCanvasRect(system, /*staffIdx*/ 0, first, last);

    //! [THEN] It has the same vertical position and height
    EXPECT_GT(rect.height(), 0.0);
    EXPECT_NEAR(rect.top(), staffRect.top(), LAYOUT_TOLERANCE);
    EXPECT_NEAR(rect.height(), staffRect.height(), LAYOUT_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, RegionCanvasRect_JianpuStaff)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(muse::io::path_t("data/automation.mscx")));
    ASSERT_TRUE(score);
    Staff* staff = score->staff(0);
    ASSERT_TRUE(staff);
    staff->setStaffType(Fraction(0, 1), *StaffType::preset(StaffTypes::JIANPU));
    ASSERT_EQ(staff->lines(Fraction(0, 1)), 0);

    for (double mag : { 1.0, 1.5 }) {
        SCOPED_TRACE(mag);
        staff->staffType(Fraction(0, 1))->setUserMag(mag);
        score->setLayoutAll();
        score->doLayout();

        const Measure* measure = score->firstMeasure();
        ASSERT_TRUE(measure);
        const System* system = measure->system();
        ASSERT_TRUE(system);
        const SysStaff* sysStaff = system->staff(0);
        ASSERT_TRUE(sysStaff);

        const muse::RectF staffRect = sysStaff->bbox().translated(system->canvasPos());
        const muse::RectF rect = NotationAutomationUtils::regionCanvasRect(system, 0, measure, measure);
        const double staffSpatium = system->spatium() * staff->staffMag(Fraction(0, 1));

        EXPECT_TRUE(staffRect.isValid());
        EXPECT_TRUE(rect.isValid());
        EXPECT_NEAR(rect.top(), staffRect.top(), LAYOUT_TOLERANCE);
        EXPECT_NEAR(rect.height(), staffRect.height(), LAYOUT_TOLERANCE);
        EXPECT_NEAR(staffRect.top(), system->canvasPos().y() + sysStaff->y()
                    - staffSpatium * BARLINE_SPAN_1LINESTAFF_TO * 0.5, LAYOUT_TOLERANCE);
        EXPECT_NEAR(staffRect.height(), staffSpatium * (BARLINE_SPAN_1LINESTAFF_TO - BARLINE_SPAN_1LINESTAFF_FROM) * 0.5,
                    LAYOUT_TOLERANCE);
    }
}

TEST_F(NotationScene_NotationAutomationTests, TickFromX_LeftEdge)
{
    const Measure* firstMeasure = s_score->measureAtIdx(0);
    const Measure* secondMeasure = s_score->measureAtIdx(1);
    const Measure* thirdMeasure = s_score->measureAtIdx(2);
    const Measure* fourthMeasure = s_score->measureAtIdx(3);
    const Measure* fifthMeasure = s_score->measureAtIdx(4);
    const Measure* sixthMeasure = s_score->measureAtIdx(5);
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
    const Measure* firstMeasure = s_score->measureAtIdx(0);
    const Measure* secondMeasure = s_score->measureAtIdx(1);
    const Measure* thirdMeasure = s_score->measureAtIdx(2);
    const Measure* fourthMeasure = s_score->measureAtIdx(3);
    const Measure* fifthMeasure = s_score->measureAtIdx(4);
    const Measure* sixthMeasure = s_score->measureAtIdx(5);
    ASSERT_TRUE(firstMeasure && secondMeasure && thirdMeasure && fourthMeasure && fifthMeasure && sixthMeasure);

    const int barTicks = firstMeasure->ticks().ticks();

    //! [WHEN] Getting the tick at the right edge of each system's region
    //! [THEN] It is the last tick of the region: the tick before the next region, or the end of the score
    EXPECT_EQ(tickAt(firstMeasure, secondMeasure, /*x*/ 1.0), 2 * barTicks - 1);
    EXPECT_EQ(tickAt(thirdMeasure, fourthMeasure, /*x*/ 1.0), 4 * barTicks - 1);
    EXPECT_EQ(tickAt(fifthMeasure, sixthMeasure, /*x*/ 1.0), 6 * barTicks);
}

TEST_F(NotationScene_NotationAutomationTests, DefaultDisplayValue_Volume)
{
    //! [WHEN] Getting the default display value of Volume
    const double defaultDisplay = NotationAutomationDisplayMapping::defaultDisplayValue(AutomationType::Volume);

    //! [THEN] It is where 0 dB is displayed
    EXPECT_NEAR(defaultDisplay, displayFor(AutomationType::Volume, volumeValue(0.0)), TOLERANCE);
    EXPECT_NEAR(defaultDisplay, 0.75, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, DefaultDisplayValue_Pan)
{
    //! [WHEN] Getting the default display value of Pan
    //! [THEN] It is in the center
    EXPECT_NEAR(NotationAutomationDisplayMapping::defaultDisplayValue(AutomationType::Pan), 0.5, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, ToDisplay_Dynamics)
{
    const double quiet = levelOf(DynamicType::PPP);
    const double loud = levelOf(DynamicType::FFF);
    const double middle = (quiet + loud) / 2.0;

    //! [WHEN] Mapping the quietest and the loudest sounding levels, and the one halfway between them
    //! [THEN] They are at the bottom, at the top, and in the middle of the lane
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, quiet), 0.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, loud), 1.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, middle), 0.5, TOLERANCE);

    //! [WHEN] Mapping levels below the quietest and above the loudest sounding levels
    //! [THEN] They are clamped to the bottom and to the top of the lane
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, levelOf(DynamicType::PPPPP)), 0.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, levelOf(DynamicType::FFFFF)), 1.0, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, FromDisplay_Dynamics)
{
    const double quiet = levelOf(DynamicType::PPP);
    const double loud = levelOf(DynamicType::FFF);
    const double middle = (quiet + loud) / 2.0;

    //! [WHEN] Getting the values at the bottom, at the top, and in the middle of the lane
    //! [THEN] They are the quietest, the loudest, and the halfway sounding levels
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 0.0), quiet, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 1.0), loud, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 0.5), middle, TOLERANCE);

    //! [WHEN] Getting the value below the bottom of the lane
    //! [THEN] It is the quietest level
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, -0.5), quiet, TOLERANCE);

    //! [WHEN] Getting the value at the top of the lane for a point that is already above the loudest level
    //! [THEN] The value of the point is kept
    const double aboveLoud = levelOf(DynamicType::FFFFF);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 1.0, /*isMuseSampler*/ false, aboveLoud), aboveLoud, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, ToDisplay_MuseSamplerDynamics)
{
    const double quiet = levelOf(DynamicType::PPPPP);
    const double loud = levelOf(DynamicType::FFF);
    const double middle = (quiet + loud) / 2.0;

    //! [WHEN] Mapping levels for a MuseSampler sound
    //! [THEN] The range starts at PPPPP (the top of the fade out, just above the bottom of the lane) and ends at FFF
    //! NOTE: See MUSE_SAMPLER_DYNAMICS_RANGE - 0.01 is the top of the fade out...
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, quiet, /*isMuseSampler*/ true), 0.01, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, loud, /*isMuseSampler*/ true), 1.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Dynamics, middle, /*isMuseSampler*/ true), 0.505, TOLERANCE);

    //! [THEN] PPP, which is at the bottom of the default range, is above the fade out
    EXPECT_GT(displayFor(AutomationType::Dynamics, levelOf(DynamicType::PPP), /*isMuseSampler*/ true), 0.01);
}

TEST_F(NotationScene_NotationAutomationTests, FromDisplay_MuseSamplerDynamics)
{
    const double quiet = levelOf(DynamicType::PPPPP);
    const double loud = levelOf(DynamicType::FFF);
    const double middle = (quiet + loud) / 2.0;

    //! [WHEN] Getting the values for a MuseSampler sound
    //! [THEN] The bottom is silence, the top of the fade out is PPPPP, and the top of the lane is FFF
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 0.0, /*isMuseSampler*/ true), 0.0, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 0.01, /*isMuseSampler*/ true), quiet, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 0.505, /*isMuseSampler*/ true), middle, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Dynamics, 1.0, /*isMuseSampler*/ true), loud, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, ToDisplay_Volume)
{
    //! [WHEN] Mapping the ends of the volume range, and values beyond them
    //! [THEN] The ends are at the bottom and at the top of the lane, and values beyond them are clamped
    EXPECT_NEAR(displayFor(AutomationType::Volume, 0.0), 0.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Volume, 1.0), 1.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Volume, -0.5), 0.0, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Volume, 1.5), 1.0, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, FromDisplay_Volume)
{
    //! [WHEN] Getting the values at the bottom of the lane, at 75%, at 50% and at the top
    //! [THEN] They are the minimum volume, 0 dB, -12 dB and the maximum volume
    EXPECT_NEAR(valueFor(AutomationType::Volume, 0.0), 0.0, TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Volume, 0.75), volumeValue(0.0), TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Volume, 0.5), volumeValue(-12.0), TOLERANCE);
    EXPECT_NEAR(valueFor(AutomationType::Volume, 1.0), 1.0, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, ToDisplay_Tempo)
{
    //! [WHEN] Mapping the default tempo, tempos below and above it, and a tempo above the display cap
    //! [THEN] The default is in the middle, the others are on the corresponding side of it, and the last one is clamped to the top
    EXPECT_NEAR(displayFor(AutomationType::Tempo, tempoValue(120.0)), 0.5, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Tempo, tempoValue(60.0)), 0.25, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Tempo, tempoValue(210.0)), 0.75, TOLERANCE);
    EXPECT_NEAR(displayFor(AutomationType::Tempo, tempoValue(TEMPO_DISPLAY_CAP_BPM + 100.0)), 1.0, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, FromDisplay_Tempo)
{
    //! [WHEN] Getting the values at 25%, 50%, 75% and at the top of the lane
    //! [THEN] They are 60 BPM, 120 BPM, 210 BPM and the display cap
    EXPECT_NEAR(bpmOf(valueFor(AutomationType::Tempo, 0.25)), 60.0, BPM_TOLERANCE);
    EXPECT_NEAR(bpmOf(valueFor(AutomationType::Tempo, 0.5)), 120.0, BPM_TOLERANCE);
    EXPECT_NEAR(bpmOf(valueFor(AutomationType::Tempo, 0.75)), 210.0, BPM_TOLERANCE);
    EXPECT_NEAR(bpmOf(valueFor(AutomationType::Tempo, 1.0)), TEMPO_DISPLAY_CAP_BPM, BPM_TOLERANCE);

    //! [WHEN] Getting the value far beyond the top of the lane
    //! [THEN] It is clamped to the highest valid tempo
    EXPECT_NEAR(valueFor(AutomationType::Tempo, 10.0), MAX_NORMALIZED_TEMPO.raw(), TOLERANCE);

    //! [WHEN] Getting the value at the top of the lane for a point that is already above the display cap
    //! [THEN] The tempo of the point is kept
    const double aboveCap = TEMPO_DISPLAY_CAP_BPM + 100.0;
    EXPECT_NEAR(bpmOf(valueFor(AutomationType::Tempo, 1.0, /*isMuseSampler*/ false, tempoValue(aboveCap))), aboveCap, BPM_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_Dynamics)
{
    //! [WHEN] Nudging a dynamics value up and down by one unit
    //! [THEN] It moves by 1%
    EXPECT_NEAR(nudgedValue(AutomationType::Dynamics, 0.5, 1), 0.51, TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Dynamics, 0.5, -1), 0.49, TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_Volume)
{
    //! [WHEN] Nudging a volume value up and down by one unit
    //! [THEN] It moves by 1 dB
    EXPECT_NEAR(nudgedValue(AutomationType::Volume, volumeValue(-24.0), 1), volumeValue(-23.0), TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Volume, volumeValue(-24.0), -1), volumeValue(-25.0), TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_Tempo)
{
    //! [WHEN] Nudging a tempo up and down by one unit
    //! [THEN] It moves by 1 BPM
    EXPECT_NEAR(nudgedBpm(120.0, 1), 121.0, BPM_TOLERANCE);
    EXPECT_NEAR(nudgedBpm(120.0, -1), 119.0, BPM_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_Mixed_More)
{
    //! [WHEN] Nudging values by ten units
    //! [THEN] They move by ten times the step of their type
    EXPECT_NEAR(nudgedValue(AutomationType::Dynamics, 0.5, 10), 0.6, TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Volume, volumeValue(-24.0), 10), volumeValue(-14.0), TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Pan, 0.5, 10), 0.55, TOLERANCE);
    EXPECT_NEAR(nudgedBpm(120.0, 10), 130.0, BPM_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_EndOfRange)
{
    //! [WHEN] Nudging values that are less than a step from the end of the range
    //! [THEN] They stop at the end
    EXPECT_NEAR(nudgedValue(AutomationType::Dynamics, levelOf(DynamicType::FFF) - 0.005, 1), levelOf(DynamicType::FFF), TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Volume, volumeValue(11.5), 1), 1.0, TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Pan, 0.9975, 1), 1.0, TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Pan, 0.0025, -1), 0.0, TOLERANCE);
    EXPECT_NEAR(nudgedBpm(299.5, 1), TEMPO_DISPLAY_CAP_BPM, BPM_TOLERANCE);
}

TEST_F(NotationScene_NotationAutomationTests, Nudged_AboveRange)
{
    //! [WHEN] Nudging values that are above the range up
    //! [THEN] They are unchanged
    EXPECT_NEAR(nudgedValue(AutomationType::Dynamics, 0.8, 1), 0.8, TOLERANCE);
    EXPECT_NEAR(nudgedValue(AutomationType::Volume, 1.2, 1), 1.2, TOLERANCE);
    EXPECT_NEAR(nudgedBpm(400.0, 1), 400.0, BPM_TOLERANCE);
}
