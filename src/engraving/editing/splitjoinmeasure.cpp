/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "splitjoinmeasure.h"

#include "dom/chord.h"
#include "dom/chordrest.h"
#include "dom/factory.h"
#include "dom/masterscore.h"
#include "dom/measure.h"
#include "dom/range.h"
#include "dom/score.h"
#include "dom/segment.h"
#include "dom/spanner.h"
#include "dom/staff.h"
#include "dom/stafftypechange.h"
#include "dom/timesig.h"

#include "addremoveelement.h"
#include "editerror.h"
#include "editspanner.h"
#include "transaction/transaction.h"

using namespace mu::engraving;

// Find grace chord at same index
static EngravingItem* matchGraceChord(Spanner* spanner, EngravingItem* found, const EngravingItem* oldElement, bool isStart)
{
    if (!found || !found->isChord() || !oldElement || !oldElement->isChord() || !toChord(oldElement)->isGrace()) {
        return found;
    }
    Chord* chord = toChord(found);
    const size_t graceIndex = toChord(oldElement)->graceIndex();
    if (graceIndex >= chord->graceNotes().size()) {
        return found;
    }
    Chord* graceChord = chord->graceNotes().at(graceIndex);
    if (isStart) {
        chord->removeStartingSpanner(spanner);
        graceChord->addStartingSpanner(spanner);
    } else {
        chord->removeEndingSpanner(spanner);
        graceChord->addEndingSpanner(spanner);
    }
    return graceChord;
}

static void reanchorSpanner(Transaction& tx, Spanner* spanner)
{
    EngravingItem* oldStart = spanner->startElement();
    EngravingItem* oldEnd = spanner->endElement();

    // Clear the elements first, so that computeStart/EndElement() doesn't remove the spanner from the old chords'
    // starting/ending spanner lists: that change would bypass the undo stack, but undo relies on those lists
    spanner->setStartElement(nullptr);
    spanner->setEndElement(nullptr);
    spanner->computeStartElement();
    spanner->computeEndElement();
    EngravingItem* newStart = matchGraceChord(spanner, spanner->startElement(), oldStart, /*isStart*/ true);
    EngravingItem* newEnd = matchGraceChord(spanner, spanner->endElement(), oldEnd, /*isStart*/ false);

    spanner->setStartElement(oldStart);
    spanner->setEndElement(oldEnd);
    tx.push(new ChangeStartEndSpanner(spanner, newStart, newEnd));
}

//---------------------------------------------------------
//   splitMeasure
//---------------------------------------------------------

void SplitJoinMeasure::splitMeasure(Transaction& tx, MasterScore* masterScore, const Fraction& tick)
{
    Segment* segment = masterScore->tick2segment(tick, false, SegmentType::ChordRest);

    if (segment->rtick().isZero()) {
        tx.fail(EditError::CANNOT_SPLIT_MEASURE_FIRST_BEAT);
        return;
    }
    if (segment->splitsTuplet()) {
        tx.fail(EditError::CANNOT_SPLIT_MEASURE_TUPLET);
        return;
    }

    Measure* measure = masterScore->tick2measure(tick);

    for (size_t staffIdx = 0; staffIdx < masterScore->nstaves(); ++staffIdx) {
        if (measure->isMeasureRepeatGroup(static_cast<int>(staffIdx))) {
            tx.fail(EditError::CANNOT_SPLIT_MEASURE_REPEAT);
            return;
        }
    }

    Fraction stick = measure->tick();
    Fraction etick = measure->endTick();

    Fraction ticks1 = tick - stick;
    Fraction ticks2 = measure->ticks() - ticks1;

    ticks1.reduce();
    ticks2.reduce();
    // Now make sure this reduction doesn't go 'beyond' the original measure's
    // actual denominator for both resultant measures.
    if (ticks1.denominator() < measure->ticks().denominator()) {
        if (measure->ticks().denominator() % measure->timesig().denominator() == 0) {
            int mult = measure->ticks().denominator() / ticks1.denominator();
            // *= operator automatically reduces via GCD, so rather do literal multiplication:
            ticks1.setDenominator(ticks1.denominator() * mult);
            ticks1.setNumerator(ticks1.numerator() * mult);
        }
    }
    if (ticks2.denominator() < measure->ticks().denominator()) {
        if (measure->ticks().denominator() % measure->timesig().denominator() == 0) {
            int mult = measure->ticks().denominator() / ticks2.denominator();
            ticks2.setDenominator(ticks2.denominator() * mult);
            ticks2.setNumerator(ticks2.numerator() * mult);
        }
    }
    if (ticks1.denominator() > 128 || ticks2.denominator() > 128) {
        tx.fail(EditError::CANNOT_SPLIT_MEASURE_TOO_SHORT);
        return;
    }

    // Spanners are kept rather than copied with the range, so that they keep their identity, links and part edits
    ScoreRange range;
    range.read(measure->first(), measure->last(), /*readSpanner*/ false);

    // Spanners starting or ending in the measure are kept out of the spanner maps while it is replaced
    // Afterwards they are re-anchored to the new measures' elements.
    std::vector<Spanner*> detachedSpanners;
    for (Score* score : masterScore->scoreList()) {
        for (const auto& spannerEntry : score->spanner()) {
            Spanner* spanner = spannerEntry.second;
            const bool startsInMeasure = spanner->tick() >= stick && spanner->tick() < etick;
            const bool endsInMeasure = spanner->tick2() >= stick && spanner->tick2() < etick;
            if (startsInMeasure || endsInMeasure) {
                detachedSpanners.push_back(spanner);
            }
        }
    }
    for (Spanner* s : detachedSpanners) {
        s->score()->spannerMap().removeSpanner(s);
    }

    // The time changes alter the ticks of the spanners crossing the measure, and of those starting right after it:
    // inserting the new measures there lengthens a volta instead of moving it. Their ticks are restored afterwards.
    std::vector<std::tuple<Spanner*, Fraction, Fraction> > spanners;
    for (const auto& spannerEntry : masterScore->spanner()) {
        Spanner* spanner = spannerEntry.second;
        if ((spanner->tick() < stick && spanner->tick2() > stick) || spanner->tick() == etick) {
            spanners.emplace_back(spanner, spanner->tick(), spanner->ticks());
        }
    }

    MeasureBase* nm = measure->next();

    // create empty measures:
    Score::InsertMeasureOptions options;
    options.createMeasureRests = true;
    options.moveSignaturesClef = false;
    options.moveStaffTypeChanges = false;
    options.ignoreBarLines = true;

    masterScore->insertMeasure(tx, nm, options);
    Measure* m2 = toMeasure(nm ? nm->prev() : masterScore->lastMeasure());
    masterScore->insertMeasure(tx, m2, options);
    Measure* m1 = toMeasure(m2->prev());

    for (Score* s : masterScore->scoreList()) {
        Measure* m = s->tick2measure(tick);
        s->undoRemoveMeasures(m, m, true, false);
    }
    masterScore->undoInsertTime(measure->tick(), -measure->ticks());

    m1->setTick(measure->tick());
    m2->setTick(tick);

    m1->setTimesig(measure->timesig());
    m2->setTimesig(measure->timesig());

    m1->adjustToLen(ticks1, false);
    m2->adjustToLen(ticks2, false);

    // set correct barline types if needed
    for (Score* linkedScore : masterScore->scoreList()) {
        Measure* sM1 = linkedScore->tick2measure(m1->tick());
        Measure* sM2 = linkedScore->tick2measure(m2->tick());
        // TODO: handle other end barline types; they may differ per staff
        if (measure->endBarLineType() == BarLineType::END_REPEAT) {
            sM2->undoChangeProperty(Pid::REPEAT_END, true);
        }
        if (measure->getProperty(Pid::REPEAT_START).toBool()) {
            sM1->undoChangeProperty(Pid::REPEAT_START, true);
        }
    }

    range.write(tx, masterScore, m1->tick());

    for (const auto& [s, t, ticks] : spanners) {
        if (s->tick() != t) {
            s->undoChangeProperty(Pid::SPANNER_TICK, t);
        }
        if (s->ticks() != ticks) {
            s->undoChangeProperty(Pid::SPANNER_TICKS, ticks);
        }
    }

    for (Spanner* spanner : detachedSpanners) {
        spanner->score()->spannerMap().addSpanner(spanner);
        reanchorSpanner(tx, spanner);
    }

    for (size_t staffIdx = 0; staffIdx < masterScore->nstaves(); ++staffIdx) {
        Staff* staff = masterScore->staves().at(staffIdx);
        if (staff->isStaffTypeStartFrom(stick)) {
            StaffTypeChange* stc = Factory::createStaffTypeChange(m1);
            stc->setTrack(staffIdx * VOICES);
            masterScore->addElement(stc);
        }
    }
}

//---------------------------------------------------------
//   joinMeasure
//---------------------------------------------------------

void SplitJoinMeasure::joinMeasures(Transaction& tx, MasterScore* masterScore, const Fraction& tick1, const Fraction& tick2)
{
    Measure* m1 = masterScore->tick2measure(tick1);
    Measure* m2 = masterScore->tick2measure(tick2);

    if (!m1 || !m2) {
        return;
    }

    for (size_t staffIdx = 0; staffIdx < masterScore->nstaves(); ++staffIdx) {
        if (m1->isMeasureRepeatGroupWithPrevM(static_cast<int>(staffIdx))
            || m2->isMeasureRepeatGroupWithNextM(static_cast<int>(staffIdx))) {
            tx.fail(EditError::CANNOT_SPLIT_MEASURE_REPEAT);
            return;
        }
        if (masterScore->staves().at(staffIdx)->staffTypeRange(tick2).first > tick1.ticks()) {
            tx.fail(EditError::CANNOT_JOIN_MEASURE_STAFFTYPE_CHANGE);
            return;
        }
    }

    if (m1->isMMRest()) {
        m1 = m1->mmRestFirst();
    }
    if (m2->isMMRest()) {
        m2 = m2->mmRestLast();
    }

    masterScore->deselectAll();

    ScoreRange range;
    range.read(m1->first(), m2->last());

    Fraction startTick = m1->tick();
    Fraction endTick = m2->endTick();

    auto spanners = masterScore->spannerMap().findContained(startTick.ticks(), endTick.ticks());
    for (auto i : spanners) {
        masterScore->doUndoRemoveElement(i.value);
    }

    std::map<Spanner*, Fraction> spannersEndingInRange;
    std::multimap<int, Spanner*> spannerMap = masterScore->spanner();
    for (std::pair<int, Spanner*> i : spannerMap) {
        Spanner* s = i.second;
        if (s->tick() >= startTick && s->tick() < endTick) {
            s->setStartElement(0);
        }
        if (s->tick2() >= startTick && s->tick2() < endTick) {
            s->setEndElement(0);
        }
        // Maintain length of spanners starting outside and ending within join range
        if (s->tick() < startTick && s->tick2() < endTick) {
            spannersEndingInRange.emplace(s, s->tick2());
        }
        // Remove spanners starting within join range and ending outside
        // These will be replaced on range.write
        if (s->tick() > startTick && s->tick() < endTick && s->tick2() > endTick) {
            masterScore->doUndoRemoveElement(s);
        }
    }

    MeasureBase* next = m2->next();
    masterScore->deleteMeasures(m1, m2, true);

    Score::InsertMeasureOptions options;
    options.createMeasureRests = true;
    options.moveSignaturesClef = false;
    options.moveStaffTypeChanges = false;
    options.ignoreBarLines = true;
    Measure* joinedMeasure = toMeasure(masterScore->insertMeasure(tx, next, options));

    for (auto spannerToFixup : spannersEndingInRange) {
        Spanner* sp = spannerToFixup.first;
        Fraction spEndTick = spannerToFixup.second;

        sp->setTick2(spEndTick);
    }

    for (size_t staffIdx = 0; staffIdx < masterScore->nstaves(); ++staffIdx) {
        Staff* staff = masterScore->staves().at(staffIdx);
        if (staff->isStaffTypeStartFrom(tick1)) {
            StaffTypeChange* stc = engraving::Factory::createStaffTypeChange(joinedMeasure);
            stc->setTrack(staffIdx * VOICES);
            masterScore->addElement(stc);
        }
    }

    const Fraction newTimesig = m1->timesig();
    Fraction newLen;
    for (Measure* mm = m1; mm; mm = mm->nextMeasure()) {
        newLen += mm->ticks();
        if (mm == m2) {
            break;
        }
    }

    // The loop since measures are not currently linked in MuseScore
    // change nominal time sig, as inserted measure took it from next measure
    for (Score* linkedScore : masterScore->scoreList()) {
        Measure* ins = linkedScore->tick2measure(startTick);
        ins->undoChangeProperty(Pid::TIMESIG_NOMINAL, newTimesig);
        // set correct barline types if needed
        // TODO: handle other end barline types; they may differ per staff
        if (m2->endBarLineType() == BarLineType::END_REPEAT) {
            ins->undoChangeProperty(Pid::REPEAT_END, true);
        }
        if (m1->getProperty(Pid::REPEAT_START).toBool()) {
            ins->undoChangeProperty(Pid::REPEAT_START, true);
        }
    }
    Measure* inserted = (next ? next->prevMeasure() : masterScore->lastMeasure());
    inserted->adjustToLen(newLen, /* appendRests... */ false);

    range.write(tx, masterScore, m1->tick());

    // if there are some Time Signatures in joined measures, move last one to the next measure (if there is not one already)
    Segment* ts = inserted->last()->prev(SegmentType::TimeSig);
    if (ts && ts->rtick().isNotZero()) {
        for (Segment* insMSeg = inserted->last()->prev(SegmentType::TimeSig); insMSeg && insMSeg->rtick().isNotZero();
             insMSeg = insMSeg->prev(SegmentType::TimeSig)) {
            for (staff_idx_t staffIdx = 0; staffIdx < masterScore->nstaves(); ++staffIdx) {
                if (TimeSig* insTimeSig = toTimeSig(insMSeg->element(staffIdx * VOICES))) {
                    TimeSig* lts = nullptr;
                    for (EngravingObject* l : insTimeSig->linkList()) {
                        Score* linkedScore = l->score();
                        TimeSig* timeSig = toTimeSig(l);
                        Segment* tSeg = timeSig->segment();
                        track_idx_t track = timeSig->track();
                        Measure* sNext = next ? linkedScore->tick2measure(next->tick()) : nullptr;
                        Segment* nextTSeg = sNext ? sNext->undoGetSegmentR(SegmentType::TimeSig, Fraction(0, 1)) : nullptr;
                        if (sNext && !nextTSeg->element(track)) {
                            TimeSig* nsig = Factory::copyTimeSig(*timeSig);
                            nsig->setScore(linkedScore);
                            nsig->setTrack(track);
                            nsig->setOwnershipParent(nextTSeg);

                            linkedScore->doUndoAddElement(nsig);

                            if (!lts) {
                                lts = nsig;
                            } else {
                                tx.push(new Link(lts, nsig));
                            }
                        }
                        linkedScore->doUndoRemoveElement(timeSig);
                        if (tSeg->empty()) {
                            linkedScore->doUndoRemoveElement(tSeg);
                        }
                    }
                }
            }
        }
    }
}
