/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "measurewrite.h"

#include "dom/measure.h"
#include "dom/measurenumber.h"
#include "dom/mmrestrange.h"
#include "dom/spacer.h"
#include "dom/textlinebase.h"

#include "types/typesconv.h"
#include "twrite.h"

using namespace mu::engraving;
using namespace mu::engraving::write;

void MeasureWrite::writeMeasure(const Measure* measure, XmlWriter& xml, WriteContext& ctx,
                                staff_idx_t staff,
                                bool writeSystemElements,
                                bool forceTimeSig)
{
    if (MScore::debugMode) {
        const int mno = measure->measureNumber() + 1;
        xml.comment(String(u"Measure %1").arg(mno));
    }
    if (measure->ticks() != measure->timesig()) {
        // this is an irregular measure
        xml.startElement(measure, { { "len", measure->ticks().toString() } });
    } else {
        xml.startElement(measure);
    }

    ctx.setCurTick(measure->tick());
    ctx.setCurTrack(staff * VOICES);

    if (measure->mmRestCount() > 0) {
        xml.tag("multiMeasureRest", measure->mmRestCount());
    }
    if (writeSystemElements) {
        TWrite::writeItemEid(measure, xml);

        if (measure->isMMRest()) {
            Measure* lastMeasure = measure->mmRestLast();
            EID eidOfLastMeasure = lastMeasure->eid();
            if (!eidOfLastMeasure.isValid()) {
                eidOfLastMeasure = lastMeasure->assignNewEID();
            }
            xml.tag("mmRestLast", eidOfLastMeasure.toStdString());
        }

        if (measure->repeatStart()) {
            xml.tag("startRepeat");
        }
        if (measure->repeatEnd()) {
            xml.tag("endRepeat", measure->repeatCount());
        }
        TWrite::writeProperty(measure, xml, Pid::EXCLUDE_FROM_NUMBERING);
        TWrite::writeProperty(measure, xml, Pid::BREAK_MMR);
        TWrite::writeProperty(measure, xml, Pid::USER_STRETCH);
        TWrite::writeProperty(measure, xml, Pid::MEASURE_NUMBER_OFFSET);
        TWrite::writeProperty(measure, xml, Pid::MEASURE_NUMBER_MODE);
    }
    MStaff* mstaff = measure->mstaves()[staff];
    if (mstaff->measureNumber() && !mstaff->measureNumber()->generated()) {
        TWrite::write(mstaff->measureNumber(), xml, ctx);
    }

    if (mstaff->mmRangeText() && !mstaff->mmRangeText()->generated()) {
        TWrite::write(mstaff->mmRangeText(), xml, ctx);
    }

    if (mstaff->vspacerUp()) {
        xml.tag("vspacerUp", mstaff->vspacerUp()->gap().val());
    }
    if (mstaff->vspacerDown()) {
        if (mstaff->vspacerDown()->spacerType() == SpacerType::FIXED) {
            xml.tag("vspacerFixed", mstaff->vspacerDown()->gap().val());
        } else {
            xml.tag("vspacerDown", mstaff->vspacerDown()->gap().val());
        }
    }
    if (!mstaff->visible()) {
        xml.tag("visible", mstaff->visible());
    }
    if (mstaff->stemless()) {
        xml.tag("stemless", mstaff->stemless());
    }
    if (mstaff->hideIfEmpty() != AutoOnOff::AUTO) {
        xml.tag("hideIfEmpty", TConv::toXml(mstaff->hideIfEmpty()));
    }
    if (mstaff->measureRepeatCount()) {
        xml.tag("measureRepeatCount", mstaff->measureRepeatCount());
    }

    track_idx_t strack = staff * VOICES;
    track_idx_t etrack = strack + VOICES;
    for (const EngravingItem* e : measure->el()) {
        if (e->generated()) {
            continue;
        }

        bool writeSystem = writeSystemElements;
        if (e->systemFlag()) {
            ElementType et = e->type();
            if ((et == ElementType::REHEARSAL_MARK)
                || (et == ElementType::SYSTEM_TEXT)
                || (et == ElementType::TRIPLET_FEEL)
                || (et == ElementType::PLAYTECH_ANNOTATION)
                || (et == ElementType::JUMP)
                || (et == ElementType::MARKER)
                || (et == ElementType::TEMPO_TEXT)
                || isSystemTextLine(e)) {
                writeSystem = (e->staffIdx() == staff); // always show these on appropriate staves
            }
        }

        if (e->staffIdx() != staff) {
            if (!e->systemFlag() || (e->systemFlag() && !writeSystem)) {
                continue;
            }
        }

        TWrite::writeItem(e, xml, ctx);
    }
    assert(measure->first());
    assert(measure->last());
    if (measure->first() && measure->last()) {
        TWrite::writeSegments(xml, ctx, strack, etrack, segmentsToWrite(measure), writeSystemElements, forceTimeSig);
    }
    TWrite::writeParenGroups(measure, xml, ctx, staff);

    xml.endElement();
}

std::vector<Segment*> MeasureWrite::segmentsToWrite(const Measure* measure)
{
    /* Layout moves the time signature at the start of an MM rest from its first underlying measure onto the MM rest.
     * During writing, the MM rest is written after that measure, and the reader needs the time signature before the measure's
     * contents to get its length right, so we write the signature in the underlying measure instead of the MM. */

    auto startTimeSigSegment = [](const Measure* mmRest) {
        return mmRest->findSegmentR(SegmentType::TimeSig, Fraction(0, 1));
    };

    const Segment* segToSkip = nullptr;
    Segment* segToInsert = nullptr;
    if (measure->isMMRest()) {
        segToSkip = startTimeSigSegment(measure);
    } else if (measure->mmRest()) {
        segToInsert = startTimeSigSegment(measure->mmRest());
    }

    std::vector<Segment*> segments;
    for (Segment* s = measure->first(); s; s = s->next()) {
        // insert it where the measure would place it if it had this segment itself
        if (segToInsert && (s->rtick().isNotZero() || segToInsert->goesBefore(s))) {
            segments.push_back(segToInsert);
            segToInsert = nullptr;
        }
        if (s != segToSkip) {
            segments.push_back(s);
        }
    }
    if (segToInsert) {
        segments.push_back(segToInsert);
    }

    return segments;
}
