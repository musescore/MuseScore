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

#include "editpagelocks.h"
#include "editsystemlocks.h"

#include <algorithm>

#include "transaction/transaction.h"
#include "transaction/undoablecommand.h"

#include "../dom/measure.h"
#include "../dom/measurebase.h"
#include "../dom/page.h"
#include "../dom/pagelockindicator.h"
#include "../dom/rangelock.h"
#include "../dom/score.h"
#include "../dom/system.h"

using namespace mu::engraving;

//---------------------------------------------------------
//   AddPageLock
//---------------------------------------------------------

class AddPageLock : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, AddPageLock)

    const RangeLock* m_pageLock;
public:
    AddPageLock(const RangeLock* pageLock)
        : m_pageLock(pageLock) {}

    void undo() override
    {
        Score* score = m_pageLock->startMB()->score();
        score->removePageLock(m_pageLock);
    }

    void redo() override
    {
        Score* score = m_pageLock->startMB()->score();
        score->addPageLock(m_pageLock);
    }

    void cleanup(bool undo) override
    {
        if (!undo) {
            delete m_pageLock;
            m_pageLock = nullptr;
        }
    }

    UNDO_NAME("AddPageLock")

    std::vector<EngravingObject*> objectItems() const override
    {
        return { m_pageLock->startMB(), m_pageLock->endMB() };
    }
};

//---------------------------------------------------------
//   RemovePageLock
//---------------------------------------------------------

class RemovePageLock : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, RemovePageLock)

    const RangeLock* m_pageLock;
public:
    RemovePageLock(const RangeLock* pageLock)
        : m_pageLock(pageLock) {}

    void undo() override
    {
        Score* score = m_pageLock->startMB()->score();
        score->addPageLock(m_pageLock);
    }

    void redo() override
    {
        Score* score = m_pageLock->startMB()->score();
        score->removePageLock(m_pageLock);
    }

    void cleanup(bool undo) override
    {
        if (undo) {
            delete m_pageLock;
            m_pageLock = nullptr;
        }
    }

    UNDO_NAME("RemovePageLock")
    std::vector<EngravingObject*> objectItems() const override
    {
        return { m_pageLock->startMB(), m_pageLock->endMB() };
    }
};

//---------------------------------------------------------
//   EditPageLocks
//---------------------------------------------------------

void EditPageLocks::undoAddPageLock(Transaction& tx, const RangeLock* lock)
{
    removeLayoutBreaksOnAddPageLock(tx, lock);
    tx.push(new AddPageLock(lock));
}

void EditPageLocks::undoRemovePageLock(Transaction& tx, const RangeLock* lock)
{
    tx.push(new RemovePageLock(lock));
}

void EditPageLocks::undoRemoveAllLocks(Transaction& tx, Score* score)
{
    std::vector<const RangeLock*> allLocks = score->pageLocks()->allLocks(); // copy
    for (const RangeLock* lock : allLocks) {
        undoRemovePageLock(tx, lock);
    }
}

void EditPageLocks::togglePageLock(Transaction& tx, Score* score, const std::vector<Page*>& pages)
{
    const bool unlockAll = Page::allLocked(pages);

    for (Page* page : pages) {
        MeasureBase* startMeas = page->firstMeasureBase();
        const RangeLock* currentLock = score->pageLocks()->lockStartingAt(startMeas);
        if (currentLock && unlockAll) {
            undoRemovePageLock(tx, currentLock);
            continue;
        } else if (!currentLock && !unlockAll) {
            RangeLock* newPageLock = new RangeLock(startMeas, page->lastMeasureBase());
            undoAddPageLock(tx, newPageLock);
        }
    }
}

void EditPageLocks::toggleScoreLock(Transaction& tx, Score* score)
{
    const bool unlockAll = Page::allLocked(score->pages());

    for (Page* page : score->pages()) {
        MeasureBase* startMeas = page->firstMeasureBase();
        const RangeLock* currentLock = score->pageLocks()->lockStartingAt(startMeas);
        if (currentLock && unlockAll) {
            undoRemovePageLock(tx, currentLock);
            continue;
        } else if (!currentLock && !unlockAll) {
            RangeLock* newPageLock = new RangeLock(startMeas, page->lastMeasureBase());
            undoAddPageLock(tx, newPageLock);
        }
    }
}

void EditPageLocks::addRemovePageLocks(Transaction& tx, Score* score, int interval, bool lock)
{
    // Should only be called on range selection of whole score
    MeasureBase* startMeasure = score->selection().startMeasureBase();
    MeasureBase* endMeasure = score->selection().endMeasureBase();
    if (!endMeasure) {
        endMeasure = score->lastMeasureMM();
    }

    if (!startMeasure || !endMeasure) {
        return;
    }

    if (lock) {
        for (const Page* page : score->pages()) {
            if (page->lastMeasureBase()->isBefore(startMeasure)) {
                continue;
            }
            if (page->firstMeasureBase()->isAfter(endMeasure)) {
                break;
            }
            if (!page->isLocked()) {
                undoAddPageLock(tx, new RangeLock(page->firstMeasureBase(), page->lastMeasureBase()));
            }
        }
        return;
    }

    std::vector<const RangeLock*> currentLocks = score->pageLocks()->locksContainedInRange(startMeasure, endMeasure);
    for (const RangeLock* l : currentLocks) {
        undoRemovePageLock(tx, l);
    }

    if (interval == 0) {
        return;
    }

    int count = 0;
    MeasureBase* lockStart = nullptr;
    for (MeasureBase* mb = startMeasure; mb; mb = mb->nextMM()) {
        if (count == 0) {
            lockStart = mb;
        }
        count++;
        if (count == interval || mb == endMeasure) {
            undoAddPageLock(tx, new RangeLock(lockStart, mb));
            lockStart = nullptr;
            count = 0;
        }
        if (mb == endMeasure) {
            break;
        }
    }
}

void EditPageLocks::makeIntoPage(Transaction& tx, Score* score, MeasureBase* first, MeasureBase* last)
{
    const RangeLock* lockContainingFirst = score->pageLocks()->lockContaining(first);
    const RangeLock* lockContainingLast = score->pageLocks()->lockContaining(last);

    if (lockContainingFirst) {
        undoRemovePageLock(tx, lockContainingFirst);
        if (lockContainingFirst->startMB()->isBefore(first)) {
            MeasureBase* oneBeforeFirst = first->prevMM();
            RangeLock* newLockBefore = new RangeLock(lockContainingFirst->startMB(), oneBeforeFirst);
            undoAddPageLock(tx, newLockBefore);
        }
    }

    if (lockContainingLast) {
        if (lockContainingLast != lockContainingFirst) {
            undoRemovePageLock(tx, lockContainingLast);
        }
        if (last->isBefore(lockContainingLast->endMB())) {
            MeasureBase* oneAfterLast = last->nextMM();
            RangeLock* newLockAfter = new RangeLock(oneAfterLast, lockContainingLast->endMB());
            undoAddPageLock(tx, newLockAfter);
        }
    }

    std::vector<const RangeLock*> locksContainedInRange = score->pageLocks()->locksContainedInRange(first, last);
    for (const RangeLock* lock : locksContainedInRange) {
        if (lock != lockContainingFirst && lock != lockContainingLast) {
            undoRemovePageLock(tx, lock);
        }
    }

    RangeLock* newLock = new RangeLock(first, last);
    undoAddPageLock(tx, newLock);
}

void EditPageLocks::moveMeasuresToPrevPage(Transaction& tx, Score* score, MeasureBase* first, MeasureBase* last)
{
    const Page* prevPage = last->prevPage();
    if (!prevPage) {
        return;
    }

    // Lock systems we are moving to the previous page
    std::vector<System*> systemsToLock;
    System* curSystem = nullptr;
    for (MeasureBase* curMeasure = last; curMeasure && curMeasure != first->prevMM(); curMeasure = curMeasure->prevMM()) {
        if (curMeasure->system() == curSystem) {
            continue;
        }
        curSystem = curMeasure->system();

        if (!curSystem->isLocked()) {
            systemsToLock.push_back(curSystem);
        }
    }
    EditSystemLocks::toggleSystemLock(tx, score, systemsToLock);

    MeasureBase* prevPageFirstMeas = prevPage->firstMeasureBase();

    const RangeLock* prevPageLock = score->pageLocks()->lockStartingAt(prevPageFirstMeas);
    if (prevPageLock) {
        undoRemovePageLock(tx, prevPageLock);
    }

    const Page* curPage = last->page();
    const RangeLock* curPageLock = score->pageLocks()->lockStartingAt(curPage->firstMeasureBase());
    if (curPageLock) {
        undoRemovePageLock(tx, curPageLock);
        if (curPageLock->endMB() != last) {
            MeasureBase* nextMB = last->nextMM();
            RangeLock* newLockOnCurPage = new RangeLock(nextMB, curPageLock->endMB());
            undoAddPageLock(tx, newLockOnCurPage);
        }
    }

    RangeLock* pageLock = new RangeLock(prevPageFirstMeas, last);
    undoAddPageLock(tx, pageLock);
}

void EditPageLocks::moveMeasuresToNextPage(Transaction& tx, Score* score, MeasureBase* first, MeasureBase* last)
{
    const Page* curPage = first->page();
    MeasureBase* startMeas = curPage->firstMeasureBase();
    bool refMeasureIsStartOfPage = first == startMeas;

    // With no next page, a new one is made for the systems
    const Page* nextPage = first->nextPage();
    if (!nextPage && refMeasureIsStartOfPage) {
        return;
    }

    // Lock systems we are moving to the next page
    std::vector<System*> systemsToLock;
    System* curSystem = nullptr;
    for (MeasureBase* curMeasure = first; curMeasure && curMeasure != last->nextMM();
         curMeasure = curMeasure->nextMM()) {
        if (curMeasure->system() == curSystem) {
            continue;
        }
        curSystem = curMeasure->system();

        if (!curSystem->isLocked()) {
            systemsToLock.push_back(curSystem);
        }
    }
    EditSystemLocks::toggleSystemLock(tx, score, systemsToLock);

    const RangeLock* curLock = score->pageLocks()->lockStartingAt(startMeas);
    if (curLock) {
        undoRemovePageLock(tx, curLock);
    }

    if (!refMeasureIsStartOfPage) {
        MeasureBase* prevMeas = first->prevMM();
        if (!curLock) {
            prevMeas->undoSetBreak(true, LayoutBreakType::PAGE);
        } else {
            RangeLock* pageLock = new RangeLock(startMeas, prevMeas);
            undoAddPageLock(tx, pageLock);
        }
    }

    const RangeLock* nextPageLock = nextPage ? score->pageLocks()->lockStartingAt(nextPage->firstMeasureBase()) : nullptr;
    if (nextPageLock) {
        undoRemovePageLock(tx, nextPageLock);
    }

    if (nextPageLock || refMeasureIsStartOfPage) {
        RangeLock* newNextPageLock = new RangeLock(first, nextPage->lastMeasureBase());
        undoAddPageLock(tx, newNextPageLock);
    }
}

void EditPageLocks::applyLockToSelection(Transaction& tx, Score* score)
{
    MeasureBase* first = nullptr;
    MeasureBase* last = nullptr;

    if (score->selection().isRange()) {
        first = score->selection().startMeasureBase();
        last = score->selection().endMeasureBase();
    } else {
        for (EngravingItem* el : score->selection().elements()) {
            if (el->isPageLockIndicator()) {
                const RangeLock* lock = toPageLockIndicator(el)->pageLock();
                first = lock->startMB();
                last = lock->endMB();
                break;
            }
            MeasureBase* mb = el->findMeasureBase();
            if (!mb) {
                continue;
            }
            if (!first || mb->isBefore(first)) {
                first = mb;
            }
            if (!last || mb->isAfter(last)) {
                last = mb;
            }
        }
    }

    if (!first || !last) {
        return;
    }

    const RangeLock* lockOnLast = score->pageLocks()->lockContaining(last);
    if (lockOnLast && lockOnLast->endMB() == last) {
        undoRemovePageLock(tx, lockOnLast);
    } else if (first != last) {
        makeIntoPage(tx, score, first, last);
    } else {
        makeIntoPage(tx, score, first->page()->firstMeasureBase(), last);
    }
}

void EditPageLocks::lockAllSystemsAndPages(Transaction& tx, Score* score, MeasureBase* first, MeasureBase* last)
{
    if (!first || !last) {
        first = score->firstMM();
        last = nullptr;
    }

    // Collect the ranges up front: adding locks must not change which systems/pages we act on
    std::vector<std::pair<MeasureBase*, MeasureBase*> > systemRanges;
    std::vector<std::pair<MeasureBase*, MeasureBase*> > pageRanges;
    const System* prevSystem = nullptr;
    const Page* prevPage = nullptr;

    for (MeasureBase* mb = first; mb && (!last || mb->isBeforeOrEqual(last)); mb = mb->nextMM()) {
        const System* system = mb->system();
        if (system && system != prevSystem) {
            prevSystem = system;
            MeasureBase* sysFirst = system->first();
            const bool isMeasureSystem = sysFirst && (sysFirst->isMeasure() || sysFirst->isHBox());
            if (isMeasureSystem && !system->isLocked()) {
                systemRanges.emplace_back(sysFirst, system->last());
            }
        }

        const Page* page = mb->page();
        if (page && page != prevPage) {
            prevPage = page;
            MeasureBase* pageFirst = page->firstMeasureBase();
            MeasureBase* pageLast = page->lastMeasureBase();
            if (pageFirst && pageLast && !page->isLocked()) {
                pageRanges.emplace_back(pageFirst, pageLast);
            }
        }
    }

    for (const auto& [sysFirst, sysLast] : systemRanges) {
        EditSystemLocks::undoAddSystemLock(tx, new RangeLock(sysFirst, sysLast));
    }

    for (const auto& [pageFirst, pageLast] : pageRanges) {
        if (score->pageLocks()->lockStartingAt(pageFirst)) {
            continue;
        }
        undoAddPageLock(tx, new RangeLock(pageFirst, pageLast));
    }
}

void EditPageLocks::removeLayoutBreaksAndLocks(Transaction& tx, Score* score, MeasureBase* first, MeasureBase* last)
{
    if (!first || !last) {
        first = score->firstMM();
        last = nullptr;
    }

    std::vector<const RangeLock*> systemLocks;
    std::vector<const RangeLock*> pageLocks;
    auto addUnique = [](std::vector<const RangeLock*>& locks, const RangeLock* lock) {
        if (lock && std::find(locks.begin(), locks.end(), lock) == locks.end()) {
            locks.push_back(lock);
        }
    };

    // Collect the locks containing mb and remove its breaks
    auto processMeasure = [&](MeasureBase* mb) {
        addUnique(systemLocks, score->systemLocks()->lockContaining(mb));
        addUnique(pageLocks, score->pageLocks()->lockContaining(mb));

        mb->undoSetBreak(false, LayoutBreakType::LINE);
        mb->undoSetBreak(false, LayoutBreakType::PAGE);
        mb->undoSetBreak(false, LayoutBreakType::NOBREAK);
    };

    for (MeasureBase* mb = first; mb && (!last || mb->isBeforeOrEqual(last)); mb = mb->nextMM()) {
        processMeasure(mb);

        if (mb->isMeasure() && toMeasure(mb)->isMMRest()) {
            const Measure* mmRest = toMeasure(mb);
            for (Measure* m = mmRest->mmRestFirst(); m; m = m->nextMeasure()) {
                processMeasure(m);
                if (m == mmRest->mmRestLast()) {
                    break;
                }
            }
        }
    }

    for (const RangeLock* lock : systemLocks) {
        EditSystemLocks::undoRemoveSystemLock(tx, lock);
    }
    for (const RangeLock* lock : pageLocks) {
        undoRemovePageLock(tx, lock);
    }
}

void EditPageLocks::removePageLocksOnAddLayoutBreak(Transaction& tx, Score* score, LayoutBreakType breakType, const MeasureBase* measure)
{
    IF_ASSERT_FAILED(breakType != LayoutBreakType::NOBREAK) {
        return; // NOBREAK not allowed on locked measures
    }

    const RangeLock* lock = score->pageLocks()->lockContaining(measure);
    MeasureBase* lockEndMeasure = lock ? lock->endMB() : nullptr;
    if (lock && breakType == LayoutBreakType::PAGE) {
        undoRemovePageLock(tx, lock);

        if (measure != lockEndMeasure && measure->next()) {
            // Make sure the resultant page is locked
            undoAddPageLock(tx, new RangeLock(measure->next(), lockEndMeasure));
        }
    }
}

void EditPageLocks::removeLayoutBreaksOnAddPageLock(Transaction&, const RangeLock* lock)
{
    for (MeasureBase* mb = lock->startMB(); mb && mb->isBeforeOrEqual(lock->endMB()); mb = mb->nextMM()) {
        mb->undoSetBreak(false, LayoutBreakType::PAGE);
    }
}

void EditPageLocks::removePageLocksOnRemoveMeasures(Transaction& tx, Score* score, const MeasureBase* m1, const MeasureBase* m2)
{
    std::vector<const RangeLock*> allPageLocks = score->pageLocks()->allLocks();
    for (const RangeLock* lock : allPageLocks) {
        MeasureBase* lockStart = lock->startMB();
        MeasureBase* lockEnd = lock->endMB();
        bool lockStartIsInRange = lockStart->isAfterOrEqual(m1) && lockStart->isBeforeOrEqual(m2);
        bool lockEndIsInRange = lockEnd->isAfterOrEqual(m1) && lockEnd->isBeforeOrEqual(m2);
        if (lockStartIsInRange || lockEndIsInRange) {
            undoRemovePageLock(tx, lock);
        }
        if (lockStartIsInRange && !lockEndIsInRange) {
            MeasureBase* newLockStart = m2->nextMeasure();
            if (newLockStart) {
                undoAddPageLock(tx, new RangeLock(newLockStart, lockEnd));
            }
        } else if (!lockStartIsInRange && lockEndIsInRange) {
            MeasureBase* newLockEnd = m1->prevMeasure();
            if (newLockEnd) {
                undoAddPageLock(tx, new RangeLock(lockStart, newLockEnd));
            }
        }
    }
}

void EditPageLocks::removePageLocksContainingMMRests(Transaction& tx, Score* score)
{
    std::vector<const RangeLock*> allLocks = score->pageLocks()->allLocks(); // copy
    for (const RangeLock* lock : allLocks) {
        if ((lock->startMB()->isMeasure() && toMeasure(lock->startMB())->isMMRest())
            || (lock->endMB()->isMeasure() && toMeasure(lock->endMB())->isMMRest())) {
            undoRemovePageLock(tx, lock);
            continue;
        }
        for (MeasureBase* mb = lock->startMB(); mb; mb = mb->next()) {
            if (mb->isMeasure() && toMeasure(mb)->mmRest()) {
                undoRemovePageLock(tx, lock);
                break;
            }
            if (mb->isAfter(lock->endMB())) {
                break;
            }
        }
    }
}

void EditPageLocks::updatePageLocksOnCreateMMRests(Transaction& tx, Score* score, Measure* first, Measure* last)
{
    // NOTE: this must be done during layout as the mmRests get created.

    for (const RangeLock* lock : score->pageLocks()->locksContainedInRange(first, last)) {
        // These locks are inside the range of the mmRest so remove them
        undoRemovePageLock(tx, lock);
    }

    const RangeLock* lockOnFirst = score->pageLocks()->lockContaining(first);
    const RangeLock* lockOnLast = score->pageLocks()->lockContaining(last);

    if (lockOnFirst) {
        MeasureBase* startMB = lockOnFirst->startMB();
        MeasureBase* endMB = lockOnFirst->endMB();

        if (startMB->isBefore(first)) {
            if (endMB->isBeforeOrEqual(last)) {
                endMB = first->mmRest();
            } else {
                return;
            }
        } else {
            startMB = first->mmRest();
        }

        if (startMB != lockOnFirst->startMB() || endMB != lockOnFirst->endMB()) {
            undoRemovePageLock(tx, lockOnFirst);
            undoAddPageLock(tx, new RangeLock(startMB, endMB));
        }
    }

    if (!lockOnLast || lockOnLast == lockOnFirst) {
        return;
    }

    MeasureBase* startMB = lockOnLast->startMB();
    MeasureBase* endMB = lockOnLast->endMB();
    assert(startMB->isAfter(first) && endMB->isAfter(last));

    undoRemovePageLock(tx, lockOnLast);
    startMB = last->nextMM();
    undoAddPageLock(tx, new RangeLock(startMB, endMB));
}
