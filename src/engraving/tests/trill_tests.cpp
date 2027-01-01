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

#include "global/realfn.h"

#include "engraving/compat/engravingcompat.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/trill.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"

using namespace mu::engraving;
using namespace muse;

static const muse::io::path_t TRILL_DATA_DIR("trill_data/");

// A 4.7.8 score: a trill on a voice 1 note in measure 1, and one on a voice 2 note in measure 2.
// Both were dragged. The offsets saved in 4.7 include the default offset from the style.
class Engraving_TrillTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score.reset(ScoreRW::readScore(TRILL_DATA_DIR + "dragged-478.mscx"));
        ASSERT_TRUE(m_score);

        for (Spanner* spanner : m_score->spannerList()) {
            ASSERT_TRUE(spanner->isTrill());
            ASSERT_EQ(spanner->spannerSegments().size(), 1u);
            (spanner->voice() == 0 ? m_voice1Trill : m_voice2Trill) = spanner->frontSegment();
        }
        ASSERT_TRUE(m_voice1Trill);
        ASSERT_TRUE(m_voice2Trill);
    }

    void setStyle(Sid sid, const PropertyValue& value, PlacementV placement)
    {
        m_score->transactionManager()->transaction(TranslatableString::untranslatable("Trill tests"), [&](Transaction&) {
            m_score->undoChangeStyleVal(Sid::trillPlacement, placement);
            m_score->undoChangeStyleVal(sid, value);
        });
    }

    // From the top staff line, in spatiums
    double layoutY(const SpannerSegment* segment) const { return segment->ldata()->pos().y() / segment->spatium(); }
    double yWithOffset(const SpannerSegment* segment) const { return segment->pos().y() / segment->spatium(); }

    std::unique_ptr<MasterScore> m_score;
    SpannerSegment* m_voice1Trill = nullptr;
    SpannerSegment* m_voice2Trill = nullptr;
};

TEST_F(Engraving_TrillTests, offsetAboveIgnoresPlacementStyle)
{
    setStyle(Sid::trillPosAbove, PointF(0.0, -8.0), PlacementV::BELOW);

    EXPECT_TRUE(m_voice1Trill->placeAbove());
    EXPECT_TRUE(RealIsEqual(layoutY(m_voice1Trill), -8.0));
}

TEST_F(Engraving_TrillTests, offsetBelowIgnoresPlacementStyle)
{
    setStyle(Sid::trillPosBelow, PointF(0.0, 8.0), PlacementV::ABOVE);

    EXPECT_TRUE(m_voice2Trill->placeBelow());
    EXPECT_TRUE(RealIsEqual(layoutY(m_voice2Trill), 4.0 + 8.0));
}

TEST_F(Engraving_TrillTests, draggedTrillAboveKeepsPositionFrom478)
{
    compat::EngravingCompat::doPostLayoutCompatIfNeeded(m_score.get());

    EXPECT_NEAR(yWithOffset(m_voice1Trill), 0.12, 0.01);
}

TEST_F(Engraving_TrillTests, draggedTrillBelowKeepsPositionFrom478)
{
    compat::EngravingCompat::doPostLayoutCompatIfNeeded(m_score.get());

    EXPECT_NEAR(yWithOffset(m_voice2Trill), 4.0 + 3.16, 0.01);
}
