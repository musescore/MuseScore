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

#include "edittuplet.h"

#include <algorithm>
#include <map>
#include <set>
#include <unordered_set>

#include "../dom/chord.h"
#include "../dom/chordrest.h"
#include "../dom/durationtype.h"
#include "../dom/factory.h"
#include "../dom/input.h"
#include "../dom/measure.h"
#include "../dom/mscore.h"
#include "../dom/note.h"
#include "../dom/rest.h"
#include "../dom/score.h"
#include "../dom/select.h"
#include "../dom/staff.h"
#include "../dom/tuplet.h"
#include "../dom/utils.h"

#include "editerror.h"
#include "noteinput.h"
#include "transaction/transaction.h"

#include "log.h"

using namespace mu::engraving;

// The ratio of a tuplet that divides a duration of `ticks`
static Fraction dividingRatio(const Fraction& ratio, const Fraction& ticks, bool autoBaseLen)
{
    Fraction result = ratio;
    if (autoBaseLen) {
        result.setDenominator(Tuplet::computeTupletDenominator(ratio.numerator(), ticks));
    }
    return result;
}

// Too short to divide into a tuplet, since the tuplet's notes would be shorter than any note value
static bool isTooShortToDivide(const TDuration& duration)
{
    return duration < TDuration(DurationType::V_512TH) && !duration.isMeasure();
}

static bool isValidTuplet(const Fraction& ratio, const TDuration& baseLen)
{
    return baseLen.isValid() && !baseLen.isMeasure() && ratio.numerator() > 0 && ratio.denominator() > 0;
}

static Fraction tupletEnd(const Staff* staff, const Fraction& tick, Tuplet* parent, const Fraction& ratio, const TDuration& baseLen)
{
    const Fraction ticks = baseLen.fraction() * ratio.denominator();
    return tick + actualTicks(ticks, parent, staff->timeStretch(tick));
}

// A tuplet must not cross a barline or the end of its parent tuplet
static Fraction tupletLimit(const Tuplet* parent, const Measure* measure)
{
    return parent ? parent->tick() + parent->actualTicks() : measure->endTick();
}

// Selected chords/rests a tuplet can start at, in score order
static std::vector<ChordRest*> selectedTupletChordRests(const Score* score)
{
    // Score order, not pointer order
    const std::set<ChordRest*> selectedChordRests = score->selection().chordRests();
    std::vector<ChordRest*> sortedChordRests(selectedChordRests.begin(), selectedChordRests.end());
    std::sort(sortedChordRests.begin(), sortedChordRests.end(), [](const ChordRest* a, const ChordRest* b) {
        return a->tick() != b->tick() ? a->tick() < b->tick() : a->track() < b->track();
    });

    std::vector<ChordRest*> chordRests;

    // Make sure each linked group is handled only once
    std::unordered_set<const LinkedObjects*> handledLinks;

    for (ChordRest* chordRest : sortedChordRests) {
        if (chordRest->links() && !handledLinks.insert(chordRest->links()).second) {
            continue;
        }

        if (!chordRest->isGrace() && !(chordRest->isChord() && toChord(chordRest)->isTrillCueNote())) {
            chordRests.push_back(chordRest);
        }
    }

    return chordRests;
}

// The selected chords/rests that get a tuplet: one whose tuplet doesn't fit is left as it is (as is a measure rest,
// which has no duration to use as the subdivision), and one that the tuplet before it in its track will replace gets none
static std::vector<ChordRest*> tupletStarts(const Score* score, const Fraction& ratio)
{
    std::vector<ChordRest*> starts;
    std::map<track_idx_t, Fraction> tupletEndTicks;
    for (ChordRest* chordRest : selectedTupletChordRests(score)) {
        const auto previous = tupletEndTicks.find(chordRest->track());
        if (previous != tupletEndTicks.end() && chordRest->tick() < previous->second) {
            continue;
        }
        if (!EditTuplet::canAddTuplet(chordRest, ratio, chordRest->durationType())) {
            continue;
        }
        tupletEndTicks[chordRest->track()] = EditTuplet::tupletEndTick(chordRest, ratio, chordRest->durationType());
        starts.push_back(chordRest);
    }

    return starts;
}

static void selectTupletStart(Score* score, const Tuplet* tuplet)
{
    if (tuplet->elements().empty()) {
        return;
    }

    DurationElement* firstElement = tuplet->elements().front();
    // SINGLE also moves the input position
    if (firstElement->isChord()) {
        const std::vector<Note*>& notes = toChord(firstElement)->notes();
        IF_ASSERT_FAILED(!notes.empty()) {
            score->select(firstElement, SelectType::SINGLE);
        } else {
            score->select(notes.front(), SelectType::SINGLE);
            score->select({ notes.begin() + 1, notes.end() }, SelectType::ADD);
        }
    } else {
        score->select(firstElement, SelectType::SINGLE);
    }
}

// Selects where input continues in a new tuplet, and uses its base length as the input duration
static void selectNewTuplet(Score* score, Tuplet* tuplet)
{
    const std::vector<DurationElement*>& elements = tuplet->elements();
    DurationElement* elementForSelect = nullptr;
    if (!elements.empty()) {
        DurationElement* firstElement = elements.front();
        if (firstElement->isRest()) {
            elementForSelect = firstElement;
        } else if (elements.size() > 1) {
            elementForSelect = elements[1];
        }
    }

    if (elementForSelect) {
        score->select(elementForSelect, SelectType::SINGLE, 0);
        score->inputState().setDuration(tuplet->baseLen());
    }
}

std::vector<Tuplet*> EditTuplet::addTuplets(Transaction& tx, Score* score, const Fraction& ratio, TupletNumberType numberType,
                                            TupletBracketType bracketType, bool autoBaseLen, TupletSelectedDuration selectedDurationAs)
{
    const bool asSubdivision = selectedDurationAs == TupletSelectedDuration::SUBDIVISION;
    Selection& selection = score->selection();
    const bool wasRangeSelection = selection.isRange();
    const Fraction startTick = selection.tickStart();
    const Fraction endTick = selection.tickEnd();
    const staff_idx_t startStaff = selection.staffStart();
    const staff_idx_t endStaff = selection.staffEnd();
    Box* startBox = selection.startBox();
    Box* endBox = selection.endBox();

    const std::vector<ChordRest*> selectedChordRests = selectedTupletChordRests(score);
    const std::vector<ChordRest*> tupletChordRests = asSubdivision ? tupletStarts(score, ratio) : selectedChordRests;
    if (asSubdivision && !selectedChordRests.empty() && tupletChordRests.empty()) {
        tx.fail(EditError::NO_SPACE_FOR_TUPLET);
        return {};
    }
    if (!asSubdivision && std::any_of(selectedChordRests.begin(), selectedChordRests.end(), [](const ChordRest* chordRest) {
        return isTooShortToDivide(chordRest->durationType());
    })) {
        tx.fail(EditError::TUPLET_NOTE_VALUE_TOO_SHORT);
        return {};
    }

    // ticks taken before any tuplet is created
    std::vector<std::pair<ChordRest*, Fraction> > starts;
    for (ChordRest* chordRest : tupletChordRests) {
        starts.emplace_back(chordRest, chordRest->tick());
    }

    std::vector<Tuplet*> tuplets;
    // a subdivision tuplet can end after the range
    Fraction rangeEndTick = endTick;
    for (const auto& [chordRest, tick] : starts) {
        // an earlier tuplet may have replaced it, e.g. on a linked staff
        if (asSubdivision && score->findCR(tick, chordRest->track()) != chordRest) {
            continue;
        }

        Tuplet* tuplet = nullptr;
        if (asSubdivision) {
            tuplet = addTuplet(tx, score, chordRest, ratio, chordRest->durationType(), numberType, bracketType);
            if (tuplet) {
                rangeEndTick = std::max(rangeEndTick, tuplet->endTick());
            }
        } else {
            tuplet = addTuplet(tx, score, chordRest, dividingRatio(ratio, chordRest->ticks(), autoBaseLen), numberType, bracketType);
        }
        if (tuplet) {
            tuplets.push_back(tuplet);
        }
    }

    if (wasRangeSelection) {
        selection.setRangeTicks(startTick, rangeEndTick, startStaff, endStaff, startBox, endBox);
        selection.updateSelectedElements();
    } else if (!tuplets.empty()) {
        selectTupletStart(score, tuplets.front());
    }

    if (!tuplets.empty()) {
        score->inputState().setDuration(tuplets.front()->baseLen());
    }

    return tuplets;
}

Tuplet* EditTuplet::addTupletAtInputPosition(Transaction& tx, Score* score, const Fraction& ratio, TupletNumberType numberType,
                                             TupletBracketType bracketType, bool autoBaseLen, TupletSelectedDuration selectedDurationAs)
{
    const InputState& is = score->inputState();
    const bool asSubdivision = selectedDurationAs == TupletSelectedDuration::SUBDIVISION;

    // Insert input inserts the tuplet's time, so it needn't fit where the input position is
    if (is.usingNoteEntryMethod(NoteEntryMethod::TIMEWISE)) {
        PendingTuplet pending;
        pending.ratio = ratio;
        pending.numberType = numberType;
        pending.bracketType = bracketType;
        pending.autoBaseLen = autoBaseLen;
        pending.durationAsSubdivision = asSubdivision;
        Tuplet* tuplet = NoteInput::insertTuplet(tx, score, pending);
        if (tuplet) {
            selectNewTuplet(score, tuplet);
        }
        return tuplet;
    }

    if (asSubdivision && !canAddTuplet(is.segment(), is.track(), ratio, is.duration())) {
        tx.fail(EditError::NO_SPACE_FOR_TUPLET);
        return nullptr;
    }
    if (!asSubdivision && isTooShortToDivide(is.duration())) {
        tx.fail(EditError::TUPLET_NOTE_VALUE_TOO_SHORT);
        return nullptr;
    }

    score->expandVoice();
    ChordRest* chordRest = is.cr();
    if (!chordRest) {
        return nullptr;
    }

    Tuplet* tuplet = nullptr;
    if (asSubdivision) {
        tuplet = addTuplet(tx, score, chordRest, ratio, is.duration(), numberType, bracketType);
    } else {
        // changeCRlen() would continue in the next measure, and the tuplet would divide only the first part
        const Fraction endTick = chordRest->tick() + actualTicks(is.ticks(), chordRest->tuplet(),
                                                                 chordRest->staff()->timeStretch(chordRest->tick()));
        if (endTick > tupletLimit(chordRest->tuplet(), chordRest->measure())) {
            tx.fail(EditError::NO_SPACE_FOR_TUPLET);
            return nullptr;
        }

        score->changeCRlen(chordRest, is.duration());
        tuplet = addTuplet(tx, score, chordRest, dividingRatio(ratio, is.ticks(), autoBaseLen), numberType, bracketType);
    }
    if (tuplet) {
        selectNewTuplet(score, tuplet);
    }

    return tuplet;
}

Tuplet* EditTuplet::addTuplet(Transaction& tx, Score* score, ChordRest* destinationChordRest, const Fraction& ratio,
                              TupletNumberType numberType, TupletBracketType bracketType)
{
    if (isTooShortToDivide(destinationChordRest->durationType())) {
        tx.fail(EditError::TUPLET_NOTE_VALUE_TOO_SHORT);
        return nullptr;
    }

    Measure* measure = destinationChordRest->measure();
    if (measure && measure->isMMRest()) {
        return nullptr;
    }

    Fraction f(destinationChordRest->ticks());

    f.reduce();         //measure duration might not be reduced

    Fraction _ratio;
    _ratio.setNumerator(ratio.numerator() != -1 ? ratio.numerator() : f.numerator());
    _ratio.setDenominator(ratio.denominator() != -1 ? ratio.denominator() : f.numerator());

    Fraction fr = f * Fraction(1, _ratio.denominator());
    if (!TDuration::isValid(fr)) {
        LOGD() << "cannot create tuplet with ratio " << _ratio.toString() << " for duration " << f.toString();
        tx.fail(EditError::TUPLET_RATIO_NOT_POSSIBLE);
        return nullptr;
    }

    return addTuplet(tx, score, destinationChordRest, _ratio, TDuration(fr), numberType, bracketType);
}

bool EditTuplet::canAddTuplet(const ChordRest* chordRest, const Fraction& ratio, const TDuration& baseLen)
{
    if (!chordRest || !isValidTuplet(ratio, baseLen)) {
        return false;
    }

    const Measure* measure = chordRest->measure();
    if (!measure || measure->isMMRest() || chordRest->isGrace()) {
        return false;
    }

    // changeCRlen() can't change the length of a measure repeat
    if (chordRest->isMeasureRepeat() && baseLen.fraction() * ratio.denominator() != chordRest->ticks()) {
        return false;
    }

    return tupletEndTick(chordRest, ratio, baseLen) <= tupletLimit(chordRest->tuplet(), measure);
}

bool EditTuplet::canAddTuplet(const Segment* segment, track_idx_t track, const Fraction& ratio, const TDuration& baseLen)
{
    if (!segment || track == muse::nidx) {
        return false;
    }

    if (const ChordRest* chordRest = segment->cr(track)) {
        return canAddTuplet(chordRest, ratio, baseLen);
    }

    const Measure* measure = segment->measure();
    const Staff* staff = segment->score()->staff(track2staff(track));
    if (!isValidTuplet(ratio, baseLen) || !measure || measure->isMMRest() || !staff) {
        return false;
    }

    // inside a longer chord/rest, the tuplet would be in that chord/rest's tuplet
    const ChordRest* previous = segment->nextChordRest(track, /*backwards*/ true, /*stopAtMeasureBoundary*/ true);
    Tuplet* parent = previous && previous->endTick() > segment->tick() ? previous->tuplet() : nullptr;

    return tupletEnd(staff, segment->tick(), parent, ratio, baseLen) <= tupletLimit(parent, measure);
}

Fraction EditTuplet::tupletEndTick(const ChordRest* chordRest, const Fraction& ratio, const TDuration& baseLen)
{
    return tupletEnd(chordRest->staff(), chordRest->tick(), chordRest->tuplet(), ratio, baseLen);
}

Tuplet* EditTuplet::addTuplet(Transaction& tx, Score* score, ChordRest* destinationChordRest, const Fraction& ratio,
                              const TDuration& baseLen, TupletNumberType numberType, TupletBracketType bracketType)
{
    if (!canAddTuplet(destinationChordRest, ratio, baseLen)) {
        LOGD() << "cannot create tuplet with ratio " << ratio.toString()
               << " for duration " << (baseLen.fraction() * ratio.denominator()).toString();
        tx.fail(isValidTuplet(ratio, baseLen) ? EditError::NO_SPACE_FOR_TUPLET : EditError::TUPLET_RATIO_NOT_POSSIBLE);
        return nullptr;
    }

    Measure* measure = destinationChordRest->measure();
    Tuplet* ot = destinationChordRest->tuplet();
    const Fraction f = baseLen.fraction() * ratio.denominator();

    // Shorten a longer chord/rest first, so that the remainder is filled with rests. Shorten it to
    // the base length, since changeCRlen() only shortens correctly to a single note value
    if (destinationChordRest->ticks() > f) {
        score->changeCRlen(destinationChordRest, baseLen.fraction());
    }

    // Clear the rest of the time the tuplet will take
    if (destinationChordRest->ticks() < f) {
        score->makeGap(destinationChordRest->segment(), destinationChordRest->track(), f, ot, /*keepChord*/ true);
    }

    Tuplet* tuplet = Factory::createTuplet(measure);
    tuplet->setRatio(ratio);

    tuplet->setNumberType(numberType);
    if (tuplet->numberType() == TupletNumberType(tuplet->style().styleI(Sid::tupletNumberType))) {
        tuplet->setPropertyFlags(Pid::NUMBER_TYPE, PropertyFlags::STYLED);
    } else {
        tuplet->setPropertyFlags(Pid::NUMBER_TYPE, PropertyFlags::UNSTYLED);
    }

    tuplet->setBracketType(bracketType);
    if (tuplet->bracketType() == TupletBracketType(tuplet->style().styleI(Sid::tupletBracketType))) {
        tuplet->setPropertyFlags(Pid::BRACKET_TYPE, PropertyFlags::STYLED);
    } else {
        tuplet->setPropertyFlags(Pid::BRACKET_TYPE, PropertyFlags::UNSTYLED);
    }

    tuplet->setTicks(f);
    tuplet->setBaseLen(baseLen);

    tuplet->setTrack(destinationChordRest->track());
    tuplet->setTick(destinationChordRest->tick());

    if (ot) {
        tuplet->setTuplet(ot);
    }

    createTuplet(tx, score, destinationChordRest, tuplet);

    return tuplet;
}

void EditTuplet::createTuplet(Transaction&, Score* score, ChordRest* ocr, Tuplet* tuplet)
{
    track_idx_t track = ocr->track();
    Measure* measure = ocr->measure();
    Fraction tick = ocr->tick();
    Fraction an = (tuplet->ticks() * tuplet->ratio()) / tuplet->baseLen().fraction();
    if (!an.denominator()) {
        return;
    }

    if (ocr->tuplet()) {
        tuplet->setTuplet(ocr->tuplet());
    }
    score->removeChordRest(ocr, false);

    ChordRest* cr;
    if (ocr->isMeasureRepeat()) {
        cr = Factory::createRest(score->dummy());
    } else {
        cr = toChordRest(ocr->clone());
    }

    int actualNotes = an.numerator() / an.denominator();

    tuplet->setTrack(track);
    cr->setTuplet(tuplet);
    cr->setTrack(track);
    cr->setDurationType(tuplet->baseLen());
    cr->setTicks(tuplet->baseLen().fraction());

    score->undoAddCR(cr, measure, tick);

    Fraction ticks = cr->actualTicks();

    for (int i = 0; i < (actualNotes - 1); ++i) {
        tick += ticks;
        Rest* rest = Factory::createRest(score->dummy());
        rest->setTuplet(tuplet);
        rest->setTrack(track);
        rest->setDurationType(tuplet->baseLen());
        rest->setTicks(tuplet->baseLen().fraction());
        score->undoAddCR(rest, measure, tick);
    }
}

void EditTuplet::deleteTuplet(Transaction& tx, Score* score, Tuplet* tuplet, bool replaceWithRest)
{
    std::vector<DurationElement*> elements = tuplet->elements();
    for (DurationElement* de : elements) {
        if (de->isChordRest()) {
            score->removeChordRest(toChordRest(de), true);
        } else {
            assert(de->isTuplet());
            deleteTuplet(tx, score, toTuplet(de), false);
        }
    }
    if (replaceWithRest) {
        score->setRest(tuplet->tick(), tuplet->track(), tuplet->ticks(), true, tuplet->tuplet());
    }
}
