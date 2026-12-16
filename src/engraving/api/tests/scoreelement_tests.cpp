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
    apiv1::EngravingItem* original = apiv1::wrap(toEngravingItem(segment->element(0)), true);
    apiv1::EngravingItem* clone = original->clone();
    ASSERT_TRUE(clone);
    apiv1::EngravingItem* newElement = apiv1::wrap(Factory::createItem(ElementType::STAFF_TEXT, score->dummy()), false);

    delete score;

    delete newElement;
    delete clone;
    delete original;
}

//! Lists of items (selection.elements, segment.annotations and others) must wrap each item
//! with the wrapper of its actual type, otherwise the type-specific properties (Note.pitch,
//! Harmony.plainText and others) are undefined in plugins
TEST(Engraving_ApiScoreElementTests, listItemsAreWrappedByTheirType)
{
    MasterScore* score = ScoreRW::readScore(DATA_DIR + "empty.mscx");
    ASSERT_TRUE(score);

    Segment* segment = score->firstSegment(SegmentType::ChordRest);
    ASSERT_TRUE(segment && segment->element(0));
    ASSERT_TRUE(segment->element(0)->isChordRest());

    std::vector<EngravingItem*> items = { segment->element(0) };
    QObject owner;
    QQmlListProperty<apiv1::EngravingItem> list = apiv1::wrapContainerProperty<apiv1::EngravingItem>(&owner, items);

    ASSERT_EQ(list.count(&list), 1);
    apiv1::EngravingItem* item = list.at(&list, 0);
    EXPECT_TRUE(qobject_cast<apiv1::ChordRest*>(item));

    delete item;
    delete score;
}
