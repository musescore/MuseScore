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

#include "segment.h"

#include <climits>

#include "translation.h"

#include "../editing/editspanner.h"
#include "../editing/navigation.h"
#include "types/typesconv.h"
#include "rendering/score/tlayout.h"

#include "accidental.h"
#include "arpeggio.h"
#include "barline.h"
#include "beam.h"
#include "chord.h"
#include "chordrest.h"
#include "clef.h"
#include "engravingitem.h"
#include "hammeronpulloff.h"
#include "harppedaldiagram.h"
#include "hook.h"
#include "instrchange.h"
#include "keysig.h"
#include "measure.h"
#include "mscore.h"
#include "note.h"
#include "ornament.h"
#include "parenthesis.h"
#include "part.h"
#include "rest.h"
#include "score.h"
#include "staff.h"
#include "staffstate.h"
#include "system.h"
#include "systemlockindicator.h"
#include "timesig.h"
#include "tuplet.h"
#include "utils.h"

#ifndef ENGRAVING_NO_ACCESSIBILITY
#include "accessibility/accessibleitem.h"
#endif

#include "log.h"

using namespace mu::engraving;

namespace mu::engraving {
//---------------------------------------------------------
//   subTypeName
//---------------------------------------------------------

const char* Segment::subTypeName() const
{
    return subTypeName(m_segmentType);
}

const char* Segment::subTypeName(SegmentType t)
{
    switch (t) {
    case SegmentType::Invalid:               return "Invalid";
    case SegmentType::BeginBarLine:          return "BeginBarLine";
    case SegmentType::HeaderClef:            return "HeaderClef";
    case SegmentType::Clef:                  return "Clef";
    case SegmentType::KeySig:                return "Key Signature";
    case SegmentType::Ambitus:               return "Ambitus";
    case SegmentType::TimeSig:               return "Time Signature";
    case SegmentType::StartRepeatBarLine:    return "Begin Repeat";
    case SegmentType::ClefStartRepeatAnnounce:    return "Clef Repeat Start Courtesy";
    case SegmentType::KeySigStartRepeatAnnounce:  return "Key Sig Repeat Start Courtesy";
    case SegmentType::TimeSigStartRepeatAnnounce: return "Time Sig Repeat Start Courtesy";
    case SegmentType::BarLine:               return "BarLine";
    case SegmentType::Breath:                return "Breath";
    case SegmentType::ChordRest:             return "ChordRest";
    case SegmentType::ClefRepeatAnnounce:    return "Clef Repeat Courtesy";
    case SegmentType::KeySigRepeatAnnounce:  return "Key Sig Repeat Courtesy";
    case SegmentType::TimeSigRepeatAnnounce: return "Time Sig Repeat Courtesy";
    case SegmentType::EndBarLine:            return "EndBarLine";
    case SegmentType::KeySigAnnounce:        return "Key Sig Courtesy";
    case SegmentType::TimeSigAnnounce:       return "Time Sig Courtesy";
    case SegmentType::TimeTick:              return "Time tick";
    default:
        return "??";
    }
}

//---------------------------------------------------------
//   setElement
//---------------------------------------------------------

void Segment::setElement(track_idx_t track, EngravingItem* el)
{
    if (el) {
        el->setOwnershipParent(this);
        m_elist[track] = el;
        setEmpty(false);
    } else {
        m_elist[track] = 0;
        checkEmpty();
    }
}

//---------------------------------------------------------
//   remove
//---------------------------------------------------------

void Segment::removeElement(track_idx_t track)
{
    EngravingItem* el = element(track);
    if (el && el->isChordRest()) {
        ChordRest* cr = (ChordRest*)el;
        Beam* beam = cr->beam();
        if (beam) {
            beam->remove(cr);
        }
        Tuplet* tuplet = cr->tuplet();
        if (tuplet) {
            tuplet->remove(cr);
        }
    }
}

//---------------------------------------------------------
//   Segment
//---------------------------------------------------------

Segment::Segment(DummyParentOr<Measure> m)
    : EngravingItem(ElementType::SEGMENT, m, ElementFlag::EMPTY | ElementFlag::ENABLED | ElementFlag::NOT_SELECTABLE)
{
    init();
}

Segment::Segment(DummyParentOr<Measure> m, SegmentType st, const Fraction& t)
    : EngravingItem(ElementType::SEGMENT, m, ElementFlag::EMPTY | ElementFlag::ENABLED | ElementFlag::NOT_SELECTABLE)
{
//      assert(t >= Fraction(0,1));
//      assert(t <= m->ticks());
    m_segmentType = st;
    m_tick = t;
    init();
}

//---------------------------------------------------------
//   Segment
//---------------------------------------------------------

Segment::Segment(const Segment& s)
    : EngravingItem(s)
{
    m_segmentType        = s.m_segmentType;
    m_tick               = s.m_tick;
    m_extraLeadingSpace  = s.m_extraLeadingSpace;

    for (EngravingItem* e : s.m_annotations) {
        add(e->clone());
    }

    m_elist.reserve(s.m_elist.size());
    for (EngravingItem* e : s.m_elist) {
        EngravingItem* ne = 0;
        if (e) {
            ne = e->clone();
            ne->setOwnershipParent(this);
        }
        m_elist.push_back(ne);
    }
    m_shapes  = s.m_shapes;
}

void Segment::setOwnershipParent(DummyParentOr<Measure> parent)
{
    EngravingItem::setOwnershipParent(parent);
}

//---------------------------------------------------------
//   setSegmentType
//---------------------------------------------------------

void Segment::setSegmentType(SegmentType t)
{
    assert(m_segmentType != SegmentType::Clef || t != SegmentType::ChordRest);
    m_segmentType = t;
}

//---------------------------------------------------------
//   setScore
//---------------------------------------------------------

void Segment::setScore(Score* score)
{
    EngravingItem::setScore(score);
    for (EngravingItem* e : m_elist) {
        if (e) {
            e->setScore(score);
        }
    }
    for (EngravingItem* e : m_annotations) {
        e->setScore(score);
    }
}

Segment::~Segment()
{
    for (EngravingItem* e : m_elist) {
        if (!e) {
            continue;
        }

        Staff* staff = e->staff();

        if (e->isTimeSig() && staff) {
            staff->removeTimeSig(toTimeSig(e));
        }

        delete e;
    }

    muse::DeleteAll(m_annotations);
}

#ifndef ENGRAVING_NO_ACCESSIBILITY
AccessibleItemPtr Segment::createAccessible()
{
    return std::make_shared<AccessibleItem>(this, AccessibleItem::Group);
}

#endif

//---------------------------------------------------------
//   init
//---------------------------------------------------------

void Segment::init()
{
    size_t staves = score()->nstaves();
    size_t tracks = staves * VOICES;
    m_elist.assign(tracks, 0);
    m_preAppendedItems.assign(tracks, 0);
    m_shapes.assign(staves, Shape());
}

//---------------------------------------------------------
//   tick
//---------------------------------------------------------

Fraction Segment::tick() const
{
    return m_tick + measure()->tick();
}

//---------------------------------------------------------
//   next1
///   return next \a Segment, don’t stop searching at end
///   of \a Measure
//---------------------------------------------------------

Segment* Segment::next1() const
{
    if (next()) {
        return next();
    }
    Measure* m = measure()->nextMeasure();
    return m ? m->first() : 0;
}

//---------------------------------------------------------
//   next1enabled
//---------------------------------------------------------

Segment* Segment::next1enabled() const
{
    Segment* s = next1();
    while (s && !s->enabled()) {
        s = s->next1();
    }
    return s;
}

//---------------------------------------------------------
//   next1MM
//---------------------------------------------------------

Segment* Segment::next1MM() const
{
    if (next()) {
        return next();
    }
    Measure* m = measure()->nextMeasureMM();
    return m ? m->first() : 0;
}

Segment* Segment::next1(SegmentType types) const
{
    for (Segment* s = next1(); s; s = s->next1()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

Segment* Segment::next1WithElemsOnStaff(staff_idx_t staffIdx, SegmentType segType) const
{
    Segment* next = next1(segType);

    track_idx_t startTrack = staffIdx * VOICES;
    track_idx_t endTrack = startTrack + VOICES - 1;
    while (next && !next->hasElements(startTrack, endTrack)) {
        next = next->next1(segType);
    }

    return next;
}

Segment* Segment::next1WithElemsOnTrack(track_idx_t trackIdx, SegmentType segType) const
{
    Segment* next = next1(segType);

    while (next && !next->hasElements(trackIdx, trackIdx)) {
        next = next->next1(segType);
    }

    return next;
}

Segment* Segment::next1MM(SegmentType types) const
{
    for (Segment* s = next1MM(); s; s = s->next1MM()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

Segment* Segment::next1MMenabled() const
{
    Segment* s = next1MM();
    while (s && !s->enabled()) {
        s = s->next1MM();
    }
    return s;
}

//---------------------------------------------------------
//   next
//    got to next segment which has subtype in types
//---------------------------------------------------------

Segment* Segment::next(SegmentType types) const
{
    for (Segment* s = next(); s; s = s->next()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

//---------------------------------------------------------
//   nextInStaff
///   Returns next \c Segment in the staff with given index
//---------------------------------------------------------

Segment* Segment::nextInStaff(staff_idx_t staffIdx, SegmentType type) const
{
    Segment* s = next(type);
    const track_idx_t minTrack = staffIdx * VOICES;
    const track_idx_t maxTrack = (staffIdx + 1) * VOICES - 1;
    while (s && !s->hasElements(minTrack, maxTrack)) {
        s = s->next(type);
    }
    return s;
}

//---------------------------------------------------------
//   prev
//    got to previous segment which has subtype in types
//---------------------------------------------------------

Segment* Segment::prev(SegmentType types) const
{
    for (Segment* s = prev(); s; s = s->prev()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

Segment* Segment::prevWithElementsOnTrack(track_idx_t trackIdx, SegmentType segType) const
{
    Segment* prevSeg = prev(segType);

    while (prevSeg && !prevSeg->element(trackIdx)) {
        prevSeg = prevSeg->prev(segType);
    }

    return prevSeg;
}

//---------------------------------------------------------
//   prev1
///   return previous \a Segment, don’t stop searching at
///   \a Measure begin
//---------------------------------------------------------

Segment* Segment::prev1() const
{
    if (prev()) {
        return prev();
    }
    Measure* m = measure()->prevMeasure();
    return m ? m->last() : 0;
}

Segment* Segment::prev1WithElemsOnStaff(staff_idx_t staffIdx, SegmentType segType) const
{
    Segment* prev = prev1(segType);

    track_idx_t startTrack = staffIdx * VOICES;
    track_idx_t endTrack = startTrack + VOICES - 1;
    while (prev && !prev->hasElements(startTrack, endTrack)) {
        prev = prev->prev1(segType);
    }

    return prev;
}

Segment* Segment::prev1WithElemsOnTrack(track_idx_t trackIdx, SegmentType segType) const
{
    Segment* prev = prev1(segType);

    while (prev && !prev->hasElements(trackIdx, trackIdx)) {
        prev = prev->prev1(segType);
    }

    return prev;
}

Segment* Segment::prev1enabled() const
{
    Segment* s = prev1();
    while (s && !s->enabled()) {
        s = s->prev1();
    }
    return s;
}

Segment* Segment::prev1MM() const
{
    if (prev()) {
        return prev();
    }
    Measure* m = measure()->prevMeasureMM();
    return m ? m->last() : 0;
}

Segment* Segment::prev1MMenabled() const
{
    Segment* s = prev1MM();
    while (s && !s->enabled()) {
        s = s->prev1MM();
    }
    return s;
}

Segment* Segment::prev1(SegmentType types) const
{
    for (Segment* s = prev1(); s; s = s->prev1()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

Segment* Segment::prev1MM(SegmentType types) const
{
    for (Segment* s = prev1MM(); s; s = s->prev1MM()) {
        if (s->segmentType() & types) {
            return s;
        }
    }
    return 0;
}

Segment* Segment::nextActive() const
{
    Segment* ns = next();
    while (ns && !ns->isActive()) {
        ns = ns->next();
    }
    return ns;
}

Segment* Segment::nextEnabled() const
{
    Segment* ns = next();
    while (ns && !ns->enabled()) {
        ns = ns->next();
    }
    return ns;
}

Segment* Segment::prevActive() const
{
    Segment* ps = prev();
    while (ps && !ps->isActive()) {
        ps = ps->prev();
    }
    return ps;
}

Segment* Segment::prevEnabled() const
{
    Segment* ps = prev();
    while (ps && !ps->enabled()) {
        ps = ps->prev();
    }
    return ps;
}

//---------------------------------------------------------
//   nextCR
//    get next ChordRest Segment
//---------------------------------------------------------

Segment* Segment::nextCR(track_idx_t track, bool sameStaff) const
{
    track_idx_t strack = track;
    track_idx_t etrack;
    if (sameStaff) {
        strack &= ~(VOICES - 1);
        etrack = strack + VOICES;
    } else {
        etrack = strack + 1;
    }
    for (Segment* seg = next1(); seg; seg = seg->next1()) {
        if (seg->isChordRestType()) {
            if (track == muse::nidx) {
                return seg;
            }
            for (track_idx_t t = strack; t < etrack; ++t) {
                if (seg->element(t)) {
                    return seg;
                }
            }
        }
    }
    return 0;
}

//---------------------------------------------------------
//   nextChordRest
//    get the next ChordRest, start at this segment
//---------------------------------------------------------

ChordRest* Segment::nextChordRest(track_idx_t track, bool backwards, bool stopAtMeasureBoundary) const
{
    const Segment* seg = this;
    while (seg) {
        EngravingItem* el = seg->element(track);
        if (el && el->isChordRest()) {
            return toChordRest(el);
        }

        if (backwards) {
            seg = stopAtMeasureBoundary ? seg->prev() : seg->prev1();
            continue;
        }

        seg = stopAtMeasureBoundary ? seg->next() : seg->next1();
    }
    return nullptr;
}

EngravingItem* Segment::element(track_idx_t track) const
{
    if (track >= m_elist.size()) {
        return nullptr;
    }

    return m_elist[track];
}

System* Segment::system() const
{
    Measure* m = measure();
    return m ? m->system() : nullptr;
}

//---------------------------------------------------------
//   insertStaff
//---------------------------------------------------------

void Segment::insertStaff(staff_idx_t staff)
{
    track_idx_t track = staff * VOICES;
    for (voice_idx_t voice = 0; voice < VOICES; ++voice) {
        m_elist.insert(m_elist.begin() + track, 0);
        m_preAppendedItems.insert(m_preAppendedItems.begin() + track, 0);
    }
    m_shapes.insert(m_shapes.begin() + staff, Shape());

    for (EngravingItem* e : m_annotations) {
        if (moveDownWhenAddingStaves(e, staff)) {
            e->setTrack(e->track() + VOICES);
        }
    }
    fixStaffIdx();
}

//---------------------------------------------------------
//   removeStaff
//---------------------------------------------------------

void Segment::removeStaff(staff_idx_t staff)
{
    track_idx_t track = staff * VOICES;
    m_elist.erase(m_elist.begin() + track, m_elist.begin() + track + VOICES);
    m_preAppendedItems.erase(m_preAppendedItems.begin() + track, m_preAppendedItems.begin() + track + VOICES);
    m_shapes.erase(m_shapes.begin() + staff);

    for (EngravingItem* e : m_annotations) {
        staff_idx_t staffIdx = e->staffIdx();
        if (staffIdx > staff) {
            e->setTrack(e->track() - VOICES);
        }
    }

    fixStaffIdx();
}

//---------------------------------------------------------
//   checkElement
//---------------------------------------------------------

void Segment::checkElement(EngravingItem* el, track_idx_t track)
{
    // prevent segmentation fault on out of bounds index
    IF_ASSERT_FAILED(track < m_elist.size()) {
        return;
    }
    // generated elements can be overwritten
    if (m_elist[track] && !m_elist[track]->generated()) {
        LOGD("add(%s): there is already a %s at track %zu tick %d",
             el->typeName(),
             m_elist[track]->typeName(),
             track,
             tick().ticks()
             );
//            abort();
    }
}

//---------------------------------------------------------
//   add
//---------------------------------------------------------

void Segment::add(EngravingItem* el)
{
//      LOGD("%p segment %s add(%d, %d, %s)", this, subTypeName(), tick(), el->track(), el->typeName());

    if (el->ownershipParent() != this) {
        el->setOwnershipParent(this);
    }

    if (generated() && !el->generated()) {
        // Layout created this segment for generated items, but it now holds a user item, so its removal must be undoable
        setGenerated(false);
    }

    track_idx_t track = el->track();
    assert(track != muse::nidx);
    assert(track < score()->ntracks());
    assert(el->score() == score());
    assert(score()->nstaves() * VOICES == m_elist.size());

    switch (el->type()) {
    case ElementType::MEASURE_REPEAT:
        m_elist[track] = el;
        setEmpty(false);
        break;

    //fallthrough
    case ElementType::HARMONY:
    case ElementType::FRET_DIAGRAM:
    case ElementType::TEMPO_TEXT:
    case ElementType::DYNAMIC:
    case ElementType::EXPRESSION:
    case ElementType::SYMBOL:
    case ElementType::STAFF_TEXT:
    case ElementType::STAVE_SHARING_CHANGE:
    case ElementType::STAVE_SHARING_LABEL:
    case ElementType::SYSTEM_TEXT:
    case ElementType::TRIPLET_FEEL:
    case ElementType::PLAYTECH_ANNOTATION:
    case ElementType::CAPO:
    case ElementType::REHEARSAL_MARK:
    case ElementType::MARKER:
    case ElementType::IMAGE:
    case ElementType::TEXT:
    case ElementType::TREMOLOBAR:
    case ElementType::TAB_DURATION_SYMBOL:
    case ElementType::FIGURED_BASS:
    case ElementType::FERMATA:
    case ElementType::STICKING:
        m_annotations.push_back(el);
        break;

    case ElementType::STRING_TUNINGS: {
        m_annotations.push_back(el);
        // Shared parts display copies of their origin parts' string tunings. Tunings should not be registered in them
        if (!el->part()->isSharedPart()) {
            el->part()->addStringTunings(toStringTunings(el));
        }
        break;
    }

    case ElementType::PLAY_COUNT_TEXT:
        assert(isType(SegmentType::BarLineTypes));
        if (!findAnnotation(ElementType::PLAY_COUNT_TEXT, el->track(), el->track())) {
            m_annotations.push_back(el);
        }
        break;

    case ElementType::STAFF_STATE:
        if (toStaffState(el)->staffStateType() == StaffStateType::INSTRUMENT) {
            StaffState* ss = toStaffState(el);
            Part* part = el->part();
            part->setInstrument(ss->instrument(), tick());
        }
        m_annotations.push_back(el);
        break;

    case ElementType::INSTRUMENT_CHANGE: {
        InstrumentChange* is = toInstrumentChange(el);
        Part* part = is->part();
        part->setInstrument(is->instrument(), tick());
        m_annotations.push_back(el);
        break;
    }

    case ElementType::HARP_DIAGRAM:
        // Shared parts display copies of their origin parts' diagrams; the origin parts own them
        if (el->part()->isSharedPart()) {
            m_annotations.push_back(el);
            break;
        }
        // already a diagram in this segment
        if (el->part()->harpDiagrams().count(toHarpPedalDiagram(el)->segment()->tick().ticks()) > 0) {
            break;
        }
        el->part()->addHarpDiagram(toHarpPedalDiagram(el));
        m_annotations.push_back(el);
        break;

    case ElementType::CLEF:
        assert(m_segmentType & SegmentType::ClefTypes);
        checkElement(el, track);
        m_elist[track] = el;
        if (!el->generated()) {
            el->staff()->setClef(toClef(el));
        }
        setEmpty(false);
        break;

    case ElementType::TIMESIG:
        assert(segmentType() & SegmentType::TimeSigTypes);
        checkElement(el, track);
        m_elist[track] = el;
        el->staff()->addTimeSig(toTimeSig(el));
        setEmpty(false);
        if (segmentType() & SegmentType::CourtesyTimeSigTypes) {
            toTimeSig(el)->setIsCourtesy(true);
        }
        break;

    case ElementType::KEYSIG:
        assert(m_segmentType & SegmentType::KeySigTypes);
        checkElement(el, track);
        m_elist[track] = el;
        if (m_segmentType & SegmentType::CourtesyKeySigTypes) {
            toKeySig(el)->setIsCourtesy(true);
        }
        if (!el->generated() && !toKeySig(el)->isCourtesy()) {
            el->staff()->setKey(tick(), toKeySig(el)->keySigEvent());
        }
        setEmpty(false);
        break;

    case ElementType::CHORD:
    case ElementType::REST:
    case ElementType::MMREST:
        assert(m_segmentType == SegmentType::ChordRest);
        {
            if (el->isChord()) {
                auto promoteChordDirectParens = [](Chord* c) {
                    for (Note* n : c->notes()) {
                        if (Accidental* acc = n->accidental()) {
                            acc->promoteDirectParenthesesToMeasure();
                        }
                        n->promoteDirectParenthesesToMeasure();
                    }
                };
                Chord* ch = toChord(el);
                promoteChordDirectParens(ch);
                for (Chord* gc : ch->graceNotes()) {
                    promoteChordDirectParens(gc);
                }
            }
            if (track % VOICES) {
                bool v;
                if (el->isChord()) {
                    v = false;
                    // consider chord visible if any note is visible
                    Chord* c = toChord(el);
                    for (Note* n : c->notes()) {
                        if (n->visible()) {
                            v = true;
                            break;
                        }
                    }
                } else {
                    v = el->visible();
                }

                if (v && measure()->score()->ntracks() > track) {
                    measure()->setHasVoices(track / VOICES, true);
                }
            }
        }
    // fall through

    case ElementType::BAR_LINE:
    case ElementType::BREATH:
        if (track < score()->nstaves() * VOICES) {
            checkElement(el, track);
            m_elist[track] = el;
        }
        setEmpty(false);
        break;

    case ElementType::AMBITUS:
        assert(m_segmentType == SegmentType::Ambitus);
        checkElement(el, track);
        m_elist[track] = el;
        setEmpty(false);
        break;

    case ElementType::TIME_TICK_ANCHOR:
        assert(m_segmentType == SegmentType::TimeTick);
        m_elist[track] = el;
        setEmpty(false);
        break;

    default:
        ASSERT_X(String(u"Segment::add() unknown %1").arg(String::fromAscii(el->typeName())));
        return;
    }

    el->added();
}

//---------------------------------------------------------
//   remove
//---------------------------------------------------------

void Segment::remove(EngravingItem* el)
{
// LOGD("%p Segment::remove %s %p", this, el->typeName(), el);

    track_idx_t track = el->track();

    switch (el->type()) {
    case ElementType::CHORD:
    case ElementType::REST:
    {
        m_elist[track] = 0;
        staff_idx_t staffIdx = el->staffIdx();
        measure()->checkMultiVoices(staffIdx);
        // spanners with this cr as start or end element will need relayout
        SpannerMap& smap = score()->spannerMap();
        auto spanners = smap.findOverlapping(tick().ticks(), tick().ticks());
        for (auto interval : spanners) {
            Spanner* s = interval.value;
            EngravingItem* start = s->startElement();
            EngravingItem* end = s->endElement();
            if (s->startElement() == el) {
                start = nullptr;
            }
            if (s->endElement() == el) {
                end = nullptr;
            }
            if (start != s->startElement() || end != s->endElement()) {
                score()->undo(new ChangeStartEndSpanner(s, start, end));
            }
        }
    }
    break;

    case ElementType::MMREST:
    case ElementType::MEASURE_REPEAT:
    case ElementType::TIME_TICK_ANCHOR:
        m_elist[track] = 0;
        break;

    case ElementType::HARMONY:
    case ElementType::FRET_DIAGRAM:
        score()->rebuildFretBox();
    //fallthrough
    case ElementType::DYNAMIC:
    case ElementType::EXPRESSION:
    case ElementType::FIGURED_BASS:
    case ElementType::IMAGE:
    case ElementType::MARKER:
    case ElementType::REHEARSAL_MARK:
    case ElementType::STAFF_TEXT:
    case ElementType::STAVE_SHARING_CHANGE:
    case ElementType::STAVE_SHARING_LABEL:
    case ElementType::SYSTEM_TEXT:
    case ElementType::TRIPLET_FEEL:
    case ElementType::PLAYTECH_ANNOTATION:
    case ElementType::SYMBOL:
    case ElementType::TAB_DURATION_SYMBOL:
    case ElementType::TEMPO_TEXT:
    case ElementType::TEXT:
    case ElementType::TREMOLOBAR:
    case ElementType::FERMATA:
    case ElementType::STICKING:
    case ElementType::PLAY_COUNT_TEXT:
        removeAnnotation(el);
        break;
    case ElementType::CAPO:
        for (Staff* staff : el->part()->staves()) {
            staff->removeCapoParams(el->tick());
        }
        removeAnnotation(el);
        break;

    case ElementType::STRING_TUNINGS:
        if (!el->part()->isSharedPart()) {
            el->part()->removeStringTunings(toStringTunings(el));
        }
        removeAnnotation(el);
        break;

    case ElementType::STAFF_STATE:
        if (toStaffState(el)->staffStateType() == StaffStateType::INSTRUMENT) {
            el->part()->removeInstrument(toStaffState(el)->instrument(), tick());
        }
        removeAnnotation(el);
        break;

    case ElementType::INSTRUMENT_CHANGE:
        // Ensure that the entry in the Part's InstrumentList for this segment's tick is the one this InstrumentChange owns:
        el->part()->removeInstrument(toInstrumentChange(el)->instrument(), tick());
        removeAnnotation(el);
        break;

    case ElementType::HARP_DIAGRAM:
        if (!el->part()->isSharedPart()) {
            el->part()->removeHarpDiagram(toHarpPedalDiagram(el));
        }
        removeAnnotation(el);
        break;

    case ElementType::TIMESIG:
        m_elist[track] = 0;
        el->staff()->removeTimeSig(toTimeSig(el));
        break;

    case ElementType::KEYSIG:
        m_elist[track] = 0;
        if (!el->generated() && !toKeySig(el)->isCourtesy()) {
            el->staff()->removeKey(tick());
        }
        break;

    case ElementType::CLEF:
        el->staff()->removeClef(toClef(el));
    // updateNoteLines(this, el->track());
    // fall through

    case ElementType::BAR_LINE:
    case ElementType::AMBITUS:
        m_elist[track] = 0;
        break;

    case ElementType::BREATH:
        m_elist[track] = 0;
        break;

    default:
        ASSERT_X(String(u"Segment::remove() unknown %1").arg(String::fromAscii(el->typeName())));
        return;
    }
    triggerLayout();
    checkEmpty();
    el->removed();
}

//---------------------------------------------------------
//   segmentType
//    returns segment type suitable for storage of EngravingItem
//---------------------------------------------------------

SegmentType Segment::segmentType(ElementType type)
{
    switch (type) {
    case ElementType::CHORD:
    case ElementType::REST:
    case ElementType::MMREST:
    case ElementType::MEASURE_REPEAT:
    case ElementType::JUMP:
    case ElementType::MARKER:
        return SegmentType::ChordRest;
    case ElementType::CLEF:
        return SegmentType::Clef;
    case ElementType::KEYSIG:
        return SegmentType::KeySig;
    case ElementType::TIMESIG:
        return SegmentType::TimeSig;
    case ElementType::BAR_LINE:
        return SegmentType::StartRepeatBarLine;
    case ElementType::BREATH:
        return SegmentType::Breath;
    default:
        LOGD("Segment:segmentType():  bad type: <%s>", TConv::toXml(type).ascii());
        return SegmentType::Invalid;
    }
}

//---------------------------------------------------------
//   sortStaves
//---------------------------------------------------------

void Segment::sortStaves(std::vector<staff_idx_t>& dst)
{
    std::vector<EngravingItem*> dl;
    dl.reserve(dst.size());

    for (staff_idx_t i = 0; i < dst.size(); ++i) {
        track_idx_t startTrack = dst[i] * VOICES;
        track_idx_t endTrack   = startTrack + VOICES;
        for (track_idx_t k = startTrack; k < endTrack; ++k) {
            dl.push_back(m_elist[k]);
        }
    }
    std::swap(m_elist, dl);
    std::map<staff_idx_t, staff_idx_t> map;
    for (staff_idx_t k = 0; k < dst.size(); ++k) {
        map.insert({ dst[k], k });
    }
    for (EngravingItem* e : m_annotations) {
        if (e->isTopSystemObject()) {
            continue;
        }
        e->setTrack(map[e->staffIdx()] * VOICES + e->voice());
    }
    fixStaffIdx();
}

//---------------------------------------------------------
//   fixStaffIdx
//---------------------------------------------------------

void Segment::fixStaffIdx()
{
    int track = 0;
    for (EngravingItem* e : m_elist) {
        if (e) {
            e->setTrack(track);
        }
        ++track;
    }
}

//---------------------------------------------------------
//   checkEmpty
//---------------------------------------------------------

void Segment::checkEmpty() const
{
    if (!m_annotations.empty()) {
        setEmpty(false);
        return;
    }
    setEmpty(true);
    for (const EngravingItem* e : m_elist) {
        if (e) {
            setEmpty(false);
            break;
        }
    }
}

double Segment::xPosInSystemCoords() const
{
    return ldata()->pos().x() + measure()->x();
}

void Segment::setXPosInSystemCoords(double x)
{
    mutldata()->setPosX(x - measure()->x());
}

bool Segment::isTupletSubdivisionOnStaff(staff_idx_t staffIdx) const
{
    Fraction timeStretch = score()->staff(staffIdx)->timeStretch(tick());
    int denom = (m_tick * timeStretch).reduced().denominator();
    bool denomIsPowOfTwo = (denom & (denom - 1)) == 0;
    // A non-power-of-two denominator is possible only with tuplets
    return !denomIsPowOfTwo;
}

bool Segment::isInsideTupletOnStaff(staff_idx_t staffIdx) const
{
    const Segment* refCRSeg = isChordRestType() && hasElements(staffIdx) ? this : prev1WithElemsOnStaff(staffIdx, SegmentType::ChordRest);
    if (!refCRSeg || refCRSeg->measure() != measure()) {
        return false;
    }

    track_idx_t startTrack = staff2track(staffIdx);
    track_idx_t endTrack = startTrack + VOICES;
    for (track_idx_t track = startTrack; track < endTrack; ++track) {
        ChordRest* chordRest = toChordRest(refCRSeg->element(track));
        if (chordRest && chordRest->tuplet() && tick() != chordRest->topTuplet()->tick()) {
            return true;
        }
    }

    return false;
}

//---------------------------------------------------------
//   swapElements
//---------------------------------------------------------

void Segment::swapElements(track_idx_t i1, track_idx_t i2)
{
    std::iter_swap(m_elist.begin() + i1, m_elist.begin() + i2);
    if (m_elist[i1]) {
        m_elist[i1]->setTrack(i1);
    }
    if (m_elist[i2]) {
        m_elist[i2]->setTrack(i2);
    }
    triggerLayout();
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue Segment::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::TICK:
        return m_tick;
    case Pid::LEADING_SPACE:
        return extraLeadingSpace();
    case Pid::END_OF_MEASURE_CHANGE:
        return endOfMeasureChange();
    default:
        return EngravingItem::getProperty(propertyId);
    }
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue Segment::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::LEADING_SPACE:
        return 0.0_sp;
    default:
        return EngravingItem::propertyDefault(propertyId);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool Segment::setProperty(Pid propertyId, const PropertyValue& v)
{
    switch (propertyId) {
    case Pid::TICK:
        setRtick(v.value<Fraction>());
        break;
    case Pid::LEADING_SPACE:
        setExtraLeadingSpace(v.value<Spatium>());
        for (EngravingItem* e : m_elist) {
            if (e) {
                e->setGenerated(false);
            }
        }
        break;
    case Pid::END_OF_MEASURE_CHANGE:
        setEndOfMeasureChange(v.toBool());
        break;
    default:
        return EngravingItem::setProperty(propertyId, v);
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   widthInStaff
//---------------------------------------------------------

double Segment::widthInStaff(staff_idx_t staffIdx, SegmentType nextSegType) const
{
    const double segX = x();
    double nextSegX = segX;

    Segment* nextSeg = nextInStaff(staffIdx, nextSegType);
    if (nextSeg) {
        nextSegX = nextSeg->x();
    } else {
        Segment* lastSeg = measure()->lastEnabled();
        if (lastSeg->segmentType() & nextSegType) {
            nextSegX = lastSeg->x() + lastSeg->width();
        } else {
            nextSegX = lastSeg->x();
        }
    }

    return nextSegX - segX;
}

//---------------------------------------------------------
//   ticksInStaff
//---------------------------------------------------------

Fraction Segment::ticksInStaff(staff_idx_t staffIdx) const
{
    const Fraction segTick = tick();
    Fraction nextSegTick = segTick;

    Segment* nextSeg = nextInStaff(staffIdx, SegmentType::Duration);
    if (nextSeg) {
        nextSegTick = nextSeg->tick();
    } else {
        Segment* lastSeg = measure()->last();
        nextSegTick = lastSeg->tick() + lastSeg->ticks();
    }

    return nextSegTick - segTick;
}

//---------------------------------------------------------
//   splitsTuplet
//---------------------------------------------------------

bool Segment::splitsTuplet() const
{
    for (EngravingItem* e : m_elist) {
        if (!(e && e->isChordRest())) {
            continue;
        }
        // an outer tuplet's first element is the inner tuplet, not the chord or rest
        const DurationElement* el = toChordRest(e);
        for (const Tuplet* t = el->tuplet(); t; el = t, t = t->tuplet()) {
            if (el != t->elements().front()) {
                return true;
            }
        }
    }
    return false;
}

//---------------------------------------------------------
//   operator<
///   return true if segment is before s in list
//---------------------------------------------------------

bool Segment::operator<(const Segment& s) const
{
    if (tick() < s.tick()) {
        return true;
    }
    if (tick() > s.tick()) {
        return false;
    }
    for (Segment* ns = next1(); ns && (ns->tick() == s.tick()); ns = ns->next1()) {
        if (ns == &s) {
            return true;
        }
    }
    return false;
}

//---------------------------------------------------------
//   operator>
///   return true if segment is after s in list
//---------------------------------------------------------

bool Segment::operator>(const Segment& s) const
{
    if (tick() > s.tick()) {
        return true;
    }
    if (tick() < s.tick()) {
        return false;
    }
    for (Segment* ns = prev1(); ns && (ns->tick() == s.tick()); ns = ns->prev1()) {
        if (ns == &s) {
            return true;
        }
    }
    return false;
}

//---------------------------------------------------------
//   hasElements
///  Returns true if the segment has at least one element.
///  Annotations are not considered.
//---------------------------------------------------------

bool Segment::hasElements() const
{
    for (const EngravingItem* e : m_elist) {
        if (e) {
            return true;
        }
    }
    return false;
}

//---------------------------------------------------------
//   hasElements
///  return true if an annotation of type type or and element is found in the track range
//---------------------------------------------------------

bool Segment::hasElements(track_idx_t minTrack, track_idx_t maxTrack) const
{
    for (track_idx_t curTrack = minTrack; curTrack <= maxTrack; curTrack++) {
        if (element(curTrack)) {
            return true;
        }
    }
    return false;
}

bool Segment::hasElements(staff_idx_t staffIdx) const
{
    track_idx_t startTrack = staffIdx * VOICES;
    track_idx_t endTrack = startTrack + VOICES - 1;
    return hasElements(startTrack, endTrack);
}

//---------------------------------------------------------
//   allElementsInvisible
///  return true if all elements in the segment are invisible
//---------------------------------------------------------

bool Segment::allElementsInvisible() const
{
    if (isType(SegmentType::TimeTick)) {
        return true;
    }

    if (isType(SegmentType::BarLineTypes | SegmentType::ChordRest)) {
        return false;
    }

    System* sys = system();
    for (staff_idx_t staffIdx = 0; staffIdx < score()->nstaves(); ++staffIdx) {
        Staff* staff = score()->staves().at(staffIdx);
        if (!staff->visible()) {
            continue;
        }
        if (sys && staffIdx < sys->staves().size() && !sys->staves().at(staffIdx)->show()) {
            continue;
        }
        track_idx_t endTrack = staffIdx * VOICES + VOICES;
        for (track_idx_t track = staffIdx * VOICES; track < endTrack; ++track) {
            EngravingItem* e = m_elist[track];
            if (e && e->visible() && !muse::RealIsEqual(e->width(), 0.0)) {
                return false;
            }
        }
    }

    return true;
}

//---------------------------------------------------------
//   hasAnnotationOrElement
///  return true if an annotation of type type or and element is found in the track range
//---------------------------------------------------------

bool Segment::hasAnnotationOrElement(ElementType type, track_idx_t minTrack, track_idx_t maxTrack) const
{
    for (const EngravingItem* e : m_annotations) {
        if (e->type() == type && e->track() >= minTrack && e->track() <= maxTrack) {
            return true;
        }
    }
    return hasElements(minTrack, maxTrack);
}

bool Segment::hasAnnotationOrElement(staff_idx_t staffIdx) const
{
    for (const EngravingItem* e : m_annotations) {
        if (e->staffIdx() == staffIdx) {
            return true;
        }
    }
    return hasElements(staffIdx);
}

//---------------------------------------------------------
//   findAnnotation
///  Returns the first found annotation of type type
///  or nullptr if nothing was found.
//---------------------------------------------------------

EngravingItem* Segment::findAnnotation(ElementType type, track_idx_t minTrack, track_idx_t maxTrack) const
{
    for (EngravingItem* e : m_annotations) {
        if (e->type() == type && e->track() >= minTrack && e->track() <= maxTrack) {
            return e;
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   findAnnotations
///  Returns the list of found annotations
///  or an empty list if nothing was found.
//---------------------------------------------------------

std::vector<EngravingItem*> Segment::findAnnotations(ElementType type, track_idx_t minTrack, track_idx_t maxTrack) const
{
    std::vector<EngravingItem*> found;
    for (EngravingItem* e : m_annotations) {
        if (e->type() == type && e->track() >= minTrack && e->track() <= maxTrack) {
            found.push_back(e);
        }
    }
    return found;
}

//---------------------------------------------------------
//   removeAnnotation
//---------------------------------------------------------

void Segment::removeAnnotation(EngravingItem* e)
{
    for (auto i = m_annotations.begin(); i != m_annotations.end(); ++i) {
        if (*i == e) {
            m_annotations.erase(i);
            break;
        }
    }
}

//---------------------------------------------------------
//   clearAnnotations
//---------------------------------------------------------

void Segment::clearAnnotations()
{
    m_annotations.clear();
}

//---------------------------------------------------------
//   scanElements
//---------------------------------------------------------

void Segment::scanElements(std::function<void(EngravingItem*)> func)
{
    bool scanAllTimeSigs = (isType(SegmentType::TimeSigTypes)
                            && style().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() != TimeSigPlacement::NORMAL);
    for (size_t track = 0; track < score()->nstaves() * VOICES; ++track) {
        size_t staffIdx = track / VOICES;
        bool thisMeasureVisible = measure()->visible(staffIdx) && score()->staff(staffIdx)->show();
        if (!scanAllTimeSigs && !thisMeasureVisible) {
            Measure* nextMeasure = measure()->nextMeasure();
            bool nextMeasureVisible = nextMeasure
                                      && nextMeasure->system() == measure()->system()
                                      && nextMeasure->visible(staffIdx)
                                      && score()->staff(staffIdx)->show();
            if (!((isEndBarLineType() && (nextMeasureVisible || measure()->isCutawayClef(staffIdx)))
                  || (isClefType() && measure()->isCutawayClef(staffIdx)))) {
                track += VOICES - 1;
                continue;
            }
        }
        EngravingItem* e = element(track);
        if (e == 0) {
            continue;
        }
        e->scanElements(func);
    }
    for (EngravingItem* e : annotations()) {
        if (!e->systemFlag() && (!measure() || !measure()->visible(e->staffIdx()))) {
            continue;
        }
        e->scanElements(func);
    }
}

//---------------------------------------------------------
//   firstElement
//   This function returns the first main element from a
//   segment, or a barline if it spanns in the staff
//---------------------------------------------------------

EngravingItem* Segment::firstElementForNavigation(staff_idx_t staff) const
{
    if (isChordRestType()) {
        track_idx_t strack = staff * VOICES;
        track_idx_t etrack = strack + VOICES;
        for (track_idx_t v = strack; v < etrack; ++v) {
            EngravingItem* el = element(v);
            if (!el) {
                continue;
            }
            return el->isChord() ? toChord(el)->notes().back() : el;
        }
    } else {
        return getElement(staff);
    }
    return 0;
}

//---------------------------------------------------------
//   lastElement
//   This function returns the last main element from a
//   segment, or a barline if it spanns in the staff
//---------------------------------------------------------

EngravingItem* Segment::lastElementForNavigation(staff_idx_t staff) const
{
    if (segmentType() == SegmentType::ChordRest) {
        for (int voice = static_cast<int>(staff * VOICES + (VOICES - 1)); voice / static_cast<int>(VOICES) == static_cast<int>(staff);
             voice--) {
            EngravingItem* el = element(voice);
            if (!el) {            //there is no chord or rest on this voice
                continue;
            }
            if (el->isChord()) {
                return toChord(el)->notes().front();
            } else {
                return el;
            }
        }
    } else {
        return getElement(staff);
    }

    return 0;
}

//---------------------------------------------------------
//   getElement
//   protected because it is used by the firstElement and
//   lastElement functions when segment types that have
//   just one element to avoid duplicated code
//
//   Use firstElement, or lastElement instead of this
//---------------------------------------------------------

EngravingItem* Segment::getElement(staff_idx_t staff) const
{
    segmentType();
    if (segmentType() == SegmentType::ChordRest) {
        return firstElementForNavigation(staff);
    } else if (segmentType() & (SegmentType::EndBarLine | SegmentType::BarLine | SegmentType::StartRepeatBarLine)) {
        for (int i = static_cast<int>(staff); i >= 0; i--) {
            if (!element(i * VOICES)) {
                continue;
            }
            BarLine* b = toBarLine(element(i * VOICES));
            if (i + b->spanStaff() >= static_cast<int>(staff)) {
                return element(i * VOICES);
            }
        }
    } else {
        return element(staff * VOICES);
    }
    return 0;
}

//---------------------------------------------------------
//   nextAnnotation
//   return next element in _annotations
//---------------------------------------------------------

EngravingItem* Segment::nextAnnotation(EngravingItem* e) const
{
    if (m_annotations.empty() || e == m_annotations.back()) {
        return nullptr;
    }
    auto ei = std::find(m_annotations.begin(), m_annotations.end(), e);
    if (ei == m_annotations.end()) {
        return nullptr;                   // element not found
    }
    // TODO: firstVisibleStaff() for system elements? see Spanner::nextSpanner()
    auto resIt = std::find_if(ei + 1, m_annotations.end(), [e](EngravingItem* nextElem) {
        return nextElem && nextElem->staffIdx() == e->staffIdx();
    });

    return m_annotations.end() == resIt ? nullptr : *resIt;
}

//---------------------------------------------------------
//   prevAnnotation
//   return previous element in _annotations
//---------------------------------------------------------

EngravingItem* Segment::prevAnnotation(EngravingItem* e) const
{
    if (e == m_annotations.front()) {
        return nullptr;
    }
    auto reverseIt = std::find(m_annotations.rbegin(), m_annotations.rend(), e);
    if (reverseIt == m_annotations.rend()) {
        return nullptr;                   // element not found
    }
    // TODO: firstVisibleStaff() for system elements? see Spanner::nextSpanner()
    auto resIt = std::find_if(reverseIt + 1, m_annotations.rend(), [e](EngravingItem* prevElem) {
        return prevElem && prevElem->staffIdx() == e->staffIdx();
    });

    return m_annotations.rend() == resIt ? nullptr : *resIt;
}

//---------------------------------------------------------
//   firstAnnotation
//---------------------------------------------------------

EngravingItem* Segment::firstAnnotation(staff_idx_t activeStaff) const
{
    for (auto i = m_annotations.begin(); i != m_annotations.end(); ++i) {
        // TODO: firstVisibleStaff() for system elements? see Spanner::nextSpanner()
        if ((*i)->staffIdx() == activeStaff) {
            return *i;
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   lastAnnotation
//---------------------------------------------------------

EngravingItem* Segment::lastAnnotation(staff_idx_t activeStaff) const
{
    for (auto i = m_annotations.rbegin(); i != m_annotations.rend(); ++i) {
        // TODO: firstVisibleStaff() for system elements? see Spanner::nextSpanner()
        EngravingItem* e = *i;
        IF_ASSERT_FAILED(e) {
            continue;
        }
        if (e->staffIdx() == activeStaff) {
            return e;
        }
    }
    return nullptr;
}

//--------------------------------------------------------
//   firstInNextSegments
//   Searches for the next segment that has elements on the
//   active staff and returns its first element
//
//   Uses firstElement so it also returns a barline if it
//   spans into the active staff
//--------------------------------------------------------

EngravingItem* Segment::firstInNextSegments(staff_idx_t activeStaff) const
{
    EngravingItem* re = 0;
    const Segment* seg = this;
    while (!re) {
        seg = seg->next1MMenabled();
        if (!seg) {   //end of staff, or score
            break;
        }

        re = seg->firstElementForNavigation(activeStaff);
    }

    if (re) {
        return re;
    }

    if (!seg) {   //end of staff
        if (activeStaff + 1 >= score()->nstaves()) {   //end of score
            return 0;
        }
        seg = score()->firstSegmentMM(SegmentType::All);
        return seg->element((activeStaff + 1) * VOICES);
    }
    return 0;
}

//---------------------------------------------------------
//   firstElementOfSegment
//   returns the first non null element
//---------------------------------------------------------

EngravingItem* Segment::firstElementOfSegment(staff_idx_t activeStaff) const
{
    if (isTimeTickType()) {
        return nullptr;
    }

    for (auto i: m_elist) {
        if (i && i->staffIdx() == activeStaff) {
            if (i->isDurationElement()) {
                DurationElement* de = toDurationElement(i);
                Tuplet* tuplet = de->tuplet();
                if (tuplet && de == tuplet->elements().front()) {
                    return tuplet;
                }
            }

            if (i->isChord()) {
                Chord* chord = toChord(i);
                return chord->firstGraceOrNote();
            } else {
                return i;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   nextElementOfSegment
//   returns the next element after the given element
//---------------------------------------------------------

EngravingItem* Segment::nextElementOfSegment(EngravingItem* e, staff_idx_t activeStaff) const
{
    for (size_t track = 0; track < score()->nstaves() * VOICES - 1; ++track) {
        if (element(track) == 0) {
            continue;
        }
        EngravingItem* el = element(track);
        if (el == e) {
            EngravingItem* next = element(track + 1);
            while (track < score()->nstaves() * VOICES - 1
                   && (!next || next->staffIdx() != activeStaff)) {
                next = element(++track);
            }
            if (!next || next->staffIdx() != activeStaff) {
                return nullptr;
            }
            if (next->isChord()) {
                return toChord(next)->notes().back();
            } else {
                return next;
            }
        }
        if (el->isChord()) {
            std::vector<Note*> notes = toChord(el)->notes();
            auto i = std::find(notes.begin(), notes.end(), e);
            if (i == notes.end()) {
                continue;
            }
            if (i != notes.begin()) {
                return *(i - 1);
            } else {
                EngravingItem* nextEl = element(++track);
                while (track < score()->nstaves() * VOICES - 1
                       && (!nextEl || nextEl->staffIdx() != activeStaff)) {
                    nextEl = element(++track);
                }
                if (!nextEl || nextEl->staffIdx() != activeStaff) {
                    return nullptr;
                }
                if (nextEl->isChord()) {
                    return toChord(nextEl)->notes().back();
                }
                return nextEl;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   prevElementOfSegment
//   returns the previous element before the given element
//---------------------------------------------------------

EngravingItem* Segment::prevElementOfSegment(EngravingItem* e, staff_idx_t activeStaff) const
{
    for (int track = static_cast<int>(score()->nstaves() * VOICES) - 1; track > 0; --track) {
        if (element(track) == 0) {
            continue;
        }
        EngravingItem* el = element(track);
        if (el == e) {
            EngravingItem* prev = element(track - 1);
            while (track > 0
                   && (!prev || prev->staffIdx() != activeStaff)) {
                prev = element(--track);
            }
            if (!prev) {
                return nullptr;
            }
            if (prev->staffIdx() == e->staffIdx()) {
                if (prev->isChord()) {
                    return toChord(prev)->notes().front();
                } else {
                    return prev;
                }
            }
            return nullptr;
        }
        if (el->isChord()) {
            Chord* chord = toChord(el);
            GraceNotesGroup& graceNotesBefore = chord->graceNotesBefore();
            if (!graceNotesBefore.empty()) {
                ChordRest* next = Navigation::prevChordRest(chord);
                if (next) {
                    if (next->isChord()) {
                        return toChord(next)->notes().back();
                    }
                    return toRest(next);
                }
            }

            std::vector<Note*> notes = chord->notes();
            auto i = std::find(notes.begin(), notes.end(), e);
            if (i == notes.end()) {
                continue;
            }
            if (i != --notes.end()) {
                return *(i + 1);
            } else {
                EngravingItem* prevEl = element(--track);
                while (track > 0
                       && (!prevEl || prevEl->staffIdx() != activeStaff)) {
                    prevEl = element(--track);
                }
                if (!prevEl) {
                    return nullptr;
                }
                if (prevEl->staffIdx() == e->staffIdx()) {
                    if (prevEl->isChord()) {
                        return toChord(prevEl)->notes().front();
                    }
                    return prevEl;
                }
                return nullptr;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   lastElementOfSegment
//   returns the last element
//---------------------------------------------------------

EngravingItem* Segment::lastElementOfSegment(staff_idx_t activeStaff) const
{
    if (isTimeTickType()) {
        return nullptr;
    }

    const std::vector<EngravingItem*>& elements = m_elist;
    for (auto it = elements.rbegin(); it != elements.rend(); ++it) {
        EngravingItem* item = *it;
        if (item && item->staffIdx() == activeStaff) {
            if (item->isChord()) {
                Chord* chord = toChord(item);
                if (!chord->graceNotesAfter().empty()) {
                    return chord->graceNotesAfter().back()->notes().back();
                }

                const std::vector<Articulation*>& articulations = chord->articulations();
                if (!articulations.empty()) {
                    Articulation* lastArtic = articulations.back();
                    if (lastArtic->isTapping()) {
                        Tapping* tap = toTapping(lastArtic);
                        if (tap->halfSlurBelow()) {
                            return tap->halfSlurBelow()->frontSegment();
                        } else if (tap->halfSlurAbove()) {
                            return tap->halfSlurAbove()->frontSegment();
                        }
                    }
                    return lastArtic;
                }
                return chord->upNote();
            }
            return item;
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   firstSpanner
//---------------------------------------------------------

Spanner* Segment::firstSpanner(staff_idx_t activeStaff) const
{
    std::multimap<int, Spanner*> mmap = score()->spanner();
    auto range = mmap.equal_range(tick().ticks());
    if (range.first != range.second) {  // range not empty
        for (auto i = range.first; i != range.second; ++i) {
            Spanner* s = i->second;
            if (s->segmentsEmpty()) {
                continue;
            }

            if (s->startSegment() == this) {
                EngravingItem* e = s->startElement();
                if (s->staffIdx() == activeStaff || (e && e->isMeasure() && activeStaff == 0)) {
                    return s;
                }
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   lastSpanner
//---------------------------------------------------------

Spanner* Segment::lastSpanner(staff_idx_t activeStaff) const
{
    std::multimap<int, Spanner*> mmap = score()->spanner();
    auto range = mmap.equal_range(tick().ticks());
    if (range.first != range.second) {  // range not empty
        for (auto i = --range.second;; --i) {
            Spanner* s = i->second;
            if (s->segmentsEmpty()) {
                continue;
            }

            if (s->startSegment() == this) {
                EngravingItem* e = s->startElement();
                if (s->staffIdx() == activeStaff || (e && e->isMeasure() && activeStaff == 0)) {
                    return s;
                }
            }
            if (i == range.first) {
                break;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   notChordRestType
//---------------------------------------------------------

bool Segment::notChordRestType() const
{
    return segmentType() != SegmentType::ChordRest;
}

//---------------------------------------------------------
//   nextElement
//---------------------------------------------------------

EngravingItem* Segment::nextElement(staff_idx_t activeStaff)
{
    EngravingItem* e = score()->selection().element();
    if (!e && !score()->selection().elements().empty()) {
        e = score()->selection().elements().front();
    }
    if (!e) {
        return nullptr;
    }
    switch (e->type()) {
    case ElementType::DYNAMIC:
    case ElementType::HARMONY:
    case ElementType::EXPRESSION:
    case ElementType::SYMBOL:
    case ElementType::FERMATA:
    case ElementType::FRET_DIAGRAM:
    case ElementType::TEMPO_TEXT:
    case ElementType::STAFF_TEXT:
    case ElementType::STAVE_SHARING_LABEL:
    case ElementType::SYSTEM_TEXT:
    case ElementType::TRIPLET_FEEL:
    case ElementType::PLAYTECH_ANNOTATION:
    case ElementType::CAPO:
    case ElementType::STRING_TUNINGS:
    case ElementType::REHEARSAL_MARK:
    case ElementType::MARKER:
    case ElementType::IMAGE:
    case ElementType::TEXT:
    case ElementType::TREMOLOBAR:
    case ElementType::TAB_DURATION_SYMBOL:
    case ElementType::FIGURED_BASS:
    case ElementType::STAFF_STATE:
    case ElementType::INSTRUMENT_CHANGE:
    case ElementType::HARP_DIAGRAM:
    case ElementType::STICKING:
    case ElementType::TUPLET: {
        EngravingItem* next = nullptr;
        if (e->ownershipParent() == this) {
            next = nextAnnotation(e);

            if (next && next->isFretDiagram()) {
                FretDiagram* fretDiagram = toFretDiagram(next);
                if (fretDiagram->harmony()) {
                    next = fretDiagram->harmony();
                }
            }
        }
        if (next) {
            return next;
        } else {
            Spanner* s = firstSpanner(activeStaff);
            if (s) {
                return s->spannerSegments().front();
            }
        }
        Segment* nextSegment = this->next1MMenabled();
        while (nextSegment) {
            EngravingItem* nextEl = nextSegment->firstElementOfSegment(activeStaff);
            if (nextEl) {
                return nextEl;
            }

            if (EngravingItem* annotation = nextSegment->firstAnnotation(activeStaff)) {
                if (annotation && annotation->isFretDiagram()) {
                    FretDiagram* fretDiagram = toFretDiagram(annotation);
                    if (fretDiagram->harmony()) {
                        annotation = fretDiagram->harmony();
                    }
                }

                return annotation;
            }

            nextSegment = nextSegment->next1MMenabled();
        }
        break;
    }
    case ElementType::SEGMENT: {
        if (!m_annotations.empty()) {
            EngravingItem* next = firstAnnotation(activeStaff);
            if (next) {
                if (next->isFretDiagram()) {
                    if (Harmony* harmony = toFretDiagram(next)->harmony()) {
                        return harmony;
                    }
                }

                return next;
            }
        }
        Spanner* sp = firstSpanner(activeStaff);
        if (sp) {
            return sp->spannerSegments().front();
        }

        Segment* nextSegment = this->next1MMenabled();
        while (nextSegment) {
            if (EngravingItem* annotation = nextSegment->firstAnnotation(activeStaff)) {
                return annotation;
            }

            EngravingItem* nextEl = nextSegment->firstElementOfSegment(activeStaff);
            if (nextEl) {
                return nextEl;
            }
            nextSegment = nextSegment->next1MMenabled();
        }
        break;
    }
    default: {
        EngravingItem* p;
        if (e->isTieSegment() || e->isGlissandoSegment() || e->isGuitarBendSegment()) {
            SpannerSegment* s = toSpannerSegment(e);
            Spanner* sp = s->spanner();
            p = sp->startElement();
        } else {
            p = e;
            EngravingItem* pp = p->ownershipParentItem();
            if (pp->isNote() || pp->isRest() || (pp->isChord() && !p->isNote())) {
                p = pp;
            }
        }
        EngravingItem* el = p;
        for (; p && !p->isSegment(); p = p->layoutParent()) {
        }
        Segment* seg = toSegment(p);
        // next in _elist
        EngravingItem* nextEl = seg->nextElementOfSegment(el, activeStaff);
        if (nextEl) {
            return nextEl;
        }
        if (!m_annotations.empty()) {
            EngravingItem* next = seg->firstAnnotation(activeStaff);
            if (next) {
                if (next->isStaffText()) {
                    if (SoundFlag* soundFlag = toStaffText(next)->soundFlag()) {
                        return soundFlag;
                    }
                }
                if (next->isFretDiagram()) {
                    if (Harmony* harmony = toFretDiagram(next)->harmony()) {
                        return harmony;
                    }
                }

                return next;
            }
        }
        Spanner* s = firstSpanner(activeStaff);
        if (s) {
            return s->spannerSegments().front();
        }

        for (SpannerSegment* spannerSeg : system()->spannerSegments()) {
            if (spannerSeg->staffIdx() == activeStaff && spannerSeg->isHammerOnPullOffSegment()) {
                for (HammerOnPullOffText* hopoText : toHammerOnPullOffSegment(spannerSeg)->hopoText()) {
                    if (hopoText->startChord() && hopoText->startChord()->segment() == this) {
                        return hopoText;
                    }
                }
            }
        }

        Segment* nextSegment = seg->next1MMenabled();
        for (; nextSegment && nextSegment->isTimeTickType(); nextSegment = nextSegment->next1MMenabled()) {
            if (EngravingItem* annotation = nextSegment->firstAnnotation(activeStaff)) {
                return annotation;
            }
            if (Spanner* spanner = nextSegment->firstSpanner(activeStaff)) {
                return spanner->spannerSegments().front();
            }
        }
        if (!nextSegment) {
            MeasureBase* mb = measure()->next();
            return mb && mb->isBox() ? mb : Navigation::lastElement(score());
        }

        Measure* nsm = nextSegment->measure();
        if (nsm != measure()) {
            // check for frame, measure elements
            MeasureBase* nmb = measure()->nextMM();
            EngravingItem* nme = nsm->el().empty() ? nullptr : nsm->el().front();
            if (nsm != nmb) {
                return nmb;
            } else if (nme && nme->isTextBase() && nme->staffIdx() == e->staffIdx()) {
                return nme;
            } else if (nme && nme->isLayoutBreak() && e->staffIdx() == 0) {
                return nme;
            } else if (nmb->isEndOfSystemLock()) {
                System* system = nmb->system();
                if (system) {
                    for (SystemLockIndicator* lockInd : system->systemLockIndicators()) {
                        if (nmb->systemLock() == lockInd->systemLock()) {
                            return lockInd;
                        }
                    }
                }
            } else if (nmb->isEndOfPageLock()) {
                System* system = nmb->system();
                PageLockIndicator* pli = system ? system->pageLockIndicator() : nullptr;
                if (pli) {
                    return pli;
                }
            } //TODO: StaffVisibilityIndicator handling
        }

        while (nextSegment) {
            nextEl = nextSegment->firstElementOfSegment(activeStaff);
            if (nextEl) {
                return nextEl;
            }

            if (EngravingItem* annotation = nextSegment->firstAnnotation(activeStaff)) {
                return annotation;
            }

            nextSegment = nextSegment->next1MMenabled();
        }
    }
    break;
    }
    return nullptr;
}

//---------------------------------------------------------
//   prevElement
//---------------------------------------------------------

EngravingItem* Segment::prevElement(staff_idx_t activeStaff)
{
    EngravingItem* e = score()->selection().element();
    if (!e && !score()->selection().elements().empty()) {
        e = score()->selection().elements().back();
    }
    if (!e) {
        return nullptr;
    }
    switch (e->type()) {
    case ElementType::DYNAMIC:
    case ElementType::EXPRESSION:
    case ElementType::HARMONY:
    case ElementType::SYMBOL:
    case ElementType::FERMATA:
    case ElementType::FRET_DIAGRAM:
    case ElementType::TEMPO_TEXT:
    case ElementType::STAFF_TEXT:
    case ElementType::STAVE_SHARING_LABEL:
    case ElementType::SOUND_FLAG:
    case ElementType::SYSTEM_TEXT:
    case ElementType::TRIPLET_FEEL:
    case ElementType::PLAYTECH_ANNOTATION:
    case ElementType::CAPO:
    case ElementType::STRING_TUNINGS:
    case ElementType::REHEARSAL_MARK:
    case ElementType::MARKER:
    case ElementType::IMAGE:
    case ElementType::TEXT:
    case ElementType::TREMOLOBAR:
    case ElementType::TAB_DURATION_SYMBOL:
    case ElementType::FIGURED_BASS:
    case ElementType::STAFF_STATE:
    case ElementType::INSTRUMENT_CHANGE:
    case ElementType::HARP_DIAGRAM:
    case ElementType::STICKING: {
        if (e->isStaffText()) {
            if (SoundFlag* soundFlag = toStaffText(e)->soundFlag()) {
                return soundFlag;
            }
        }

        EngravingItem* prevAnnotation = nullptr;
        if (e->ownershipParent() == this) {
            prevAnnotation = this->prevAnnotation(e);
        }
        if (prevAnnotation) {
            return prevAnnotation;
        } else if (const Segment* prevSeg = prev1()) {
            const Spanner* s = prevSeg->lastSpanner(activeStaff);
            if (s) {
                return s->spannerSegments().back();
            }
        }

        if (notChordRestType()) {
            EngravingItem* lastEl = lastElementOfSegment(activeStaff);
            if (lastEl) {
                return lastEl;
            }
        }
        if (isTimeTickType()) {
            Segment* prevSeg = prev1MMenabled();
            return prevSeg ? prevSeg->lastElementOfSegment(activeStaff) : nullptr;
        }
        track_idx_t track = score()->nstaves() * VOICES - 1;
        Segment* s = this;
        EngravingItem* el = s->element(track);
        while (track > 0 && (!el || el->staffIdx() != activeStaff)) {
            if (s != this) {
                if (EngravingItem* annotation = s->lastAnnotation(activeStaff)) {
                    return annotation;
                }
            }

            el = s->element(--track);

            if (track == 0) {
                track = score()->nstaves() * VOICES - 1;
                s = s->prev1MMenabled();
            }
        }
        if (el->staffIdx() != activeStaff) {
            return nullptr;
        }
        if (el->isChordRest()) {
            ChordRest* cr = this->cr(el->track());
            if (cr) {
                EngravingItem* elCr = cr->lastElementBeforeSegment();
                if (elCr) {
                    return elCr;
                }
            }
        }
        if (el->isChord()) {
            return toChord(el)->lastElementBeforeSegment();
        } else if (el->isNote()) {
            Chord* c = toNote(el)->chord();
            return c->lastElementBeforeSegment();
        } else {
            return el;
        }
    }
    case ElementType::ARPEGGIO:
    case ElementType::CHORD_BRACKET:
    case ElementType::TREMOLO_SINGLECHORD:
    case ElementType::TREMOLO_TWOCHORD: {
        EngravingItem* el = this->element(e->track());
        assert(el->isChord());
        return toChord(el)->prevElement();
    }
    default: {
        EngravingItem* el = e;
        Segment* seg = this;
        if (e->isTieSegment() || e->isGlissandoSegment() || e->isNoteLineSegment()) {
            SpannerSegment* s = toSpannerSegment(e);
            Spanner* sp = s->spanner();
            el = sp->startElement();
            seg = sp->startSegment();
        } else {
            EngravingItem* ep = e->ownershipParentItem();
            if (ep->isNote() || ep->isRest() || (ep->isChord() && !e->isNote())) {
                el = e->ownershipParentItem();
            }
        }

        EngravingItem* prev = seg->prevElementOfSegment(el, activeStaff);
        if (prev) {
            if (prev->isChordRest()) {
                ChordRest* cr = seg->cr(prev->track());
                if (cr) {
                    EngravingItem* elCr = cr->lastElementBeforeSegment();
                    if (elCr) {
                        return elCr;
                    }
                }
            }
            if (prev->isChord()) {
                return toChord(prev)->lastElementBeforeSegment();
            } else if (prev->isNote()) {
                Chord* c = toNote(prev)->chord();
                return c->lastElementBeforeSegment();
            } else {
                return prev;
            }
        } else {
            System* system = seg->system();
            for (SpannerSegment* spannerSeg : system->spannerSegments()) {
                if (spannerSeg->staffIdx() == activeStaff && spannerSeg->isHammerOnPullOffSegment()) {
                    for (HammerOnPullOffText* hopoText : toHammerOnPullOffSegment(spannerSeg)->hopoText()) {
                        if (hopoText->endChord() && hopoText->endChord()->segment() == seg) {
                            return hopoText;
                        }
                    }
                }
            }
        }

        Segment* prevSeg = seg->prev1MMenabled();
        for (; prevSeg && prevSeg->isTimeTickType(); prevSeg = prevSeg->prev1MMenabled()) {
            if (Spanner* spanner = prevSeg->lastSpanner(activeStaff)) {
                return spanner->spannerSegments().front();
            }
            if (EngravingItem* annotation = prevSeg->lastAnnotation(activeStaff)) {
                return annotation;
            }
        }
        if (!prevSeg) {
            MeasureBase* mb = measure()->prev();
            return mb && mb->isBox() ? mb : Navigation::firstElement(score());
        }

        Measure* psm = prevSeg->measure();
        if (psm != measure()) {
            // check for frame, measure elements
            MeasureBase* pmb = measure()->prevMM();
            EngravingItem* me = measure()->el().empty() ? nullptr : measure()->el().back();
            if (me && me->isTextBase() && me->staffIdx() == e->staffIdx()) {
                return me;
            } else if (me && me->isLayoutBreak() && e->staffIdx() == 0) {
                return me;
            } else if (measure()->isEndOfPageLock()) {
                System* system = measure()->system();
                PageLockIndicator* pli = system ? system->pageLockIndicator() : nullptr;
                if (pli) {
                    return pli;
                }
            } else if (measure()->isEndOfSystemLock()) {
                System* system = measure()->system();
                if (system) {
                    for (SystemLockIndicator* lockInd : system->systemLockIndicators()) {
                        if (measure()->systemLock() == lockInd->systemLock()) {
                            return lockInd;
                        }
                    }
                }
            } else if (psm != pmb) {
                return pmb;
            } //TODO: StaffVisibilityIndicator handling
        }

        if (EngravingItem* annotation = prevSeg->lastAnnotation(activeStaff)) {
            return annotation;
        }
        if (!prev) {
            prev = prevSeg->lastElementOfSegment(activeStaff);
        }

        while (!prev && prevSeg) {
            prevSeg = prevSeg->prev1MMenabled();

            if (EngravingItem* annotation = prevSeg->lastAnnotation(activeStaff)) {
                prev = annotation;
            } else {
                prev = prevSeg->lastElementOfSegment(activeStaff);
            }
        }
        if (!prevSeg) {
            return Navigation::firstElement(score());
        }

        if (prevSeg->notChordRestType()) {
            EngravingItem* lastEl = prevSeg->lastElementOfSegment(activeStaff);
            if (lastEl) {
                return lastEl;
            }
        }
        Spanner* s1 = prevSeg->lastSpanner(activeStaff);
        if (s1) {
            return s1->spannerSegments().front();
        } else if (!prevSeg->annotations().empty()) {
            EngravingItem* next = prevSeg->lastAnnotation(activeStaff);
            if (next) {
                return next;
            }
        }
        if (prev->isChordRest() || prev->isNote()) {
            ChordRest* cr = prevSeg->cr(prev->track());
            if (cr) {
                EngravingItem* elCr = cr->lastElementBeforeSegment();
                if (elCr) {
                    return elCr;
                }
            }
        }
        if (prev->isChord()) {
            return toChord(prev)->lastElementBeforeSegment();
        } else if (prev->isNote()) {
            Chord* c = toNote(prev)->chord();
            return c->lastElementBeforeSegment();
        } else {
            return prev;
        }
    }
    }
}

EngravingItem* Segment::firstElement(staff_idx_t staffIdx) const
{
    track_idx_t startTrack = staffIdx * VOICES;
    track_idx_t endTrack = startTrack + VOICES;
    for (track_idx_t track =  startTrack; track < endTrack; ++track) {
        if (EngravingItem* item = m_elist[track]) {
            return item;
        }
    }
    return nullptr;
}

//--------------------------------------------------------
//   lastInPrevSegments
//   Searches for the previous segment that has elements on
//   the active staff and returns its last element
//
//   Uses lastElement so it also returns a barline if it
//   spans into the active staff
//--------------------------------------------------------

EngravingItem* Segment::lastInPrevSegments(staff_idx_t activeStaff) const
{
    EngravingItem* re = 0;
    const Segment* seg = this;

    while (!re) {
        seg = seg->prev1MMenabled();
        if (!seg) {   //end of staff, or score
            break;
        }

        re = seg->lastElementOfSegment(activeStaff);
    }

    if (re) {
        return re;
    }

    if (!seg) {   //end of staff
        if (activeStaff == 0) {   //end of score
            return 0;
        }

        re = 0;
        seg = score()->lastSegmentMM();
        while (true) {
            //if (seg->segmentType() == SegmentType::EndBarLine)
            //      score()->inputState().setTrack((activeStaff - 1) * VOICES ); //correction

            if ((re = seg->lastElementForNavigation(activeStaff - 1)) != 0) {
                return re;
            }

            seg = seg->prev1MMenabled();
        }
    }

    return 0;
}

//---------------------------------------------------------
//   accessibleExtraInfo
//---------------------------------------------------------

String Segment::accessibleExtraInfo() const
{
    String rez;
    if (!annotations().empty()) {
        String temp;
        for (const EngravingItem* a : annotations()) {
            if (!score()->selectionFilter().canSelect(a)) {
                continue;
            }
            switch (a->type()) {
            case ElementType::DYNAMIC:
                //they are added in the chordrest, because they are for only one staff
                break;
            default:
                temp = temp + u' ' + a->accessibleInfo();
            }
        }
        if (!temp.isEmpty()) {
            rez = rez + muse::mtrc("engraving", "Annotations:") + temp;
        }
    }

    String startSpanners;
    String endSpanners;

    auto spanners = score()->spannerMap().findOverlapping(tick().ticks(), tick().ticks());
    for (auto interval : spanners) {
        Spanner* s = interval.value;
        if (!score()->selectionFilter().canSelect(s)) {
            continue;
        }
        if (segmentType() == SegmentType::EndBarLine
            || segmentType() == SegmentType::BarLine
            || segmentType() == SegmentType::StartRepeatBarLine) {
            if (s->isVolta()) {
                continue;
            }
        } else {
            if (s->isVolta() || s->isTie()) {     //ties are added in Note
                continue;
            }
        }

        if (s->tick() == tick()) {
            startSpanners += u" " + muse::mtrc("engraving", "Start of %1").arg(s->accessibleInfo());
        }

        const Segment* seg = 0;
        switch (s->type()) {
        case ElementType::VOLTA:
        case ElementType::SLUR:
            seg = this;
            break;
        default:
            seg = next1MM(SegmentType::ChordRest);
            break;
        }

        if (seg && s->tick2() == seg->tick()) {
            endSpanners += u" " + muse::mtrc("engraving", "End of %1").arg(s->accessibleInfo());
        }
    }

    return rez + startSpanners + endSpanners;
}

//---------------------------------------------------------
//   createShapes
//---------------------------------------------------------

void Segment::createShapes()
{
    setVisible(false);
    for (size_t staffIdx = 0; staffIdx < score()->nstaves(); ++staffIdx) {
        createShape(staffIdx);
    }
}

namespace {
constexpr double DEFAULT_STAFF_HEIGHT_SP = 4.0;
constexpr double SPAN_STAFF_SHAPE_MARGIN_SP = 0.25;

bool isStaffVisibleForSegmentShape(const Measure* m, const Staff* staff, staff_idx_t staffIdx)
{
    const System* sys = m ? m->system() : nullptr;
    return staff && staff->show() && (!sys || staffIdx >= sys->staves().size() || sys->staff(staffIdx)->show());
}

void addMeasureParenGroupsToChordRestShape(const Segment* seg, staff_idx_t staffIdx, Shape& s)
{
    const Measure* m = seg->measure();
    if (!m || !m->parenthesisGroups() || m->parenthesisGroups()->empty()) {
        return;
    }

    const Score* score = seg->score();
    const size_t nstaves = score->nstaves();
    const Staff* curStaff = (staffIdx < nstaves) ? score->staff(staffIdx) : nullptr;
    const bool curStaffVisible = isStaffVisibleForSegmentShape(m, curStaff, staffIdx);
    const double sp = seg->spatium();

    for (const ParenthesisGroup* group : *m->parenthesisGroups()) {
        if (!group || group->empty()) {
            continue;
        }
        // Accidental groups are already included in Note::shape() (TLayout::fillNoteShape);
        // single-chord non-spanStaff note groups are already included in Chord::shape() (ChordLayout::fillShape).
        if (!group->anyParen() || !group->anyParen()->spanStaff()) {
            const Chord* singleNoteChord = nullptr;
            bool allNotesSameChord = true;
            bool allAccidentals = true;
            for (const EngravingItem* groupEl : group->elements()) {
                if (!groupEl) {
                    continue;
                }
                if (!groupEl->isAccidental()) {
                    allAccidentals = false;
                }
                if (groupEl->isNote()) {
                    const Chord* ch = toNote(groupEl)->chord();
                    if (!ch || (singleNoteChord && singleNoteChord != ch)) {
                        allNotesSameChord = false;
                    } else {
                        singleNoteChord = ch;
                    }
                } else {
                    allNotesSameChord = false;
                }
            }
            if (allAccidentals || (allNotesSameChord && singleNoteChord)) {
                continue;
            }
        }

        bool matchesSegment = false;
        bool touchesStaff = false;
        bool isCrossStaff = false;
        staff_idx_t anchorStaff = muse::nidx;
        double minY = DBL_MAX;
        double maxY = -DBL_MAX;
        for (const EngravingItem* groupEl : group->elements()) {
            if (!groupEl || groupEl->ldata()->isSkipDraw()) {
                continue;
            }
            // Exclude non-ChordRest groups (KeySig/Clef/TimeSig/BarLine) sharing rtick == 0
            if (!groupEl->isNote() && !groupEl->isRest() && !groupEl->isAccidental()) {
                continue;
            }
            if (groupEl->tick() != seg->tick()) {
                continue;
            }
            matchesSegment = true;
            const staff_idx_t elStaff = groupEl->vStaffIdx();
            if (elStaff != muse::nidx && (anchorStaff == muse::nidx || elStaff < anchorStaff)) {
                anchorStaff = elStaff;
            }
            if (elStaff == staffIdx) {
                touchesStaff = true;
                const RectF elBbox = groupEl->ldata()->bbox().translated(groupEl->pos());
                if (elBbox.isValid()) {
                    minY = std::min(minY, elBbox.top());
                    maxY = std::max(maxY, elBbox.bottom());
                }
            } else if (elStaff != muse::nidx) {
                isCrossStaff = true;
            }
        }
        if (!matchesSegment) {
            continue;
        }

        const Part* anchorPart = (anchorStaff != muse::nidx && anchorStaff < nstaves && score->staff(anchorStaff))
                                 ? score->staff(anchorStaff)->part()
                                 : nullptr;

        for (Parenthesis* p : { group->leftParen(), group->rightParen() }) {
            if (!p || !p->addToSkyline() || p->ldata()->isSkipDraw() || p->shape().empty()) {
                continue;
            }
            if (p->spanStaff() && !curStaffVisible) {
                continue;
            }

            bool spansThisStaff = false;
            if (p->spanStaff() && anchorStaff != muse::nidx && nstaves > 0 && curStaff
                && (!anchorPart || curStaff->part() == anchorPart)) {
                const staff_idx_t lo = (anchorStaff >= static_cast<staff_idx_t>(p->spanStavesAbove()))
                                       ? (anchorStaff - static_cast<staff_idx_t>(p->spanStavesAbove()))
                                       : 0;
                const staff_idx_t hi = std::min(anchorStaff + static_cast<staff_idx_t>(p->spanStavesBelow()),
                                                nstaves - 1);
                spansThisStaff = (staffIdx >= lo && staffIdx <= hi);
            }

            if (!touchesStaff && !spansThisStaff) {
                continue;
            }

            // Subtract the anchor origin recorded when ParenthesisLayout positioned p so
            // intermediate Segment X moves before final Measure layout never shift the shape.
            const PointF localPos = p->pos() - p->ldata()->anchorOriginInMeasure;
            const bool multiStaffSpan = p->spanStaff() && (p->spanStavesAbove() > 0 || p->spanStavesBelow() > 0);
            if (!isCrossStaff && !multiStaffSpan) {
                s.add(p->shape().translated(localPos));
            } else if (p->spanStaff()) {
                const RectF pBbox = p->ldata()->bbox().translated(localPos);
                const double staffH = curStaff ? curStaff->staffHeight(seg->tick()) : DEFAULT_STAFF_HEIGHT_SP * sp;
                const double margin = SPAN_STAFF_SHAPE_MARGIN_SP * sp;
                s.add(RectF(pBbox.left(), -margin, pBbox.width(), staffH + 2.0 * margin), p);
            } else {
                const RectF pBbox = p->ldata()->bbox().translated(localPos);
                const double yTop = (minY < maxY) ? minY : 0.0;
                const double yHeight = (minY < maxY) ? std::max(maxY - minY, sp) : DEFAULT_STAFF_HEIGHT_SP * sp;
                s.add(RectF(pBbox.left(), yTop, pBbox.width(), yHeight), p);
            }
        }
    }
}

// Reserve horizontal space on staves spanned by a parenthesized cross-staff Arpeggio when this staff has no Chord with
// spanArpeggio() (for example, when this staff contains a Rest).
void addCrossStaffArpeggioToShape(const Segment* seg, staff_idx_t staffIdx, track_idx_t strack, track_idx_t etrack,
                                  const std::vector<EngravingItem*>& elist, Shape& s)
{
    for (track_idx_t track = strack; track < etrack; ++track) {
        const EngravingItem* e = elist[track];
        if (e && e->isChord() && (toChord(e)->arpeggio() || toChord(e)->spanArpeggio())) {
            return;
        }
    }

    const Score* score = seg->score();
    const Staff* curStaff = (staffIdx < score->nstaves()) ? score->staff(staffIdx) : nullptr;
    const double staffH = curStaff ? curStaff->staffHeight(seg->tick()) : DEFAULT_STAFF_HEIGHT_SP* seg->spatium();
    for (const EngravingItem* e : elist) {
        if (!e || !e->isChord()) {
            continue;
        }
        const Arpeggio* arp = toChord(e)->arpeggio();
        if (!arp || (!arp->leftParen() && !arp->rightParen()) || !arp->addToSkyline() || arp->ldata()->isSkipDraw()) {
            continue;
        }
        const staff_idx_t startStf = arp->vStaffIdx();
        if (staffIdx < startStf) {
            continue;
        }
        const staff_idx_t endStf = track2staff(arp->track() + arp->span() - 1);
        bool reachesThisStaff = (staffIdx <= endStf);
        if (!reachesThisStaff && arp->userLen2() > 0.0) {
            const System* sys = seg->measure() ? seg->measure()->system() : nullptr;
            if (sys && startStf < sys->staves().size() && staffIdx < sys->staves().size()
                && sys->staff(staffIdx)->y() > sys->staff(startStf)->y()) {
                const double arpBottomInSys = sys->staff(startStf)->y() + e->pos().y() + arp->pos().y()
                                              + arp->shape().bbox().bottom();
                reachesThisStaff = (arpBottomInSys > sys->staff(staffIdx)->y());
            } else if (staffIdx == startStf + 1 && arp->userLen2() > staffH) {
                reachesThisStaff = true;
            }
        }
        if (reachesThisStaff) {
            const double arpX = e->pos().x() + arp->pos().x();
            const Shape arpShape = arp->shape();
            for (const ShapeElement& arpEl : arpShape.elements()) {
                s.add(RectF(arpX + arpEl.left(), 0.0, arpEl.width(), staffH), arpEl.item() ? arpEl.item() : arp);
            }
        }
    }
}

void addMeasureParenGroupsToNonChordRestShape(const Segment* seg, staff_idx_t staffIdx, Shape& s)
{
    const Measure* m = seg->measure();
    if (!m || !m->parenthesisGroups() || m->parenthesisGroups()->empty()) {
        return;
    }

    const Score* score = seg->score();
    const size_t nstaves = score->nstaves();
    const Staff* curStaff = (staffIdx < nstaves) ? score->staff(staffIdx) : nullptr;
    const bool curStaffVisible = isStaffVisibleForSegmentShape(m, curStaff, staffIdx);

    for (const ParenthesisGroup* group : *m->parenthesisGroups()) {
        if (!group || group->empty()) {
            continue;
        }
        const EngravingItem* firstVisible = nullptr;
        const EngravingItem* lastVisible = nullptr;
        bool allBarLines = true;
        bool hasBarLineInThisSeg = false;
        staff_idx_t minBarStaff = muse::nidx;
        staff_idx_t maxBarStaff = 0;

        for (const EngravingItem* groupEl : group->elements()) {
            if (!groupEl || groupEl->ldata()->isSkipDraw() || !groupEl->visible()) {
                continue;
            }
            if (groupEl->isNote() || groupEl->isRest() || groupEl->isAccidental()) {
                firstVisible = nullptr;
                lastVisible = nullptr;
                allBarLines = false;
                break;
            }
            if (!groupEl->isBarLine()) {
                allBarLines = false;
            } else if (groupEl->ownershipParent() == seg) {
                hasBarLineInThisSeg = true;
                const staff_idx_t stf = groupEl->vStaffIdx();
                if (stf != muse::nidx) {
                    minBarStaff = (minBarStaff == muse::nidx) ? stf : std::min(minBarStaff, stf);
                    maxBarStaff = std::max(maxBarStaff, stf);
                }
            }
            if (!firstVisible) {
                firstVisible = groupEl;
            }
            lastVisible = groupEl;
        }

        if (allBarLines && hasBarLineInThisSeg && minBarStaff != muse::nidx && minBarStaff < maxBarStaff) {
            if (curStaffVisible && staffIdx >= minBarStaff && staffIdx <= maxBarStaff) {
                const double staffH = curStaff ? curStaff->staffHeight(seg->tick()) : DEFAULT_STAFF_HEIGHT_SP* seg->spatium();
                for (Parenthesis* p : { group->leftParen(), group->rightParen() }) {
                    if (p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                        const RectF pBbox = p->ldata()->bbox().translated(p->pos() - p->ldata()->anchorOriginInMeasure);
                        s.add(RectF(pBbox.left(), 0.0, pBbox.width(), staffH), p);
                    }
                }
            }
            continue;
        }
        if (!firstVisible || !lastVisible) {
            continue;
        }

        auto belongsHere = [seg, staffIdx](const EngravingItem* el) {
            return el && el->ownershipParent() == seg && el->vStaffIdx() == staffIdx
                   && (!el->isTimeSig() || toTimeSig(el)->showOnThisStaff());
        };

        if (belongsHere(firstVisible)) {
            if (Parenthesis* p = group->leftParen(); p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                s.add(p->shape().translated(p->pos() - p->ldata()->anchorOriginInMeasure));
            }
        }
        if (belongsHere(lastVisible)) {
            if (Parenthesis* p = group->rightParen(); p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                s.add(p->shape().translated(p->pos() - p->ldata()->anchorOriginInMeasure));
            }
        }
    }
}
} // namespace

//---------------------------------------------------------
//   createShape
//---------------------------------------------------------

void Segment::createShape(staff_idx_t staffIdx)
{
    Shape& s = m_shapes[staffIdx];
    s.clear();

    if (const System* system = this->system()) {
        const std::vector<SysStaff*>& staves = system->staves();

        if (staffIdx < staves.size() && !staves[staffIdx]->show()) {
            return;
        }
    }

    if (!score()->staff(staffIdx)->show()) {
        return;
    }

    track_idx_t strack = staffIdx * VOICES;
    track_idx_t etrack = strack + VOICES;
    for (EngravingItem* e : m_elist) {
        if (!e) {
            continue;
        }
        track_idx_t effectiveTrack = e->vStaffIdx() * VOICES + e->voice();
        if (effectiveTrack >= strack && effectiveTrack < etrack) {
            setVisible(true);
            if (e->isRest() && toRest(e)->isFullMeasureRest() && measure()->hasVoices(e->staffIdx())) {
                // A full measure rest in a measure with multiple voices must be ignored
                // Unless the measure is made of *only* full rests
                bool isAllFullRests = true;
                for (track_idx_t track = strack; track < etrack; ++track) {
                    EngravingItem* element = m_elist[track];
                    if (element && !(element->isRest() && toRest(element)->isFullMeasureRest())) {
                        isAllFullRests = false;
                        break;
                    }
                }
                if (!isAllFullRests) {
                    continue;
                }
            }
            if (e->isMMRest() || (e->isMeasureRepeat() && toMeasureRepeat(e)->numMeasures() > 1)) {
                continue;
            }
            if (e->addToSkyline() || (e->isChordRest() && toChordRest(e)->lyrics().size() > 0)) {
                s.add(e->shape().translate((e->isClef() ? e->ldata()->pos() : e->pos()) + e->staffOffset()));
            }
            // Non-standard trills display a cue note that we must add to shape here
            if (e->isChord()) {
                addArticulationsToShape(toChord(e), s);
            }
        }
    }

    if (isChordRestType()) {
        addMeasureParenGroupsToChordRestShape(this, staffIdx, s);
        addCrossStaffArpeggioToShape(this, staffIdx, strack, etrack, m_elist, s);
    } else {
        addMeasureParenGroupsToNonChordRestShape(this, staffIdx, s);
    }

    for (EngravingItem* e : m_annotations) {
        if (!e || e->staffIdx() != staffIdx) {
            continue;
        }

        setVisible(true);

        // Still include harmony attached to fret diagram
        if (e->isFretDiagram() && !e->addToSkyline() && toFretDiagram(e)->harmony()) {
            e = toHarmony(toFretDiagram(e)->harmony());
        }

        if (!e->addToSkyline()) {
            continue;
        }

        if (e->isHarmony() || e->isFretDiagram()) {
            // TODO: eliminate once and for all this addHorizontalSpace hack [M.S.]
            PointF pos = e->pos();
            // Harmony attached to invisible fret diagram
            const EngravingItem* parent = e->layoutParent();
            if (e->isHarmony() && parent && parent->isFretDiagram()) {
                pos += parent->pos();
            }
            RectF bbox = e->ldata()->bbox().translated(pos);
            if (Parenthesis* p = e->leftParen()) {
                bbox.unite(p->ldata()->bbox().translated(p->pos() + pos));
            }
            if (Parenthesis* p = e->rightParen()) {
                bbox.unite(p->ldata()->bbox().translated(p->pos() + pos));
            }
            s.addHorizontalSpacing(e, bbox.left(), bbox.right());
            if (e->isFretDiagram()) {
                if (Harmony* harmony = toFretDiagram(e)->harmony()) {
                    RectF harmBbox = harmony->ldata()->bbox().translated(harmony->pos() + e->pos());
                    if (Parenthesis* p = harmony->leftParen()) {
                        harmBbox.unite(p->ldata()->bbox().translated(p->pos() + harmony->pos() + e->pos()));
                    }
                    if (Parenthesis* p = harmony->rightParen()) {
                        harmBbox.unite(p->ldata()->bbox().translated(p->pos() + harmony->pos() + e->pos()));
                    }
                    s.addHorizontalSpacing(harmony, harmBbox.left(), harmBbox.right());
                }
            }
        } else if (!e->isRehearsalMark()
                   && !e->isFretDiagram()
                   && !e->isHarmony()
                   && !e->isTempoText()
                   && !e->isDynamic()
                   && !e->isExpression()
                   && !e->isFiguredBass()
                   && !e->isSymbol()
                   && !e->isFSymbol()
                   && !e->isSystemText()
                   && !e->isTripletFeel()
                   && !e->isInstrumentChange()
                   && !e->isArticulationFamily()
                   && !e->isStaffText()
                   && !e->isHarpPedalDiagram()
                   && !e->isPlayTechAnnotation()
                   && !e->isCapo()
                   && !e->isStringTunings()
                   && !e->isPlayCountText()) {
            // annotations added here are candidates for collision detection
            s.add(e->shape().translate(e->pos() + e->staffOffset()));
        }
    }

    for (track_idx_t track = strack; track < etrack; ++track) {
        if (!m_preAppendedItems[track]) {
            continue;
        }
        EngravingItem* item = m_preAppendedItems[track];
        if (item->isGraceNotesGroup()) {
            toGraceNotesGroup(item)->addToShape();
        } else {
            Shape& shape = m_shapes[item->vStaffIdx()];
            shape.add(item->shape().translate(item->pos() + item->staffOffset()));
        }
    }
}

void Segment::addArticulationsToShape(const Chord* chord, Shape& shape)
{
    auto addTappingHalfSlurToShape = [&] (TappingHalfSlur* slur) {
        IF_ASSERT_FAILED(!slur->segmentsEmpty()) {
            return;
        }
        TappingHalfSlurSegment* slurSeg = toTappingHalfSlurSegment(slur->frontSegment());
        Shape slurSegShape = slurSeg->shape();
        // Semi-hack: we don't know the exact position at this stage, but we know that it
        // must end approx on the center of the notehead
        Note* note = slur->up() ? chord->upNote() : chord->downNote();
        double approxPosX = chord->x() + note->x() + 0.5 * note->headWidth() - slurSegShape.right();
        slurSegShape.translateX(approxPosX);
        shape.add(slurSegShape);
    };

    for (Articulation* art : chord->articulations()) {
        if (art->isOrnament() || !art->addToSkyline()) {
            continue;
        }
        shape.add(art->shape().translated(art->pos() + chord->pos()));
        if (art->isTapping()) {
            if (TappingHalfSlur* halfSlur = toTapping(art)->halfSlurAbove()) {
                addTappingHalfSlurToShape(halfSlur);
            }
            if (TappingHalfSlur* halfSlur = toTapping(art)->halfSlurBelow()) {
                addTappingHalfSlurToShape(halfSlur);
            }
        }
    }

    Ornament* ornament = chord->findOrnament();
    if (ornament) {
        Chord* cueNoteChord = ornament->cueNoteChord();
        if (cueNoteChord && cueNoteChord->upNote()->addToSkyline()) {
            shape.add(cueNoteChord->shape().translate(cueNoteChord->pos() + cueNoteChord->staffOffset()));
        }
    }

    if (const ParenthesisGroupList* groups = chord->parenthesisGroups()) {
        for (const ParenthesisGroup* group : *groups) {
            if (!group || group->empty()) {
                continue;
            }
            const bool hasNonLvArticulation = std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationFamily() && !toArticulation(el)->isLaissezVib();
            });
            if (!hasNonLvArticulation) {
                continue;
            }
            for (Parenthesis* paren : { group->leftParen(), group->rightParen() }) {
                if (paren && paren->ldata()->isSetShape() && paren->addToSkyline()) {
                    shape.add(paren->shape().translated(paren->pos() + chord->pos() + chord->staffOffset()));
                }
            }
        }
    }
}

static bool isArticulationOrFermataElement(const EngravingItem* item)
{
    if (!item) {
        return false;
    }
    if (item->isArticulationOrFermata()) {
        return true;
    }
    if (item->isParenthesis()) {
        const EngravingItem* owner = item->ownershipParentItem();
        if (!owner) {
            return false;
        }
        if (owner->isArticulationOrFermata()) {
            return true;
        }
        if (const ParenthesisGroup* group = owner->findParenthesisGroup(toParenthesis(item))) {
            return std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationOrFermata();
            });
        }
    }
    return false;
}

//---------------------------------------------------------
//   minRight
//    calculate minimum distance needed to the right
//---------------------------------------------------------

double Segment::minRight() const
{
    double distance = 0.0;
    for (Shape sh : shapes()) {
        sh.remove_if([](ShapeElement& el) { return isArticulationOrFermataElement(el.item()); });
        distance = std::max(distance, sh.right());
    }
    return distance;
}

double Segment::minLeft() const
{
    double distance = DBL_MAX;
    for (Shape sh : shapes()) {
        sh.remove_if([](ShapeElement& el) { return isArticulationOrFermataElement(el.item()); });
        double l = sh.left();
        if (l < distance) {
            distance = l;
        }
    }
    return distance != DBL_MAX ? -distance : 0.0;
}

void Segment::setSpacing(double val)
{
    m_spacing = val;
}

double Segment::spacing() const
{
    return m_spacing;
}

bool Segment::hasTimeSigAboveStaves() const
{
    return isType(SegmentType::TimeSigTypes)
           && style().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() == TimeSigPlacement::ABOVE_STAVES;
}

bool Segment::makeSpaceForTimeSigAboveStaves() const
{
    bool makeSpace = style().styleB(Sid::timeSigCenterOnBarline)
                     ? style().styleV(Sid::timeSigVSMarginCentered).value<TimeSigVSMargin>() == TimeSigVSMargin::CREATE_SPACE
                     : style().styleV(Sid::timeSigVSMarginNonCentered).value<TimeSigVSMargin>() == TimeSigVSMargin::CREATE_SPACE;
    return hasTimeSigAboveStaves() && makeSpace;
}

bool Segment::hasTimeSigAcrossStaves() const
{
    return isType(SegmentType::TimeSigTypes)
           && style().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() == TimeSigPlacement::ACROSS_STAVES;
}

bool Segment::canWriteSpannerStartEnd(track_idx_t track, const Spanner* spanner) const
{
    staff_idx_t staffIdx = track2staff(track);
    if (isChordRestType() && (element(track) || (!spanner->isVoiceSpecific() && hasElements(staffIdx)))) {
        return true;
    }

    if (isTimeTickType()) {
        Segment* crSegAtSameTick
            = score()->tick2segment(tick(), true, SegmentType::ChordRest, style().styleB(Sid::createMultiMeasureRests));
        if (!crSegAtSameTick || !crSegAtSameTick->canWriteSpannerStartEnd(track, spanner)) {
            return true;
        }
    }

    return score()->lastMeasure()->last() == this;
}

double Segment::elementsTopOffsetFromSkyline(staff_idx_t staffIndex) const
{
    System* segmentSystem = measure()->system();
    SysStaff* staffSystem = segmentSystem ? segmentSystem->staff(staffIndex) : nullptr;

    if (!staffSystem) {
        return 0;
    }

    SkylineLine north = staffSystem->skyline().north();
    int topOffset = INT_MAX;
    for (const ShapeElement& element : north.elements()) {
        Segment* seg = prev1enabled();
        if (!seg) {
            continue;
        }
        bool ok = seg->pagePos().x() <= element.left() && element.left() <= pagePos().x();
        if (!ok) {
            continue;
        }

        if (element.top() < topOffset) {
            topOffset = element.top();
        }
    }

    if (topOffset == INT_MAX) {
        topOffset = 0;
    }

    return topOffset;
}

double Segment::elementsBottomOffsetFromSkyline(staff_idx_t staffIndex) const
{
    System* segmentSystem = measure()->system();
    SysStaff* staffSystem = segmentSystem ? segmentSystem->staff(staffIndex) : nullptr;

    if (!staffSystem) {
        return 0;
    }

    SkylineLine south = staffSystem->skyline().south();
    int bottomOffset = INT_MIN;
    for (const ShapeElement& element : south.elements()) {
        Segment* seg = prev1enabled();
        if (!seg) {
            continue;
        }
        bool ok = seg->pagePos().x() <= element.left() && element.left() <= pagePos().x();
        if (!ok) {
            continue;
        }

        if (element.bottom() > bottomOffset) {
            bottomOffset = element.bottom();
        }
    }

    if (bottomOffset == INT_MIN) {
        bottomOffset = staffSystem->bbox().height();
    }

    return bottomOffset;
}

//------------------------------------------------------
// shortestChordRest()
// returns the shortest chordRest of a segment. IMPORTANT:
// this is not the same as the ticks() of the segment. The
// actual duration of the segment may be shorter than its
// shortest chordRest. Invisible chordRests are ignored.
//------------------------------------------------------
Fraction Segment::shortestChordRest() const
{
    Fraction shortest = measure()->ticks(); // Initializing at the highest possible value ( = time signature of the measure)
    Fraction cur = measure()->ticks();
    for (auto elem : elist()) {
        if (!elem || !elem->staff()->show() || !elem->isChordRest() || (elem->isRest() && toRest(elem)->isGap())
            || (!elem->visible()
                && measure()->hasVoices(elem->staffIdx(), measure()->tick(), measure()->ticks(), /*considerInvisible*/ true))) {
            continue;
        }
        cur = toChordRest(elem)->actualTicks();
        assert(cur.isNotZero());
        if (cur < shortest) {
            shortest = cur;
        }
    }
    return shortest;
}

bool Segment::hasAccidentals() const
{
    if (!isChordRestType()) {
        return false;
    }
    for (EngravingItem* e : elist()) {
        if (!e || !e->isChord() || (e->staff() && !e->staff()->show())) {
            continue;
        }
        for (Note* note : toChord(e)->notes()) {
            if (note->accidental() && note->accidental()->addToSkyline()) {
                return true;
            }
        }
    }
    return false;
}

bool Segment::goesBefore(const Segment* nextSegment) const
{
    Measure* meas = measure();
    Measure* prevMeasure = meas->prevMeasure();
    const bool thisMeasureIsStartRepeat = meas->repeatStart();
    const bool prevMeasureIsEndRepeat = prevMeasure ? prevMeasure->repeatEnd() : false;

    bool thisIsClef = isClefType();
    bool nextIsClef = nextSegment->isClefType();
    bool thisIsBarline = isType(SegmentType::BarLine | SegmentType::EndBarLine | SegmentType::StartRepeatBarLine);
    bool nextIsBarline = nextSegment->isType(SegmentType::BarLine | SegmentType::EndBarLine | SegmentType::StartRepeatBarLine);

    bool thisIsStartRepeat = isStartRepeatBarLineType();
    bool nextIsStartRepeat = nextSegment->isStartRepeatBarLineType();
    bool thisIsKeySig = isKeySigType();
    bool thisIsTimeSig = isTimeSigType();
    bool nextIsKeySig = nextSegment->isKeySigType();
    bool nextIsTimeSig = nextSegment->isTimeSigType();

    // Place non header clefs AFTER header clefs, key signatures, time signatures
    const bool firstSystemMeasure = meas->findSegmentR(SegmentType::HeaderClef, Fraction(0, 1));
    bool thisIsHeader = isHeaderClefType() || (rtick() == Fraction(0, 1) && firstSystemMeasure && !thisIsClef);
    bool nextIsHeader = nextSegment->isHeaderClefType() || (nextSegment->rtick() == Fraction(0, 1) && firstSystemMeasure && !nextIsClef);

    bool thisIsEndOfMeasure = endOfMeasureChange();

    // Place segments in correct place when "Place all changes before the barline" is enabled
    if (thisIsEndOfMeasure && nextSegment->tick() != meas->endTick()) {
        return false;
    }

    if (thisIsEndOfMeasure && nextIsBarline) {
        return true;
    }

    // Place key signatures and time signatures in correct place when "Allow changes between end-start repeats" is enabled
    if ((thisIsKeySig || thisIsTimeSig || thisIsClef) && nextIsStartRepeat && thisMeasureIsStartRepeat && prevMeasureIsEndRepeat) {
        return style().styleB(Sid::changesBetweenEndStartRepeat);
    }
    if ((nextIsKeySig || nextIsTimeSig || nextIsClef) && thisIsStartRepeat && thisMeasureIsStartRepeat && prevMeasureIsEndRepeat) {
        return !style().styleB(Sid::changesBetweenEndStartRepeat);
    }

    if (thisIsClef && nextIsBarline) {
        ClefToBarlinePosition clefPos = ClefToBarlinePosition::AUTO;
        for (EngravingItem* item : elist()) {
            if (item && item->isClef()) {
                clefPos = toClef(item)->clefToBarlinePosition();
                break;
            }
        }
        return clefPos != ClefToBarlinePosition::AFTER;
    }

    if (thisIsBarline && nextIsClef) {
        ClefToBarlinePosition clefPos = ClefToBarlinePosition::AUTO;
        for (EngravingItem* item : nextSegment->elist()) {
            if (item && item->isClef()) {
                clefPos = toClef(item)->clefToBarlinePosition();
                break;
            }
        }
        return clefPos == ClefToBarlinePosition::AFTER;
    }

    if (thisIsClef && (nextIsKeySig || nextIsTimeSig) && rtick() == Fraction(0, 1) && nextSegment->rtick() == Fraction(0, 1)
        && !nextIsHeader && thisMeasureIsStartRepeat && prevMeasureIsEndRepeat) {
        // Between repeats
        return true;
    }

    if ((thisIsKeySig || thisIsTimeSig) && nextIsClef && rtick() == Fraction(0, 1) && nextSegment->rtick() == Fraction(0, 1)
        && !thisIsHeader && thisMeasureIsStartRepeat && prevMeasureIsEndRepeat) {
        // Between repeats
        return false;
    }

    return segmentType() < nextSegment->segmentType();
}
} // namespace mu::engraving
