/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited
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

#include "engraving/dom/box.h"
#include "engraving/dom/measure.h" // IWYU pragma: keep
#include "engraving/dom/page.h"
#include "engraving/dom/system.h"
#include "engraving/editing/editpagelocks.h"
#include "engraving/editing/editsystemlocks.h"
#include "engraving/editing/reset.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t PAGE_LOCKS_DATA_DIR("page_locks_data/");

class Engraving_PageLocksTests : public ::testing::Test
{
protected:
    // Page 1: bars 1-7, page 2: bars 8-15, notes in one bar, multimeasure rests on
    MasterScore* readScoreWithMMRests(int barWithNotesIdx)
    {
        MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
        if (!score) {
            return nullptr;
        }
        score->transactionManager()->transaction(TranslatableString::untranslatable("Unlock pages"), [&](auto& tx) {
            EditPageLocks::undoRemoveAllLocks(tx, score);
        });
        score->startCmd(TranslatableString::untranslatable("Engraving page locks tests"));
        Measure* barWithNotes = score->measureAtIdx(barWithNotesIdx);
        score->setNoteRest(barWithNotes->first(SegmentType::ChordRest), 0, NoteVal(60), barWithNotes->ticks());
        score->measureAtIdx(6)->undoSetBreak(true, LayoutBreakType::PAGE);
        score->measureAtIdx(7)->undoChangeProperty(Pid::BREAK_MMR, true); // page breaks don't split multimeasure rests
        score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
        score->endCmd();
        return score;
    }

    void removeAllPageLocks(MasterScore* score)
    {
        score->startCmd(TranslatableString::untranslatable("Engraving page locks tests"));
        score->cmdSelectAll();
        score->endCmd();

        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
            EditPageLocks::addRemovePageLocks(tx, score, 0, false);
        });
        ASSERT_TRUE(score->pageLocks()->allLocks().empty());
    }

    void moveSystemsToNextPage(MasterScore* score, MeasureBase* first, MeasureBase* last)
    {
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
            EditPageLocks::moveMeasuresToNextPage(tx, score, first, last);
        });
    }
};

TEST_F(Engraving_PageLocksTests, readLocksFromFile)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    std::vector<const RangeLock*> locks = score->pageLocks()->allLocks();
    EXPECT_FALSE(locks.empty());

    for (MeasureBase* mb = score->first()->next(); mb; mb = mb->next()) {
        EXPECT_TRUE(mb->pageLock());
    }

    for (Page* page : score->pages()) {
        EXPECT_TRUE(page->isLocked());
    }

    for (const RangeLock* lock : locks) {
        int measureCount = 0;
        for (MeasureBase* mb = lock->startMB(); mb && mb->isBeforeOrEqual(lock->endMB()); mb = mb->next()) {
            ++measureCount;
        }
        EXPECT_EQ(measureCount, 4);
    }

    delete score;
}

TEST_F(Engraving_PageLocksTests, lockMeasuresPerPage)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    const RangeLocks* pagelocks = score->pageLocks();
    std::vector<const RangeLock*> allLocks = pagelocks->allLocks();
    EXPECT_FALSE(allLocks.empty());

    score->startCmd(TranslatableString::untranslatable("Engraving page locks tests"));
    score->cmdSelectAll();
    score->endCmd();

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::addRemovePageLocks(tx, score, 0, false); // Remove all locks
    });

    allLocks = pagelocks->allLocks();
    EXPECT_TRUE(allLocks.empty());

    std::vector<MeasureBase*> measuresAtPageStart;
    std::vector<MeasureBase*> measuresAtPageEnd;
    for (Page* page : score->pages()) {
        measuresAtPageStart.push_back(page->firstMeasureBase());
        measuresAtPageEnd.push_back(page->lastMeasureBase());
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::addRemovePageLocks(tx, score, 0, true); // Lock current layout
    });

    for (MeasureBase* mb : measuresAtPageStart) {
        EXPECT_TRUE(mb->isStartOfPageLock());
    }
    for (MeasureBase* mb : measuresAtPageEnd) {
        EXPECT_TRUE(mb->isEndOfPageLock());
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::addRemovePageLocks(tx, score, 4, false); // Add locks every 4 measures
    });

    allLocks = pagelocks->allLocks();
    for (const RangeLock* lock : allLocks) {
        int measureCount = 0;
        for (MeasureBase* mb = lock->startMB(); mb && mb->isBeforeOrEqual(lock->endMB()); mb = mb->next()) {
            ++measureCount;
        }
        EXPECT_EQ(measureCount, 4);
    }

    delete score;
}

TEST_F(Engraving_PageLocksTests, makeIntoPage)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    MeasureBase* thirdMeasure = score->measureBaseAtIdx(2);
    ASSERT_TRUE(thirdMeasure);
    MeasureBase* sixthMeasure = score->measureBaseAtIdx(5);
    ASSERT_TRUE(sixthMeasure);

    EXPECT_NE(thirdMeasure->system(), sixthMeasure->system());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::makeIntoPage(tx, score, thirdMeasure, sixthMeasure);
    });

    EXPECT_TRUE(thirdMeasure->prev()->isEndOfPageLock());

    EXPECT_TRUE(thirdMeasure->isStartOfPageLock());
    EXPECT_TRUE(sixthMeasure->isEndOfPageLock());

    EXPECT_TRUE(sixthMeasure->next()->isStartOfPageLock());

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveToPreviousNext)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    MeasureBase* thirdMeasure = score->measureBaseAtIdx(2);
    ASSERT_TRUE(thirdMeasure);
    MeasureBase* sixthMeasure = score->measureBaseAtIdx(5);
    ASSERT_TRUE(sixthMeasure);

    EXPECT_NE(thirdMeasure->system(), sixthMeasure->system());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::moveMeasuresToPrevPage(tx, score, sixthMeasure, sixthMeasure);
    });

    EXPECT_TRUE(sixthMeasure->isEndOfPageLock());
    EXPECT_TRUE(sixthMeasure->next()->isStartOfPageLock());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::moveMeasuresToNextPage(tx, score, thirdMeasure, thirdMeasure);
    });

    EXPECT_TRUE(thirdMeasure->prev()->isEndOfPageLock());
    EXPECT_TRUE(thirdMeasure->isStartOfPageLock());

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveToNextPageAtScoreEndLocked)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(removeAllPageLocks(score));

    // The file's last page has one system: lock the unlocked layout instead
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
        EditPageLocks::addRemovePageLocks(tx, score, 0, true);
    });

    const Page* lastPage = score->pages().back();
    ASSERT_GE(lastPage->systems().size(), 2u);
    MeasureBase* lastPageStart = lastPage->firstMeasureBase();
    MeasureBase* first = lastPage->systems().at(1)->first();
    MeasureBase* last = lastPage->systems().back()->last();
    ASSERT_TRUE(lastPageStart->isStartOfPageLock());

    moveSystemsToNextPage(score, first, last);

    EXPECT_TRUE(lastPageStart->isStartOfPageLock());
    EXPECT_TRUE(first->prev()->isEndOfPageLock());
    EXPECT_NE(first->page(), lastPageStart->page());
    EXPECT_EQ(first->page(), score->pages().back());

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveToNextPageAtScoreEndUnlocked)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);
    ASSERT_NO_FATAL_FAILURE(removeAllPageLocks(score));

    const Page* lastPage = score->pages().back();
    ASSERT_GE(lastPage->systems().size(), 2u);
    MeasureBase* lastPageStart = lastPage->firstMeasureBase();
    MeasureBase* first = lastPage->systems().at(1)->first();
    MeasureBase* last = lastPage->systems().back()->last();

    moveSystemsToNextPage(score, first, last);

    EXPECT_TRUE(first->prev()->pageBreak());
    EXPECT_NE(first->page(), lastPageStart->page());
    EXPECT_EQ(first->page(), score->pages().back());

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveLastPageStartToNextPage)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    const Page* lastPage = score->pages().back();
    MeasureBase* lastPageStart = lastPage->firstMeasureBase();
    MeasureBase* lastPageEnd = lastPage->lastMeasureBase();
    const size_t lockCount = score->pageLocks()->allLocks().size();

    moveSystemsToNextPage(score, lastPageStart, lastPage->systems().front()->last());

    // Nothing to move: the systems already start the last page
    const RangeLock* lock = lastPageStart->pageLock();
    ASSERT_TRUE(lock);
    EXPECT_EQ(lock->startMB(), lastPageStart);
    EXPECT_EQ(lock->endMB(), lastPageEnd);
    EXPECT_EQ(score->pageLocks()->allLocks().size(), lockCount);

    delete score;
}

TEST_F(Engraving_PageLocksTests, togglePageLock)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    EXPECT_TRUE(score->pages().front()->isLocked());

    score->select(score->firstMeasure(), SelectType::RANGE);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::togglePageLock(tx, score, score->selection().pagesContainingSelection());
    });

    EXPECT_FALSE(score->pages().front()->isLocked());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::togglePageLock(tx, score, score->selection().pagesContainingSelection());
    });

    EXPECT_TRUE(score->pages().front()->isLocked());

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::toggleScoreLock(tx, score);
    });

    for (Page* page : score->pages()) {
        EXPECT_FALSE(page->isLocked());
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::toggleScoreLock(tx, score);
    });

    for (Page* page : score->pages()) {
        EXPECT_TRUE(page->isLocked());
    }

    delete score;
}

TEST_F(Engraving_PageLocksTests, removePageLockOnExpandMMRest)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);
    score->startCmd(TranslatableString::untranslatable("Enable MM rests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, true);
    score->endCmd();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Unlock pages"), [&](auto& tx) {
        EditPageLocks::undoRemoveAllLocks(tx, score);
    });
    score->transactionManager()->transaction(TranslatableString::untranslatable("Lock compressed layout"), [&](auto& tx) {
        EditPageLocks::toggleScoreLock(tx, score);
    });
    ASSERT_FALSE(score->pageLocks()->allLocks().empty());
    const RangeLock* firstLock = score->pageLocks()->allLocks().front();
    ASSERT_TRUE(firstLock->endMB()->isMeasure());
    ASSERT_TRUE(toMeasure(firstLock->endMB())->isMMRest());
    score->startCmd(TranslatableString::untranslatable("Expand MM rests"));
    score->undoChangeStyleVal(Sid::createMultiMeasureRests, false);
    score->endCmd();
    bool retained = false;
    for (const RangeLock* lock : score->pageLocks()->allLocks()) {
        retained = retained || lock == firstLock;
    }
    EXPECT_FALSE(retained);
    delete score;
}

TEST_F(Engraving_PageLocksTests, lockSystemAtStartOfPageLock)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-1.mscx");
    ASSERT_TRUE(score);

    // The second page lock, and the first two measures in it
    std::vector<const RangeLock*> pageLocks = score->pageLocks()->allLocks();
    ASSERT_GE(pageLocks.size(), 2);
    MeasureBase* pageStart = pageLocks.at(1)->startMB();
    MeasureBase* pageEnd = pageLocks.at(1)->endMB();
    MeasureBase* systemEnd = pageStart->next();
    ASSERT_TRUE(systemEnd->isBefore(pageEnd));

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
        EditSystemLocks::undoAddSystemLock(tx, new RangeLock(pageStart, systemEnd));
    });

    // Locking a system that starts together with a page lock leaves the page lock alone
    EXPECT_TRUE(pageStart->isStartOfSystemLock());
    EXPECT_TRUE(systemEnd->isEndOfSystemLock());
    EXPECT_TRUE(pageStart->isStartOfPageLock());
    EXPECT_EQ(pageStart->pageLock()->endMB(), pageEnd);

    delete score;
}

// Create a new page with a range starting/ending on frames (boxes)...
TEST_F(Engraving_PageLocksTests, pageLockFrameRange)
{
    MasterScore* score = ScoreRW::readScore(PAGE_LOCKS_DATA_DIR + "page_locks-frames.mscx");
    EXPECT_TRUE(score);

    HBox* startBox = nullptr;
    TBox* endBox = nullptr;

    //! [GIVEN] A range starting at the second HBox (horizontal frame) in the given score, and
    //! ending at the first (non title) TBox...
    int boxesFound = 0;
    for (MeasureBase* mb = score->first(); mb; mb = mb->next()) {
        if (mb->isHBox() && !startBox) {
            boxesFound++;
            if (boxesFound > 1) {
                startBox = toHBox(mb);
            }
        }
        if (mb->isTBox() && !endBox) {
            TBox* tBox = toTBox(mb);
            if (!tBox->isTitleFrame()) {
                endBox = tBox;
            }
            break;
        }
    }

    IF_ASSERT_FAILED(startBox && endBox) {
        delete score;
        return;
    }

    score->select(startBox, SelectType::SINGLE);
    score->select(endBox, SelectType::RANGE);

    const Selection& sel = score->selection();
    EXPECT_TRUE(sel.isRange());
    EXPECT_TRUE(sel.startMeasureBase() && sel.startMeasureBase()->isHBox());
    EXPECT_TRUE(sel.endMeasureBase() && sel.endMeasureBase()->isTBox());

    //! [WHEN] Adding a page lock over the current selection...
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving system locks tests"), [&](auto& tx) {
        EditPageLocks::applyLockToSelection(tx, score);
    });

    //! [THEN] The result matches our expectations...
    EXPECT_TRUE(startBox->isStartOfPageLock());
    EXPECT_TRUE(endBox->isEndOfPageLock());
    const RangeLock* lock = score->pageLocks()->lockContaining(startBox);
    ASSERT_TRUE(lock);
    EXPECT_EQ(lock->startMB(), startBox);
    EXPECT_EQ(lock->endMB(), endBox);

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveSystemEndingWithMMRestToNextPage)
{
    //! [GIVEN] A system on page 1 holding bar 1 (with notes) and a multimeasure rest
    MasterScore* score = readScoreWithMMRests(0);
    ASSERT_TRUE(score);
    Measure* bar1 = score->measureAtIdx(0);
    System* system = bar1->system();
    ASSERT_TRUE(system);
    ASSERT_EQ(system->first(), bar1);
    ASSERT_TRUE(system->last()->isMeasure() && toMeasure(system->last())->isMMRest());
    ASSERT_EQ(system->page(), score->pages().front());

    //! [WHEN] Moving the system to the next page
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
        EditPageLocks::moveMeasuresToNextPage(tx, score, system->first(), system->last());
    });

    //! [THEN] It is on page 2 and locked
    ASSERT_TRUE(bar1->system());
    EXPECT_EQ(bar1->system()->page(), score->pages().at(1));
    EXPECT_TRUE(bar1->isStartOfSystemLock());

    delete score;
}

TEST_F(Engraving_PageLocksTests, moveSystemStartingWithMMRestToPrevPage)
{
    //! [GIVEN] A system on page 2 holding a multimeasure rest and bar 15 (with notes)
    MasterScore* score = readScoreWithMMRests(14);
    ASSERT_TRUE(score);
    Measure* bar15 = score->measureAtIdx(14);
    System* system = bar15->system();
    ASSERT_TRUE(system);
    ASSERT_EQ(system->last(), bar15);
    ASSERT_TRUE(system->first()->isMeasure() && toMeasure(system->first())->isMMRest());
    ASSERT_EQ(system->page(), score->pages().at(1));

    //! [WHEN] Moving the system to the previous page
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving page locks tests"), [&](auto& tx) {
        EditPageLocks::moveMeasuresToPrevPage(tx, score, system->first(), system->last());
    });

    //! [THEN] It is on page 1 and locked
    ASSERT_TRUE(bar15->system());
    EXPECT_EQ(bar15->system()->page(), score->pages().front());
    EXPECT_TRUE(bar15->isEndOfSystemLock());

    delete score;
}

TEST_F(Engraving_PageLocksTests, resetToDefaultLayoutRemovesBreaksAndLocks)
{
    //! [GIVEN] A score with multimeasure rests, a page break hidden inside one, a page lock on page 2,
    //! no-breaks on a frame and inside a multimeasure rest, and a section break at the end
    MasterScore* score = readScoreWithMMRests(0);
    ASSERT_TRUE(score);
    ASSERT_GE(score->pages().size(), 2);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Lock page 2"), [&](auto& tx) {
        EditPageLocks::togglePageLock(tx, score, { score->pages().at(1) });
    });
    ASSERT_FALSE(score->pageLocks()->allLocks().empty());

    MeasureBase* frame = score->first();
    ASSERT_TRUE(frame->isBox());
    Measure* hiddenBar = score->measureAtIdx(3);
    Measure* lastBar = score->lastMeasure();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Add breaks"), [&](auto& tx) {
        UNUSED(tx);
        frame->undoSetBreak(true, LayoutBreakType::NOBREAK);
        hiddenBar->undoSetBreak(true, LayoutBreakType::NOBREAK);
        lastBar->undoSetBreak(true, LayoutBreakType::SECTION);
    });
    ASSERT_TRUE(score->lastMeasureMM()->sectionBreak());

    Measure* mmRest = score->measureAtIdx(1)->mmRest(); // bars 2-7
    ASSERT_TRUE(mmRest);
    ASSERT_EQ(mmRest->mmRestLast(), score->measureAtIdx(6));
    EXPECT_TRUE(mmRest->pageBreak());
    EXPECT_TRUE(frame->noBreak());
    EXPECT_TRUE(hiddenBar->noBreak());

    auto hasNonSectionBreak = [](const MeasureBase* mb) {
        return mb->lineBreak() || mb->pageBreak() || mb->noBreak();
    };

    //! [WHEN] Resetting the score to its default layout
    const size_t undoStackSize = score->undoStack()->size();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Reset to default layout"), [&](auto& tx) {
        Reset::resetToDefaultLayout(tx, score);
    });
    EXPECT_EQ(score->undoStack()->size(), undoStackSize + 1);

    //! [THEN] All locks, line/page breaks and no-breaks are gone, but the section break stays
    EXPECT_TRUE(score->pageLocks()->allLocks().empty());
    EXPECT_TRUE(score->systemLocks()->allLocks().empty());
    for (const MeasureBase* mb = score->first(); mb; mb = mb->next()) {
        EXPECT_FALSE(hasNonSectionBreak(mb));
    }
    for (const MeasureBase* mb = score->firstMM(); mb; mb = mb->nextMM()) {
        EXPECT_FALSE(hasNonSectionBreak(mb));
    }
    EXPECT_TRUE(score->lastMeasureMM()->sectionBreak());

    //! [THEN] One undo brings everything back
    score->undoRedo(true, nullptr);
    EXPECT_FALSE(score->pageLocks()->allLocks().empty());
    EXPECT_TRUE(score->measureAtIdx(1)->mmRest() && score->measureAtIdx(1)->mmRest()->pageBreak());
    EXPECT_TRUE(frame->noBreak());
    EXPECT_TRUE(hiddenBar->noBreak());

    delete score;
}
