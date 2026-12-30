/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#include <cfloat>
#include <unordered_set>

#include "systemlayout.h"

#include "realfn.h"

#include "style/defaultstyle.h"

#include "dom/barline.h"
#include "dom/beam.h"
#include "dom/box.h"
#include "dom/bracket.h"
#include "dom/bracketitem.h"
#include "dom/chord.h"
#include "dom/dynamic.h"
#include "dom/factory.h"
#include "dom/guitarbend.h"
#include "dom/instrumentname.h"
#include "dom/layoutbreak.h"
#include "dom/lyrics.h"
#include "dom/measure.h"
#include "dom/measurenumber.h"
#include "dom/mmrest.h"
#include "dom/mmrestrange.h"
#include "dom/note.h"
#include "dom/ornament.h"
#include "dom/page.h"
#include "dom/pagelockindicator.h"
#include "dom/part.h"
#include "dom/parenthesis.h"
#include "dom/pedal.h"
#include "dom/playcounttext.h"
#include "dom/rest.h"
#include "dom/score.h"
#include "dom/slur.h"
#include "dom/spacer.h"
#include "dom/staff.h"
#include "dom/stafflines.h"
#include "dom/system.h"
#include "dom/systemlockindicator.h"
#include "dom/tie.h"
#include "dom/timesig.h"
#include "dom/tremolosinglechord.h"
#include "dom/tremolotwochord.h"
#include "dom/tuplet.h"
#include "dom/volta.h"
#include "dom/whammybar.h"

#include "tlayout.h"
#include "alignmentlayout.h"
#include "autoplace.h"
#include "beamlayout.h"
#include "beamtremololayout.h"
#include "boxlayout.h"
#include "chordlayout.h"
#include "guitarbendlayout.h"
#include "guitardivelayout.h"
#include "harmonylayout.h"
#include "lyricslayout.h"
#include "measurelayout.h"
#include "mmrestlayout.h"
#include "parenthesislayout.h"
#include "tupletlayout.h"
#include "restlayout.h"
#include "slurtielayout.h"
#include "horizontalspacing.h"
#include "dynamicslayout.h"
#include "stavesharinglayout.h"
#include "systemheaderlayout.h"

#include "defer.h"
#include "log.h"

using namespace mu::engraving;
using namespace mu::engraving::rendering::score;

// A measure that must stay on the same system as the next one.
// A break or the start or end of a lock splits a measure repeat group.
static bool keepWithNext(const MeasureBase* mb)
{
    if (mb->noBreak()) {
        return true;
    }
    if (mb->lineBreak() || mb->pageBreak() || mb->sectionBreak() || mb->isEndOfSystemLock() || mb->isEndOfPageLock()) {
        return false;
    }
    const MeasureBase* next = mb->nextMM();
    if (next && (next->isStartOfSystemLock() || next->isStartOfPageLock())) {
        return false;
    }
    return mb->isMeasure() && toMeasure(mb)->measureRepeatKeepsWithNext();
}

//---------------------------------------------------------
//   collectSystem
//---------------------------------------------------------

System* SystemLayout::collectSystem(LayoutContext& ctx)
{
    TRACEFUNC;

    if (!ctx.state().curMeasure()) {
        return nullptr;
    }

    const MeasureBase* measure = ctx.dom().systems().empty() ? 0 : ctx.dom().systems().back()->measures().back();
    if (measure) {
        measure = measure->mbWithPrecedingSectionBreak();
    }

    bool firstSysLongName = ctx.conf().styleV(Sid::firstSystemInstNameVisibility).value<InstrumentLabelVisibility>()
                            == InstrumentLabelVisibility::LONG;
    if (measure) {
        ctx.mutState().setFirstSystem(measure->sectionBreak() && !ctx.conf().isFloatMode());
        if (const LayoutBreak* layoutBreak = measure->sectionBreakElement()) {
            ctx.mutState().setFirstSystemIndent(ctx.state().firstSystem()
                                                && ctx.conf().firstSystemIndent()
                                                && layoutBreak->firstSystemIndentation());
            ctx.mutState().setStartWithLongNames(
                ctx.state().firstSystem() && firstSysLongName && layoutBreak->startWithLongNames());
        }
    } else {
        ctx.mutState().setStartWithLongNames(ctx.state().firstSystem() && firstSysLongName);
    }

    System* system = getNextSystem(ctx);
    for (SysStaff* staff : system->staves()) {
        staff->skyline().clear();
    }

    LAYOUT_CALL() << LAYOUT_ITEM_INFO(system);

    double curSysWidth = 0.0;
    double leadingHBoxesWidth = 0.0;
    double targetSystemWidth = ctx.conf().styleD(Sid::pagePrintableWidth) * DPI;
    system->setWidth(targetSystemWidth);

    // save state of measure
    MeasureBase* breakMeasure = nullptr;

    System* oldSystem = nullptr;

    MeasureState prevMeasureState;
    prevMeasureState.curHeader = ctx.state().curMeasure()->header();
    prevMeasureState.curTrailer = ctx.state().curMeasure()->trailer();

    const RangeLock* systemLock = ctx.conf().viewMode() == LayoutMode::PAGE || ctx.conf().viewMode() == LayoutMode::SYSTEM
                                  ? ctx.dom().systemLocks()->lockStartingAt(ctx.state().curMeasure()) : nullptr;

    if (systemLock) {
        StaveSharingLayout::updateStaveSharingForFullSystem(systemLock->startMB(), systemLock->endMB(), ctx);
    }

    while (ctx.state().curMeasure()) {      // collect measure for system
        oldSystem = ctx.mutState().curMeasure()->system();
        system->appendMeasure(ctx.mutState().curMeasure());

        bool sharedTrackMapChanged = false;
        if (!systemLock) {
            for (Part* p : ctx.dom().parts()) {
                if (p->isSharedPart()) {
                    SharedPart* sp = toSharedPart(p);
                    prevMeasureState.staveSharingStates[sp] = sp->exactStaveSharingStateAtTick(ctx.mutState().curMeasure()->tick());
                }
            }

            sharedTrackMapChanged = StaveSharingLayout::updateStaveSharingForLastAddedMeasure(system, ctx);
        }

        MeasureLayout::layoutMeasure(ctx.mutState().curMeasure(), ctx);

        if (ctx.state().curMeasure()->isMeasure()) {
            Measure* m = toMeasure(ctx.mutState().curMeasure());
            if (!(oldSystem && oldSystem->page() && oldSystem->page() != ctx.state().page())) {
                MeasureLayout::computePreSpacingItems(m, ctx);
            }

            if (measureHasCrossStuffOrModifiedBeams(m)) {
                updateCrossBeams(system, ctx);
            }

            if (m->isFirstInSystem()) {
                leadingHBoxesWidth = curSysWidth;
                SystemLayout::layoutSystem(system, ctx, curSysWidth);
                MeasureLayout::addSystemHeader(m, ctx.state().firstSystem(), ctx);
            } else {
                bool createHeader = ctx.state().prevMeasure()->isHBox() && toHBox(ctx.state().prevMeasure())->createSystemHeader();
                if (createHeader) {
                    MeasureLayout::addSystemHeader(m, false, ctx);
                } else if (m->header()) {
                    MeasureLayout::removeSystemHeader(m);
                }
            }

            MeasureLayout::createEndBarLines(m, true, ctx);

            if (keepWithNext(m) || systemLock) {
                MeasureLayout::removeSystemTrailer(m, ctx);
            } else {
                MeasureLayout::addSystemTrailer(m, m->nextMeasure(), ctx);
            }

            MeasureLayout::setRepeatCourtesiesAndParens(m, ctx);

            MeasureLayout::updateGraceNotes(m, ctx);

            if (!systemLock) {
                curSysWidth = HorizontalSpacing::updateSpacingForLastAddedMeasure(system);
            }
        } else if (ctx.state().curMeasure()->isHBox()) {
            if (!systemLock) {
                curSysWidth = HorizontalSpacing::updateSpacingForLastAddedMeasure(system);
            }
        } else {
            // vbox:
            MeasureLayout::getNextMeasure(ctx);
            SystemLayout::layout2(system, ctx);         // compute staff distances
            return system;
        }

        bool doBreak = !systemLock && system->measures().size() > 1 && curSysWidth > targetSystemWidth
                       && !keepWithNext(ctx.state().prevMeasure());
        if (doBreak) {
            breakMeasure = ctx.mutState().curMeasure();
            system->removeLastMeasure();
            ctx.mutState().curMeasure()->setSystem(oldSystem);
            while (ctx.state().prevMeasure() && keepWithNext(ctx.state().prevMeasure()) && system->measures().size() > 1) {
                ctx.mutState().setTick(ctx.state().tick() - ctx.state().curMeasure()->ticks());
                if (ctx.state().curMeasure()->isMeasure()) {
                    ctx.mutState().setMeasureNumber(toMeasure(ctx.state().curMeasure())->measureNumber());
                }

                ctx.mutState().setNextMeasure(ctx.mutState().curMeasure());
                ctx.mutState().setCurMeasure(ctx.mutState().prevMeasure());
                ctx.mutState().setPrevMeasure(ctx.mutState().curMeasure()->prev());

                system->removeLastMeasure();
                ctx.mutState().curMeasure()->setSystem(oldSystem);
            }
            // re-align voice offsets for the evicted measures' real system, in case it never gets rebuilt in this pass
            for (staff_idx_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
                ChordLayout::layoutVoiceOffsets(oldSystem, staffIdx, ctx);
            }

            if (sharedTrackMapChanged) {
                // The last added measure caused sharedTrackMap to change. Now we are removing that measure so we must restore it.
                // This recreates generated clefs, key and time signatures even if the track map ends up unchanged, so always relayout
                StaveSharingLayout::updateStaveSharingForFullSystem(system->first(), system->last(), ctx);
                StaveSharingLayout::relayoutMeasuresOnTrackMapChanged(system, ctx);
            }

            break;
        }

        if (oldSystem && system != oldSystem && muse::contains(ctx.state().systemList(), oldSystem)) {
            oldSystem->clear();
        }

        if (ctx.state().prevMeasure() && ctx.state().prevMeasure()->isMeasure() && ctx.state().prevMeasure()->system() == system) {
            Measure* m = toMeasure(ctx.mutState().prevMeasure());

            MeasureLayout::createEndBarLines(m, false, ctx);

            if (m->trailer()) {
                MeasureLayout::removeSystemTrailer(m, ctx);
            }

            MeasureLayout::setRepeatCourtesiesAndParens(m, ctx);

            MeasureLayout::updateGraceNotes(m, ctx);

            if (!systemLock) {
                curSysWidth = HorizontalSpacing::updateSpacingForLastAddedMeasure(system);
            }

            if (ctx.state().curMeasure()->isMeasure()) {
                MeasureLayout::updateKeySignatures(toMeasure(ctx.state().curMeasure()), ctx);
            }
        }

        const MeasureBase* mb = ctx.state().curMeasure();
        const MeasureBase* next = mb->nextMM();
        bool lineBreak  = false;
        switch (ctx.conf().viewMode()) {
        case LayoutMode::PAGE:
        case LayoutMode::SYSTEM:
            lineBreak = mb->pageBreak() || mb->lineBreak() || mb->sectionBreak() || mb->isEndOfSystemLock() || mb->isEndOfPageLock()
                        || (next && next->isStartOfSystemLock()) || (next && next->isStartOfPageLock());
            break;
        case LayoutMode::FLOAT:
        case LayoutMode::LINE:
        case LayoutMode::HORIZONTAL_FIXED:
            lineBreak = false;
            break;
        }

        // preserve state of next measure (which is about to become current measure)
        if (ctx.state().nextMeasure()) {
            MeasureBase* nmb = ctx.mutState().nextMeasure();
            if (nmb->isMeasure() && ctx.conf().styleB(Sid::createMultiMeasureRests)) {
                Measure* nm = toMeasure(nmb);
                if (nm->hasMMRest()) {
                    nmb = nm->mmRest();
                }
            }
            if (nmb->isMeasure()) {
                prevMeasureState.clear();
                prevMeasureState.measure = toMeasure(nmb);
                prevMeasureState.measurePos = nmb->x();
                prevMeasureState.measureWidth = nmb->width();
                for (Segment& seg : toMeasure(nmb)->segments()) {
                    prevMeasureState.elementPositions.emplace(&seg, seg.ldata()->pos());
                    prevMeasureState.elementWidths.emplace(&seg, seg.width());
                    for (EngravingItem* item : seg.annotations()) {
                        if (item->isHarmony() || item->isFretDiagram()) {
                            prevMeasureState.elementPositions.emplace(item, item->ldata()->pos());
                        }
                    }
                }
            }
            if (!keepWithNext(ctx.state().curMeasure())) {
                // current measure is not a nobreak,
                // so next measure could possibly start a system
                prevMeasureState.curHeader = nmb->header();
            }
            if (!keepWithNext(nmb)) {
                // next measure is not a nobreak
                // so it could possibly end a system
                prevMeasureState.curTrailer = nmb->trailer();
            }
        }

        MeasureLayout::getNextMeasure(ctx);

        // ElementType nt = lc.curMeasure ? lc.curMeasure->type() : ElementType::INVALID;
        mb = ctx.state().curMeasure();
        if (lineBreak || !mb || mb->isVBoxBase()) {
            break;
        }
    }

    assert(ctx.state().prevMeasure());

    if (ctx.state().endTick() < ctx.state().prevMeasure()->tick()) {
        // we've processed the entire range
        // but we need to continue layout until we reach a system whose last measure is the same as previous layout
        MeasureBase* curMB = ctx.mutState().curMeasure();
        Measure* m = curMB && curMB->isMeasure() ? toMeasure(curMB) : nullptr;
        bool curMeasureMayHaveJoinedBeams = m && BeamLayout::measureMayHaveBeamsJoinedIntoNext(m);
        if (ctx.state().prevMeasure() == ctx.state().systemOldMeasure() && !curMeasureMayHaveJoinedBeams) {
            // If current measure has possible beams joining to the next, we need to continue layout. This needs a better solution in future. [M.S.]
            // this system ends in the same place as the previous layout
            // ok to stop
            if (m) {
                // we may have previously processed first measure(s) of next system
                // so now we must restore to original state
                if (m->repeatStart()) {
                    Segment* s = m->findSegmentR(SegmentType::StartRepeatBarLine, Fraction(0, 1));
                    if (!s->enabled()) {
                        s->setEnabled(true);
                    }
                }
                const MeasureBase* pbmb = ctx.state().prevMeasure()->mbWithPrecedingSectionBreak();
                bool localFirstSystem = pbmb->sectionBreak() && !ctx.conf().isMode(LayoutMode::FLOAT);
                MeasureBase* nm = breakMeasure ? breakMeasure : m;
                // Before the header, as this can change the system start's clefs and key signatures
                prevMeasureState.restoreStaveSharing(ctx, breakMeasure != nullptr);
                if (prevMeasureState.curHeader) {
                    MeasureLayout::addSystemHeader(m, localFirstSystem, ctx);
                } else {
                    MeasureLayout::removeSystemHeader(m);
                }
                for (;;) {
                    // TODO: what if the nobreak group takes the entire system - is this correct?
                    if (prevMeasureState.curTrailer && !keepWithNext(m)) {
                        MeasureLayout::addSystemTrailer(m, m->nextMeasure(), ctx);
                    } else {
                        MeasureLayout::removeSystemTrailer(m, ctx);
                    }

                    MeasureLayout::setRepeatCourtesiesAndParens(m, ctx);

                    MeasureLayout::updateGraceNotes(m, ctx);

                    prevMeasureState.restoreMeasure();
                    MeasureLayout::layoutMeasureElements(m, ctx);
                    BeamLayout::restoreBeams(m, ctx);
                    SystemLayout::restoreOldSystemLayout(m->system(), ctx);

                    if (m == nm || !keepWithNext(m)) {
                        break;
                    }
                    m = m->nextMeasure();
                }
            }
            ctx.mutState().setRangeDone(true);
        }
    }

    if (ctx.dom().allStavesInvisible()) {
        // Edge case. Can only happen if all instruments have been deleted.
        return system;
    }

    /*************************************************************
     * SYSTEM NOW HAS A COMPLETE SET OF MEASURES
     * Now perform all operation to finalize system.
     * **********************************************************/

    StaveSharingLayout::updateEndOfSystemClefs(system, ctx);
    StaveSharingLayout::removeStaleRestateLabels(system, ctx);

    // Break cross-measure beams
    if (ctx.state().prevMeasure() && ctx.state().prevMeasure()->isMeasure()) {
        Measure* pm = toMeasure(ctx.mutState().prevMeasure());
        BeamLayout::breakCrossMeasureBeams(pm, ctx);
    }

    // Hide empty staves
    hideEmptyStaves(system, ctx, ctx.state().firstSystem());

    // Re-create shapes to account for newly hidden/unhidden staves
    // (and for potential forgotten shape updates, for example in MeasureLayout::setRepeatCourtesiesAndParens)
    for (MeasureBase* mb : system->measures()) {
        if (mb->isMeasure()) {
            for (Segment& seg : toMeasure(mb)->segments()) {
                seg.createShapes();
            }
        }
    }

    // Relayout system to account for newly hidden/unhidden staves
    SystemLayout::layoutSystem(system, ctx, leadingHBoxesWidth);

    // Create end barlines and system trailer if needed (cautionary time/key signatures etc)
    Measure* lm  = system->lastMeasure();
    if (lm) {
        MeasureLayout::createEndBarLines(lm, true, ctx);
        Measure* nm = lm->nextMeasure();
        if (nm) {
            MeasureLayout::addSystemTrailer(lm, nm, ctx);
        }
    }

    updateTimeSigAboveStavesXPos(system, ctx);

    // Recompute spacing to account for the last changes (barlines, hidden staves, etc)
    curSysWidth = HorizontalSpacing::computeSpacingForFullSystem(system);

    if (curSysWidth > targetSystemWidth) {
        HorizontalSpacing::squeezeSystemToFit(system, curSysWidth, targetSystemWidth);
    }

    if (shouldBeJustified(system, curSysWidth, targetSystemWidth, ctx)) {
        HorizontalSpacing::justifySystem(system, curSysWidth, targetSystemWidth);
    }

    clearBigTimeSigNotShown(system, ctx);

    // LAYOUT MEASURES
    bool createBrackets = false;
    for (MeasureBase* mb : system->measures()) {
        if (mb->isMeasure()) {
            mb->setSystem(system);
            Measure* m = toMeasure(mb);
            MeasureLayout::layoutMeasureElements(m, ctx);
            MeasureLayout::layoutStaffLines(m, ctx);
            if (createBrackets) {
                SystemHeaderLayout::addBrackets(system, toMeasure(mb), ctx);
                createBrackets = false;
            }
        } else if (mb->isHBox()) {
            HBox* curHBox = toHBox(mb);
            TLayout::layoutMeasureBase(curHBox, ctx);
            createBrackets = curHBox->createSystemHeader();
        }
    }

    // re-align voice offsets now that the system's final measure set is known
    for (staff_idx_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
        ChordLayout::layoutVoiceOffsets(system, staffIdx, ctx);
    }

    layoutSystemElements(system, ctx);
    SystemLayout::layout2(system, ctx);     // compute staff distances

    if (ctx.state().rangeDone() && oldSystem && !oldSystem->measures().empty() && oldSystem->measures().front()->tick() >= system->endTick()
        && !(oldSystem->page() && oldSystem->page() != ctx.state().page())) {
        // We may have unfinished layouts of certain elements in the next system
        // - ties & bends (in LayoutChords::updateLineAttachPoints())
        // - fret diagrams & harmony (in layoutMeasure)
        // Restore them to the correct state.
        SystemLayout::restoreOldSystemLayout(oldSystem, ctx);
    }

    return system;
}

bool SystemLayout::shouldBeJustified(System* system, double curSysWidth, double targetSystemWidth, LayoutContext& ctx)
{
    bool shouldJustify = true;

    MeasureBase* lm = system->measures().back();
    if ((curSysWidth / targetSystemWidth) < ctx.conf().styleD(Sid::lastSystemFillLimit)) {
        shouldJustify = false;
        const MeasureBase* lastMb = ctx.state().curMeasure();

        // For systems with a section break, don't justify
        if (lm && lm->sectionBreak()) {
            lastMb = nullptr;
        }

        // Justify if system is followed by a measure or HBox
        while (lastMb) {
            if (lastMb->isMeasure() || lastMb->isHBox()) {
                shouldJustify = true;
                break;
            }
            // Frames can contain section breaks too, account for that here
            if (lastMb->sectionBreak()) {
                shouldJustify = false;
                break;
            }
            lastMb = lastMb->nextMeasure();
        }
    }

    return shouldJustify && !MScore::noHorizontalStretch;
}

void SystemLayout::layoutSystemLockIndicators(System* system, LayoutContext& ctx)
{
    UNUSED(ctx);

    const std::vector<SystemLockIndicator*> lockIndicators = system->systemLockIndicators();
    // In PAGE view, at most ONE lock indicator can exist per system.
    assert(lockIndicators.size() <= 1);
    system->deleteSystemLockIndicators();

    const RangeLock* lock = system->systemLock();
    if (!lock) {
        return;
    }

    SystemLockIndicator* lockIndicator = Factory::createSystemLockIndicator(system, lock);
    lockIndicator->setTrack(0);
    system->addSystemLockIndicator(lockIndicator);

    TLayout::layoutSystemIndicatorIcon(lockIndicator, lockIndicator->mutldata());
}

void SystemLayout::layoutPageLockIndicators(System* system)
{
    Page* page = system->page();
    system->deletePageLockIndicator();

    IF_ASSERT_FAILED(!page->systems().empty()) {
        return;
    }

    const RangeLock* lock = page->pageLock();
    if (!lock || page->systems().back() != system) {
        return;
    }

    PageLockIndicator* lockIndicator = Factory::createPageLockIndicator(system, lock);
    lockIndicator->setTrack(0);
    system->setPageLockIndicator(lockIndicator);

    TLayout::layoutPageLockIndicator(lockIndicator, lockIndicator->mutldata());
}

//---------------------------------------------------------
//   getNextSystem
//---------------------------------------------------------

System* SystemLayout::getNextSystem(LayoutContext& ctx)
{
    bool isVBox = ctx.state().curMeasure()->isVBox();
    System* system = nullptr;
    if (ctx.state().systemList().empty()) {
        system = Factory::createSystem(ctx.mutDom().score());
        ctx.mutState().setSystemOldMeasure(nullptr);
    } else {
        system = muse::takeFirst(ctx.mutState().systemList());
        ctx.mutState().setSystemOldMeasure(system->measures().empty() ? 0 : system->measures().back());
        system->clear();       // remove measures from system
    }
    ctx.mutDom().systems().push_back(system);
    if (!isVBox) {
        size_t nstaves = ctx.dom().nstaves();
        system->adjustStavesNumber(nstaves);
        for (staff_idx_t i = 0; i < nstaves; ++i) {
            system->staff(i)->setShow(ctx.dom().staff(i)->show());
        }
    }
    return system;
}

enum class StaffHideMode {
    HIDE_WHEN_STAFF_EMPTY,
    HIDE_WHEN_INSTRUMENT_EMPTY,
    ALWAYS_SHOW
};

static StaffHideMode computeHideMode(const System* system, const Staff* staff, const staff_idx_t staffIdx, const bool globalHideIfEmpty,
                                     bool& hasSystemSpecificOverrides)
{
    if (Part* part = staff->part(); part && part->isSharedPart() && staff != part->staves().front()) {
        return StaffHideMode::HIDE_WHEN_STAFF_EMPTY;
    }

    // Check for system-specific overrides
    bool hasSystemSpecificOverrideHide = false;
    bool hasSystemSpecificOverrideDontHide = false;

    for (const MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }

        const Measure* measure = toMeasure(mb);
        const AutoOnOff hideIfEmpty = measure->hideStaffIfEmpty(staffIdx);

        hasSystemSpecificOverrideHide |= (hideIfEmpty == AutoOnOff::ON);
        hasSystemSpecificOverrideDontHide |= (hideIfEmpty == AutoOnOff::OFF);
    }

    if (hasSystemSpecificOverrideDontHide) {
        hasSystemSpecificOverrides = true;
        return StaffHideMode::ALWAYS_SHOW;
    } else if (hasSystemSpecificOverrideHide) {
        hasSystemSpecificOverrides = true;
        return StaffHideMode::HIDE_WHEN_STAFF_EMPTY;
    }

    // Consider staff setting
    AutoOnOff staffHideMode = staff->hideWhenEmpty();
    switch (staffHideMode) {
    case AutoOnOff::ON:
        return StaffHideMode::HIDE_WHEN_STAFF_EMPTY;
    case AutoOnOff::OFF:
        return StaffHideMode::ALWAYS_SHOW;
    case AutoOnOff::AUTO:
        break;
    }

    // Consider part setting
    AutoOnOff partHideMode = staff->part()->hideWhenEmpty();
    switch (partHideMode) {
    case AutoOnOff::ON:
        break;
    case AutoOnOff::OFF:
        return StaffHideMode::ALWAYS_SHOW;
    case AutoOnOff::AUTO:
        // Consider global setting
        if (!globalHideIfEmpty) {
            return StaffHideMode::ALWAYS_SHOW;
        }
    }

    return staff->part()->hideStavesWhenIndividuallyEmpty()
           ? StaffHideMode::HIDE_WHEN_STAFF_EMPTY
           : StaffHideMode::HIDE_WHEN_INSTRUMENT_EMPTY;
}

static bool computeShowSysStaff(const System* system, const Staff* staff, const staff_idx_t staffIdx,
                                const Fraction& stick, const SpannerMap::IntervalList& spanners,
                                const StaffHideMode hideMode)
{
    if (hideMode == StaffHideMode::ALWAYS_SHOW) {
        return true;
    }

    // Check if there are spanners
    for (const auto& spanner : spanners) {
        if (spanner.value->staff() == staff
            && !spanner.value->systemFlag()
            && !(spanner.stop == stick.ticks() && !spanner.value->isSlur())) {
            return true;
        }
    }

    // Check if the staff is empty in the system
    for (const MeasureBase* m : system->measures()) {
        if (!m->isMeasure()) {
            continue;
        }
        const Measure* measure = toMeasure(m);
        if (!measure->isEmpty(staffIdx)) {
            return true;
        }
    }

    // check if notes moved into this staff
    Part* part = staff->part();
    const size_t n = part->nstaves();
    if (n > 1) {
        staff_idx_t idx = part->staves().front()->idx();
        for (staff_idx_t i = 0; i < n; ++i) {
            staff_idx_t st = idx + i;

            for (MeasureBase* mb : system->measures()) {
                if (!mb->isMeasure()) {
                    continue;
                }

                const Measure* m = toMeasure(mb);
                bool empty = m->isEmpty(st);
                if (hideMode == StaffHideMode::HIDE_WHEN_INSTRUMENT_EMPTY && !empty) {
                    return true;
                } else if (empty) {
                    continue;
                }

                for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
                    for (voice_idx_t voice = 0; voice < VOICES; ++voice) {
                        ChordRest* cr = s->cr(st * VOICES + voice);
                        int staffMove = cr ? cr->staffMove() : 0;
                        if (!cr || cr->isRest() || cr->staffMove() == 0) {
                            // The case staffMove == 0 has already been checked by measure->isEmpty()
                            continue;
                        }
                        if (staffIdx == st + staffMove) {
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

void SystemLayout::hideEmptyStaves(System* system, LayoutContext& ctx, bool isFirstSystem)
{
    if (ctx.dom().nstaves() == 0) {
        // No staves, nothing to hide
        return;
    }

    if (ctx.dom().nstaves() == 1) {
        // One staff, show if not manually hidden score-wide
        const bool show = ctx.dom().staves().front()->show();
        system->staves().front()->setShow(show);
        system->setHasStaffVisibilityIndicator(false);
        return;
    }

    const Fraction stick = system->first()->tick();
    const Fraction etick = system->last()->endTick();
    const auto& spanners = ctx.dom().spannerMap().findOverlapping(stick.ticks(), etick.ticks() - 1);

    const bool globalHideIfEmpty = ctx.conf().styleB(Sid::hideEmptyStaves)
                                   && !(isFirstSystem && ctx.conf().styleB(Sid::dontHideStavesInFirstSystem));

    bool hasSystemSpecificOverrides = false;
    bool hasHiddenStaves = false;
    bool systemIsEmpty = true;
    staff_idx_t staffIdx = 0;

    for (const Staff* staff : ctx.dom().staves()) {
        SysStaff* ss = system->staff(staffIdx);

        DEFER {
            ++staffIdx;
        };

        if (!staff->show()) {
            ss->setShow(false);
            continue;
        }

        const StaffHideMode hideMode = computeHideMode(system, staff, staffIdx, globalHideIfEmpty, hasSystemSpecificOverrides);
        const bool show = computeShowSysStaff(system, staff, staffIdx, stick, spanners, hideMode);
        ss->setShow(show);
        if (show) {
            systemIsEmpty = false;
        } else {
            hasHiddenStaves = true;
        }
    }

    system->setHasStaffVisibilityIndicator(hasSystemSpecificOverrides || hasHiddenStaves);

    // If the system is empty, unhide the staves with `showIfEntireSystemEmpty` set to true, if any
    const Staff* firstVisible = nullptr;
    if (systemIsEmpty) {
        for (const Staff* staff : ctx.dom().staves()) {
            SysStaff* ss  = system->staff(staff->idx());
            if (staff->showIfEntireSystemEmpty() && !ss->show()) {
                ss->setShow(true);
                systemIsEmpty = false;
            } else if (!firstVisible && staff->show()) {
                firstVisible = staff;
            }
        }
    }

    // If there are no such staves, unhide the first one
    if (systemIsEmpty) {
        const Staff* staff = firstVisible ? firstVisible : ctx.dom().staves().front();
        SysStaff* ss = system->staff(staff->idx());
        ss->setShow(true);
    }
}

bool SystemLayout::canChangeSysStaffVisibility(const System* system, const staff_idx_t staffIdx)
{
    if (system->staves().size() <= 1) {
        // Only one staff; always visible
        return false;
    }

    const Staff* staff = system->score()->staff(staffIdx);

    if (system->staff(staffIdx)->show()) {
        // SysStaff is visible; check if can hide
        const Fraction stick = system->first()->tick();
        const Fraction etick = system->last()->endTick();
        const auto& spanners = system->score()->spannerMap().findOverlapping(stick.ticks(), etick.ticks() - 1);

        return !computeShowSysStaff(system, staff, staffIdx, system->first()->tick(), spanners, StaffHideMode::HIDE_WHEN_STAFF_EMPTY);
    }

    // SysStaff is hidden; check if can show
    if (!staff->show()) {
        return false;
    }

    return true;
}

void SystemLayout::updateTimeSigAboveStavesXPos(System* system, LayoutContext& ctx)
{
    if (ctx.conf().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() != TimeSigPlacement::ABOVE_STAVES) {
        return;
    }

    staff_idx_t nstaves = ctx.dom().nstaves();
    bool centerOnBarline = ctx.conf().styleB(Sid::timeSigCenterOnBarline);

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        Measure* measure = toMeasure(mb);
        for (Segment& seg : measure->segments()) {
            if (!seg.isType(SegmentType::TimeSigTypes)) {
                continue;
            }

            std::set<TimeSig*> timeSigToKeep;
            for (staff_idx_t staffIdx = 0; staffIdx < nstaves; ++staffIdx) {
                TimeSig* timeSig = toTimeSig(seg.element(staff2track(staffIdx)));
                if (!timeSig || !timeSig->showOnThisStaff()) {
                    continue;
                }

                timeSigToKeep.insert(timeSig);
                if (system->staff(staffIdx)->show()) {
                    continue;
                }

                staff_idx_t nextVisStaff = system->nextVisibleStaff(staffIdx);
                if (nextVisStaff == muse::nidx) {
                    continue;
                }

                TimeSig* nextVisTimeSig = toTimeSig(seg.element(staff2track(nextVisStaff)));
                if (nextVisTimeSig) {
                    timeSigToKeep.insert(nextVisTimeSig);
                }
            }

            Segment* prevBarlineSeg = nullptr;
            Segment* prevRepeatAnnounceTimeSigSeg = nullptr;
            if (centerOnBarline) {
                for (Segment* prevSeg = seg.prev1(); prevSeg && prevSeg->tick() == seg.tick(); prevSeg = prevSeg->prev1()) {
                    if (prevSeg->isEndBarLineType()) {
                        prevBarlineSeg = prevSeg;
                    } else if (prevSeg->isTimeSigRepeatAnnounceType()) {
                        prevRepeatAnnounceTimeSigSeg = prevSeg;
                    }
                }
            }

            for (staff_idx_t staffIdx = 0; staffIdx < nstaves; ++staffIdx) {
                TimeSig* timeSig = toTimeSig(seg.element(staff2track(staffIdx)));
                if (!timeSig) {
                    continue;
                }
                const ParenthesisGroup* tsGroup = timeSig->elementParenthesisGroup();
                Parenthesis* leftParen = tsGroup ? tsGroup->leftParen() : timeSig->leftParen();
                Parenthesis* rightParen = tsGroup ? tsGroup->rightParen() : timeSig->rightParen();
                if (!muse::contains(timeSigToKeep, timeSig)) {
                    timeSig->mutldata()->reset(); // Eliminates the shape
                    if (leftParen) {
                        leftParen->mutldata()->reset();
                    }
                    if (rightParen) {
                        rightParen->mutldata()->reset();
                    }
                    continue;
                }

                auto parenXInSeg = [timeSig](const Parenthesis* p) -> double {
                    return p->ownershipParent() == timeSig
                           ? (p->x() + timeSig->x())
                           : (p->x() - p->ldata()->anchorOriginInMeasure.x());
                };
                auto shiftMeasureParens = [timeSig, leftParen, rightParen](double dx) {
                    if (leftParen && leftParen->ownershipParent() != timeSig) {
                        leftParen->mutldata()->moveX(dx);
                    }
                    if (rightParen && rightParen->ownershipParent() != timeSig) {
                        rightParen->mutldata()->moveX(dx);
                    }
                };

                if (prevBarlineSeg && prevBarlineSeg->system() == system && !prevRepeatAnnounceTimeSigSeg) {
                    // Center timeSig on its segment
                    RectF bbox = timeSig->ldata()->bbox();
                    double oldXPos = timeSig->x();
                    double newXPos = -0.5 * (bbox.right() + bbox.left());
                    timeSig->mutldata()->setPosX(newXPos);
                    shiftMeasureParens(newXPos - oldXPos);
                } else if (!seg.isTimeSigRepeatAnnounceType()) {
                    // Left-align to parenthesis if present
                    double xLeftParens = DBL_MAX;
                    if (leftParen && !leftParen->ldata()->isSkipDraw() && leftParen->ldata()->bbox().isValid()) {
                        xLeftParens = parenXInSeg(leftParen) + leftParen->ldata()->bbox().left();
                    }
                    if (xLeftParens != DBL_MAX) {
                        timeSig->mutldata()->moveX(-xLeftParens);
                        shiftMeasureParens(-xLeftParens);
                    }
                } else {
                    // TimeSigRepeatAnnounce: right-align to segment
                    double xRight = -DBL_MAX;
                    xRight = std::max(xRight, timeSig->shape().right() + timeSig->x());
                    if (leftParen && !leftParen->ldata()->isSkipDraw() && leftParen->ldata()->bbox().isValid()) {
                        xRight = std::max(xRight, leftParen->ldata()->bbox().right() + parenXInSeg(leftParen));
                    }
                    if (rightParen && !rightParen->ldata()->isSkipDraw() && rightParen->ldata()->bbox().isValid()) {
                        xRight = std::max(xRight, rightParen->ldata()->bbox().right() + parenXInSeg(rightParen));
                    }
                    if (xRight != -DBL_MAX) {
                        timeSig->mutldata()->moveX(-xRight);
                        shiftMeasureParens(-xRight);
                    }
                }
            }

            seg.createShapes();
        }
    }
}

void SystemLayout::clearBigTimeSigNotShown(System* system, LayoutContext& ctx)
{
    if (ctx.conf().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() == TimeSigPlacement::NORMAL) {
        return;
    }

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& seg : toMeasure(mb)->segments()) {
            if (!seg.isType(SegmentType::TimeSigTypes)) {
                continue;
            }
            for (staff_idx_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
                TimeSig* ts = toTimeSig(seg.element(staff2track(staffIdx)));
                if (!ts) {
                    continue;
                }
                if (!ts->showOnThisStaff() || ts->effectiveStaffIdx() == muse::nidx) {
                    ts->mutldata()->reset(); // Deletes shape
                }
            }
        }
    }
}

void SystemLayout::layoutSticking(const std::vector<Sticking*> stickings, System* system, LayoutContext& ctx)
{
    if (stickings.empty()) {
        return;
    }

    for (Sticking* sticking : stickings) {
        TLayout::layoutItem(sticking, ctx);
    }

    std::vector<EngravingItem*> stickingItems(stickings.begin(), stickings.end());
    AlignmentLayout::alignItemsForSystem(stickingItems, system);
}

void SystemLayout::layoutLyrics(const ElementsToLayout& elements, LayoutContext& ctx)
{
    System* system = elements.system;
    // NOTE: in continuous view, this means we layout spanners for the entire score.
    // TODO: find way to optimize this and only layout where necessary.
    Fraction stick = system->measures().front()->tick();
    Fraction etick = system->measures().back()->endTick();

    for (Spanner* sp : elements.partialLyricsLines) {
        TLayout::layoutSystem(sp, system, ctx);
    }

    //-------------------------------------------------------------
    // Lyric
    //-------------------------------------------------------------
    // Layout lyrics dashes and melisma
    // NOTE: loop on a *copy* of unmanagedSpanners because in some cases
    // the underlying operation may invalidate some of the iterators.
    // TODO: figure out why lyrics lines are in this "unmanagedSpanners" container
    bool dashOnFirstNoteSyllable = ctx.conf().style().styleB(Sid::lyricsShowDashIfSyllableOnFirstNote);
    std::set<Spanner*> unmanagedSpanners = ctx.dom().unmanagedSpanners();
    std::vector<Spanner*> laidOutLyricsSpanners;
    for (Spanner* sp : unmanagedSpanners) {
        if (!sp->systemFlag() && sp->staff() && !sp->staff()->show()) {
            continue;
        }
        bool dashOnFirst = dashOnFirstNoteSyllable && !toLyricsLine(sp)->isEndMelisma();
        if (sp->tick() >= etick || sp->tick2() < stick || (sp->tick2() == stick && !dashOnFirst)) {
            continue;
        }
        TLayout::layoutSystem(sp, system, ctx);
        laidOutLyricsSpanners.push_back(sp);
    }
    LyricsLayout::computeVerticalPositions(system, ctx);

    for (Spanner* sp : laidOutLyricsSpanners) {
        ParenthesisLayout::layoutSpannerParentheses(sp, ctx);
    }
}

void SystemLayout::layoutVoltas(const ElementsToLayout& elementsToLayout, LayoutContext& ctx)
{
    System* system = elementsToLayout.system;

    processLines(system, ctx, elementsToLayout.voltas);

    std::set<Volta*> alignedVoltas;
    for (size_t i = 0; i < elementsToLayout.voltas.size(); ++i) {
        Volta* volta1 = toVolta(elementsToLayout.voltas[i]);
        if (alignedVoltas.count(volta1)) {
            continue;
        }

        std::vector<EngravingItem*> voltasToAlign;
        voltasToAlign.push_back(volta1->backSegment());

        for (size_t j = i + 1; j < elementsToLayout.voltas.size(); ++j) {
            Volta* volta2 = toVolta(elementsToLayout.voltas[j]);
            if (volta2->staffIdx() == volta1->staffIdx() && volta2->tick() == volta1->tick2()) {
                voltasToAlign.push_back(volta2->frontSegment());
                volta1 = volta2;
            }
        }

        if (voltasToAlign.size() > 1) {
            AlignmentLayout::alignItemsGroup(voltasToAlign, system);
            for (EngravingItem* vs : voltasToAlign) {
                alignedVoltas.insert(toVoltaSegment(vs)->volta());
            }
        }
    }
}

void SystemLayout::layoutDynamicExpressionAndHairpins(const ElementsToLayout& elementsToLayout, LayoutContext& ctx)
{
    System* system = elementsToLayout.system;

    std::vector<EngravingItem*> dynamicsExprAndHairpinsToAlign;

    for (Dynamic* dynamic : elementsToLayout.dynamics) {
        TLayout::layoutItem(dynamic, ctx);
        if (dynamic->autoplace()) {
            Autoplace::autoplaceSegmentElement(dynamic, dynamic->mutldata());
            dynamicsExprAndHairpinsToAlign.push_back(dynamic);
        }
    }

    for (Expression* e : elementsToLayout.expressions) {
        TLayout::layoutItem(e, ctx);
        if (e->addToSkyline()) {
            dynamicsExprAndHairpinsToAlign.push_back(e);
        }
    }

    processLines(system, ctx, elementsToLayout.hairpins);

    for (SpannerSegment* spannerSegment : system->spannerSegments()) {
        if (spannerSegment->isHairpinSegment()) {
            dynamicsExprAndHairpinsToAlign.push_back(spannerSegment);
        }
    }

    AlignmentLayout::alignItemsWithTheirSnappingChain(dynamicsExprAndHairpinsToAlign, system);
}

void SystemLayout::layoutBigTimeSigs(const ElementsToLayout& elementsToLayout, const LayoutContext& ctx)
{
    System* system = elementsToLayout.system;

    for (TimeSig* timeSig : elementsToLayout.timeSigAboveStaves) {
        Autoplace::autoplaceSegmentElement(timeSig, timeSig->mutldata());
        if (const ParenthesisGroup* group = timeSig->elementParenthesisGroup()) {
            if (Measure* m = timeSig->measure()) {
                ParenthesisLayout::layoutParenthesisGroup(m, group, ctx);
                const staff_idx_t si = timeSig->staffIdx();
                if (si < system->staves().size()) {
                    const PointF toSkyline(m->pos().x(), -system->staff(si)->y());
                    for (Parenthesis* p : { group->leftParen(), group->rightParen() }) {
                        if (p && p->addToSkyline() && !p->ldata()->isSkipDraw()) {
                            system->staff(si)->skyline().add(p->shape().translated(p->pos() + toSkyline));
                        }
                    }
                }
            }
        }
    }
}

static void autoplaceHarmony(EngravingItem* harmony)
{
    FretDiagram* fdParent = harmony->parent()->isFretDiagram() ? toFretDiagram(harmony->parent()) : nullptr;
    if (fdParent && !fdParent->visible()) {
        harmony->mutldata()->moveY(-fdParent->pos().y());
    }
    Autoplace::autoplaceSegmentElement(harmony, harmony->mutldata());
}

void SystemLayout::layoutHarmonies(const std::vector<Harmony*> harmonies, System* system, LayoutContext& ctx)
{
    if (!ctx.conf().styleB(Sid::verticallyAlignChordSymbols)) {
        for (Harmony* harmony : harmonies) {
            autoplaceHarmony(harmony);
        }
        return;
    }

    // Only vertically align one chord symbol per tick & staff
    std::set<std::pair<Fraction, staff_idx_t> > harmonyPositions;
    std::vector<EngravingItem*> harmonyItemsAlign;
    std::vector<EngravingItem*> harmonyItemsNoAlign;

    for (Harmony* h : harmonies) {
        if (muse::contains(harmonyPositions, { h->tick(), h->staffIdx() })) {
            harmonyItemsNoAlign.push_back(h);
            continue;
        }

        TLayout::layoutHarmony(h, h->mutldata(), ctx);
        autoplaceHarmony(h);
        harmonyItemsAlign.push_back(h);
        harmonyPositions.insert({ h->tick(), h->staffIdx() });
    }

    AlignmentLayout::alignItemsForSystem(harmonyItemsAlign, system);

    for (EngravingItem* harmony : harmonyItemsNoAlign) {
        autoplaceHarmony(harmony);
    }
}

void SystemLayout::layoutFretDiagrams(const ElementsToLayout& elements, System* system, LayoutContext& ctx)
{
    if (!ctx.conf().styleB(Sid::verticallyAlignChordSymbols)) {
        for (FretDiagram* fretDiag : elements.fretDiagrams) {
            Autoplace::autoplaceSegmentElement(fretDiag, fretDiag->mutldata());
        }

        for (Harmony* harmony : elements.harmonies) {
            autoplaceHarmony(harmony);
        }

        for (FretDiagram* fretDiag : elements.fretDiagrams) {
            if (Harmony* harmony = fretDiag->harmony()) {
                SkylineLine& skl = system->staff(fretDiag->staffIdx())->skyline().north();
                Segment* s = fretDiag->segment();
                const PointF harmOffset = harmony->pos() + fretDiag->pos() + s->pos() + s->measure()->pos();
                Shape harmShape = harmony->ldata()->shape().translated(harmOffset);
                for (const Parenthesis* p : { harmony->leftParen(), harmony->rightParen() }) {
                    if (p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                        harmShape.add(p->shape().translated(p->pos() + harmOffset));
                    }
                }
                skl.add(harmShape);
            }
        }

        return;
    }

    // Only vertically align one fd per tick & staff
    std::set<std::pair<Fraction, staff_idx_t> > fretHarmonyPositions;
    std::vector<EngravingItem*> fretItemsAlign;
    std::vector<EngravingItem*> fretOrHarmonyItemsNoAlign;
    std::vector<Harmony*> harmonyItemsAlign(elements.harmonies.begin(), elements.harmonies.end());

    for (FretDiagram* fd : elements.fretDiagrams) {
        if (muse::contains(fretHarmonyPositions, { fd->tick(), fd->staffIdx() })) {
            fretOrHarmonyItemsNoAlign.push_back(fd);
            if (fd->harmony()) {
                harmonyItemsAlign.erase(std::remove(harmonyItemsAlign.begin(), harmonyItemsAlign.end(), fd->harmony()));
                fretOrHarmonyItemsNoAlign.push_back(fd->harmony());
            }
            continue;
        }

        TLayout::layoutFretDiagram(fd, fd->mutldata(), ctx);
        Autoplace::autoplaceSegmentElement(fd, fd->mutldata());
        fretItemsAlign.push_back(fd);
        fretHarmonyPositions.insert({ fd->tick(), fd->staffIdx() });
    }

    // Find harmony with no fret diagram at the same tick as a fret diagram
    for (Harmony* h : elements.harmonies) {
        if (h->getParentFretDiagram()) {
            continue;
        }
        if (muse::contains(fretHarmonyPositions, { h->tick(), h->staffIdx() })) {
            harmonyItemsAlign.erase(std::remove(harmonyItemsAlign.begin(), harmonyItemsAlign.end(), h));
            fretOrHarmonyItemsNoAlign.push_back(h);
            continue;
        }

        Autoplace::autoplaceSegmentElement(h, h->mutldata());
        fretHarmonyPositions.insert({ h->tick(), h->staffIdx() });
    }

    // align 1 fret diagram per tick & staff
    AlignmentLayout::alignItemsForSystem(fretItemsAlign, system);

    layoutHarmonies(harmonyItemsAlign, system, ctx);

    // autoplace everything else
    for (EngravingItem* item : fretOrHarmonyItemsNoAlign) {
        if (item->isFretDiagram()) {
            Autoplace::autoplaceSegmentElement(item, item->mutldata());
            Harmony* harmony = toFretDiagram(item)->harmony();
            if (harmony) {
                autoplaceHarmony(harmony);
            }
        } else if (item->isHarmony()) {
            autoplaceHarmony(item);
        }
    }
}

void SystemLayout::layoutSystemElements(System* system, LayoutContext& ctx)
{
    TRACEFUNC;

    if (ctx.dom().nstaves() == 0) {
        return;
    }

    // Continuous view does not center items between staves (it collects no pages and doesn't call centerPendingSystems)
    if (!ctx.conf().isLinearMode()) {
        ctx.mutState().addSystemNeedingCentering(system);
    }

    ElementsToLayout elementsToLayout(system);

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        if (ctx.conf().isLinearMode() && (mb->tick() < ctx.state().startTick() || mb->tick() > ctx.state().endTick())) {
            // in continuous view, entire score is one system but we only need to process the range
            continue;
        }

        Measure* measure = toMeasure(mb);

        MeasureLayout::layoutMeasureNumber(measure, ctx);
        MMRestLayout::layoutMMRestRange(measure, ctx);
        MeasureLayout::layoutPlayCountText(measure, ctx);
        MeasureLayout::layoutTimeTickAnchors(measure, ctx);

        collectElementsToLayout(measure, elementsToLayout, ctx);
    }

    const std::vector<Segment*>& sl = elementsToLayout.segments;
    if (sl.empty()) {
        return;
    }

    for (Chord* chord : elementsToLayout.chords) {
        GraceNotesGroup& graceBefore = chord->graceNotesBefore();
        GraceNotesGroup& graceAfter = chord->graceNotesAfter();
        TLayout::layoutGraceNotesGroup2(&graceBefore, graceBefore.mutldata());
        TLayout::layoutGraceNotesGroup2(&graceAfter, graceAfter.mutldata());
        if (TabDurationSymbol* symbol = chord->tabDur()) {
            TLayout::layoutTabDurationSymbol2(symbol, symbol->mutldata());
            ChordLayout::fillShape(chord, chord->mutldata());
        }
    }

    for (ChordRest* cr : elementsToLayout.chordRests) {
        BeamLayout::layoutNonCrossBeams(cr, ctx);
    }

    RestLayout::alignRests(elementsToLayout.system, ctx);
    RestLayout::checkFullMeasureRestCollisions(elementsToLayout.system, ctx);

    for (BarLine* bl : elementsToLayout.barlines) {
        TLayout::updateBarlineShape(bl, bl->mutldata(), ctx);
    }

    for (Measure* m : elementsToLayout.measures) {
        ParenthesisLayout::layoutMeasureParenthesisGroups(m, ctx);
        if (const ParenthesisGroupList* groups = m->parenthesisGroups()) {
            std::set<Segment*> dirtyBarLineSegs;
            for (const ParenthesisGroup* group : *groups) {
                if (!group) {
                    continue;
                }
                for (const EngravingItem* el : group->elements()) {
                    if (el && el->isBarLine() && el->ownershipParent() && el->ownershipParent()->isSegment()) {
                        dirtyBarLineSegs.insert(toSegment(el->ownershipParent()));
                    }
                }
            }
            for (Segment* seg : dirtyBarLineSegs) {
                seg->createShapes();
            }
        }
    }

    createSkylines(elementsToLayout, ctx);

    /* The skyline grows as elements are laid out, so whatever is laid out first ends up closest to the
     * staff. We changed the stacking order of lyrics, from after pedals to before dynamics, so we use
     * this style to keep compatibility for <4.8 scores. This will no longer be necessary if we implement
     * a proper customisable stacking order. */
    const LyricsStackingOrder lyricsStackingOrder = ctx.conf().styleV(Sid::lyricsStackingOrder).value<LyricsStackingOrder>();

    layoutTiesAndBends(elementsToLayout, ctx);

    if (ctx.conf().isLinearMode()) {
        // TODO: get rid of this
        doLayoutNoteSpannersLinear(system, ctx);
    }

    for (Chord* c : elementsToLayout.chords) {
        ChordLayout::layoutArticulations(c, ctx);
        ChordLayout::layoutArticulations2(c, ctx);
        ChordLayout::layoutChordBaseFingering(c, system, ctx);
        ChordLayout::layoutJianpuDurationLines(c, ctx);
    }

    layoutTuplets(elementsToLayout.chordRests, ctx);

    collectSpannersToLayout(elementsToLayout, ctx);

    processLines(system, ctx, elementsToLayout.slurs);

    for (Spanner* sp : elementsToLayout.slurs) {
        Slur* slur = toSlur(sp);
        ChordRest* scr = toChordRest(slur->startElement());
        ChordRest* ecr = toChordRest(slur->endElement());
        if (scr && scr->isChord()) {
            ChordLayout::layoutArticulations3(toChord(scr), slur, ctx);
        }
        if (ecr && ecr->isChord()) {
            ChordLayout::layoutArticulations3(toChord(ecr), slur, ctx);
        }
        if (slur->isHammerOnPullOff()) {
            StaffType* staffType = slur->staff()->staffType(slur->tick());
            if ((staffType->isTabStaff() && ctx.conf().styleB(Sid::hopoAlignLettersTabStaves))
                || (!staffType->isTabStaff() && ctx.conf().styleB(Sid::hopoAlignLettersStandardStaves))) {
                AlignmentLayout::alignHopoLetters(toHammerOnPullOff(slur), system);
            }
        }
    }

    processLines(system, ctx, elementsToLayout.trills);

    layoutSticking(elementsToLayout.stickings, system, ctx);

    for (EngravingItem* item : elementsToLayout.fermatasAndTremoloBars) {
        TLayout::layoutItem(item, ctx);
    }

    for (FiguredBass* item : elementsToLayout.figuredBass) {
        TLayout::layoutItem(item, ctx);
        if (item->autoplace()) {
            Autoplace::autoplaceSegmentElement(item, item->mutldata(), true);
        }
    }

    if (lyricsStackingOrder == LyricsStackingOrder::LYRICS_BEFORE_DYNAMICS) {
        layoutLyrics(elementsToLayout, ctx);
    }

    layoutDynamicExpressionAndHairpins(elementsToLayout, ctx);

    processLines(system, ctx, elementsToLayout.allOtherSpanners);

    for (MeasureNumber* mno : elementsToLayout.measureNumbers) {
        if (!mno->visible()) {
            continue;
        }
        Autoplace::autoplaceMeasureElement(mno, mno->mutldata());
        system->staff(mno->staffIdx())->skyline().add(mno->ldata()->bbox().translated(mno->measure()->pos() + mno->pos()
                                                                                      + mno->staffOffset()), mno);
    }

    for (MMRestRange* mmrr : elementsToLayout.mmrRanges) {
        Autoplace::autoplaceMeasureElement(mmrr, mmrr->mutldata());
        system->staff(mmrr->staffIdx())->skyline().add(mmrr->ldata()->bbox().translated(mmrr->measure()->pos() + mmrr->pos()), mmrr);
    }

    processLines(system, ctx, elementsToLayout.ottavas);
    processLines(system, ctx, elementsToLayout.pedal, /*align=*/ true);

    if (lyricsStackingOrder == LyricsStackingOrder::LYRICS_AFTER_PEDALS) {
        layoutLyrics(elementsToLayout, ctx);
    }

    for (HarpPedalDiagram* hpd : elementsToLayout.harpDiagrams) {
        TLayout::layoutItem(hpd, ctx);
    }

    bool hasFretDiagram = elementsToLayout.fretDiagrams.size() > 0;
    if (!hasFretDiagram) {
        layoutHarmonies(elementsToLayout.harmonies, system, ctx);
    }

    for (StaffTextBase* st : elementsToLayout.staffText) {
        TLayout::layoutItem(st, ctx);
    }

    for (InstrumentChange* ic : elementsToLayout.instrChanges) {
        TLayout::layoutItem(ic, ctx);
    }

    for (EngravingItem* item : elementsToLayout.playTechCapoStringTunTripletFeel) {
        TLayout::layoutItem(item, ctx);
    }

    if (hasFretDiagram) {
        layoutFretDiagrams(elementsToLayout, system, ctx);
    }

    for (SystemText* systemText : elementsToLayout.systemText) {
        TLayout::layoutSystemText(systemText, systemText->mutldata());
    }

    layoutVoltas(elementsToLayout, ctx);

    for (RehearsalMark* rm : elementsToLayout.rehMarks) {
        TLayout::layoutItem(rm, ctx);
    }

    std::vector<EngravingItem*> tempoElementsToAlign;
    for (TempoText* tt : elementsToLayout.tempoText) {
        TLayout::layoutItem(tt, ctx);
        tempoElementsToAlign.push_back(tt);
    }

    processLines(system, ctx, elementsToLayout.tempoChangeLines);
    for (SpannerSegment* spannerSeg : system->spannerSegments()) {
        if (spannerSeg->isGradualTempoChangeSegment()) {
            tempoElementsToAlign.push_back(spannerSeg);
        }
    }

    for (PlayCountText* pt : elementsToLayout.playCountText) {
        TLayout::layoutPlayCountText(pt, pt->mutldata());
        if (pt->autoplace()) {
            Autoplace::autoplaceSegmentElement(pt, pt->mutldata());
        }
    }

    AlignmentLayout::alignItemsWithTheirSnappingChain(tempoElementsToAlign, system);

    for (RehearsalMark* rehearsMark : elementsToLayout.rehMarks) {
        Autoplace::autoplaceSegmentElement(rehearsMark, rehearsMark->mutldata());
    }

    for (EngravingItem* item : elementsToLayout.markersAndJumps) {
        TLayout::layoutItem(item, ctx);
    }

    for (Image* image : elementsToLayout.images) {
        TLayout::layoutItem(image, ctx);
    }

    for (StaveSharingChange* ssc : elementsToLayout.staveSharingChanges) {
        TLayout::layoutItem(ssc, ctx);
    }

    layoutBigTimeSigs(elementsToLayout, ctx);
}

void SystemLayout::collectElementsToLayout(Measure* measure, ElementsToLayout& elements, const LayoutContext& ctx)
{
    elements.measures.push_back(measure);

    System* system = elements.system;
    for (size_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
        if (measure->showMeasureNumberOnStaff(staffIdx)) {
            if (MeasureNumber* mno = measure->measureNumber(staffIdx)) {
                elements.measureNumbers.push_back(mno);
            }
        }

        if (!system->staff(staffIdx)->show()) {
            continue;
        }

        MMRestRange* mmrr = measure->mmRangeText(staffIdx);
        if (mmrr && mmrr->addToSkyline()) {
            elements.mmrRanges.push_back(mmrr);
        }

        for (EngravingItem* item : measure->el()) {
            if (item->effectiveStaffIdx() == staffIdx && (item->isMarker() || item->isJump())) {
                elements.markersAndJumps.push_back(item);
            }
        }
    }

    track_idx_t nTracks = ctx.dom().ntracks();
    for (Segment* s = measure->first(); s; s = s->next()) {
        if (s->isChordRestType() || !s->annotations().empty()) {
            elements.segments.push_back(s);
        }

        for (track_idx_t track = 0; track < nTracks; /* intentionally empty*/ ) {
            if (s->hasTimeSigAboveStaves()) {
                TimeSig* timeSig = toTimeSig(s->element(track));
                if (timeSig && timeSig->showOnThisStaff()) {
                    elements.timeSigAboveStaves.push_back(timeSig);
                }
                track += VOICES;
                continue;
            }

            if (!system->staff(track2staff(track))->show()) {
                track += VOICES;
                continue;
            }

            if (s->isType(SegmentType::BarLineTypes)) {
                if (BarLine* bl = toBarLine(s->element(track))) {
                    elements.barlines.push_back(bl);
                }
                track += VOICES;
                continue;
            }

            if (s->isChordRestType()) {
                if (ChordRest* cr = toChordRest(s->element(track))) {
                    elements.chordRests.push_back(cr);
                    if (cr->isChord()) {
                        elements.chords.push_back(toChord(cr));

                        auto collectBends = [&elements, system] (Chord* chord) {
                            for (Note* note : chord->notes()) {
                                for (Spanner* sp : note->spannerBack()) {
                                    if (sp->isGuitarBend()) {
                                        elements.guitarBends.push_back(toGuitarBend(sp));
                                    }
                                }

                                for (Spanner* sp : note->spannerFor()) {
                                    if (sp->isGuitarBend()) {
                                        GuitarBend* bend = toGuitarBend(sp);
                                        Note* endNote = bend->endNote();
                                        if (bend->bendType() == GuitarBendType::SLIGHT_BEND
                                            || (endNote && endNote->tick() >= system->endTick())) {
                                            elements.guitarBends.push_back(bend);
                                        }
                                    }
                                }
                            }
                        };

                        Chord* chord = toChord(cr);
                        for (Chord* grace : chord->graceNotesBefore()) {
                            collectBends(grace);
                        }
                        collectBends(chord);
                        for (Chord* grace : chord->graceNotesAfter()) {
                            collectBends(grace);
                        }
                    }
                }
                ++track;
                continue;
            }

            ++track;
        }

        for (EngravingItem* item : s->annotations()) {
            if (!item->systemFlag() && !system->staff(item->staffIdx())->show()) {
                continue;
            }
            switch (item->type()) {
            case ElementType::STICKING:
                elements.stickings.push_back(toSticking(item));
                break;
            case ElementType::FERMATA:
            case ElementType::TREMOLOBAR:
                elements.fermatasAndTremoloBars.push_back(item);
                break;
            case ElementType::FIGURED_BASS:
                elements.figuredBass.push_back(toFiguredBass(item));
                break;
            case ElementType::DYNAMIC:
                elements.dynamics.push_back(toDynamic(item));
                break;
            case ElementType::EXPRESSION:
                elements.expressions.push_back(toExpression(item));
                break;
            case ElementType::HARP_DIAGRAM:
                elements.harpDiagrams.push_back(toHarpPedalDiagram(item));
                break;
            case ElementType::FRET_DIAGRAM:
                elements.fretDiagrams.push_back(toFretDiagram(item));
                if (Harmony* h = toFretDiagram(item)->harmony()) {
                    elements.harmonies.push_back(h);
                }
                break;
            case ElementType::STAFF_TEXT:
            case ElementType::STAVE_SHARING_LABEL:
                elements.staffText.push_back(toStaffTextBase(item));
                break;
            case ElementType::STAVE_SHARING_CHANGE:
                elements.staveSharingChanges.push_back(toStaveSharingChange(item));
                break;
            case ElementType::INSTRUMENT_CHANGE:
                elements.instrChanges.push_back(toInstrumentChange(item));
                break;
            case ElementType::PLAYTECH_ANNOTATION:
            case ElementType::CAPO:
            case ElementType::STRING_TUNINGS:
            case ElementType::TRIPLET_FEEL:
                elements.playTechCapoStringTunTripletFeel.push_back(item);
                break;
            case ElementType::SYSTEM_TEXT:
                elements.systemText.push_back(toSystemText(item));
                break;
            case ElementType::REHEARSAL_MARK:
                elements.rehMarks.push_back(toRehearsalMark(item));
                break;
            case ElementType::TEMPO_TEXT:
                elements.tempoText.push_back(toTempoText(item));
                break;
            case ElementType::IMAGE:
                elements.images.push_back(toImage(item));
                break;
            case ElementType::HARMONY:
                elements.harmonies.push_back(toHarmony(item));
                break;
            case ElementType::PLAY_COUNT_TEXT:
                elements.playCountText.push_back(toPlayCountText(item));
                break;
            default:
                break;
            }
        }
    }
}

void SystemLayout::collectSpannersToLayout(ElementsToLayout& elements, const LayoutContext& ctx)
{
    const System* system = elements.system;

    // NOTE: in continuous view, this means we layout spanners for the entire score.
    // TODO: find way to optimize this and only layout where necessary.
    Fraction stick = system->measures().front()->tick();
    Fraction etick = system->measures().back()->endTick();

    auto spanners = ctx.dom().spannerMap().findOverlapping(stick.ticks(), etick.ticks());
    std::sort(spanners.begin(), spanners.end(), [](const auto& sp1, const auto& sp2) {
        return sp1.value->tick() < sp2.value->tick();
    });

    std::vector<Spanner*> allSpanners;
    allSpanners.reserve(spanners.size());
    for (auto item : spanners) {
        allSpanners.push_back(item.value);
    }

    for (Spanner* spanner : allSpanners) {
        if (!spanner->systemFlag() && !system->staff(spanner->staffIdx())->show()) {
            continue;
        }
        if (spanner->tick() >= etick || spanner->tick2() < stick) {
            continue;
        }

        if (spanner->tick2() == stick) {
            // Only these two spanner types are laid out if at the end of the previous system
            // TODO: pedal makes sense, but slur doesn't... to figure out
            if (spanner->isSlur() && !toSlur(spanner)->isCrossStaff() && !toSlur(spanner)->hasCrossBeams()) {
                elements.slurs.push_back(spanner);
            } else if (spanner->isPedal() && toPedal(spanner)->connect45HookToNext()) {
                elements.pedal.push_back(spanner);
            }
        } else {
            switch (spanner->type()) {
            case ElementType::SLUR:
            case ElementType::HAMMER_ON_PULL_OFF:
                if (!toSlur(spanner)->isCrossStaff() && !toSlur(spanner)->hasCrossBeams()) {
                    elements.slurs.push_back(spanner);
                }
                break;
            case ElementType::PEDAL:
                elements.pedal.push_back(spanner);
                break;
            case ElementType::TRILL:
                elements.trills.push_back(spanner);
                break;
            case ElementType::VOLTA:
                elements.voltas.push_back(spanner);
                break;
            case ElementType::HAIRPIN:
                elements.hairpins.push_back(spanner);
                break;
            case ElementType::GRADUAL_TEMPO_CHANGE:
                elements.tempoChangeLines.push_back(spanner);
                break;
            case ElementType::PARTIAL_LYRICSLINE:
                elements.partialLyricsLines.push_back(spanner);
                break;
            case ElementType::OTTAVA:
                if (!spanner->staff()->staffType()->isTabStaff()) {
                    elements.ottavas.push_back(spanner);
                }
                break;
            default:
                elements.allOtherSpanners.push_back(spanner);
                break;
            }
        }
    }
}

void SystemLayout::createSkylines(const ElementsToLayout& elementsToLayout, LayoutContext& ctx)
{
    System* system = elementsToLayout.system;
    for (size_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
        SysStaff* ss = system->staff(staffIdx);
        Skyline& skyline = ss->skyline();
        skyline.clear();
        for (Measure* m : elementsToLayout.measures) {
            if (m->staffLines(staffIdx)->addToSkyline()) {
                ss->skyline().add(m->staffLines(staffIdx)->ldata()->bbox().translated(m->pos()), m->staffLines(staffIdx));
            }
            for (Segment& s : m->segments()) {
                if (!s.enabled()) {
                    continue;
                }
                PointF p(s.pos() + m->pos());
                if (s.isType(SegmentType::BarLineTypes)) {
                    BarLine* bl = toBarLine(s.element(staffIdx * VOICES));
                    if (bl && bl->addToSkyline()) {
                        skyline.add(bl->shape().translated(bl->pos() + p + bl->staffOffset()));
                    }
                } else if (s.isType(SegmentType::TimeSigTypes)) {
                    TimeSig* ts = toTimeSig(s.element(staffIdx * VOICES));
                    if (ts && ts->addToSkyline() && ts->showOnThisStaff()) {
                        TimeSigPlacement timeSigPlacement = ts->style().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>();
                        if (timeSigPlacement != TimeSigPlacement::ACROSS_STAVES) {
                            skyline.add(ts->shape().translate(ts->pos() + p + ts->staffOffset()));
                        }
                    }
                } else {
                    track_idx_t strack = staffIdx * VOICES;
                    track_idx_t etrack = strack + VOICES;
                    for (EngravingItem* e : s.elist()) {
                        if (!e) {
                            continue;
                        }
                        track_idx_t effectiveTrack = e->vStaffIdx() * VOICES + e->voice();
                        if (effectiveTrack < strack || effectiveTrack >= etrack) {
                            continue;
                        }

                        // add element to skyline
                        if (e->addToSkyline()) {
                            const PointF offset = e->staffOffset();
                            Shape shape = e->shape();
                            // add grace notes to skyline
                            if (e->isChord()) {
                                Chord* chord = toChord(e);
                                GraceNotesGroup& graceBefore = chord->graceNotesBefore();
                                GraceNotesGroup& graceAfter = chord->graceNotesAfter();
                                if (!graceBefore.empty()) {
                                    skyline.add(graceBefore.shape().translate(graceBefore.pos() + p + offset));
                                }
                                if (!graceAfter.empty()) {
                                    skyline.add(graceAfter.shape().translate(graceAfter.pos() + p + offset));
                                }

                                // If present, add ornament cue note to skyline
                                Ornament* ornament = chord->findOrnament();
                                if (ornament) {
                                    Chord* cue = ornament->cueNoteChord();
                                    if (cue && cue->upNote()->visible()) {
                                        skyline.add(cue->shape().translate(cue->pos() + p + cue->staffOffset()));
                                    }
                                }

                                // Don't include cross-staff arpeggios or their attached parentheses
                                Arpeggio* arp = chord->spanArpeggio();
                                shape.remove_if([arp](ShapeElement& s) {
                                    if (!arp || !s.item()) {
                                        return false;
                                    }
                                    if ((s.item()->isArpeggio() || s.item()->isChordBracket()) && toArpeggio(s.item()) == arp) {
                                        return true;
                                    }
                                    return s.item()->isParenthesis() && s.item()->ownershipParent() == arp;
                                });
                                if (arp) {
                                    RectF staffBbox = ss->bbox();
                                    const RectF localArpBbox = arp->shape().empty() ? arp->ldata()->bbox() : arp->shape().bbox();
                                    RectF arpBbox = localArpBbox.translated(arp->pos() + e->pos() + p + offset);
                                    if (chord->track() == arp->track()) {
                                        staffBbox.setTop(arpBbox.top());
                                    } else if (chord->track() == arp->endTrack()) {
                                        double endBottom = arpBbox.bottom();
                                        if (arp->vStaffIdx() != staffIdx && chord->downNote()) {
                                            // arp->pos().y() is relative to its start staff, so compute the bottom in this staff's coordinates
                                            endBottom = chord->downNote()->pos().y() + 0.5 * chord->downNote()->headHeight()
                                                        + arp->userLen2() + e->pos().y() + offset.y();
                                            if (arp->leftParen() || arp->rightParen()) {
                                                endBottom += arp->style().styleAbsolute(Sid::parenthesisVerticalExtension) * arp->mag();
                                            }
                                        }
                                        staffBbox.setBottom(std::max(staffBbox.bottom(), endBottom));
                                        arpBbox.setTop(std::min(arpBbox.top(), staffBbox.top()));
                                        arpBbox.setBottom(endBottom);
                                    }
                                    shape.add(arpBbox & staffBbox, arp);
                                }
                            }
                            skyline.add(shape.translate(e->pos() + p + offset));
                        }

                        // add tremolo to skyline
                        if (e->isChord()) {
                            Chord* ch = item_cast<Chord*>(e);
                            // tremoloSingleChord is added directly to chord shape
                            if (ch->tremoloTwoChord()) {
                                TremoloTwoChord* t = ch->tremoloTwoChord();
                                Chord* c1 = t->chord1();
                                Chord* c2 = t->chord2();
                                if (c1 && !c1->staffMove() && c2 && !c2->staffMove()) {
                                    if (t->chord() == e && t->addToSkyline()) {
                                        skyline.add(t->shape().translate(t->pos() + e->pos() + p));
                                    }
                                }
                            }
                        }

                        // add beams to skline
                        if (e->isChordRest()) {
                            ChordRest* cr = toChordRest(e);
                            if (BeamLayout::isStartOfNonCrossBeam(cr)) {
                                Beam* b = cr->beam();
                                b->addSkyline(skyline);
                            }
                        }
                    }
                }
            }

            if (const ParenthesisGroupList* parenGroups = m->parenthesisGroups()) {
                for (const ParenthesisGroup* group : *parenGroups) {
                    if (!group || group->empty()) {
                        continue;
                    }
                    bool sameStaffOnThis = true;
                    for (const EngravingItem* groupEl : group->elements()) {
                        if (!groupEl || groupEl->vStaffIdx() != staffIdx) {
                            sameStaffOnThis = false;
                            break;
                        }
                    }
                    if (!sameStaffOnThis) {
                        continue;
                    }
                    const bool isBigTimeSig = std::all_of(group->elements().begin(), group->elements().end(),
                                                          [](const EngravingItem* el) {
                        return el && el->isTimeSig() && (toTimeSig(el)->isAboveStaves() || toTimeSig(el)->isAcrossStaves());
                    });
                    if (isBigTimeSig) {
                        continue;
                    }
                    const PointF toSkyline(m->pos().x(), -ss->y());
                    if (Parenthesis* lp = group->leftParen(); lp && lp->addToSkyline() && !lp->ldata()->isSkipDraw()) {
                        skyline.add(lp->shape().translated(lp->pos() + toSkyline));
                    }
                    if (Parenthesis* rp = group->rightParen(); rp && rp->addToSkyline() && !rp->ldata()->isSkipDraw()) {
                        skyline.add(rp->shape().translated(rp->pos() + toSkyline));
                    }
                }
            }
        }
    }
}

void SystemLayout::doLayoutTies(System* system, const std::vector<Segment*>& sl, const Fraction& stick, const Fraction& etick,
                                LayoutContext& ctx)
{
    UNUSED(etick);

    for (Segment* s : sl) {
        for (EngravingItem* e : s->elist()) {
            if (!e || !e->isChord()) {
                continue;
            }
            Chord* c = toChord(e);
            for (Chord* ch : c->graceNotes()) {
                layoutTies(ch, system, stick, ctx);
            }
            layoutTies(c, system, stick, ctx);
        }
    }
}

void SystemLayout::layoutTuplets(const std::vector<ChordRest*>& chordRests, LayoutContext& ctx)
{
    std::set<Tuplet*> laidoutTuplets;
    for (auto revIter = chordRests.rbegin(); revIter != chordRests.rend(); ++revIter) {
        ChordRest* cr = *revIter;
        Tuplet* tuplet = cr->topTuplet();

        if (!tuplet || muse::contains(laidoutTuplets, tuplet)) {
            continue;
        }

        TupletLayout::layoutTupletAndNestedTuplets(tuplet, ctx); // this lays out also the inner tuplets
        laidoutTuplets.insert(tuplet);
    }
}

void SystemLayout::layoutTiesAndBends(const ElementsToLayout& elementsToLayout, LayoutContext& ctx)
{
    System* system = elementsToLayout.system;
    if (elementsToLayout.measures.empty()) {
        return;
    }
    Fraction stick = elementsToLayout.measures.front()->tick();

    for (Chord* chord : elementsToLayout.chords) {
        for (Chord* grace : chord->graceNotesBefore()) {
            layoutTies(grace, system, stick, ctx);
        }
        layoutTies(chord, system, stick, ctx);
        for (Chord* grace : chord->graceNotesAfter()) {
            layoutTies(grace, system, stick, ctx);
        }
    }

    GuitarDiveLayout::updateDiveSequences(elementsToLayout.guitarBends, ctx);

    for (GuitarBend* bend : elementsToLayout.guitarBends) {
        /* Bends which cross a system break are collected by both systems they touch, so we
         * lay out only the segment which belongs to this one: */
        TLayout::layoutGuitarBend(bend, ctx, system);
    }
}

void SystemLayout::layoutNoteAnchoredSpanners(System* system, Chord* chord)
{
    // Add all spanners attached to notes, otherwise these will be removed if outside of the layout range
    for (Note* note : chord->notes()) {
        for (Spanner* spanner : note->spannerFor()) {
            for (SpannerSegment* spannerSeg : spanner->spannerSegments()) {
                spannerSeg->moveToSystem(system);
            }
        }
    }
}

void SystemLayout::doLayoutNoteSpannersLinear(System* system, LayoutContext& ctx)
{
    constexpr Fraction start = Fraction(0, 1);
    for (Measure* measure = system->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment* segment = measure->first(); segment; segment = segment->next()) {
            if (!segment->isChordRestType()) {
                continue;
            }
            for (EngravingItem* e : segment->elist()) {
                if (!e || !e->isChord()) {
                    continue;
                }
                Chord* c = toChord(e);
                for (Chord* ch : c->graceNotes()) {
                    layoutTies(ch, system, start, ctx);
                    layoutNoteAnchoredSpanners(system, ch);
                }
                layoutTies(c, system, start, ctx);
                layoutNoteAnchoredSpanners(system, c);
            }
        }
    }
}

void SystemLayout::processLines(System* system, LayoutContext& ctx, const std::vector<Spanner*>& lines, bool align)
{
    std::vector<SpannerSegment*> segments;
    for (Spanner* sp : lines) {
        SpannerSegment* ss = TLayout::layoutSystem(sp, system, ctx);        // create/layout spanner segment for this system
        if (ss->autoplaceApplies() && ss->autoplace()) {
            segments.push_back(ss);
        }
    }

    if (align && segments.size() > 1) {
        const size_t nstaves = system->staves().size();
        const double defaultY = segments[0]->ldata()->pos().y();
        std::vector<double> yAbove(nstaves, -DBL_MAX);
        std::vector<double> yBelow(nstaves, -DBL_MAX);

        for (SpannerSegment* ss : segments) {
            if (ss->visible()) {
                double& staffY = ss->spanner() && ss->spanner()->placeAbove() ? yAbove[ss->staffIdx()] : yBelow[ss->staffIdx()];
                staffY = std::max(staffY, ss->ldata()->pos().y());
            }
        }
        for (SpannerSegment* ss : segments) {
            const double& staffY = ss->spanner() && ss->spanner()->placeAbove() ? yAbove[ss->staffIdx()] : yBelow[ss->staffIdx()];
            if (staffY > -DBL_MAX) {
                ss->mutldata()->setPosY(staffY);
            } else {
                ss->mutldata()->setPosY(defaultY);
            }
        }
    }

    if (segments.size() > 0 && segments.front()->isSlurSegment()) {
        SlurTieLayout::adjustOverlappingSlurs(system->spannerSegments());
    }

    //
    // Fix harmonic marks and vibrato overlaps
    //
    SpannerSegment* prevSegment = nullptr;
    bool fixed = false;

    for (SpannerSegment* ss : segments) {
        if (fixed) {
            fixed = false;
            prevSegment = ss;
            continue;
        }
        if (prevSegment) {
            if (prevSegment->visible()
                && ss->visible()
                && prevSegment->isHarmonicMarkSegment()
                && ss->isVibratoSegment()
                && muse::RealIsEqual(prevSegment->x(), ss->x())) {
                double diff = ss->ldata()->bbox().bottom() - prevSegment->ldata()->bbox().bottom()
                              + prevSegment->ldata()->bbox().top();
                prevSegment->mutldata()->moveY(diff);
                fixed = true;
            }
            if (prevSegment->visible()
                && ss->visible()
                && prevSegment->isVibratoSegment()
                && ss->isHarmonicMarkSegment()
                && muse::RealIsEqual(prevSegment->x(), ss->x())) {
                double diff = prevSegment->ldata()->bbox().bottom() - ss->ldata()->bbox().bottom()
                              + ss->ldata()->bbox().top();
                ss->mutldata()->moveY(diff);
                fixed = true;
            }
        }

        prevSegment = ss;
    }

    for (Spanner* sp : lines) {
        ParenthesisLayout::layoutSpannerParentheses(sp, ctx);
    }

    //
    // add shapes to skyline
    //
    for (SpannerSegment* ss : segments) {
        if (ss->addToSkyline()) {
            staff_idx_t stfIdx = ss->effectiveStaffIdx();
            if (stfIdx == muse::nidx) {
                continue;
            }
            system->staff(stfIdx)->skyline().add(ss->shape().translate(ss->pos()));
            if (ss->isHammerOnPullOffSegment()) {
                TLayout::layoutHammerOnPullOffSegment(toHammerOnPullOffSegment(ss), ctx);
            }
        }
    }
}

void SystemLayout::layoutTies(Chord* ch, System* system, const Fraction& stick, LayoutContext& ctx)
{
    SysStaff* staff = system->staff(ch->staffIdx());
    if (!staff->show()) {
        return;
    }
    std::vector<TieSegment*> stackedForwardTies;
    std::vector<TieSegment*> stackedBackwardTies;
    for (Note* note : ch->notes()) {
        Tie* t = note->tieFor();
        if (t && !t->isLaissezVib()) {
            TieSegment* ts = SlurTieLayout::layoutTieFor(t, system);
            if (ts && ts->addToSkyline()) {
                staff->skyline().add(ts->shape().translate(ts->pos()));
                stackedForwardTies.push_back(ts);
            }
        }
        t = note->tieBack();
        if (t) {
            if (note->incomingPartialTie() || t->startNote()->tick() < stick) {
                TieSegment* ts = SlurTieLayout::layoutTieBack(t, system, ctx);
                if (ts && ts->addToSkyline()) {
                    staff->skyline().add(ts->shape().translate(ts->pos()));
                    stackedBackwardTies.push_back(ts);
                }
            }
        }
    }

    SlurTieLayout::layoutLaissezVibChord(ch, ctx);

    if (!ch->staffType()->isTabStaff()) {
        SlurTieLayout::resolveVerticalTieCollisions(stackedForwardTies);
        SlurTieLayout::resolveVerticalTieCollisions(stackedBackwardTies);
        for (TieSegment* ts : stackedForwardTies) {
            ParenthesisLayout::layoutSpannerParentheses(ts->spanner(), ctx);
        }
        for (TieSegment* ts : stackedBackwardTies) {
            ParenthesisLayout::layoutSpannerParentheses(ts->spanner(), ctx);
        }
    }
}

bool SystemLayout::measureHasCrossStuffOrModifiedBeams(const Measure* measure)
{
    for (const Segment& seg : measure->segments()) {
        if (!seg.isChordRestType()) {
            continue;
        }
        for (const EngravingItem* e : seg.elist()) {
            if (!e || !e->isChordRest()) {
                continue;
            }
            const Beam* beam = toChordRest(e)->beam();
            if (beam && (beam->cross() || beam->userModified())) {
                return true;
            }
            const Chord* c = e->isChord() ? toChord(e) : nullptr;
            if (c && c->tremoloTwoChord()) {
                const TremoloTwoChord* trem = c->tremoloTwoChord();
                const Chord* c1 = trem->chord1();
                const Chord* c2 = trem->chord2();
                if (trem->userModified() || c1->staffMove() != c2->staffMove()) {
                    return true;
                }
            }
            if (e->isChord() && !toChord(e)->graceNotes().empty()) {
                for (const Chord* grace : toChord(e)->graceNotes()) {
                    if (grace->beam() && (grace->beam()->cross() || grace->beam()->userModified())) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

void SystemLayout::updateCrossBeams(System* system, LayoutContext& ctx)
{
    LAYOUT_CALL() << LAYOUT_ITEM_INFO(system);

    SystemLayout::layout2(system, ctx); // Computes staff distances, essential for the rest of the calculations
    // Update grace cross beams
    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& seg : toMeasure(mb)->segments()) {
            if (!seg.isChordRestType()) {
                continue;
            }
            for (EngravingItem* e : seg.elist()) {
                if (!e || !e->isChord()) {
                    continue;
                }
                for (Chord* grace : toChord(e)->graceNotes()) {
                    if (grace->beam() && (grace->beam()->cross() || grace->beam()->userModified())
                        && grace->beam()->elements().front() == grace) {
                        BeamLayout::layout(grace->beam(), ctx);
                    }
                }
            }
        }
    }
    // Update normal chords cross beams and respective segments
    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        bool somethingChanged = false;
        for (Segment& seg : toMeasure(mb)->segments()) {
            if (!seg.isChordRestType()) {
                continue;
            }
            for (EngravingItem* e : seg.elist()) {
                if (!e || !e->isChord()) {
                    continue;
                }
                Chord* chord = toChord(e);
                if (chord->beam() && (chord->beam()->cross() || chord->beam()->userModified())
                    && chord->beam()->elements().front() == chord) {
                    bool prevUp = chord->up();
                    Stem* stem = chord->stem();
                    double prevStemLength = stem ? stem->length() : 0.0;
                    BeamLayout::layout(chord->beam(), ctx);
                    if (chord->up() != prevUp || (stem && stem->length() != prevStemLength)) {
                        // If the chord has changed direction needs to be re-laid out
                        ChordLayout::layoutChords1(ctx, &seg, chord->vStaffIdx());
                        somethingChanged = true;
                    }
                } else if (chord->tremoloTwoChord()) {
                    TremoloTwoChord* t = chord->tremoloTwoChord();
                    Chord* c1 = t->chord1();
                    Chord* c2 = t->chord2();
                    if (t->userModified() || (c1->staffMove() != 0 || c2->staffMove() != 0)) {
                        bool prevUp = chord->up();
                        ChordLayout::computeUp(chord, ctx);
                        if (chord->up() != prevUp) {
                            ChordLayout::layoutChords1(ctx, &seg, chord->vStaffIdx());
                            somethingChanged = true;
                        }
                    }
                }
            }
            if (somethingChanged) {
                seg.createShapes();
            }
        }
    }
}

void SystemLayout::restoreOldSystemLayout(System* system, LayoutContext& ctx)
{
    layoutSystemElements(system, ctx);
}

void SystemLayout::layoutSystem(System* system, LayoutContext& ctx, double leadingHBoxesWidth)
{
    SystemHeaderLayout::updateSystemHeaderWidth(system, ctx);

    size_t nstaves = system->staves().size();

    for (size_t staffIdx = 0; staffIdx < nstaves; ++staffIdx) {
        SysStaff* s = system->staves().at(staffIdx);
        const Staff* staff = ctx.dom().staff(staffIdx);
        if (!staff->show() || !s->show()) {
            s->setbbox(RectF());
            continue;
        }

        double staffMag = staff->staffMag(Fraction(0, 1));         // ??? TODO
        int staffLines = staff->lines(Fraction(0, 1));
        if (staffLines <= 1) {
            double h = staff->lineDistance(Fraction(0, 1)) * staffMag * system->spatium();
            s->setbbox(system->leftMargin() + leadingHBoxesWidth, -h, 0.0, 2 * h);
        } else {
            double h = (staffLines - 1) * staff->lineDistance(Fraction(0, 1));
            h = h * staffMag * system->spatium();
            s->setbbox(system->leftMargin() + leadingHBoxesWidth, 0.0, 0.0, h);
        }
    }

    //---------------------------------------------------
    //  layout brackets
    //---------------------------------------------------

    SystemHeaderLayout::setBracketsXPosition(system, system->leftMargin() + leadingHBoxesWidth);

    SystemHeaderLayout::setInstrumentNamesHorizontalPos(system);
    SystemHeaderLayout::setGroupBracketsHorizontalPos(system);

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        Measure* m = toMeasure(mb);
        if (m == system->measures().front() || (m->prev() && m->prev()->isHBox())) {
            MeasureLayout::createSystemBeginBarLine(m, ctx);
        }
    }
}

//---------------------------------------------------------
//   layout2
//    called after measure layout
//    adjusts staff distance
//---------------------------------------------------------

void SystemLayout::layout2(System* system, LayoutContext& ctx)
{
    TRACEFUNC;
    LAYOUT_CALL() << LAYOUT_ITEM_INFO(system);

    Box* vb = system->vbox();
    if (vb) {
        BoxLayout::layoutBox(vb, vb->mutldata(), ctx);
        system->setbbox(vb->ldata()->bbox());
        return;
    }

    system->setPos(0.0, 0.0);
    std::vector<std::pair<size_t, SysStaff*> > visibleStaves;

    for (size_t i = 0; i < system->staves().size(); ++i) {
        const Staff* s  = ctx.dom().staff(i);
        SysStaff* ss = system->staves().at(i);
        if (s->show() && ss->show()) {
            visibleStaves.push_back(std::pair<size_t, SysStaff*>(i, ss));
        } else {
            ss->setbbox(RectF());        // already done in layout() ?
        }
    }

    double _spatium            = system->spatium();
    double y                   = 0.0;
    double minVerticalDistance = ctx.conf().styleAbsolute(Sid::minVerticalDistance);
    double staffDistance       = ctx.conf().styleAbsolute(Sid::staffDistance);
    double akkoladeDistance    = ctx.conf().styleAbsolute(Sid::akkoladeDistance);
    if (ctx.conf().isVerticalSpreadEnabled()) {
        staffDistance       = ctx.conf().styleAbsolute(Sid::minStaffSpread);
        akkoladeDistance    = ctx.conf().styleAbsolute(Sid::minStaffSpread);
    }

    if (visibleStaves.empty()) {
        return;
    }

    for (auto i = visibleStaves.begin();; ++i) {
        SysStaff* ss  = i->second;
        staff_idx_t si1 = i->first;
        const Staff* staff  = ctx.dom().staff(si1);
        auto ni = std::next(i);

        double dist = staff->staffHeight();
        double yOffset;
        double h;
        if (staff->lines(Fraction(0, 1)) == 1) {
            yOffset = _spatium * BARLINE_SPAN_1LINESTAFF_TO * 0.5;
            h = _spatium * (BARLINE_SPAN_1LINESTAFF_TO - BARLINE_SPAN_1LINESTAFF_FROM) * 0.5;
        } else {
            yOffset = 0.0;
            h = staff->staffHeight();
        }
        if (ni == visibleStaves.end()) {
            ss->setYOff(yOffset);
            ss->setbbox(system->leftMargin(), y - yOffset, system->width() - system->leftMargin(), h);
            ss->saveLayout();
            break;
        }

        staff_idx_t si2 = ni->first;
        const Staff* staff2  = ctx.dom().staff(si2);

        if (staff->part() == staff2->part()) {
            Measure* m = system->firstMeasure();
            double mag = m ? staff->staffMag(m->tick()) : 1.0;
            dist += akkoladeDistance * mag;
        } else {
            dist += staffDistance;
        }
        dist += staff2->absoluteFromSpatium(staff2->userDist());
        bool fixedSpace = false;
        for (const MeasureBase* mb : system->measures()) {
            if (!mb->isMeasure()) {
                continue;
            }
            const Measure* m = toMeasure(mb);
            Spacer* sp = m->vspacerDown(si1);
            if (sp) {
                if (sp->spacerType() == SpacerType::FIXED) {
                    dist = staff->staffHeight(m->tick()) + sp->absoluteGap();
                    fixedSpace = true;
                    break;
                } else {
                    dist = std::max(dist, staff->staffHeight(m->tick()) + sp->absoluteGap());
                }
            }
            sp = m->vspacerUp(si2);
            if (sp) {
                dist = std::max(dist, staff->staffHeight(m->tick()) + sp->absoluteGap());
            }
        }
        if (!fixedSpace) {
            // check minimum distance to next staff
            // note that in continuous view, we normally only have a partial skyline for the system
            // a full one is only built when triggering a full layout
            // therefore, we don't know the value we get from minDistance will actually be enough
            // so we remember the value between layouts and increase it when necessary
            // (the first layout on switching to continuous view gives us good initial values)
            // the result is space is good to start and grows as needed
            // it does not, however, shrink when possible - only by trigger a full layout
            // (such as by toggling to page view and back)
            const double minHorizontalClearance = ctx.conf().styleAbsolute(Sid::skylineMinHorizontalClearance);
            double d = ss->skyline().minDistance(system->System::staff(si2)->skyline(), minHorizontalClearance);
            if (ctx.conf().isLineMode()) {
                double previousDist = ss->continuousDist();
                if (d > previousDist) {
                    ss->setContinuousDist(d);
                } else {
                    d = previousDist;
                }
            }
            dist = std::max(dist, d + minVerticalDistance);
            dist = std::max(dist, minVertSpaceForCrossStaffBeams(system, si1, si2, ctx));
        }
        ss->setYOff(yOffset);
        ss->setbbox(system->leftMargin(), y - yOffset, system->width() - system->leftMargin(), h);
        ss->saveLayout();
        y += dist;
    }

    system->setSystemHeight(system->staff(visibleStaves.back().first)->bbox().bottom());
    system->setHeight(system->systemHeight());

    SystemLayout::setMeasureHeight(system, system->systemHeight(), ctx);

    //---------------------------------------------------
    //  layout brackets vertical position
    //---------------------------------------------------

    SystemHeaderLayout::layoutBracketsVertical(system, ctx);

    //---------------------------------------------------
    //  layout instrument names
    //---------------------------------------------------

    SystemHeaderLayout::setInstrumentNamesVerticalPos(system, ctx);
}

double SystemLayout::minVertSpaceForCrossStaffBeams(System* system, staff_idx_t staffIdx1, staff_idx_t staffIdx2, LayoutContext& ctx)
{
    double minSpace = -DBL_MAX;
    track_idx_t startTrack = staffIdx1 * VOICES;
    track_idx_t endTrack = staffIdx2 * VOICES + VOICES;
    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& segment : toMeasure(mb)->segments()) {
            if (!segment.isChordRestType()) {
                continue;
            }
            for (track_idx_t track = startTrack; track < endTrack; ++track) {
                EngravingItem* item = segment.element(track);
                if (!item || !item->isChord()) {
                    continue;
                }
                Beam* beam = toChord(item)->beam();
                if (!beam || !beam->autoplace() || beam->elements().front() != item) {
                    continue;
                }
                if (beam->ldata()->crossStaffBeamPos != BeamBase::CrossStaffBeamPosition::BETWEEN) {
                    continue;
                }
                const Chord* limitingChordAbove = nullptr;
                const Chord* limitingChordBelow = nullptr;
                double limitFromAbove = -DBL_MAX;
                double limitFromBelow = DBL_MAX;
                for (const ChordRest* cr : beam->elements()) {
                    if (!cr->isChord()) {
                        continue;
                    }
                    const Chord* chord = toChord(cr);
                    double minStemLength = BeamTremoloLayout::minStemLength(chord, beam->ldata()) * (chord->spatium() / 4);
                    bool isUnderCrossBeam = cr->isBelowCrossBeam(beam);
                    if (isUnderCrossBeam && chord->vStaffIdx() == staffIdx2) {
                        const Note* topNote = chord->upNote();
                        double noteLimit = topNote->y() - minStemLength;
                        if (noteLimit < limitFromBelow) {
                            limitFromBelow = noteLimit;
                            limitingChordBelow = chord;
                        }
                        limitFromBelow = std::min(limitFromBelow, noteLimit);
                    } else if (!isUnderCrossBeam && chord->vStaffIdx() == staffIdx1) {
                        const Note* bottomNote = chord->downNote();
                        double noteLimit = bottomNote->y() + minStemLength;
                        if (noteLimit > limitFromAbove) {
                            limitFromAbove = noteLimit;
                            limitingChordAbove = chord;
                        }
                    }
                }
                if (limitingChordAbove && limitingChordBelow) {
                    double minSpaceRequired = limitFromAbove - limitFromBelow;
                    beam->mutldata()->limitingChordAbove = limitingChordAbove;
                    beam->mutldata()->limitingChordBelow = limitingChordBelow;

                    const BeamSegment* topBeamSegmentForChordAbove = beam->topLevelSegmentForElement(limitingChordAbove);
                    const BeamSegment* topBeamSegmentForChordBelow = beam->topLevelSegmentForElement(limitingChordBelow);
                    if (topBeamSegmentForChordAbove->above == topBeamSegmentForChordBelow->above) {
                        // In this case the two opposing stems overlap the beam height, so we must subtract it
                        int strokeCount = std::min(BeamTremoloLayout::strokeCount(beam->ldata(), limitingChordAbove),
                                                   BeamTremoloLayout::strokeCount(beam->ldata(), limitingChordBelow));
                        double beamHeight = ctx.conf().styleAbsolute(Sid::beamWidth) + beam->beamDist() * (strokeCount - 1);
                        minSpaceRequired -= beamHeight;
                    }
                    minSpace = std::max(minSpace, minSpaceRequired);
                }
            }
        }
    }

    return minSpace;
}

void SystemLayout::restoreLayout2(System* system, LayoutContext& ctx)
{
    TRACEFUNC;
    if (system->vbox()) {
        return;
    }

    for (SysStaff* s : system->staves()) {
        s->restoreLayout();
    }

    system->setHeight(system->systemHeight());
    SystemLayout::setMeasureHeight(system, system->systemHeight(), ctx);

    // Reused systems can move across pages during partial relayout.
    // Refresh geometry derived from SysStaff vertical positions.
    SystemHeaderLayout::layoutBracketsVertical(system, ctx);
    SystemHeaderLayout::setInstrumentNamesVerticalPos(system, ctx);
}

void SystemLayout::setMeasureHeight(System* system, double height, LayoutContext& ctx)
{
    double spatium = system->spatium();
    for (MeasureBase* m : system->measures()) {
        MeasureBase::LayoutData* mldata = m->mutldata();
        if (m->isMeasure()) {
            // note that the factor 2 * _spatium must be corrected for when exporting
            // system distance in MusicXML (issue #24733)
            mldata->setBbox(0.0, -spatium, m->width(), height + 2.0 * spatium);
        } else if (m->isHBox()) {
            mldata->setBbox(m->absoluteFromSpatium(toHBox(m)->topGap()), 0.0, m->width(), height);
            BoxLayout::layoutHBox2(toHBox(m), ctx);
        } else if (m->isTBox()) {
            BoxLayout::layoutTBox(toTBox(m), toTBox(m)->mutldata(), ctx);
        } else if (m->isFBox()) {
            BoxLayout::layoutFBox(toFBox(m), toFBox(m)->mutldata(), ctx);
        } else {
            LOGD("unhandled measure type %s", m->typeName());
        }
    }
}

//---------------------------------------------------------
//   minDistance
//    Return the minimum distance between this system and s2
//    without any element collisions.
//
//    top - top system
//    bottom   - bottom system
//---------------------------------------------------------

double SystemLayout::minDistance(const System* top, const System* bottom, const LayoutContext& ctx)
{
    TRACEFUNC;

    const LayoutConfiguration& conf = ctx.conf();
    const DomAccessor& dom = ctx.dom();

    const VBox* topVBox = static_cast<VBox*>(top->vbox());
    const VBox* bottomVBox = static_cast<VBox*>(bottom->vbox());

    if (topVBox && !bottomVBox) {
        return std::max(topVBox->absoluteFromSpatium(topVBox->bottomGap()),
                        bottom->minTop() + topVBox->absoluteFromSpatium(topVBox->paddingToNotationBelow()));
    } else if (!topVBox && bottomVBox) {
        return std::max(bottomVBox->absoluteFromSpatium(bottomVBox->topGap()),
                        top->minBottom() + bottomVBox->absoluteFromSpatium(bottomVBox->paddingToNotationAbove()));
    } else if (topVBox && bottomVBox) {
        const double topToBottomGap = topVBox->absoluteFromSpatium(topVBox->bottomGap());
        const double bottomToTopGap = bottomVBox->absoluteFromSpatium(bottomVBox->topGap());
        if (topToBottomGap >= 0 && bottomToTopGap >= 0) {
            double largestGap = std::max(bottomToTopGap, topToBottomGap);
            return largestGap;
        } else {
            return topToBottomGap + bottomToTopGap;
        }
    }

    if (top->staves().empty() || bottom->staves().empty()) {
        return 0.0;
    }

    double minVerticalDistance = conf.styleAbsolute(Sid::minVerticalDistance);
    double dist = conf.isVerticalSpreadEnabled() ? conf.styleAbsolute(Sid::minSystemSpread) : conf.styleAbsolute(Sid::minSystemDistance);
    size_t firstStaff = 0;
    size_t lastStaff = 0;

    for (firstStaff = 0; firstStaff < top->staves().size() - 1; ++firstStaff) {
        if (dom.staff(firstStaff)->show() && bottom->staff(firstStaff)->show()) {
            break;
        }
    }
    for (lastStaff = top->staves().size() - 1; lastStaff > 0; --lastStaff) {
        if (dom.staff(lastStaff)->show() && top->staff(lastStaff)->show()) {
            break;
        }
    }

    const Staff* staff = dom.staff(firstStaff);
    double userDist = staff ? staff->absoluteFromSpatium(staff->userDist()) : 0.0;
    dist = std::max(dist, userDist);
    top->setFixedDownDistance(false);

    const SysStaff* sysStaff = top->staff(lastStaff);
    const double minHorizontalClearance = conf.styleAbsolute(Sid::skylineMinHorizontalClearance);
    double sld = sysStaff ? sysStaff->skyline().minDistance(bottom->staff(firstStaff)->skyline(), minHorizontalClearance) : 0;
    sld -= sysStaff ? sysStaff->bbox().height() - minVerticalDistance : 0;

    if (conf.isFloatMode()) {
        return std::max(dist, sld);
    }

    for (const MeasureBase* mb1 : top->measures()) {
        if (mb1->isMeasure()) {
            const Measure* m = toMeasure(mb1);
            const Spacer* sp = m->vspacerDown(lastStaff);
            if (sp) {
                if (sp->spacerType() == SpacerType::FIXED) {
                    dist = sp->absoluteGap();
                    top->setFixedDownDistance(true);
                    break;
                } else {
                    dist = std::max(dist, sp->absoluteGap());
                }
            }
        }
    }
    if (!top->hasFixedDownDistance()) {
        for (const MeasureBase* mb2 : bottom->measures()) {
            if (mb2->isMeasure()) {
                const Measure* m = toMeasure(mb2);
                const Spacer* sp = m->vspacerUp(firstStaff);
                if (sp) {
                    dist = std::max(dist, sp->absoluteGap());
                }
            }
        }

        dist = std::max(dist, sld);
    }
    return dist;
}

static bool itemIsPlacedAbove(const EngravingItem* item)
{
    if (item->isParenthesis()) {
        if (const EngravingItem* target = toParenthesis(item)->targetItem()) {
            return itemIsPlacedAbove(target);
        }
    }
    if (item->isArticulationFamily()) {
        return toArticulation(item)->up();
    }
    if (item->isLyricsLineSegment()) {
        return toLyricsLineSegment(item)->lyricsPlaceAbove();
    }
    return item->placeAbove();
}

void SystemLayout::removeElementFromSkyline(EngravingItem* element, const System* system)
{
    Skyline& skyline = system->staff(element->staffIdx())->skyline();
    SkylineLine& skylineLine = itemIsPlacedAbove(element) ? skyline.north() : skyline.south();

    skylineLine.remove_if([element](ShapeElement& shapeEl) {
        return shapeEl.item() && (element == shapeEl.item()
                                  || element == shapeEl.item()->ownershipParent()
                                  || element == shapeEl.item()->layoutParent());
    });
}

void SystemLayout::updateSkylineForElement(EngravingItem* element, const System* system, double yMove)
{
    Skyline& skyline = system->staff(element->staffIdx())->skyline();
    SkylineLine& skylineLine = itemIsPlacedAbove(element) ? skyline.north() : skyline.south();
    for (ShapeElement& shapeEl : skylineLine.elements()) {
        const EngravingItem* itemInSkyline = shapeEl.item();
        if (itemInSkyline && itemInSkyline->isText()) {
            const EngravingItem* owner = itemInSkyline->ownershipParentItem();
            if (owner && owner->isSLineSegment()) {
                itemInSkyline = owner;
            }
        }
        if (itemInSkyline == element || (itemInSkyline && itemInSkyline->layoutParent() == element)) {
            shapeEl.translate(0.0, yMove);
        }
    }
}

void SystemLayout::centerElementsBetweenStaves(const System* system)
{
    std::vector<Gap> gaps; // populated by collectCenterableItems
    std::vector<MMRest*> mmRestsToCenter; // populated by collectCenterableItems

    collectCenterableItems(system, gaps, mmRestsToCenter);

    for (MMRest* mmrest : mmRestsToCenter) {
        centerMMRestBetweenStaves(mmrest, system);
    }

    const double minHorizontalClearance = system->style().styleAbsolute(Sid::skylineMinHorizontalClearance);

    for (const Gap& gap : gaps) {
        if (!gap.items.empty()) {
            centerItemsInGap(gap, system, minHorizontalClearance);
        }
    }
}

void SystemLayout::centerPendingSystems(LayoutContext& ctx)
{
    for (System* system : ctx.state().systemsNeedingCentering()) {
        centerElementsBetweenStaves(system);
    }

    ctx.mutState().clearSystemsNeedingCentering();
}

static Shape shapeRelativeToStaff(const EngravingItem* item, double systemX)
{
    // Offsets are applied after centering, so measure from the non-offset position
    const double x = item->pageX() - systemX - item->offset().x();
    const double y = item->isLyrics() ? toLyrics(item)->yRelativeToStaff() - item->offset().y() : item->ldata()->pos().y();
    return item->ldata()->shape().translated(PointF(x, y));
}

void SystemLayout::collectCenterableItems(const System* system, std::vector<Gap>& gaps, std::vector<MMRest*>& mmRestsToCenter)
{
    const size_t nStaves = system->staves().size();
    if (nStaves < 2) {
        return;
    }

    struct GapsOfStaff {
        size_t forItemsBelow = muse::nidx;
        size_t forItemsAbove = muse::nidx;
    };
    std::vector<GapsOfStaff> gapsOfStaff(nStaves);
    gaps.reserve(nStaves - 1);

    staff_idx_t upperStaffIdx = system->firstVisibleStaff();
    staff_idx_t lowerStaffIdx = muse::nidx;
    for (; upperStaffIdx < nStaves; upperStaffIdx = lowerStaffIdx) {
        lowerStaffIdx = system->nextVisibleStaff(upperStaffIdx);
        if (lowerStaffIdx == muse::nidx) {
            break; // the last visible staff of the system
        }

        gapsOfStaff[upperStaffIdx].forItemsBelow = gaps.size();
        gapsOfStaff[lowerStaffIdx].forItemsAbove = gaps.size();
        gaps.emplace_back(upperStaffIdx, lowerStaffIdx, system->staff(lowerStaffIdx)->y() - system->staff(upperStaffIdx)->y());
    }

    const double systemX = system->pageX();

    auto addItem = [&](EngravingItem* item, bool above, bool isLyrics) {
        const staff_idx_t staffIdx = item->staffIdx();
        if (staffIdx >= nStaves) {
            return;
        }
        const size_t gapIdx = above ? gapsOfStaff[staffIdx].forItemsAbove : gapsOfStaff[staffIdx].forItemsBelow;
        if (gapIdx == muse::nidx) {
            // The staff is hidden, or there is no staff on that side to center against
            return;
        }

        Shape shape = shapeRelativeToStaff(item, systemX);
        shape.remove_if([](ShapeElement& shapeEl) { return shapeEl.ignoreForLayout(); });

        // Items left out of the skyline (e.g. invisible) must not take up space in the gap
        const bool takesSpace = item->isLyricsLineSegment() ? toLyricsLineSegment(item)->lyricsAddToSkyline()
                                : item->addToSkyline();
        if (!takesSpace) {
            shape.clear();
        }

        Gap& gap = gaps[gapIdx];
        if (above) {
            // Inside a gap, everything is expressed relative to its upper staff
            shape.translate(PointF(0.0, gap.yStaffDiff));
        }
        gap.items.push_back(CenterableItem { item, std::move(shape), isLyrics, !above });
    };

    for (SpannerSegment* spannerSeg : system->spannerSegments()) {
        if ((spannerSeg->isHairpinSegment() && snapChainShouldBeCenteredBetweenStaves(spannerSeg, system))
            || (spannerSeg->isWhammyBarSegment() && whammyBarShouldBeCenteredBetweenStaves(toWhammyBarSegment(spannerSeg), system))) {
            addItem(spannerSeg, spannerSeg->placeAbove(), false);
        } else if (spannerSeg->isLyricsLineSegment()) {
            bool above = toLyricsLineSegment(spannerSeg)->lyricsPlaceAbove();
            if (elementShouldBeCenteredBetweenStaves(spannerSeg, system, above)) {
                addItem(spannerSeg, above, true);
            }
        }
    }

    for (const MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (const Segment& seg : toMeasure(mb)->segments()) {
            if (seg.isChordRestType()) {
                for (EngravingItem* item : seg.elist()) {
                    if (!item) {
                        continue;
                    }
                    if (item->isMMRest() && mmRestShouldBeCenteredBetweenStaves(toMMRest(item), system)) {
                        mmRestsToCenter.push_back(toMMRest(item));
                    } else if (item->isChordRest()) {
                        for (Lyrics* lyrics : toChordRest(item)->lyrics()) {
                            bool above = lyrics->placeAbove();
                            if (elementShouldBeCenteredBetweenStaves(lyrics, system, above)) {
                                addItem(lyrics, above, true);
                            }
                        }
                    }
                }
            }
            for (EngravingItem* item : seg.annotations()) {
                if ((item->isDynamic() || item->isExpression()) && snapChainShouldBeCenteredBetweenStaves(item, system)) {
                    addItem(item, item->placeAbove(), false);
                }
            }
        }
    }
}

bool SystemLayout::shapesStackVertically(const Shape& shape1, const Shape& shape2, double minHorizontalClearance)
{
    for (const ShapeElement& shapeEl1 : shape1.elements()) {
        if (shapeEl1.height() <= 0.0) {
            continue;
        }
        for (const ShapeElement& shapeEl2 : shape2.elements()) {
            if (shapeEl2.height() <= 0.0) {
                continue;
            }
            if (intersects(shapeEl1.left(), shapeEl1.right(), shapeEl2.left(), shapeEl2.right(), minHorizontalClearance)) {
                return true;
            }
        }
    }

    return false;
}

void SystemLayout::centerBigTimeSigsAcrossStaves(const System* system)
{
    staff_idx_t nstaves = system->score()->nstaves();
    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& segment : toMeasure(mb)->segments()) {
            if (!segment.isType(SegmentType::TimeSigTypes)) {
                continue;
            }
            for (staff_idx_t staffIdx = 0; staffIdx < nstaves; ++staffIdx) {
                TimeSig* timeSig = toTimeSig(segment.element(staff2track(staffIdx)));
                if (!timeSig || !timeSig->showOnThisStaff()) {
                    continue;
                }
                staff_idx_t thisStaffIdx = timeSig->effectiveStaffIdx();
                if (thisStaffIdx == muse::nidx) {
                    continue;
                }
                staff_idx_t nextStaffIdx = thisStaffIdx;
                for (staff_idx_t idx = thisStaffIdx + 1; idx < nstaves; ++idx) {
                    TimeSig* nextTimeSig = toTimeSig(segment.element(staff2track(idx)));
                    if (nextTimeSig && nextTimeSig->showOnThisStaff()) {
                        staff_idx_t nextTimeSigStave = nextTimeSig->effectiveStaffIdx();
                        if (nextTimeSigStave != muse::nidx) {
                            nextStaffIdx = system->prevVisibleStaff(nextTimeSigStave);
                            break;
                        }
                    }
                    if (idx == nstaves - 1) {
                        nextStaffIdx = system->prevVisibleStaff(nstaves);
                        break;
                    }
                }
                double yTop = system->staff(thisStaffIdx)->y() + system->score()->staff(thisStaffIdx)->staffHeight(segment.tick());
                double yBottom = system->staff(nextStaffIdx)->y() + system->score()->staff(nextStaffIdx)->staffHeight(segment.tick());
                double newYPos = 0.5 * (yBottom - yTop);
                const double oldYPos = timeSig->ldata()->pos().y();
                timeSig->mutldata()->setPosY(newYPos);

                if (const ParenthesisGroup* group = timeSig->elementParenthesisGroup()) {
                    const bool onlyAcrossTimeSig = std::all_of(group->elements().begin(), group->elements().end(),
                                                               [](const EngravingItem* el) {
                        return el && el->isTimeSig() && toTimeSig(el)->isAcrossStaves();
                    });
                    if (onlyAcrossTimeSig) {
                        const double dy = newYPos - oldYPos;
                        if (Parenthesis* lp = group->leftParen()) {
                            lp->mutldata()->moveY(dy);
                        }
                        if (Parenthesis* rp = group->rightParen()) {
                            rp->mutldata()->moveY(dy);
                        }
                    }
                }
            }
        }
    }
}

bool SystemLayout::snapChainShouldBeCenteredBetweenStaves(EngravingItem* item, const System* system)
{
    // Snapped items are centered as one, so if any of them cannot be centered, none of them can
    bool allCenterable = true;
    item->ldata()->scanConnectedItemsInSnappingChain(system, [&allCenterable, system](EngravingItem* chainItem) {
        allCenterable = allCenterable && elementShouldBeCenteredBetweenStaves(chainItem, system, chainItem->placeAbove());
    });

    return allCenterable;
}

bool SystemLayout::elementShouldBeCenteredBetweenStaves(const EngravingItem* item, const System* system, bool placeAbove)
{
    const Part* itemPart = item->part();
    IF_ASSERT_FAILED(itemPart) {
        return false;
    }

    const Staff* otherStaff = item->staffToCenterAgainst(placeAbove, system);
    if (!otherStaff) {
        return false;
    }

    const bool sameInstrument = otherStaff->part() == itemPart;

    Sid centerStyleId;
    if (item->isLyrics() || item->isLyricsLineSegment()) {
        centerStyleId = sameInstrument ? Sid::lyricsAutoCenterOnGrandStaff : Sid::lyricsAutoCenterOnVocalStaves;
    } else if (item->isDynamic() || item->isExpression() || item->isHairpinSegment()) {
        centerStyleId = sameInstrument ? Sid::dynamicsHairpinsAutoCenterOnGrandStaff : Sid::dynamicsHairpinsAutoCenterOnVocalStaves;
    } else {
        return false;
    }

    AutoOnOff centerProperty;
    if (item->isLyricsLineSegment() && !item->isPartialLyricsLineSegment()) {
        // A dash or melisma line belonging to a lyric has no setting of its own: it always
        // follows that lyric. Only partial lyrics lines are configurable individually.
        const Lyrics* lyrics = toLyricsLineSegment(item)->lyrics();
        centerProperty = lyrics ? lyrics->centerBetweenStaves() : AutoOnOff::AUTO;
    } else {
        centerProperty = item->getProperty(Pid::CENTER_BETWEEN_STAVES).value<AutoOnOff>();
    }

    const bool centerStyle = item->style().styleB(centerStyleId);
    if (centerProperty == AutoOnOff::OFF || (!centerStyle && centerProperty != AutoOnOff::ON)) {
        return false;
    }

    if (sameInstrument && centerProperty != AutoOnOff::ON && !itemPart->instrument()->isNormallyMultiStaveInstrument()) {
        return false;
    }

    if (item->isDynamic() || item->isExpression() || item->isHairpinSegment()) {
        if (!(centerProperty == AutoOnOff::ON || item->appliesToAllVoicesInInstrument())) {
            return false;
        }
    }

    return true;
}

bool SystemLayout::mmRestShouldBeCenteredBetweenStaves(const MMRest* mmRest, const System* system)
{
    if (!mmRest->style().styleB(Sid::mmRestBetweenStaves)) {
        return false;
    }

    const Part* itemPart = mmRest->part();
    if (itemPart->nstaves() <= 1) {
        return false;
    }

    staff_idx_t thisStaffIdx = mmRest->staffIdx();
    staff_idx_t prevStaffIdx = system->prevVisibleStaff(thisStaffIdx);

    return prevStaffIdx != muse::nidx && mmRest->score()->staff(prevStaffIdx)->part() == itemPart;
}

bool SystemLayout::whammyBarShouldBeCenteredBetweenStaves(const WhammyBarSegment* wbar, const System* system)
{
    staff_idx_t staffIdx = wbar->staffIdx();
    Staff* thisStaff = wbar->staff();
    Staff* nextStaff = wbar->score()->staff(staffIdx + 1);
    bool nextIsLinkedTab = nextStaff && nextStaff->isTabStaff(wbar->tick()) && thisStaff->isLinked(nextStaff);
    SysStaff* nextSysStaff = system->staff(staffIdx + 1);
    return wbar->placeBelow() && nextIsLinkedTab && nextSysStaff && nextSysStaff->show();
}

bool SystemLayout::elementHasAnotherStackedOutside(const EngravingItem* element, const Shape& elementShape, const SkylineLine& skylineLine)
{
    double elemShapeLeft = elementShape.left();
    double elemShapeRight = elementShape.right();
    double elemShapeTop = elementShape.top();
    double elemShapeBottom = elementShape.bottom();

    for (const ShapeElement& skylineElement : skylineLine.elements()) {
        const EngravingItem* skylineItem = skylineElement.item();
        if (!skylineItem || skylineItem == element || skylineItem->parent() == element || skylineItem->isAccidental()
            || Autoplace::itemsShouldIgnoreEachOther(element, skylineItem)) {
            continue;
        }
        bool intersectHorizontally = elemShapeRight > skylineElement.left() && elemShapeLeft < skylineElement.right();
        if (!intersectHorizontally) {
            continue;
        }
        bool skylineElementIsStackedOnIt = skylineLine.isNorth() ? skylineElement.bottom() <= elemShapeTop
                                           : skylineElement.top() >= elemShapeBottom;
        if (skylineElementIsStackedOnIt) {
            return true;
        }
    }

    return false;
}

static SkylineLine skylineFacingGap(const System* system, staff_idx_t staffIdx, bool isUpperStaffOfGap, double yShift,
                                    const std::unordered_set<const EngravingItem*>& itemsToIgnore)
{
    const SkylineLine& skyline = isUpperStaffOfGap ? system->staff(staffIdx)->skyline().south()
                                 : system->staff(staffIdx)->skyline().north();

    SkylineLine filteredSkyline = skyline.getFilteredCopy([&itemsToIgnore](const ShapeElement& shapeEl) {
        const EngravingItem* shapeItem = shapeEl.item();
        if (!shapeItem) {
            return false;
        }
        const EngravingObject* layoutPar = shapeItem->layoutParent();
        const EngravingItem* layoutParItem = (layoutPar && layoutPar->isEngravingItem()) ? toEngravingItem(layoutPar) : nullptr;
        return muse::contains(itemsToIgnore, shapeItem)
               || muse::contains(itemsToIgnore, const_cast<const EngravingItem*>(shapeItem->ownershipParentItem()))
               || (layoutParItem && muse::contains(itemsToIgnore, layoutParItem));
    });

    if (yShift != 0.0) {
        filteredSkyline.translateY(yShift);
    }

    return filteredSkyline;
}

void SystemLayout::centerItemsInGap(const Gap& gap, const System* system, double minHorizontalClearance)
{
    /* Nothing which is itself centered in this gap may take part in measuring it */
    std::unordered_set<const EngravingItem*> movableItems;
    for (const CenterableItem& gapItem : gap.items) {
        movableItems.insert(gapItem.item);
    }

    auto getVerse = [](const EngravingItem* item) {
        if (item->isLyrics()) {
            return toLyrics(item)->verse();
        } else if (item->isLyricsLineSegment()) {
            return toLyricsLineSegment(item)->verse();
        }
        return -1;
    };

    /* An item with something non-centered stacked outside it has no gap to be centered in: it
     * stays where it is and joins the skyline, so that it constrains the items which do move */
    while (!movableItems.empty()) {
        const SkylineLine upperSkyline = skylineFacingGap(system, gap.upperStaffIdx, true, 0.0, movableItems);
        const SkylineLine lowerSkyline = skylineFacingGap(system, gap.lowerStaffIdx, false, gap.yStaffDiff, movableItems);

        std::vector<const CenterableItem*> itemsToCenter;
        bool canCenterGroup = true;
        for (const CenterableItem& gapItem : gap.items) {
            const EngravingItem* item = gapItem.item;
            if (!muse::contains(movableItems, item)) {
                continue;
            }

            const Shape itemShape = gapItem.shape.adjusted(-minHorizontalClearance, 0.0, minHorizontalClearance, 0.0);
            const SkylineLine& ownSkyline = gapItem.onUpperGapStaff ? upperSkyline : lowerSkyline;
            if (!itemShape.empty() && elementHasAnotherStackedOutside(item, itemShape, ownSkyline)) {
                movableItems.erase(item);
                canCenterGroup = false;

                // Snapped items stay together:
                gapItem.item->ldata()->scanConnectedItemsInSnappingChain(system, [&movableItems](EngravingItem* chainItem) {
                    movableItems.erase(chainItem);
                });

                // A lyrics verse stays together:
                if (gapItem.isLyrics) {
                    int verse = getVerse(item);
                    for (const CenterableItem& i : gap.items) {
                        if (i.isLyrics && i.onUpperGapStaff == gapItem.onUpperGapStaff && getVerse(i.item) == verse) {
                            movableItems.erase(i.item);
                        }
                    }
                }
            } else {
                itemsToCenter.push_back(&gapItem);
            }
        }

        if (!canCenterGroup) {
            continue;
        }

        for (const std::vector<const CenterableItem*>& group : groupItemsToCenterTogether(itemsToCenter, minHorizontalClearance)) {
            centerItemGroup(group, system, upperSkyline, lowerSkyline, gap.yStaffDiff, minHorizontalClearance);
        }
        return;
    }
}

std::vector<std::vector<const SystemLayout::CenterableItem*> > SystemLayout::groupItemsToCenterTogether(
    const std::vector<const CenterableItem*>& items, double minHorizontalClearance)
{
    /* We center lyrics as a single block so that the verses will not lose their alignment (separating the ones
     * below the upper staff from the ones above the lower staff if they don't overlap). Other centerable items
     * join the group if they overlap horizontally, or if they are snapped to each other, so that they will
     * preserve their relative positions. */
    const size_t nItems = items.size();
    std::vector<size_t> groupIds(nItems, muse::nidx);
    size_t nGroupIds = 0;

    for (size_t i = 0; i < nItems; ++i) {
        if (groupIds[i] == muse::nidx) {
            groupIds[i] = nGroupIds++;
        }
        for (size_t j = i + 1; j < nItems; ++j) {
            const bool areVersesOfTheSameBlock = items[i]->isLyrics && items[j]->isLyrics
                                                 && items[i]->onUpperGapStaff == items[j]->onUpperGapStaff;
            const bool areSnappedTogether = items[i]->item->ldata()->itemSnappedBefore() == items[j]->item
                                            || items[i]->item->ldata()->itemSnappedAfter() == items[j]->item;
            const bool mustMoveTogether = areVersesOfTheSameBlock || areSnappedTogether
                                          || shapesStackVertically(items[i]->shape, items[j]->shape, minHorizontalClearance);
            if (!mustMoveTogether) {
                continue;
            }
            if (groupIds[j] == muse::nidx) {
                groupIds[j] = groupIds[i];
            } else if (groupIds[j] != groupIds[i]) {
                const size_t idToMerge = groupIds[j];
                const size_t idToKeep = groupIds[i];
                for (size_t& groupId : groupIds) {
                    if (groupId == idToMerge) {
                        groupId = idToKeep;
                    }
                }
            }
        }
    }

    std::vector<size_t> groupIdToIndex(nGroupIds, muse::nidx);
    std::vector<std::vector<const CenterableItem*> > groups;

    for (size_t i = 0; i < nItems; ++i) {
        size_t& index = groupIdToIndex[groupIds[i]];
        if (index == muse::nidx) {
            index = groups.size();
            groups.emplace_back();
        }
        groups[index].push_back(items[i]);
    }

    return groups;
}

// How far an item moves when its group is converged: only the half sitting above the lower staff moves to meet the upper one
double SystemLayout::convergenceMoveFor(const CenterableItem* centerableItem, double convergeDistance)
{
    return centerableItem->onUpperGapStaff ? 0.0 : -convergeDistance;
}

double SystemLayout::gapConvergeDistance(const std::vector<const CenterableItem*>& group, double yStaffDiff, double minHorizontalClearance)
{
    /* A group that has items below the upper staff and above the lower one, spreads over the whole gap and
     * has no space left to center the items, so we bring the items together into the middle of the gap. This
     * function calculates how much slack there is for the lower items to converge towards the upper ones
     * before centering, so that they will be centered together. */

    double slack = DBL_MAX;
    for (const CenterableItem* upper : group) {
        if (!upper->onUpperGapStaff || upper->shape.empty()) {
            continue;
        }

        for (const CenterableItem* lower : group) {
            if (lower->onUpperGapStaff || lower->shape.empty()) {
                continue;
            }
            if (!shapesStackVertically(upper->shape, lower->shape, minHorizontalClearance)) {
                continue;
            }

            const EngravingItem* upperItem = upper->item;
            const EngravingItem* lowerItem = lower->item;
            const Lyrics* upperLyrics = upperItem->isLyrics() ? toLyrics(upperItem) : nullptr;
            const Lyrics* lowerLyrics = lowerItem->isLyrics() ? toLyrics(lowerItem) : nullptr;

            if (upperLyrics && lowerLyrics) {
                // The distance between the top-staff and bottom-staff lyrics blocks will be like between verses:
                const double verseSpace = std::max(upperLyrics->lineSpacing(), lowerLyrics->lineSpacing())
                                          * upperItem->style().styleD(Sid::lyricsLineHeight);
                const double spaceBetweenLyrics = (lowerLyrics->yRelativeToStaff() - lowerLyrics->offset().y()) + yStaffDiff
                                                  - (upperLyrics->yRelativeToStaff() - upperLyrics->offset().y());
                slack = std::min(slack, spaceBetweenLyrics - verseSpace);
                continue;
            }

            // If it's not lyrics, we just use the items' min distance
            const double minDist = std::max(upperItem->absoluteFromSpatium(upperItem->minDistance()),
                                            lowerItem->absoluteFromSpatium(lowerItem->minDistance()));
            slack = std::min(slack, upper->shape.verticalClearance(lower->shape, minHorizontalClearance) - minDist);
        }
    }

    // Nothing to do for a group that is on one staff only, or whose halves are already as close as possible
    return slack == DBL_MAX ? 0.0 : std::max(slack, 0.0);
}

void SystemLayout::centerItemGroup(const std::vector<const CenterableItem*>& group, const System* system,
                                   const SkylineLine& upperSkyline, const SkylineLine& lowerSkyline, double yStaffDiff,
                                   double minHorizontalClearance)
{
    // The least space each half has on either side
    double upperHalfSpaceAbove = DBL_MAX;
    double upperHalfSpaceBelow = DBL_MAX;
    double lowerHalfSpaceAbove = DBL_MAX;
    double lowerHalfSpaceBelow = DBL_MAX;

    for (const CenterableItem* centerableItem : group) {
        const Shape itemShape = centerableItem->shape.adjusted(-minHorizontalClearance, 0.0, minHorizontalClearance, 0.0);
        if (itemShape.empty()) {
            continue;
        }

        const bool onUpperStaff = centerableItem->onUpperGapStaff;
        const SkylineLine ownSkyline
            = (onUpperStaff ? upperSkyline : lowerSkyline).getFilteredCopy([centerableItem](const ShapeElement& shapeEl) {
            const EngravingItem* shapeItem = shapeEl.item();
            return shapeItem && (shapeItem->isAccidental() || Autoplace::itemsShouldIgnoreEachOther(centerableItem->item, shapeItem));
        });

        const double minDist = centerableItem->item->absoluteFromSpatium(centerableItem->item->minDistance());
        const double spaceAbove = (onUpperStaff ? ownSkyline : upperSkyline).verticalClearanceBelow(itemShape) - minDist;
        const double spaceBelow = (onUpperStaff ? lowerSkyline : ownSkyline).verticalClearanceAbove(itemShape) - minDist;

        if (onUpperStaff) {
            upperHalfSpaceAbove = std::min(upperHalfSpaceAbove, spaceAbove);
            upperHalfSpaceBelow = std::min(upperHalfSpaceBelow, spaceBelow);
        } else {
            lowerHalfSpaceAbove = std::min(lowerHalfSpaceAbove, spaceAbove);
            lowerHalfSpaceBelow = std::min(lowerHalfSpaceBelow, spaceBelow);
        }
    }

    double convergeDistance = gapConvergeDistance(group, yStaffDiff, minHorizontalClearance);
    if (lowerHalfSpaceAbove != DBL_MAX && upperHalfSpaceBelow != DBL_MAX) {
        /* Convergence only measures the items of the two halves, but there might be other non-centered
         * items in the gap, so we cap it at the space the group actually has in the gap */
        convergeDistance = std::min(convergeDistance, std::max(lowerHalfSpaceAbove + upperHalfSpaceBelow, 0.0));
    }

    // Space left above and below the entire group once converged, i.e. how far it can move as one rigid unit
    const double groupSpaceAbove = std::min(upperHalfSpaceAbove, lowerHalfSpaceAbove - convergeDistance);
    const double groupSpaceBelow = std::min(upperHalfSpaceBelow, lowerHalfSpaceBelow + convergeDistance);

    if (groupSpaceAbove == DBL_MAX || groupSpaceBelow == DBL_MAX) {
        return;
    }

    const double yMove = 0.5 * (groupSpaceBelow - groupSpaceAbove);

    // Move the items
    for (const CenterableItem* centerableItem : group) {
        const double itemMove = yMove + convergenceMoveFor(centerableItem, convergeDistance);
        centerableItem->item->mutldata()->moveY(itemMove);
        updateSkylineForElement(centerableItem->item, system, itemMove);
    }
}

void SystemLayout::centerMMRestBetweenStaves(MMRest* mmRest, const System* system)
{
    staff_idx_t thisIdx = mmRest->staffIdx();
    IF_ASSERT_FAILED(thisIdx > 0) {
        return;
    }

    staff_idx_t prevIdx = system->prevVisibleStaff(thisIdx);
    IF_ASSERT_FAILED(prevIdx != muse::nidx) {
        return;
    }

    SysStaff* thisStaff = system->staff(thisIdx);
    SysStaff* prevStaff = system->staff(prevIdx);
    double prevStaffHeight = system->score()->staff(prevIdx)->staffHeight(mmRest->tick());
    double yStaffDiff = prevStaff->y() + prevStaffHeight - thisStaff->y();

    PointF mmRestDefaultNumberPosition = mmRest->numberPos() - PointF(0.0, mmRest->absoluteFromSpatium(mmRest->numberOffset()));
    RectF numberBbox = mmRest->numberRect().translated(mmRestDefaultNumberPosition + mmRest->pos());
    double yBaseLine = 0.5 * (yStaffDiff - numberBbox.height());
    double yDiff = yBaseLine - numberBbox.top();

    mmRest->mutldata()->yNumberPos += yDiff;
}

void SystemLayout::MeasureState::clear()
{
    measure = nullptr;
    measureWidth = 0.0;
    measurePos = 0.0;
    elementPositions.clear();
    elementWidths.clear();
    staveSharingStates.clear();
}

void SystemLayout::MeasureState::restoreStaveSharing(LayoutContext& ctx, bool triedOnPrevSystem)
{
    bool mapChanged = false;
    Fraction tick = measure->tick();
    for (auto& [sharedPart, savedState] : staveSharingStates) {
        std::optional<StaveSharingState> curState = sharedPart->exactStaveSharingStateAtTick(tick);
        if (curState == savedState) {
            continue;
        }
        if (savedState) {
            sharedPart->setStaveSharingStateAtTick(*savedState, tick);
        } else {
            sharedPart->removeStaveSharingStateAtTick(tick);
        }
        mapChanged = true;
    }
    // Trying the measure at the end of the previous system rebuilt its shared notation as part of that system
    const bool hasStaveSharing = muse::contains_if(ctx.dom().parts(), [](const Part* p) {
        return p->isSharedPart() && toSharedPart(p)->show();
    });
    if (mapChanged || (triedOnPrevSystem && hasStaveSharing)) {
        StaveSharingLayout::updateNotationWithoutRecomputingTrackMap(measure, ctx);
    }
}

void SystemLayout::MeasureState::restoreMeasure()
{
    measure->mutldata()->setPosX(measurePos);
    measure->setWidth(measureWidth);
    for (auto pair : elementPositions) {
        pair.first->setPos(pair.second);
    }
    for (auto pair : elementWidths) {
        pair.first->setWidth(pair.second);
    }
}
