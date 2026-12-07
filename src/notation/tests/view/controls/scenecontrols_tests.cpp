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
#include <gmock/gmock.h>

#include "modularity/ioc.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/view/controls/loopmarker.h"
#include "notation/view/controls/playbackcursor.h"

#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationmock.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
const String TEST_SCORE_PATH(u"data/test.mscx");
}

//! NOTE The geometry of the loop markers and the playback cursor by the tick, on the laid out score
class Notation_SceneControlsTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score.reset(ScoreRW::readScore(TEST_SCORE_PATH));
        ASSERT_TRUE(m_score);

        m_elements = std::make_shared<NiceMock<NotationElementsMock> >();
        ON_CALL(*m_elements, msScore()).WillByDefault(Return(m_score.get()));

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, elements()).WillByDefault(Return(m_elements));
        ON_CALL(*m_notation, viewModeChanged()).WillByDefault(Return(async::Notification()));
    }

    void TearDown() override
    {
        m_notation.reset();
        m_score.reset();
    }

    //! NOTE The tick in the middle of the first measure
    Fraction middleOfFirstMeasure() const
    {
        const Measure* measure = m_score->firstMeasure();
        return measure->tick() + measure->ticks() / 2;
    }

    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<NotationElementsMock> m_elements;
    std::shared_ptr<NotationMock> m_notation;
};

TEST_F(Notation_SceneControlsTests, LoopMarker_UpdatePosition_IsAtTheTickInTheSystem)
{
    //! [GIVEN] The loop in marker
    LoopMarker marker(LoopBoundaryType::LoopIn, modularity::globalCtx());
    marker.setNotation(m_notation);

    //! [WHEN] It is at the middle of the first measure
    marker.updatePosition(middleOfFirstMeasure());

    //! [THEN] It is inside the measure horizontally and covers the system vertically
    const RectF measureRect = m_score->firstMeasure()->canvasBoundingRect();
    const RectF rect = marker.geometry();
    EXPECT_GT(rect.left(), measureRect.left());
    EXPECT_LT(rect.right(), measureRect.right());
    EXPECT_LT(rect.top(), measureRect.top());
    EXPECT_GT(rect.bottom(), measureRect.bottom());
}

TEST_F(Notation_SceneControlsTests, LoopMarker_LaterTick_IsToTheRight)
{
    //! [GIVEN] The loop in markers at the start and the middle of the first measure
    LoopMarker atStart(LoopBoundaryType::LoopIn, modularity::globalCtx());
    atStart.setNotation(m_notation);
    atStart.updatePosition(m_score->firstMeasure()->tick());

    LoopMarker atMiddle(LoopBoundaryType::LoopIn, modularity::globalCtx());
    atMiddle.setNotation(m_notation);
    atMiddle.updatePosition(middleOfFirstMeasure());

    //! [THEN] The later is to the right
    EXPECT_LT(atStart.geometry().left(), atMiddle.geometry().left());
}

TEST_F(Notation_SceneControlsTests, LoopMarker_LoopOut_IsBeforeTheLoopInAtTheSameTick)
{
    //! [GIVEN] The loop in and out markers at the same tick
    LoopMarker loopIn(LoopBoundaryType::LoopIn, modularity::globalCtx());
    loopIn.setNotation(m_notation);
    loopIn.updatePosition(middleOfFirstMeasure());

    LoopMarker loopOut(LoopBoundaryType::LoopOut, modularity::globalCtx());
    loopOut.setNotation(m_notation);
    loopOut.updatePosition(middleOfFirstMeasure());

    //! [THEN] The loop ends before the tick, so the loop out marker is to the left
    EXPECT_LT(loopOut.geometry().left(), loopIn.geometry().left());
}

TEST_F(Notation_SceneControlsTests, LoopMarker_UpdatePosition_NotifiesOnlyWhenTheGeometryIsChanged)
{
    //! [GIVEN] The loop marker
    LoopMarker marker(LoopBoundaryType::LoopIn, modularity::globalCtx());
    marker.setNotation(m_notation);

    int changes = 0;
    async::Asyncable receiver;
    marker.changed().onNotify(&receiver, [&changes]() { ++changes; });

    //! [WHEN] It is moved to the tick twice, then to another tick
    marker.updatePosition(m_score->firstMeasure()->tick());
    marker.updatePosition(m_score->firstMeasure()->tick());
    marker.updatePosition(middleOfFirstMeasure());

    //! [THEN] It notifies about two changes
    EXPECT_EQ(changes, 2);
}

TEST_F(Notation_SceneControlsTests, PlaybackCursor_Move_LaterTickIsToTheRightAndNotifies)
{
    //! [GIVEN] The playback cursor at the start of the score
    PlaybackCursor cursor(modularity::globalCtx());
    cursor.setNotation(m_notation);
    cursor.move(0);
    const RectF startRect = cursor.geometry();

    int changes = 0;
    async::Asyncable receiver;
    cursor.changed().onNotify(&receiver, [&changes]() { ++changes; });

    //! [WHEN] It moves to the middle of the first measure, and again
    cursor.move(middleOfFirstMeasure().ticks());
    cursor.move(middleOfFirstMeasure().ticks());

    //! [THEN] It is to the right in the same system and notifies once
    EXPECT_FALSE(startRect.isNull());
    EXPECT_GT(cursor.geometry().left(), startRect.left());
    EXPECT_DOUBLE_EQ(cursor.geometry().top(), startRect.top());
    EXPECT_EQ(changes, 1);
}

TEST_F(Notation_SceneControlsTests, PlaybackCursor_Contains_OnlyWhenVisible)
{
    //! [GIVEN] The playback cursor at the middle of the first measure
    PlaybackCursor cursor(modularity::globalCtx());
    cursor.setNotation(m_notation);
    cursor.move(middleOfFirstMeasure().ticks());
    const PointF center = cursor.geometry().center();

    //! [THEN] It is hit only when it is visible
    EXPECT_FALSE(cursor.contains(center));

    cursor.setVisible(true);
    EXPECT_TRUE(cursor.contains(center));
}
