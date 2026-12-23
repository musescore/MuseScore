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

#include "masklayout.h"

#include "dom/barline.h"
#include "dom/chord.h"
#include "dom/jump.h"
#include "dom/lyrics.h"
#include "dom/marker.h"
#include "dom/measure.h"
#include "dom/measurenumber.h"
#include "dom/note.h"
#include "dom/parenthesis.h"
#include "dom/score.h"
#include "dom/segment.h"
#include "dom/staff.h"
#include "dom/stafflines.h"
#include "dom/system.h"
#include "dom/page.h"
#include "dom/textlinebase.h"

using namespace mu::engraving;
using namespace mu::engraving::rendering::score;

void MaskLayout::computeMasks(LayoutContext& ctx, Page* page)
{
    TRACEFUNC;

    bool maskBarlines = ctx.conf().styleB(Sid::maskBarlinesForText);

    for (const System* system : page->systems()) {
        std::vector<TextBase*> allSystemText = collectAllSystemText(system);

        for (MeasureBase* mb : system->measures()) {
            if (!mb->isMeasure()) {
                continue;
            }
            Measure* measure = toMeasure(mb);

            if (maskBarlines) {
                for (const Segment& seg : measure->segments()) {
                    if (seg.isType(SegmentType::BarLineTypes)) {
                        computeBarlineMasks(&seg, system, allSystemText, ctx);
                    }
                }
            }

            staff_idx_t nstaves = ctx.dom().nstaves();
            for (staff_idx_t staffIdx = 0; staffIdx < nstaves; ++staffIdx) {
                if (staffIdx >= system->staves().size() || !system->staff(staffIdx)->show()) {
                    continue;
                }
                const Staff* staff = ctx.dom().staff(staffIdx);
                const StaffType* staffType = staff->staffType(measure->tick());
                StaffLines* staffLines = measure->staffLines(staffIdx);
                if (staffType->isTabStaff()) {
                    maskTABStringLinesForFrets(staffLines, ctx);
                }
            }
        }

        for (SpannerSegment* spannerSeg : system->spannerSegments()) {
            if (!spannerSeg->isSlurTieSegment() || spannerSeg->isTappingHalfSlurSegment()
                || !system->staff(spannerSeg->staffIdx())->show() || !spannerSeg->visible()) {
                continue;
            }

            spannerSeg->mutldata()->setMask(Shape());

            SlurTieSegment* slurTieSeg = toSlurTieSegment(spannerSeg);
            const bool maskOverSignatures = slurTieSeg->masksOverSignatures();
            const bool maskOverMeasureNumbers = slurTieSeg->masksOverMeasureNumbers();
            if (maskOverSignatures || maskOverMeasureNumbers) {
                computeSlurTieMasks(slurTieSeg, maskOverSignatures, maskOverMeasureNumbers);
            }
        }
    }
}

void MaskLayout::computeBarlineMasks(const Segment* barlineSement, const System* system, const std::vector<TextBase*>& allSystemText,
                                     LayoutContext& ctx)
{
    if (barlineSement->measure()->isLastInSystem() && barlineSement == barlineSement->measure()->lastEnabled()) {
        return;
    }

    staff_idx_t nstaves = ctx.dom().nstaves();

    std::vector<BarLine*> barlines;
    barlines.reserve(nstaves);

    for (staff_idx_t staffIdx = 0; staffIdx < ctx.dom().nstaves(); ++staffIdx) {
        if (!system->staff(staffIdx)->show()) {
            continue;
        }
        BarLine* barline = toBarLine(barlineSement->element(staff2track(staffIdx)));
        if (!barline || !barline->spanStaff()) {
            continue;
        }
        maskBarlineForText(barline, allSystemText);
    }
}

void MaskLayout::maskBarlineForText(BarLine* barline, const std::vector<TextBase*>& allSystemText)
{
    TRACEFUNC;

    PointF barlinePos = barline->pagePos();
    Shape barlineShape = barline->shape().translated(barlinePos);

    Shape mask;
    const double spatium = barline->spatium();

    for (TextBase* text : allSystemText) {
        const double fontSizeScaleFactor = text->size() / 10.0;
        const double collisionPadding = 0.2 * spatium * fontSizeScaleFactor;
        const bool hasFrame = text->frameType() != FrameType::NO_FRAME;
        const bool useHighResShape = !text->isDynamic() && !text->hasFrame();
        const double maskPadding = hasFrame ? 0.0 : std::clamp(0.5 * spatium * fontSizeScaleFactor, 0.1 * spatium, spatium);

        PointF textPos = text->pagePos();
        if (!barlineShape.intersects(text->ldata()->bbox().translated(textPos).padded(collisionPadding))) {
            continue;
        }

        Shape textShape = (useHighResShape ? text->ldata()->highResShape() : text->ldata()->shape()).translated(textPos);

        Shape filteredTextShape = createFilteredItemShape(textShape, barlineShape, collisionPadding);
        if (filteredTextShape.empty()) {
            continue;
        }

        filteredTextShape = filteredTextShape.bbox();
        filteredTextShape.pad(maskPadding);

        mask.add(filteredTextShape.translate(-barlinePos));
    }

    if (mask.empty()) {
        barline->mutldata()->setMask(mask);
        return;
    }

    // Ensure that we don't leave tiny barline fragments. If two masking
    // elements are too close to each other we extend them to join.
    barlineShape.translate(-barlinePos);
    const double minFragmentLengh = 0.5 * spatium;
    cleanupMask(barlineShape, mask, minFragmentLengh);

    barline->mutldata()->setMask(mask);
}

void MaskLayout::cleanupMask(const Shape& itemShape, Shape& mask, double minFragmentLength)
{
    for (size_t i = 0; i < mask.size(); ++i) {
        ShapeElement& el = mask.elements()[i];

        if (std::abs(el.top() - itemShape.top()) < minFragmentLength) {
            el.adjust(0.0, -minFragmentLength, 0.0, 0.0);
        }
        if (std::abs(itemShape.bottom() - el.bottom()) < minFragmentLength) {
            el.adjust(0.0, 0.0, 0.0, minFragmentLength);
        }
        if (std::abs(el.left() - itemShape.left()) < minFragmentLength) {
            el.adjust(-minFragmentLength, 0.0, 0.0, 0.0);
        }
        if (std::abs(itemShape.right() - el.right()) < minFragmentLength) {
            el.adjust(0.0, 0.0, minFragmentLength, 0.0);
        }

        for (size_t j = i + 1; j < mask.size(); ++j) {
            ShapeElement& otherEl = mask.elements()[j];
            if (intersects(el.left(), el.right(), otherEl.left(), otherEl.right())) {
                bool otherIsBelow = otherEl.y() > el.y();
                double vertClearance = otherIsBelow ? otherEl.top() - el.bottom() : el.top() - otherEl.bottom();
                if (vertClearance < minFragmentLength) {
                    (otherIsBelow ? el : otherEl).adjust(0.0, 0.0, 0.0, minFragmentLength);
                }
            }
            if (intersects(el.top(), el.bottom(), otherEl.top(), el.bottom())) {
                bool otherIsRight = otherEl.x() > el.x();
                double horClearance = otherIsRight ? otherEl.left() - el.right() : el.left() - otherEl.right();
                if (horClearance < minFragmentLength) {
                    (otherIsRight ? el : otherEl).adjust(0.0, 0.0, minFragmentLength, 0.0);
                }
            }
        }
    }
}

std::vector<TextBase*> MaskLayout::collectAllSystemText(const System* system)
{
    TRACEFUNC;

    std::vector<TextBase*> allText;

    for (const MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        const Measure* measure = toMeasure(mb);
        for (staff_idx_t i = 0; i < measure->mstaves().size(); ++i) {
            if (measure->showMeasureNumberOnStaff(i)) {
                if (MeasureNumber* measureNumber = measure->measureNumber(i)) {
                    allText.push_back(measureNumber);
                }
            }
        }
        for (EngravingItem* item : measure->el()) {
            const SysStaff* staff = system ? system->staff(item->staffIdx()) : nullptr;
            const bool staffVisible = staff && staff->show();
            if ((item->isMarker() || item->isJump()) && item->visible() && staffVisible) {
                allText.push_back(toTextBase(item));
            }
        }
        for (const Segment& s : measure->segments()) {
            if (!s.isType(SegmentType::Duration) || !s.enabled()) {
                continue;
            }
            for (EngravingItem* annotation : s.annotations()) {
                const SysStaff* staff = system ? system->staff(annotation->staffIdx()) : nullptr;
                const bool staffVisible = staff && staff->show();
                if (annotation->isTextBase() && annotation->visible() && staffVisible) {
                    allText.push_back(toTextBase(annotation));
                }
            }
            if (!s.isChordRestType()) {
                continue;
            }
            for (EngravingItem* chordRest : s.elist()) {
                if (!chordRest || !system->staff(chordRest->staffIdx())->show()) {
                    continue;
                }
                for (Lyrics* lyr : toChordRest(chordRest)->lyrics()) {
                    if (lyr->visible()) {
                        allText.push_back(lyr);
                    }
                }
            }
        }
    }

    for (SpannerSegment* spannerSegment : system->spannerSegments()) {
        if (!spannerSegment->isTextLineBaseSegment() || !system->staff(spannerSegment->staffIdx())->show()
            || !spannerSegment->getProperty(Pid::VISIBLE).toBool()) {
            continue;
        }
        TextLineBaseSegment* textLineBaseSegment = static_cast<TextLineBaseSegment*>(spannerSegment);
        Text* beginText = textLineBaseSegment->text();
        Text* endText = textLineBaseSegment->endText();
        if (beginText && !beginText->empty()) {
            allText.push_back(beginText);
        }
        if (endText && !endText->empty()) {
            allText.push_back(endText);
        }
    }

    return allText;
}

void MaskLayout::maskTABStringLinesForFrets(StaffLines* staffLines, const LayoutContext& ctx)
{
    staff_idx_t staffIdx = staffLines->staffIdx();
    bool linesThrough = ctx.dom().staff(staffIdx)->staffType(Fraction())->linesThrough();

    PointF staffLinesPos = staffLines->pagePos();

    double padding = ctx.conf().styleAbsolute(Sid::tabFretPadding);

    track_idx_t startTrack = staff2track(staffIdx);
    track_idx_t endTrack = startTrack + VOICES;

    Shape mask;

    auto maskFret = [&mask, linesThrough, padding, staffLinesPos] (Chord* chord) {
        for (Note* note : chord->notes()) {
            if (!note->visible()) {
                continue;
            }
            if (!note->shouldHideFret() && (!linesThrough || note->fretConflict())) {
                Shape noteShape = note->ldata()->bbox();
                noteShape.translate(note->pagePos());

                noteShape.pad(padding);
                mask.add(noteShape.translated(-staffLinesPos));
            }
        }
    };

    const Measure* measure = staffLines->measure();
    for (Segment* seg = measure->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
        for (track_idx_t track = startTrack; track < endTrack; ++track) {
            EngravingItem* el = seg->element(track);
            if (!el || !el->isChord()) {
                continue;
            }
            maskFret(toChord(el));
            for (Chord* grace : toChord(el)->graceNotes()) {
                maskFret(grace);
            }
        }
    }

    if (!linesThrough && measure->parenthesisGroups()) {
        // HACK: Overlapping mask regions which have the same y value and height cause errors
        // Parentheses on single fret marks have the same height as the fret marks
        static const double PAREN_PADDING_EPSILON = 1.0;

        for (const ParenthesisGroup* group : *measure->parenthesisGroups()) {
            if (!group || group->empty()) {
                continue;
            }
            const bool touchesStaff = std::any_of(group->elements().begin(), group->elements().end(),
                                                  [staffIdx](const EngravingItem* el) {
                return el && el->vStaffIdx() == staffIdx;
            });
            if (!touchesStaff) {
                continue;
            }

            for (const Parenthesis* paren : { group->leftParen(), group->rightParen() }) {
                if (!paren || !paren->visible() || paren->ldata()->isSkipDraw() || !paren->ldata()->bbox().isValid()) {
                    continue;
                }
                Shape parenShape = paren->ldata()->bbox().translated(paren->pagePos());
                parenShape.pad(padding);
                parenShape.adjust(0, -PAREN_PADDING_EPSILON, 0, PAREN_PADDING_EPSILON);
                mask.add(parenShape.translated(-staffLinesPos));
            }
        }
    }

    staffLines->mutldata()->setMask(mask);
}

void MaskLayout::computeSlurTieMasks(SlurTieSegment* slurTieSegment, bool maskOverSignatures, bool maskOverMeasureNumbers)
{
    TRACEFUNC;

    Spanner* spanner = slurTieSegment->spanner();
    const EngravingItem* startElement = spanner->startElement();
    const EngravingItem* endElement = spanner->endElement();
    staff_idx_t startStaffIdx = startElement ? startElement->vStaffIdx() : 0;
    staff_idx_t endStaffIdx = endElement ? endElement->vStaffIdx() : spanner->score()->nstaves() - 1;
    if (startStaffIdx > endStaffIdx) {
        std::swap(startStaffIdx, endStaffIdx);
    }

    std::vector<const EngravingItem*> itemsToMaskOver;
    if (maskOverSignatures) {
        collectSignaturesUnderSlurTie(slurTieSegment, startStaffIdx, endStaffIdx, itemsToMaskOver);
    }
    if (maskOverMeasureNumbers) {
        collectMeasureNumbersUnderSlurTie(slurTieSegment, startStaffIdx, endStaffIdx, itemsToMaskOver);
    }

    PointF slurTiePos = slurTieSegment->pagePos();
    Shape slurTieShape = slurTieSegment->shape().translated(slurTiePos);

    const double spatium = slurTieSegment->spatium();
    const double maskPadding = spatium * StyleDef::styleValues[size_t(Sid::keysigLeftMargin)].defaultValue.toDouble() / 2;
    const double horizontalCollisionPadding = maskPadding;
    const double verticalCollisionPadding = spatium * 0.1;

    /* Items at the same tick (e.g. a clef, key and time signature change, and the measure number of the bar they start)
     * are grouped and break the slur/tie only once. Each group gets its own cut, so that a slur/tie spanning several
     * of them is only broken around each one, not across the whole span between them. */
    std::map<Fraction, Shape> groups;

    for (const EngravingItem* item : itemsToMaskOver) {
        PointF itemPos = item->pagePos();
        Shape itemShape = item->shape().translated(itemPos);

        auto addParen = [&itemShape](const Parenthesis* paren) {
            if (paren && paren->visible() && !paren->ldata()->isSkipDraw() && !paren->shape().empty()) {
                itemShape.add(paren->shape().translated(paren->pagePos()));
            }
        };
        if (const ParenthesisGroup* parenGroup = item->elementParenthesisGroup()) {
            addParen(parenGroup->leftParen());
            addParen(parenGroup->rightParen());
        } else {
            addParen(item->leftParen());
            addParen(item->rightParen());
        }

        if (!slurTieShape.bbox().intersects(itemShape.bbox().adjusted(-horizontalCollisionPadding, -verticalCollisionPadding,
                                                                      horizontalCollisionPadding, verticalCollisionPadding))) {
            continue;
        }

        Shape filteredItemShape = createFilteredItemShape(itemShape, slurTieShape, horizontalCollisionPadding, verticalCollisionPadding);
        if (filteredItemShape.empty()) {
            continue;
        }

        // Framed text is masked up to its frame, as barlines are
        const bool isFramedText = item->isTextBase() && toTextBase(item)->hasFrame();
        filteredItemShape.pad(isFramedText ? 0.0 : maskPadding);
        filteredItemShape.translate(-slurTiePos);

        groups[item->tick()].add(filteredItemShape);
    }

    if (const System* sys = slurTieSegment->system()) {
        for (const MeasureBase* mb : sys->measures()) {
            if (!mb || !mb->isMeasure()) {
                continue;
            }
            const Measure* m = toMeasure(mb);
            const ParenthesisGroupList* pGroups = m->parenthesisGroups();
            if (!pGroups) {
                continue;
            }
            for (const ParenthesisGroup* grp : *pGroups) {
                if (!grp || grp->empty()) {
                    continue;
                }
                const EngravingItem* anchor = grp->elements().front();
                if (!anchor || anchor->vStaffIdx() < startStaffIdx || anchor->vStaffIdx() > endStaffIdx) {
                    continue;
                }
                Shape grpParenShape;
                for (const Parenthesis* p : { grp->leftParen(), grp->rightParen() }) {
                    if (p && p->visible() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                        grpParenShape.add(p->shape().translated(p->pagePos()));
                    }
                }
                if (grpParenShape.empty() || !slurTieShape.bbox().intersects(grpParenShape.bbox().adjusted(
                                                                                 -horizontalCollisionPadding, -verticalCollisionPadding,
                                                                                 horizontalCollisionPadding, verticalCollisionPadding))) {
                    continue;
                }
                Shape filtered = createFilteredItemShape(grpParenShape, slurTieShape, horizontalCollisionPadding, verticalCollisionPadding);
                if (!filtered.empty()) {
                    filtered.pad(maskPadding * 0.5);
                    filtered.translate(-slurTiePos);
                    groups[anchor->tick()].add(filtered);
                }
            }
        }
    }

    std::vector<RectF> cuts;
    cuts.reserve(groups.size());
    for (const auto& [tick, groupShape] : groups) {
        cuts.push_back(groupShape.bbox());
    }

    if (cuts.empty()) {
        slurTieSegment->mutldata()->setMask(Shape());
        return;
    }

    slurTieShape.translate(-slurTiePos);

    /* Avoid the slur/tie line being partially masked (i.e. it should always be either fully "cut",
     * or not masked at all, so we extend each cut vertically to encompass the slur/tie's full height): */
    const double maskTop = slurTieShape.top() - maskPadding;
    const double maskHeight = slurTieShape.bottom() + maskPadding - maskTop;

    // Cuts that overlap, or are too close to leave a visible piece of slur/tie between them, are merged into one
    const double minFragmentLength = 0.5 * spatium;
    std::sort(cuts.begin(), cuts.end(), [](const RectF& a, const RectF& b) { return a.left() < b.left(); });

    Shape mask;
    double cutLeft = cuts.front().left();
    double cutRight = cuts.front().right();
    for (size_t i = 1; i < cuts.size(); ++i) {
        if (cuts[i].left() - cutRight < minFragmentLength) {
            cutRight = std::max(cutRight, cuts[i].right());
            continue;
        }
        mask.add(RectF(cutLeft, maskTop, cutRight - cutLeft, maskHeight));
        cutLeft = cuts[i].left();
        cutRight = cuts[i].right();
    }
    mask.add(RectF(cutLeft, maskTop, cutRight - cutLeft, maskHeight));

    slurTieSegment->mutldata()->setMask(mask);
}

void MaskLayout::collectSignaturesUnderSlurTie(const SlurTieSegment* slurTieSegment, staff_idx_t startStaffIdx, staff_idx_t endStaffIdx,
                                               std::vector<const EngravingItem*>& items)
{
    const Spanner* spanner = slurTieSegment->spanner();
    const Segment* startSeg = spanner->startSegment();
    const Segment* endSeg = spanner->endSegment();

    for (const Segment* seg = startSeg; seg && seg != endSeg; seg = seg->next1()) {
        if (!seg->enabled()
            || !seg->isType(SegmentType::KeySigTypes | SegmentType::TimeSigTypes | SegmentType::ClefTypes)
            || seg->system() != slurTieSegment->system()) {
            continue;
        }
        for (staff_idx_t staffIdx = startStaffIdx; staffIdx <= endStaffIdx; ++staffIdx) {
            // Key/Time/Clef-type segments never have elements in any voice other than 0
            if (EngravingItem* item = seg->element(staff2track(staffIdx))) {
                items.push_back(item);
            }
        }
    }
}

void MaskLayout::collectMeasureNumbersUnderSlurTie(const SlurTieSegment* slurTieSegment, staff_idx_t startStaffIdx,
                                                   staff_idx_t endStaffIdx, std::vector<const EngravingItem*>& items)
{
    const Spanner* spanner = slurTieSegment->spanner();

    for (const MeasureBase* mb : slurTieSegment->system()->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        const Measure* measure = toMeasure(mb);
        for (staff_idx_t staffIdx = 0; staffIdx < spanner->score()->nstaves(); ++staffIdx) {
            const MeasureNumber* measureNumber = measure->measureNumber(staffIdx);
            // A system number is drawn over the first visible staff, which may not be its own
            const bool isOwnStaff = staffIdx >= startStaffIdx && staffIdx <= endStaffIdx;
            if (!measureNumber || !(isOwnStaff || measureNumber->systemFlag())
                || !measureNumber->visible() || !measure->showMeasureNumberOnStaff(staffIdx)) {
                continue;
            }
            const staff_idx_t numberStaffIdx = measureNumber->effectiveStaffIdx();
            if (numberStaffIdx >= startStaffIdx && numberStaffIdx <= endStaffIdx) {
                items.push_back(measureNumber);
            }
        }
    }
}

Shape MaskLayout::createFilteredItemShape(const Shape& overlyingItemShape, const Shape& maskedItemShape, const double collisionPadding)
{
    return MaskLayout::createFilteredItemShape(overlyingItemShape, maskedItemShape, collisionPadding, collisionPadding);
}

Shape MaskLayout::createFilteredItemShape(const Shape& overlyingItemShape, const Shape& maskedItemShape,
                                          const double horizontalCollisionPadding, const double verticalCollisionPadding)
{
    Shape filteredItemShape;
    filteredItemShape.elements().reserve(overlyingItemShape.elements().size());
    for (const ShapeElement& el : overlyingItemShape.elements()) {
        Shape padded = el.adjusted(-horizontalCollisionPadding, -verticalCollisionPadding,
                                   horizontalCollisionPadding, verticalCollisionPadding);
        if (maskedItemShape.intersects(padded)) {
            filteredItemShape.add(el);
        }
    }
    return filteredItemShape;
}
