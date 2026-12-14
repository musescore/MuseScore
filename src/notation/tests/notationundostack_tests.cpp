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

#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/tests/utils/scorerw.h"
#include "engraving/tests/utils/testutils.h"

#include "notation/internal/notationundostack.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace {
class GetScore : public IGetScore
{
public:
    explicit GetScore(Score* score)
        : m_score(score) {}

    Score* score() const override { return m_score; }
    muse::async::Notification scoreInited() const override { return muse::async::Notification(); }

private:
    Score* m_score = nullptr;
};
}

// The undo stack of a part notation passes the part to the transaction, so that undo restores its input position
TEST(Notation_NotationUndoStackTests, undoInPartRestoresPartInputPosition)
{
    std::unique_ptr<MasterScore> masterScore(ScoreRW::readScore("data/test.mscx"));
    ASSERT_TRUE(masterScore);
    Score* partScore = TestUtils::createPart(masterScore.get(), 0);
    ASSERT_TRUE(partScore);

    GetScore getScore(partScore);
    NotationUndoStack undoStack(&getScore, muse::async::Channel<muse::RectF>());

    Segment* first = partScore->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(first && first->element(0));
    Segment* second = first->next1(SegmentType::ChordRest);
    ASSERT_TRUE(second);
    partScore->inputState().setTrack(0);

    const muse::TranslatableString actionName = muse::TranslatableString::untranslatable("Notation undo stack tests");
    auto edit = [first](bool visible) { first->element(0)->undoChangeProperty(Pid::VISIBLE, visible); };

    // a transaction run as a whole
    partScore->inputState().setSegment(first);
    undoStack.transaction(actionName, [&](Transaction&) { edit(false); });
    partScore->inputState().setSegment(second);
    undoStack.undo(nullptr);
    EXPECT_EQ(partScore->inputState().segment(), first);

    // a transaction committed later
    partScore->inputState().setSegment(first);
    undoStack.prepareChanges(actionName);
    edit(false);
    undoStack.commitChanges();
    partScore->inputState().setSegment(second);
    undoStack.undo(nullptr);
    EXPECT_EQ(partScore->inputState().segment(), first);
}
