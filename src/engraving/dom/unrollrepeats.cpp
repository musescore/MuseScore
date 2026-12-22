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

/**
 File handling: loading and saving.
 */

#include "style/style.h"
#include "../editing/editexcerpt.h"
#include "../editing/transaction/transaction.h"

#include "barline.h"
#include "chord.h"
#include "engravingitem.h"
#include "excerpt.h"
#include "masterscore.h"
#include "measure.h"
#include "measurebase.h"
#include "note.h"
#include "part.h"
#include "repeatlist.h"
#include "score.h"
#include "segment.h"
#include "tie.h"

#include "log.h"

namespace mu::engraving {
static void removeRepeatMarkings(Score* score)
{
    // remove bar-level repeats
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        m->setRepeatStart(false);
        m->setRepeatEnd(false);
    }

    // remove volta markers
    auto smap = score->spannerMap().map();
    for (auto it = smap.cbegin(); it != smap.cend(); ++it) {
        Spanner* s = (*it).second;
        if (!s || !s->isVolta()) {
            continue;
        }
        score->removeSpanner(s);
    }

    // remove coda/fine labels and jumps
    std::vector<EngravingItem*> elems = score->getChildren(false);
    for (auto e : elems) {
        if (e->isMarker() || e->isJump()) {
            score->deleteItem(e);
        } else if (e->isBarLine()) {
            toBarLine(e)->setBarLineType(BarLineType::NORMAL);
        }
    }

    // set the last bar line to end symbol
    score->lastMeasure()->setEndBarLineType(BarLineType::END, false);
    Segment* last = score->lastMeasure()->segments().last();
    if (last->segmentType() == SegmentType::EndBarLine) {
        auto els = last->elist();
        for (size_t i = 0; i < els.size(); i++) {
            if (!els[i]) {
                continue;
            }
            toBarLine(els[i])->setBarLineType(BarLineType::END);
        }
    }
}

//---------------------------------------------------------
//   resolvePlayOnPasses
//    The unrolled score has no repeats, so the pass restrictions of
//    its notes can't be evaluated there anymore. Resolve them instead:
//    a note that is not played on the pass it was copied for is marked
//    as not played, and the restriction is removed. Ties between such a
//    note and a played one are removed, so the played one sounds by itself.
//    The music from `fromTick` on is a copy of the repeat segment
//    starting at `segmentUtick`.
//---------------------------------------------------------

static void resolvePlayOnPasses(Score* unrolled, const Fraction& fromTick, const RepeatList& repeats, int segmentUtick)
{
    std::vector<Note*> mutedNotes;

    auto resolveChord = [&mutedNotes](const Chord* chord, int pass) {
        for (Note* note : chord->notes()) {
            if (note->playOnPasses().empty()) {
                continue;
            }

            if (!note->playsOnPass(pass)) {
                note->setPlay(false);
                mutedNotes.push_back(note);
            }

            note->setPlayOnPasses({});
        }
    };

    // Positions are matched by tick, not by counting measures: a multimeasure rest is a single
    // measure in the repeat list, and measures may have been joined when the segment was appended
    for (const Measure* measure = unrolled->tick2measure(fromTick); measure; measure = measure->nextMeasure()) {
        for (const Segment* seg = measure->first(SegmentType::ChordRest); seg; seg = seg->next(SegmentType::ChordRest)) {
            if (seg->tick() < fromTick) {
                continue;
            }

            const int pass = repeats.passNumberAtUtick(segmentUtick + (seg->tick() - fromTick).ticks());

            for (const EngravingItem* item : seg->elist()) {
                if (!item || !item->isChord()) {
                    continue;
                }

                const Chord* chord = toChord(item);
                resolveChord(chord, pass);

                for (const Chord* graceChord : chord->graceNotes()) {
                    resolveChord(graceChord, pass);
                }
            }
        }
    }

    for (const Note* note : mutedNotes) {
        for (Tie* tie : { note->tieFor(), note->tieBack() }) {
            if (!tie || tie->isPartialTie() || !tie->startNote() || !tie->endNote()) {
                continue;
            }

            // A copied tie that leaves its repeat segment still points to the end note in the original
            // score. Detach it first, so that removing the copy doesn't modify the original
            const bool leavesSegment = tie->endNote()->score() != unrolled;
            if (leavesSegment) {
                tie->setEndNote(nullptr);
            }

            // The note itself is muted, so the last part is true if the other one is played
            if (leavesSegment || tie->startNote()->play() || tie->endNote()->play()) {
                unrolled->removeElement(tie);
                delete tie;
            }
        }
    }
}

//---------------------------------------------------------
//   createExcerpts
//    re-create all the excerpts once the master score
//    has been unrolled
//---------------------------------------------------------

static void createExcerpts(MasterScore* cs, const std::vector<Excerpt*>& excerpts)
{
    // borrowed from musescore.cpp endsWith(".pdf")
    for (Excerpt* e : excerpts) {
        Score* nscore = e->masterScore()->createScore();
        e->setExcerptScore(nscore);
        nscore->style().set(Sid::createMultiMeasureRests, true);
        cs->transactionManager()->transaction(TranslatableString("undoableAction", "Create parts"), [&](auto& tx) {
            tx.push(new AddExcerpt(e));
            Excerpt::createExcerpt(e);

            // borrowed from excerptsdialog.cpp
            // a new excerpt is created in AddExcerpt, make sure the parts are filed
            for (Excerpt* ee : e->masterScore()->excerpts()) {
                if (ee->excerptScore() == nscore && ee != e) {
                    ee->parts().clear();
                    ee->parts().insert(ee->parts().end(), e->parts().begin(), e->parts().end());
                }
            }
        });
    }
}

//---------------------------------------------------------
//   unrollRepeats
//    unroll all the repeats
//---------------------------------------------------------

MasterScore* MasterScore::unrollRepeats()
{
    MasterScore* original = this;

    // create a copy of the original score to play with
    MasterScore* score = original->clone();

    // if no repeats, just return the score as-is
    const RepeatList& expandedRepeats = original->expandedRepeatList();
    if (expandedRepeats.size() == 1) {
        return score;
    }

    // remove excerpts for now (they are re-created after unrolling master score)
    std::vector<Excerpt*> excerpts;
    excerpts.reserve(score->excerpts().size());
    for (Excerpt* e : score->excerpts()) {
        excerpts.push_back(new Excerpt(*e, false));
        score->masterScore()->deleteExcerpt(e);
    }

    // follow along with the repeatList
    bool first = true;
    for (const RepeatSegment* rs: expandedRepeats) {
        Fraction startTick = Fraction::fromTicks(rs->tick);
        Fraction endTick   = Fraction::fromTicks(rs->endTick());

        // the position in the unrolled score where this segment starts
        const Fraction unrolledStartTick = first ? Fraction(0, 1) : score->last()->endTick();

        // first segment left from clone, everything past that removed
        if (first) {
            if (endTick <= score->lastMeasure()->tick()) {     // check if we actually need to remove any measures
                score->deleteMeasures(score->tick2measure(endTick), score->lastMeasure());
            }
            first = false;
        } else {  // just append this section from the original to the new score
            score->appendMeasuresFromScore(original, startTick, endTick);
        }

        resolvePlayOnPasses(score, unrolledStartTick, expandedRepeats, rs->utick);
    }

    removeRepeatMarkings(score);

    score->updateTicksAndTimeSigMap();

    score->setLayoutAll();
    score->doLayout();

    // re-create excerpt parts
    if (!excerpts.empty()) {
        createExcerpts(score, excerpts);
    }

    return score;
}
}
