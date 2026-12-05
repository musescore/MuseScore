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

#include "editbarline.h"

#include "../dom/barline.h"
#include "../dom/factory.h"
#include "../dom/masterscore.h"
#include "../dom/measure.h"
#include "../dom/segment.h"
#include "../dom/staff.h"

#include "addremoveelement.h"
#include "editerror.h"
#include "editproperty.h"
#include "transaction/transaction.h"

using namespace mu::engraving;

void EditBarLine::undoChangeBarLineType(Transaction& tx, Score* score, BarLine* bl, BarLineType barType, bool allStaves,
                                        bool replace)
{
    if (barType == bl->barLineType()) {
        return;
    }

    Measure* m = bl->measure();
    if (!m) {
        return;
    }

    bool keepStartRepeat = false;

    if (barType == BarLineType::START_REPEAT && bl->segment()->segmentType() != SegmentType::BeginBarLine) {
        m = m->nextMeasure();
        if (!m) {  // we were in last measure
            return;
        }
    } else if (bl->barLineType() == BarLineType::START_REPEAT) {
        if (m->system() && m->isFirstInSystem()) {
            if (barType != BarLineType::END_REPEAT) {
                for (Score* lscore : m->score()->scoreList()) {
                    Measure* lmeasure = lscore->tick2measure(m->tick());
                    if (lmeasure) {
                        lmeasure->undoChangeProperty(Pid::REPEAT_START, false);
                    }
                }
            }
            return;
        }

        m = m->prevMeasureMM();
        if (!m) {
            return;
        }

        bl = const_cast<BarLine*>(m->endBarLine());
        if (!bl) {
            return;
        }

        if (barType == BarLineType::END_REPEAT) {
            keepStartRepeat = true;
        }
    }

    // when setting barline type on mmrest, set for underlying measure (and linked staves)
    // createMMRest will then set for the mmrest directly
    Measure* m2 = m->isMMRest() ? m->mmRestLast() : m;

    switch (barType) {
    case BarLineType::END:
    case BarLineType::NORMAL:
    case BarLineType::DOUBLE:
    case BarLineType::BROKEN:
    case BarLineType::DOTTED:
    case BarLineType::REVERSE_END:
    case BarLineType::HEAVY:
    case BarLineType::DOUBLE_HEAVY: {
        if (m->nextMeasureMM() && m->nextMeasureMM()->system() && m->nextMeasureMM()->isFirstInSystem()) {
            keepStartRepeat = true;
        }

        Segment* segment = bl->segment();
        SegmentType segmentType = segment->segmentType();

        if (segmentType == SegmentType::EndBarLine) {
            bool generated = false;
            if (bl->barLineType() == barType) {
                generated = bl->generated();                // no change: keep current status
            } else if (!bl->generated() && (barType == BarLineType::NORMAL)) {
                generated = true;                           // currently non-generated, changing to normal: assume generated
            }
            if (allStaves) {
                // use all staves of master score; we will take care of parts in loop through linked staves below
                Score* mScore = bl->masterScore();
                if (mScore->style().styleB(Sid::createMultiMeasureRests)) {
                    m2 = mScore->tick2measureMM(m2->tick());
                    if (!m2) {
                        return;
                    }
                    segment = m2->undoGetSegment(segment->segmentType(), segment->tick());
                    m2 = m2->isMMRest() ? m2->mmRestLast() : m2;
                    if (!m2) {
                        return;
                    }
                } else {
                    m2 = mScore->tick2measure(m2->tick());
                    if (!m2) {
                        return;
                    }
                    segment = m2->undoGetSegment(segment->segmentType(), segment->tick());
                }
            }
            const std::vector<EngravingItem*>& elist = allStaves ? segment->elist() : std::vector<EngravingItem*> { bl };
            for (EngravingItem* e : elist) {
                if (!e || !e->staff() || !e->isBarLine()) {
                    continue;
                }

                // handle linked staves/parts:
                // barlines themselves are not necessarily linked,
                // so use staffList to find linked staves
                BarLine* sbl = toBarLine(e);
                for (Staff* lstaff : sbl->staff()->staffList()) {
                    Score* lscore = lstaff->score();
                    track_idx_t ltrack = lstaff->idx() * VOICES;

                    // handle mmrests:
                    // set the barline on the underlying measure
                    // this will copied to the mmrest during layout, in createMMRest
                    Measure* lmeasure = lscore->tick2measure(m2->tick());
                    if (!lmeasure) {
                        continue;
                    }

                    lmeasure->undoChangeProperty(Pid::REPEAT_END, false);

                    Measure* nextMeasure = lmeasure->nextMeasure();
                    if (nextMeasure && !keepStartRepeat) {
                        nextMeasure->undoChangeProperty(Pid::REPEAT_START, false);
                    }
                    Segment* lsegment = lmeasure->undoGetSegmentR(SegmentType::EndBarLine, lmeasure->ticks());
                    BarLine* lbl = toBarLine(lsegment->element(ltrack));
                    if (!lbl) {
                        lbl = Factory::createBarLine(lsegment);
                        lbl->setTrack(ltrack);
                        lbl->setSpanStaff(lstaff->barLineSpan());
                        lbl->setSpanFrom(lstaff->barLineFrom());
                        lbl->setSpanTo(lstaff->barLineTo());
                        lbl->setBarLineType(barType);
                        lbl->setGenerated(generated);
                        lscore->addElement(lbl);
                        if (!generated) {
                            lbl->linkTo(sbl);
                        }
                    } else {
                        tx.push(new ChangeProperty(lbl, Pid::GENERATED, generated, PropertyFlags::NOSTYLE));
                        tx.push(new ChangeProperty(lbl, Pid::BARLINE_TYPE, PropertyValue::fromValue(barType), PropertyFlags::NOSTYLE));
                        // set generated flag before and after so it sticks on type change and also works on undo/redo
                        tx.push(new ChangeProperty(lbl, Pid::GENERATED, generated, PropertyFlags::NOSTYLE));
                        if (lbl != sbl && !generated && !lbl->links()) {
                            tx.push(new Link(lbl, sbl));
                        } else if (lbl != sbl && generated && lbl->isLinked(sbl)) {
                            tx.push(new Unlink(lbl));
                            while (EngravingItem* linkedOnCoveringMMRest = sbl->findLinkedInScore(lscore)) {
                                // Edge case: an additional link of this barline exists on the covering mmRest of lbl's measure
                                tx.push(new Unlink(linkedOnCoveringMMRest));
                                lscore->doUndoRemoveElement(linkedOnCoveringMMRest);
                            }
                        }
                    }
                }
            }
        } else if (segmentType == SegmentType::BeginBarLine) {
            for (Score* lscore : m2->score()->scoreList()) {
                Measure* lmeasure = lscore->tick2measure(m2->tick());
                Segment* segment1 = lmeasure->undoGetSegmentR(SegmentType::BeginBarLine, Fraction(0, 1));
                for (EngravingItem* e : segment1->elist()) {
                    if (e) {
                        tx.push(new ChangeProperty(e, Pid::GENERATED, false, PropertyFlags::NOSTYLE));
                        tx.push(new ChangeProperty(e, Pid::BARLINE_TYPE, PropertyValue::fromValue(barType), PropertyFlags::NOSTYLE));
                        // set generated flag before and after so it sticks on type change and also works on undo/redo
                        tx.push(new ChangeProperty(e, Pid::GENERATED, false, PropertyFlags::NOSTYLE));
                    }
                }
            }
        }
    }
    break;
    case BarLineType::START_REPEAT: {
        for (size_t staffIdx = 0; staffIdx < m2->score()->nstaves(); ++staffIdx) {
            if (m2->isMeasureRepeatGroupWithPrevM(staffIdx)) {
                tx.fail(EditError::CANNOT_SPLIT_MEASURE_REPEAT);
                return;
            }
        }
        for (Score* lscore : m2->score()->scoreList()) {
            Measure* lmeasure = lscore->tick2measure(m2->tick());
            if (lmeasure) {
                lmeasure->undoChangeProperty(Pid::REPEAT_START, true);
                lmeasure = lmeasure->prevMeasure();
                if (lmeasure && replace) {
                    lmeasure->undoChangeProperty(Pid::REPEAT_END, false);
                }
            }
        }
    }
    break;
    case BarLineType::END_REPEAT: {
        for (size_t staffIdx = 0; staffIdx < m2->score()->nstaves(); ++staffIdx) {
            if (m2->isMeasureRepeatGroupWithNextM(staffIdx)) {
                tx.fail(EditError::CANNOT_SPLIT_MEASURE_REPEAT);
                return;
            }
        }
        for (Score* lscore : m2->score()->scoreList()) {
            Measure* lmeasure = lscore->tick2measure(m2->tick());
            if (lmeasure) {
                lmeasure->undoChangeProperty(Pid::REPEAT_END, true);
                lmeasure = lmeasure->nextMeasure();
                if (lmeasure && replace) {
                    lmeasure->undoChangeProperty(Pid::REPEAT_START, false);
                }
            }
        }
    }
    break;
    case BarLineType::END_START_REPEAT: {
        for (size_t staffIdx = 0; staffIdx < m2->score()->nstaves(); ++staffIdx) {
            if (m2->isMeasureRepeatGroupWithNextM(staffIdx)) {
                tx.fail(EditError::CANNOT_SPLIT_MEASURE_REPEAT);
                return;
            }
        }
        for (Score* lscore : m2->score()->scoreList()) {
            Measure* lmeasure = lscore->tick2measure(m2->tick());
            if (lmeasure) {
                lmeasure->undoChangeProperty(Pid::REPEAT_END, true);
                lmeasure = lmeasure->nextMeasure();
                if (lmeasure) {
                    lmeasure->undoChangeProperty(Pid::REPEAT_START, true);
                }
            }
        }
    }
    break;
    }

    score->undoUpdatePlayCountText(m);
}
