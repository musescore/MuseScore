/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include "engraving/api/v1/elements.h"

#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/segment.h"

#include "engraving/tests/utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t DATA_DIR("cursor_data/");

//! Objects a plugin creates but never adds to the score belong to the score, not to their
//! wrapper. The wrapper is garbage-collected at an unpredictable time, which may well be
//! after the score was closed, so it must not delete the object.
TEST(Engraving_ApiScoreElementTests, wrapperOfUnaddedObjectOutlivesScore)
{
    MasterScore* score = ScoreRW::readScore(DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Segment* segment = score->firstSegment(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0));
    apiv1::EngravingItem* original = apiv1::wrap(toEngravingItem(segment->element(0)), apiv1::Ownership::SCORE);
    apiv1::EngravingItem* clone = original->clone();
    ASSERT_TRUE(clone);
    apiv1::EngravingItem* newElement = apiv1::wrap(Factory::createItem(ElementType::STAFF_TEXT, score->dummy()),
                                                   apiv1::Ownership::PLUGIN);

    delete score;

    delete newElement;
    delete clone;
    delete original;
}
