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

#include <algorithm>

#include <gtest/gtest.h>

#include "types/translatablestring.h"

#include "engraving/dom/chordrest.h"
#include "engraving/dom/engravingitem.h"
#include "engraving/dom/jianpudurationline.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/segment.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t JIANPU_DURATION_LINES_DATA_DIR("beam_data/");

namespace {
struct ChordRestLocator {
    Fraction tick;
    track_idx_t track = 0;
};

ChordRest* findJianpuChordRestWithDurationLines(MasterScore* score)
{
    for (Segment* seg = score->firstSegment(SegmentType::ChordRest); seg; seg = seg->next1(SegmentType::ChordRest)) {
        for (track_idx_t track = 0; track < score->ntracks(); ++track) {
            EngravingItem* item = seg->element(track);
            if (!item || !item->isChordRest()) {
                continue;
            }

            ChordRest* chordRest = toChordRest(item);
            if (!chordRest->onJianpuStaff() || chordRest->jianpuDurationLines().empty()) {
                continue;
            }

            return chordRest;
        }
    }

    return nullptr;
}

ChordRest* findChordRestByLocator(MasterScore* score, const ChordRestLocator& locator)
{
    for (Segment* seg = score->firstSegment(SegmentType::ChordRest); seg; seg = seg->next1(SegmentType::ChordRest)) {
        for (track_idx_t track = 0; track < score->ntracks(); ++track) {
            EngravingItem* item = seg->element(track);
            if (!item || !item->isChordRest()) {
                continue;
            }

            ChordRest* chordRest = toChordRest(item);
            if (chordRest->track() == locator.track && chordRest->tick() == locator.tick) {
                return chordRest;
            }
        }
    }

    return nullptr;
}

void expectJianpuDurationLinesOwnedByChordRest(const ChordRest* chordRest)
{
    ASSERT_FALSE(chordRest->jianpuDurationLines().empty());

    for (JianpuDurationLine* durationLine : chordRest->jianpuDurationLines()) {
        ASSERT_NE(durationLine, nullptr);
        EXPECT_EQ(durationLine->ownershipParent(), chordRest);
        EXPECT_EQ(durationLine->track(), chordRest->track());
    }
}
}

class Engraving_JianpuDurationLineTests : public ::testing::Test
{
};

TEST_F(Engraving_JianpuDurationLineTests, layoutDataStoresComputedLength)
{
    MasterScore* score = ScoreRW::readScore(JIANPU_DURATION_LINES_DATA_DIR + "jianpuBeam.mscx");
    ASSERT_TRUE(score);

    ChordRest* chordRest = findJianpuChordRestWithDurationLines(score);
    ASSERT_TRUE(chordRest);
    ASSERT_FALSE(chordRest->jianpuDurationLines().empty());

    JianpuDurationLine* durationLine = chordRest->jianpuDurationLines().front();
    ASSERT_TRUE(durationLine);
    EXPECT_EQ(durationLine->chordRest(), chordRest);
    EXPECT_DOUBLE_EQ(durationLine->mag(), chordRest->mag());

    const JianpuDurationLine::LayoutData* ldata = durationLine->ldata();
    EXPECT_GT(ldata->len, 0.0);
    EXPECT_DOUBLE_EQ(ldata->bbox().width(), ldata->len);

    delete score;
}

TEST_F(Engraving_JianpuDurationLineTests, detachedJianpuDurationLineUsesLocalPosition)
{
    MasterScore* score = ScoreRW::readScore(JIANPU_DURATION_LINES_DATA_DIR + "jianpuBeam.mscx");
    ASSERT_TRUE(score);

    ChordRest* chordRest = findJianpuChordRestWithDurationLines(score);
    ASSERT_TRUE(chordRest);

    {
        // EngravingObject requires a non-null constructor parent, so detach it afterwards.
        // Scoped so it is destroyed (and unlinked from chordRest) before the score is deleted.
        JianpuDurationLine durationLine(chordRest);
        durationLine.setOwnershipParent(nullptr);
        durationLine.setPos(PointF(2.0, 3.0));

        EXPECT_EQ(durationLine.pagePos(), PointF(2.0, 3.0));
    }

    delete score;
}

TEST_F(Engraving_JianpuDurationLineTests, jianpuUndoRedoRemoveChordRestKeepsDurationLinesOwnership)
{
    MasterScore* score = ScoreRW::readScore(JIANPU_DURATION_LINES_DATA_DIR + "jianpuBeam.mscx");
    ASSERT_TRUE(score);

    ChordRest* original = findJianpuChordRestWithDurationLines(score);
    ASSERT_TRUE(original);
    expectJianpuDurationLinesOwnedByChordRest(original);

    const ChordRestLocator locator { original->tick(), original->track() };

    score->startCmd(muse::TranslatableString::untranslatable("Jianpu duration lines tests"));
    score->undoRemoveElement(original);
    score->endCmd();

    EXPECT_EQ(findChordRestByLocator(score, locator), nullptr);

    score->undoRedo(true, nullptr);

    ChordRest* restored = findChordRestByLocator(score, locator);
    ASSERT_TRUE(restored);
    expectJianpuDurationLinesOwnedByChordRest(restored);

    score->undoRedo(false, nullptr);
    EXPECT_EQ(findChordRestByLocator(score, locator), nullptr);

    delete score;
}

TEST_F(Engraving_JianpuDurationLineTests, jianpuCloneResizeDurationLinesUsesCloneAsOwner)
{
    MasterScore* score = ScoreRW::readScore(JIANPU_DURATION_LINES_DATA_DIR + "jianpuBeam.mscx");
    ASSERT_TRUE(score);

    ChordRest* source = findJianpuChordRestWithDurationLines(score);
    ASSERT_TRUE(source);
    ASSERT_FALSE(source->jianpuDurationLines().empty());

    JianpuDurationLine* sourceDurationLine = source->jianpuDurationLines().front();

    EngravingItem* clonedItem = source->clone();
    ASSERT_TRUE(clonedItem);
    ASSERT_TRUE(clonedItem->isChordRest());

    ChordRest* cloned = toChordRest(clonedItem);
    const size_t lineCount = std::max<size_t>(1, source->jianpuDurationLines().size());
    cloned->setJianpuDurationLineCount(lineCount);
    expectJianpuDurationLinesOwnedByChordRest(cloned);
    ASSERT_FALSE(cloned->jianpuDurationLines().empty());

    JianpuDurationLine* clonedDurationLine = cloned->jianpuDurationLines().front();
    EXPECT_NE(clonedDurationLine, sourceDurationLine);

    delete cloned;
    delete score;
}

TEST_F(Engraving_JianpuDurationLineTests, jianpuSaveReloadKeepsDurationLinesOwnership)
{
    muse::io::path_t tempFile("jianpu-durationlines-save-reload-test.mscx");

    MasterScore* score = ScoreRW::readScore(JIANPU_DURATION_LINES_DATA_DIR + "jianpuBeam.mscx");
    ASSERT_TRUE(score);

    ChordRest* beforeSave = findJianpuChordRestWithDurationLines(score);
    ASSERT_TRUE(beforeSave);
    expectJianpuDurationLinesOwnedByChordRest(beforeSave);

    const ChordRestLocator locator { beforeSave->tick(), beforeSave->track() };

    ASSERT_TRUE(ScoreRW::saveScore(score, tempFile));
    delete score;

    MasterScore* reloaded = ScoreRW::readScore(tempFile, true);
    ASSERT_TRUE(reloaded);

    ChordRest* afterReload = findChordRestByLocator(reloaded, locator);
    ASSERT_TRUE(afterReload);
    expectJianpuDurationLinesOwnedByChordRest(afterReload);

    delete reloaded;
}
