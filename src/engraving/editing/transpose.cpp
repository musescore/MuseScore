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

#include "transpose.h"

#include "iengravingconfiguration.h" // IWYU pragma: keep

#include "../dom/factory.h"
#include "../dom/fret.h"
#include "../dom/harmony.h"
#include "../dom/keysig.h"
#include "../dom/linkedobjects.h"
#include "../dom/measure.h"
#include "../dom/note.h"
#include "../dom/part.h"
#include "../dom/segment.h"
#include "../dom/staff.h"
#include "../dom/utils.h"
#include "../dom/utils.h"

#include "editenharmonicspelling.h"
#include "editfretboarddiagram.h"
#include "editerror.h"
#include "editkeysig.h"
#include "transaction/transaction.h"

using namespace mu::engraving;

static muse::Ret transposeResult(bool allNotesTransposed, bool fretDiagramsCleared)
{
    if (!allNotesTransposed) {
        // The transaction is not rolled back, so the fret diagrams stay cleared
        return fretDiagramsCleared ? make_ret(EditError::TRANSPOSE_NO_FRET_DIAGRAM)
               : muse::make_ret(muse::Ret::Code::UnknownError);
    }

    return fretDiagramsCleared ? make_ok_with_warning(EditError::TRANSPOSE_NO_FRET_DIAGRAM) : muse::make_ok();
}

muse::Ret Transpose::transpose(Transaction& tx, Score* score, TransposeMode mode, TransposeDirection direction, Key trKey,
                               int transposeInterval, bool trKeys, bool transposeChordNames, bool useDoubleSharpsFlats)
{
    const Selection& selection = score->selection();
    bool result = true;
    bool fretDiagramsCleared = false;
    bool rangeSelection = selection.isRange();
    staff_idx_t startStaffIdx   = 0;
    staff_idx_t endStaffIdx     = 0;
    Fraction startTick  = Fraction(0, 1);
    if (rangeSelection) {
        startStaffIdx = selection.staffStart();
        endStaffIdx   = selection.staffEnd();
        startTick     = selection.tickStart();
    }

    Staff* st = score->staff(startStaffIdx);

    Interval interval;
    if (mode != TransposeMode::DIATONICALLY) {
        if (mode == TransposeMode::TO_KEY) {
            // calculate interval from "transpose to key"
            // find the key of the first pitched staff
            Key key = Key::C;
            for (staff_idx_t i = startStaffIdx; i < endStaffIdx; ++i) {
                Staff* s = score->staff(i);
                if (s->isPitchedStaff(startTick)) {
                    key = s->concertKey(startTick);
                    // remember this staff to use as basis in transposing key signatures
                    st = s;
                    break;
                }
            }
            if (key != trKey) {
                interval = keydiff2Interval(key, trKey, direction);
            } else {          //same key, which direction?
                if (direction == TransposeDirection::UP) {
                    interval = Interval(7, 12);
                } else if (direction == TransposeDirection::DOWN) {
                    interval = Interval(-7, -12);
                } else {      //don't do anything for same key and closest direction
                    return muse::make_ok();
                }
            }
        } else {
            interval = Interval::allIntervals[transposeInterval];
            if (direction == TransposeDirection::DOWN) {
                interval.flip();
            }
        }

        if (!rangeSelection) {
            trKeys = false;
        }
        bool fullOctave = interval.chromatic % PITCH_DELTA_OCTAVE == 0 && interval.diatonic % STEP_DELTA_OCTAVE == 0;
        if (fullOctave && (mode != TransposeMode::TO_KEY)) {
            trKeys = false;
            transposeChordNames = false;
        }
    } else {  // diatonic transposition
        if (direction == TransposeDirection::DOWN) {
            transposeInterval *= -1;
        }
    }

    if (selection.isList()) {
        const std::list<EngravingItem*>& selectionList = selection.uniqueElements();
        for (EngravingItem* e : selectionList) {
            if (!e->staff() || e->staff()->staffType(e->tick())->group() == StaffGroup::PERCUSSION) {
                continue;
            }
            if (e->staff()->primaryStaff() && e->staff()->primaryStaff()->staffType(Fraction(0, 1))->group() == StaffGroup::PERCUSSION) {
                continue;
            }
            if (e->isNote()) {
                Note* note = toNote(e);
                if (!transposeNote(note, mode, transposeInterval, trKeys, useDoubleSharpsFlats, interval)) {
                    result = false;
                }
            } else if (e->isHarmony() && transposeChordNames) {
                EngravingObject* parent = e->parent();
                if (parent && parent->isFretDiagram()) {
                    if (std::find(selectionList.begin(), selectionList.end(), parent) != selectionList.end()) {
                        continue;
                    }

                    FretDiagram* fd = toFretDiagram(parent);
                    if (!transposeFretDiagram(tx, toFretDiagram(fd), score, interval, mode, transposeInterval, trKeys,
                                              useDoubleSharpsFlats)) {
                        fretDiagramsCleared = true;
                    }
                } else {
                    transposeHarmony(tx, toHarmony(e), score, interval, mode, transposeInterval, trKeys, useDoubleSharpsFlats);
                }
            } else if (e->isFretDiagram() && transposeChordNames) {
                if (!transposeFretDiagram(tx, toFretDiagram(e), score, interval, mode, transposeInterval, trKeys, useDoubleSharpsFlats)) {
                    fretDiagramsCleared = true;
                }
            } else if (e->isKeySig() && mode != TransposeMode::DIATONICALLY && trKeys) {
                // TODO: this currently is disabled in dialog
                // if we enabled it, then it will need work
                // probably the code should look more like the range selection code
                KeySig* ks     = toKeySig(e);
                if (!ks->isAtonal()) {
                    Key key        = st->key(ks->tick());
                    Key cKey       = st->concertKey(ks->tick());
                    KeySigEvent ke = ks->keySigEvent();
                    ke.setConcertKey(cKey);
                    ke.setKey(key);
                    tx.push(new ChangeKeySig(ks, ke, ks->showCourtesy()));
                }
            }
        }
    }

    //--------------------------
    // process range selection
    //--------------------------

    std::vector<Staff*> sl;
    for (staff_idx_t staffIdx = selection.staffStart(); staffIdx < selection.staffEnd(); ++staffIdx) {
        Staff* s = score->staff(staffIdx);
        if (s->staffType(Fraction(0, 1))->group() == StaffGroup::PERCUSSION) {        // ignore percussion staff
            continue;
        }
        if (s->primaryStaff() && s->primaryStaff()->staffType(Fraction(0, 1))->group() == StaffGroup::PERCUSSION) {
            continue;
        }
        if (muse::contains(sl, s)) {
            continue;
        }
        bool alreadyThere = false;
        for (Staff* s2 : sl) {
            if (s2 == s || (s2->links() && s2->links()->contains(s))) {
                alreadyThere = true;
                break;
            }
        }
        if (!alreadyThere) {
            sl.push_back(s);
        }
    }
    std::vector<track_idx_t> tracks;
    for (Staff* s : sl) {
        track_idx_t idx = s->idx() * VOICES;
        for (voice_idx_t i = 0; i < VOICES; ++i) {
            if (score->selectionFilter().canSelectVoice(i)) {
                tracks.push_back(idx + i);
            }
        }
    }

    Segment* s1 = selection.startSegment();
    if (!s1) {
        return transposeResult(result, fretDiagramsCleared);
    }
    // if range start on mmRest, get the actual segment instead
    if (s1->measure()->isMMRest()) {
        s1 = score->tick2segment(s1->tick(), true, s1->segmentType(), false);
    }
    // if range starts with first CR of measure
    // then start looping from very beginning of measure
    // so we include key signature and can transpose that if requested
    if (s1->rtick().isZero()) {
        s1 = s1->measure()->first();
    }
    Segment* s2 = selection.endSegment();
    for (Segment* segment = s1; segment && segment != s2; segment = segment->next1()) {
        if (!segment->enabled()) {
            continue;
        }
        for (track_idx_t track : tracks) {
            if (score->staff(track / VOICES)->staffType(s1->tick())->group() == StaffGroup::PERCUSSION) {
                continue;
            }
            EngravingItem* e = segment->element(track);
            if (!e) {
                continue;
            }

            if (e->isChord()) {
                Chord* chord = toChord(e);
                const std::vector<Note*> nl = chord->notes();
                for (size_t noteIdx = 0; noteIdx < nl.size(); ++noteIdx) {
                    if (!score->selectionFilter().canSelectNoteIdx(noteIdx, nl.size(), selection.rangeContainsMultiNoteChords())) {
                        continue;
                    }
                    Note* note = nl.at(noteIdx);
                    if (!transposeNote(note, mode, transposeInterval, trKeys, useDoubleSharpsFlats, interval)) {
                        result = false;
                    }
                }
                for (Chord* g : chord->graceNotes()) {
                    for (Note* n : g->notes()) {
                        if (!transposeNote(n, mode, transposeInterval, trKeys, useDoubleSharpsFlats, interval)) {
                            result = false;
                        }
                    }
                }
            } else if (e->isKeySig() && trKeys && mode != TransposeMode::DIATONICALLY) {
                KeySig* ks = toKeySig(e);
                Fraction tick = segment->tick();
                bool startKey = tick == s1->tick() && !isFirstSystemKeySig(ks);
                bool addKey = ks->isChange();
                if ((startKey || addKey) && !ks->isAtonal()) {
                    Staff* staff = ks->staff();
                    Key oKey = ks->concertKey();
                    Key nKey = transposeKey(oKey, interval);
                    KeySigEvent ke = ks->keySigEvent();
                    // don't transpose instrument change KS, was automagically translated when precedent KS was changed
                    if (!ke.forInstrumentChange() || startKey) {
                        ke.setConcertKey(nKey);
                    }
                    // undoChangeKey handles linked staves/parts and generating new keysigs as needed
                    // it always sets the keysig non-generated
                    // so only call it when needed
                    EditKeySig::undoChangeKeySig(tx, score, staff, tick, ke);
                }
            }
        }
        if (transposeChordNames
            && (score->selectionFilter().isFiltered(ElementsSelectionFilterTypes::CHORD_SYMBOL)
                || score->selectionFilter().isFiltered(ElementsSelectionFilterTypes::FRET_DIAGRAM))) {
            for (EngravingItem* e : segment->annotations()) {
                if ((!e->isHarmony() && !e->isFretDiagram()) || (!muse::contains(tracks, e->track()))) {
                    continue;
                }

                if (e->isHarmony()) {
                    transposeHarmony(tx, toHarmony(e), score, interval, mode, transposeInterval, trKeys, useDoubleSharpsFlats);
                }

                if (e->isFretDiagram()) {
                    if (!transposeFretDiagram(tx, toFretDiagram(e), score, interval, mode, transposeInterval, trKeys,
                                              useDoubleSharpsFlats)) {
                        fretDiagramsCleared = true;
                    }
                }
            }
        }
    }
    //
    // create missing key signatures
    //
    if (trKeys && (mode != TransposeMode::DIATONICALLY) && (s1->tick() == Fraction(0, 1))) {
        for (track_idx_t track : tracks) {
            if (track % VOICES) {
                continue;
            }
            Segment* seg = score->firstMeasure()->undoGetSegmentR(SegmentType::KeySig, Fraction(0, 1));
            KeySig* ks = toKeySig(seg->element(track));
            if (!ks) {
                ks = Factory::createKeySig(seg);
                ks->setTrack(track);
                Key nKey = transposeKey(Key::C, interval);
                ks->setKey(nKey);
                score->undoAddElement(ks);
            }
        }
    }
    return transposeResult(result, fretDiagramsCleared);
}

//---------------------------------------------------------
//   transposeKeys
//    key -   -7(Cb) - +7(C#)
//---------------------------------------------------------

void Transpose::transposeKeys(Transaction& tx, Score* score, staff_idx_t staffStart, staff_idx_t staffEnd, const Fraction& ts,
                              const Fraction& tickEnd,
                              bool flip)
{
    Fraction tickStart(ts);
    if (tickStart < Fraction(0, 1)) {            // -1 and 0 are valid values to indicate start of score
        tickStart = Fraction(0, 1);
    }
    for (staff_idx_t staffIdx = staffStart; staffIdx < staffEnd; ++staffIdx) {
        Staff* st = score->staff(staffIdx);
        if (st->staffType(tickStart)->group() == StaffGroup::PERCUSSION) {
            continue;
        }

        bool createKey = tickStart.isZero();
        for (Segment* s = score->firstSegment(SegmentType::KeySig); s; s = s->next1(SegmentType::KeySig)) {
            if (!s->enabled() || s->tick() < tickStart) {
                continue;
            }
            if (tickEnd != Fraction(-1, 1) && s->tick() >= tickEnd) {
                break;
            }
            KeySig* ks = toKeySig(s->element(staffIdx * VOICES));
            if (!ks || ks->generated()) {
                continue;
            }
            Part* part = st->originPart(s->tick());
            if (!ks->isAtonal()) {
                Interval v = part->instrument(s->tick())->transpose();
                KeySigEvent ke = st->keySigEvent(s->tick());
                PreferSharpFlat pref = part->preferSharpFlat();
                Key nKey = ke.concertKey();
                if (flip && !v.isZero()) {
                    v.flip();
                    nKey = transposeKey(ke.concertKey(), v, pref);
                }

                ke.setKey(nKey);
                tx.push(new ChangeKeySig(ks, ke, ks->showCourtesy()));
            }
            if (s->tick().isZero()) {
                createKey = false;
            }
        }
        if (createKey && score->firstMeasure()) {
            Segment* seg = score->firstMeasure()->undoGetSegmentR(SegmentType::KeySig, Fraction(0, 1));
            seg->setHeader(true);
            KeySig* ks = Factory::createKeySig(seg);
            ks->setTrack(staffIdx * VOICES);
            Interval v = ks->originPart()->instrument()->transpose();
            Key cKey = Key::C;
            Key nKey = cKey;
            if (flip) {
                if (!v.isZero()) {
                    v.flip();
                    nKey = transposeKey(Key::C, v, ks->originPart()->preferSharpFlat());
                }
            } else {
                cKey = transposeKey(Key::C, v);
                nKey = cKey;
            }
            ks->setKey(cKey, nKey);
            score->undoAddElement(ks);
        }
    }
}

//---------------------------------------------------------
//   transposeSemitone
//---------------------------------------------------------

muse::Ret Transpose::transposeSemitone(Transaction& tx, Score* score, int step)
{
    if (step == 0) {
        return muse::make_ok();
    }

    TransposeDirection dir = step > 0 ? TransposeDirection::UP : TransposeDirection::DOWN;

    const muse::Ret ret = transpose(tx, score, TransposeMode::BY_INTERVAL, dir, Key::C, 1, true, true, false);
    if (!ret) {
        LOGD("Score::transposeSemitone: failed");
    } else {
        score->setSelectionChanged(true);
    }
    return ret;
}

//---------------------------------------------------------
//   transposeDiatonicAlterations
//---------------------------------------------------------
muse::Ret Transpose::transposeDiatonicAlterations(Transaction& tx, Score* score, TransposeDirection direction)
{
    // Transpose current selection diatonically (up/down) while keeping degree alterations
    // Note: Score::transpose() absolutely requires valid selection before invocation.
    if (score->selection().isNone()) {
        return muse::make_ok();
    }

    const muse::Ret ret = transpose(tx, score, TransposeMode::DIATONICALLY, direction, Key::C, 1, true, true, true);
    score->setPlayNote(true);     // For when selection is a single note, also playback that note
    score->setSelectionChanged(true);     // This will update the on-screen keyboard
    return ret;
}

//---------------------------------------------------------
//   transpositionChanged
//---------------------------------------------------------
void Transpose::transpositionChanged(Transaction& tx, Score* score, Part* part, Interval oldV, Fraction tickStart, Fraction tickEnd)
{
    if (tickStart == Fraction(-1, 1)) {
        tickStart = Fraction(0, 1);
    }

    // transpose keys first
    std::set<Score*> scores;
    for (Staff* ls : part->staff(0)->staffList()) {
        // TODO: special handling for linked staves within a score
        // could be useful for capo
        Score* lsScore = ls->score();
        if (muse::contains(scores, lsScore)) {
            continue;
        }
        scores.insert(lsScore);
        Part* lp = ls->part();
        if (!lsScore->style().styleB(Sid::concertPitch)) {
            const TrackRange trackRange = lp->trackRange();
            transposeKeys(tx, lsScore, track2staff(trackRange.startTrack), track2staff(trackRange.endTrack), tickStart, tickEnd, true);
        }
    }

    // now transpose notes and chord symbols
    for (Segment* s = score->firstSegment(SegmentType::Duration); s; s = s->next1(SegmentType::Duration)) {
        if (s->tick() < tickStart) {
            continue;
        }
        if (tickEnd != Fraction(-1, 1) && s->tick() >= tickEnd) {
            break;
        }
        Interval v = part->staff(0)->transpose(s->tick());
        v.flip();
        Interval diffV(oldV.diatonic + v.diatonic, oldV.chromatic + v.chromatic);
        for (Staff* st : part->staves()) {
            if (st->staffType(tickStart)->group() == StaffGroup::PERCUSSION) {
                continue;
            }
            track_idx_t t1 = st->idx() * VOICES;
            track_idx_t t2 = t1 + VOICES;
            for (track_idx_t track = t1; track < t2; ++track) {
                EngravingItem* e = s->element(track);
                if (e && e->isChord()) {
                    Chord* c = toChord(e);
                    for (Chord* gc : c->graceNotes()) {
                        for (Note* n : gc->notes()) {
                            int tpc = transposeTpc(n->tpc1(), v, true);
                            n->undoChangeProperty(Pid::TPC2, tpc);
                        }
                    }
                    for (Note* n : c->notes()) {
                        int tpc = transposeTpc(n->tpc1(), v, true);
                        n->undoChangeProperty(Pid::TPC2, tpc);
                    }
                }
                // find chord symbols
                for (EngravingItem* element : s->annotations()) {
                    if (element->track() != track || !element->isHarmony()) {
                        continue;
                    }
                    Harmony* h  = toHarmony(element);
                    for (EngravingObject* scoreElement : h->linkList()) {
                        if (!scoreElement->style().styleB(Sid::concertPitch)) {
                            undoTransposeHarmony(tx, toHarmony(scoreElement), diffV, false);
                        }
                    }
                }
            }
        }
    }
}

void Transpose::transpositionChanged(Transaction& tx, Score* score, Part* part, const Fraction& instrumentTick, Interval oldTransposition)
{
    Fraction tickStart = instrumentTick;
    Fraction tickEnd = { -1, 1 };

    auto mainInstrumentEndIt = part->instruments().upper_bound(tickStart.ticks());
    if (mainInstrumentEndIt != part->instruments().cend()) {
        tickEnd = Fraction::fromTicks(mainInstrumentEndIt->first);
    }

    transpositionChanged(tx, score, part, oldTransposition, tickStart, tickEnd);
}

//---------------------------------------------------------
//   transposeChord
//---------------------------------------------------------

void Transpose::transposeChord(Chord* c, const Fraction& tick)
{
    Interval dstTranspose = c->staff()->transpose(tick);

    if (dstTranspose.isZero()) {
        for (Note* n : c->notes()) {
            n->setTpc2(n->tpc1());
        }
    } else {
        dstTranspose.flip();
        for (Note* n : c->notes()) {
            n->setTpc2(transposeTpc(n->tpc1(), dstTranspose, true));
        }
    }
}

//---------------------------------------------------------
//   keydiff2Interval
//    keysig -   -7(Cb) - +7(C#)
//---------------------------------------------------------

Interval Transpose::keydiff2Interval(Key oKey, Key nKey, TransposeDirection dir)
{
    int diatonic = tpc2step(key2Tpc(nKey)) - tpc2step(key2Tpc(oKey));
    int chromatic = ((int(nKey) - int(oKey)) + (diatonic * TPC_DELTA_ENHARMONIC)) / TPC_DELTA_SEMITONE;

    if ((dir == TransposeDirection::CLOSEST && chromatic > 6)
        || (dir == TransposeDirection::DOWN && chromatic > 0)) {
        diatonic -= 7;
        chromatic -= 12;
    } else if ((dir == TransposeDirection::CLOSEST && chromatic < -6)
               || (dir == TransposeDirection::UP && chromatic < 0)) {
        diatonic += 7;
        chromatic += 12;
    }

    return Interval(diatonic, chromatic);
}

bool Transpose::transposeNote(Note* note, TransposeMode mode, int transposeInterval, bool trKeys, bool useDoubleSharpsFlats,
                              Interval interval)
{
    if (note->deadNote() && note->configuration()->keepDeadNotesUnchangedOnTranspose()) {
        return true;
    }

    if (mode == TransposeMode::DIATONICALLY) {
        return note->transposeDiatonic(transposeInterval, trKeys, useDoubleSharpsFlats);
    }

    return note->transpose(interval, useDoubleSharpsFlats);
}

void Transpose::transposeHarmony(Transaction& tx, Harmony* harmony, Score* score, Interval interval, TransposeMode mode,
                                 int transposeInterval, bool trKeys,
                                 bool useDoubleSharpsFlats)
{
    // TODO also source interval should reflect modified key (f.ex. by prefer flat)
    // now we calculate interval from first pitched staff
    // but even if it were right staff, this may differ each tick (actual key signature)
    // we can  add something like "concert pitch rootTpc" to harmony definition, or ...
    Interval kv = harmony->staff()->transpose(harmony->tick());
    Interval iv = harmony->part()->instrument(harmony->tick())->transpose();
    Interval hInterval((interval.diatonic - kv.diatonic + iv.diatonic), (interval.chromatic - kv.chromatic + iv.chromatic));

    // undoTransposeHarmony does not do links
    // because it is also used to handle transposing instruments
    // and score / parts could be in different concert pitch states
    for (EngravingObject* se : harmony->linkList()) {
        Harmony* h = toHarmony(se);
        if (mode == TransposeMode::DIATONICALLY) {
            undoTransposeHarmonyDiatonic(tx, h, transposeInterval, useDoubleSharpsFlats, trKeys);
        } else {
            undoTransposeHarmony(tx, h, hInterval, useDoubleSharpsFlats);
        }
    }
    score->rebuildFretBox();
}

bool Transpose::transposeFretDiagram(Transaction& tx, FretDiagram* diagram, Score* score, Interval interval, TransposeMode mode,
                                     int transposeInterval, bool trKeys, bool useDoubleSharpsFlats)
{
    Harmony* harmony = diagram->harmony();

    if (harmony) {
        transposeHarmony(tx, harmony, score, interval, mode, transposeInterval, trKeys, useDoubleSharpsFlats);

        std::vector<DiagramInfo> availableDiagrams = diagram->patternsFromHarmony(harmony->plainText());
        if (availableDiagrams.empty()) {
            diagram->undoFretClear();
            return false;
        }
        tx.push(new FretDataChange(diagram, harmony->plainText()));

        score->rebuildFretBox();
        return true;
    }

    // No chord symbol attached. Create harmony from diagram, transpose it, then use the new harmony to update the fret diagram
    String pattern = diagram->patternFromDiagram();
    std::vector<String> names = diagram->harmoniesFromPattern(pattern);
    if (names.empty()) {
        diagram->undoFretClear();
        return false;
    }

    Fraction tick = Fraction(0, 1);
    Segment* seg = diagram->segment();
    if (seg) {
        tick = seg->tick();
    }
    Staff* staff = diagram->staff();
    Key key = staff ? staff->key(tick) : Key::C;

    String name = findBestEnharmonicFit(names, key, score->style());

    // Transpose harmony without undo
    Interval kv = staff ? staff->transpose(tick) : Interval(0, 0);

    Part* part = diagram->part();
    Instrument* instrument = part ? part->instrument(tick) : nullptr;
    Interval iv = instrument ? instrument->transpose() : Interval(0, 0);

    Interval hInterval((interval.diatonic - kv.diatonic + iv.diatonic), (interval.chromatic - kv.chromatic + iv.chromatic));

    String transposed = transposedChordName(score, name, [&](int tpc) {
        if (mode == TransposeMode::DIATONICALLY) {
            return transposeTpcDiatonicByKey(tpc, transposeInterval, key, trKeys, useDoubleSharpsFlats);
        }
        return transposeTpc(tpc, hInterval, useDoubleSharpsFlats);
    });

    std::vector<DiagramInfo> availableDiagrams = diagram->patternsFromHarmony(transposed);
    if (availableDiagrams.empty()) {
        diagram->undoFretClear();
        return false;
    }
    tx.push(new FretDataChange(diagram, transposed));

    score->rebuildFretBox();
    return true;
}

String Transpose::transposedChordName(Score* score, const String& name, const std::function<int(int tpc)>& transformTpc)
{
    Harmony h(score->dummy());
    h.setHarmony(name);
    for (HarmonyInfo* info : h.chords()) {
        info->setRootTpc(transformTpc(info->rootTpc()));
        info->setBassTpc(transformTpc(info->bassTpc()));
    }
    h.setXmlText(h.harmonyName());
    return h.harmonyName();
}

String Transpose::findBestEnharmonicFit(const std::vector<String>& notes, Key key, const MStyle& style)
{
    std::vector<int> tpcs;
    tpcs.reserve(notes.size());
    NoteSpellingType harmonySpelling = style.styleV(Sid::chordSymbolSpelling).value<NoteSpellingType>();
    NoteCaseType harmonyCase = NoteCaseType::AUTO;
    size_t idx = 0;
    for (const String& note : notes) {
        int tpc = convertNote(note, harmonySpelling, harmonyCase, idx);
        tpcs.push_back(tpc);
    }

    int tpc = EditEnharmonicSpelling::bestEnharmonicFit(tpcs, key);

    if (tpc == Tpc::TPC_INVALID) {
        return notes.front();
    }

    String note = tpc2name(tpc, harmonySpelling, harmonyCase);

    return note;
}

//---------------------------------------------------------
//   transposeTpcDiatonicByKey
//
// returns the tpc diatonically transposed by steps, using degrees of given key
// option to keep any alteration tpc had with respect to unaltered corresponding degree of key
// option to enharmonically reduce tpc using double alterations
//---------------------------------------------------------

int Transpose::transposeTpcDiatonicByKey(int tpc, int steps, Key key, bool keepAlteredDegrees, bool useDoubleSharpsFlats)
{
    if (!tpcIsValid(tpc)) {
        return tpc;
    }

    // get step for tpc with alteration for key
    int alter;
    int step = tpc2stepByKey(tpc, key, alter);

    // transpose step and get tpc for step/key
    step += steps;
    int newTpc = step2tpcByKey(step, key);

    // if required, apply alteration to new tpc
    if (keepAlteredDegrees) {
        newTpc += alter * TPC_DELTA_SEMITONE;
    }

    // check results are in ranges
    return clampEnharmonic(newTpc, useDoubleSharpsFlats);
}

//---------------------------------------------------------
//   transposeKey
//---------------------------------------------------------

Key Transpose::transposeKey(Key key, const Interval& interval, PreferSharpFlat prefer)
{
    int keyAsTpc = key2Tpc(key);
    Key newKey = tpc2Key(transposeTpc(keyAsTpc, interval, false));

    // ignore prefer for octave transposing instruments
    if (interval.chromatic % PITCH_DELTA_OCTAVE == 0 && interval.diatonic % STEP_DELTA_OCTAVE == 0) {
        prefer = PreferSharpFlat::NONE;
    }

    return clampKey(newKey, prefer);
}

//---------------------------------------------------------
//   transposeTpc
//
// transposes a pitch spelling by a given interval.
// option to enharmonically reduce tpc using double alterations
//---------------------------------------------------------

int Transpose::transposeTpc(int tpc, Interval interval, bool useDoubleSharpsFlats)
{
    int deltaTpc = (interval.chromatic * TPC_DELTA_SEMITONE) - (interval.diatonic * TPC_DELTA_ENHARMONIC);
    if (!tpcIsValid(tpc) || deltaTpc == 0) { // perfect unison & perfect octave
        return tpc;
    }
    return clampEnharmonic(tpc + deltaTpc, useDoubleSharpsFlats);
}

//---------------------------------------------------------
//   undoTransposeHarmony
//---------------------------------------------------------

namespace {
class TransposeHarmony : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, TransposeHarmony)

public:
    TransposeHarmony(Harmony* harmony, Interval interval, bool useDoubleSharpsFlats)
        : m_harmony(harmony)
        , m_interval(interval)
        , m_useDoubleSharpsFlats(useDoubleSharpsFlats)
    {
    }

    UNDO_TYPE(CommandType::TransposeHarmony)
    UNDO_NAME("TransposeHarmony")
    UNDO_CHANGED_OBJECTS({ m_harmony })

private:
    void flip() override;

    Harmony* m_harmony = nullptr;

    Interval m_interval = Interval(0, 0);
    bool m_useDoubleSharpsFlats = false;
};
}

void TransposeHarmony::flip()
{
    Transpose::doUndoTransposeHarmony(m_harmony, m_interval, m_useDoubleSharpsFlats);
    m_interval.flip();
}

void Transpose::undoTransposeHarmony(Transaction& tx, Harmony* harmony, Interval interval, bool doubleSharpFlat)
{
    tx.push(new TransposeHarmony(harmony, interval, doubleSharpFlat));
}

void Transpose::doUndoTransposeHarmony(Harmony* harmony, Interval interval, bool useDoubleSharpsFlats)
{
    harmony->realizedHarmony().setDirty(true);   // harmony should be re-realized after transposition

    for (HarmonyInfo* info : harmony->chords()) {
        info->setRootTpc(Transpose::transposeTpc(info->rootTpc(), interval, useDoubleSharpsFlats));
        info->setBassTpc(Transpose::transposeTpc(info->bassTpc(), interval, useDoubleSharpsFlats));
    }

    harmony->setXmlText(harmony->harmonyName());
    harmony->triggerLayout();
}

//---------------------------------------------------------
//   undoTransposeHarmonyDiatonic
//---------------------------------------------------------

namespace {
class TransposeHarmonyDiatonic : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, TransposeHarmonyDiatonic)

public:
    TransposeHarmonyDiatonic(Harmony* harmony, int interval, bool useDoubleSharpsFlats, bool transposeKeys)
        : m_harmony(harmony)
        , m_interval(interval)
        , m_useDoubleSharpsFlats(useDoubleSharpsFlats)
        , m_transposeKeys(transposeKeys)
    {
    }

    UNDO_TYPE(CommandType::TransposeHarmony)
    UNDO_NAME("TransposeHarmonyDiatonic")
    UNDO_CHANGED_OBJECTS({ m_harmony })

private:
    void flip() override;

    Harmony* m_harmony = nullptr;
    int m_interval = 0;
    bool m_useDoubleSharpsFlats = false;
    bool m_transposeKeys = false;
};
}

void TransposeHarmonyDiatonic::flip()
{
    Transpose::doUndoTransposeHarmonyDiatonic(m_harmony, m_interval, m_useDoubleSharpsFlats, m_transposeKeys);

    m_interval *= -1;
}

void Transpose::undoTransposeHarmonyDiatonic(Transaction& tx, Harmony* harmony, int interval, bool doubleSharpFlat, bool transposeKeys)
{
    tx.push(new TransposeHarmonyDiatonic(harmony, interval, doubleSharpFlat, transposeKeys));
}

void Transpose::doUndoTransposeHarmonyDiatonic(Harmony* harmony, int interval, bool useDoubleSharpsFlats, bool transposeKeys)
{
    harmony->realizedHarmony().setDirty(true);   // harmony should be re-realized after transposition

    Fraction tick = Fraction(0, 1);
    Segment* seg = harmony->getParentSeg();
    if (seg) {
        tick = seg->tick();
    }
    Key key = !harmony->staff() ? Key::C : harmony->staff()->key(tick);

    for (HarmonyInfo* info : harmony->chords()) {
        info->setRootTpc(Transpose::transposeTpcDiatonicByKey(info->rootTpc(), interval, key, transposeKeys, useDoubleSharpsFlats));
        info->setBassTpc(Transpose::transposeTpcDiatonicByKey(info->bassTpc(), interval, key, transposeKeys, useDoubleSharpsFlats));
    }

    harmony->setXmlText(harmony->harmonyName());
    harmony->triggerLayout();
}
