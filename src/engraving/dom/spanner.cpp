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
#include "spanner.h"

#include "translation.h"

#include "../editing/editdata.h"
#include "../editing/navigation.h"

#include "anchors.h"
#include "chord.h"
#include "chordrest.h"
#include "location.h"
#include "lyrics.h"
#include "measure.h"
#include "note.h"
#include "parenthesis.h"
#include "part.h"
#include "score.h"
#include "segment.h"
#include "staff.h"
#include "system.h"
#include "types/typesconv.h"

#include "log.h"

using namespace mu::engraving;

namespace mu::engraving {
//---------------------------------------------------------
//   SpannerSegment
//---------------------------------------------------------

SpannerSegment::SpannerSegment(const ElementType& type, Spanner* sp, ElementFlags f)
    : EngravingItem(type, sp, f)
{
    setSpannerSegmentType(SpannerSegmentType::SINGLE);
}

SpannerSegment::SpannerSegment(const SpannerSegment& s)
    : EngravingItem(s)
{
    m_spannerSegmentType = s.m_spannerSegmentType;
    m_p2                 = s.m_p2;
    m_offset2            = s.m_offset2;
}

SpannerSegment::~SpannerSegment()
{
    // Clear non-owning layout back-pointers on the spanner's canonical parentheses so reflow/destruction never leaves dangling anchors.
    if (EngravingObject* owner = ownershipParent(); owner&& owner->isSpanner()) {
        Spanner* sp = toSpanner(owner);
        if (Parenthesis* lp = sp->leftParen(); lp && lp->spannerSegment() == this) {
            lp->setSpannerSegment(nullptr);
        }
        if (Parenthesis* rp = sp->rightParen(); rp && rp->spannerSegment() == this) {
            rp->setSpannerSegment(nullptr);
        }
    }

    // A system only places a segment, so it holds a plain back-reference to it: take
    // that reference with us, rather than relying on every deletion site to do it.
    moveToSystem(nullptr);
}

void SpannerSegment::setSpanner(Spanner* val)
{
    setOwnershipParent(val);
}

void SpannerSegment::setOwnershipParent(Spanner* spanner)
{
    EngravingItem::setOwnershipParent(spanner);
}

EngravingItem* SpannerSegment::layoutParent() const
{
    return m_system;
}

EngravingItem* SpannerSegment::accessibleParentItem() const
{
    // Not placed on a system yet, so it is the spanner that lists it;
    // see Spanner::accessibleChildren().
    if (!m_system) {
        if (EngravingItem* owner = ownershipParentItem()) {
            return owner;
        }
    }

    return EngravingItem::accessibleParentItem();
}

EngravingItemList SpannerSegment::accessibleChildren() const
{
    EngravingItemList children = EngravingItem::accessibleChildren();
    if (Spanner* sp = spanner()) {
        if (Parenthesis* lp = sp->leftParen(); lp && lp->spannerSegment() == this) {
            children.push_back(lp);
        }
        if (Parenthesis* rp = sp->rightParen(); rp && rp->spannerSegment() == this) {
            children.push_back(rp);
        }
    }

    return children;
}

void SpannerSegment::scanElements(std::function<void(EngravingItem*)> func)
{
    if (Spanner* sp = spanner()) {
        if (Parenthesis* lp = sp->leftParen(); lp && lp->spannerSegment() == this) {
            lp->scanElements(func);
        }
        if (Parenthesis* rp = sp->rightParen(); rp && rp->spannerSegment() == this) {
            rp->scanElements(func);
        }
    }

    // Visits any layout-generated system-break parentheses owned by this segment, then this segment itself.
    EngravingItem::scanElements(func);
}

bool SpannerSegment::acceptDrop(EditData& data) const
{
    if (data.dropElement && data.dropElement->isParenthesis()) {
        if (Spanner* sp = spanner()) {
            return sp->acceptDrop(data);
        }
    }

    return EngravingItem::acceptDrop(data);
}

EngravingItem* SpannerSegment::drop(Transaction& tx, EditData& data)
{
    if (data.dropElement && data.dropElement->isParenthesis()) {
        if (Spanner* sp = spanner()) {
            return sp->drop(tx, data);
        }
    }

    return EngravingItem::drop(tx, data);
}

//---------------------------------------------------------
//   mag
//---------------------------------------------------------

double SpannerSegment::mag() const
{
    if (spanner()->systemFlag()) {
        return 1.0;
    }
    return staff() ? staff()->staffMag(spanner()->tick()) : 1.0;
}

Fraction SpannerSegment::tick() const
{
    const Spanner* sp = spanner();
    return sp ? sp->tick() : Fraction(0, 1);
}

//---------------------------------------------------------
//   moveToSystem
//---------------------------------------------------------

void SpannerSegment::moveToSystem(System* s)
{
    if (m_system == s) {
        return;
    }
    if (m_system) {
        m_system->remove(this);
    }
    m_system = s;
    if (s) {
        s->add(this);
    }
}

//---------------------------------------------------------
//   spatiumChanged
//---------------------------------------------------------

void SpannerSegment::spatiumChanged(double ov, double nv)
{
    EngravingItem::spatiumChanged(ov, nv);
    if (offsetIsSpatiumDependent()) {
        m_offset2 *= (nv / ov);
    }
}

//---------------------------------------------------------
//   mimeData
//---------------------------------------------------------

muse::ByteArray SpannerSegment::mimeData(const PointF& dragOffset) const
{
    if (dragOffset.isNull()) { // where is dragOffset used?
        return spanner()->mimeData(dragOffset);
    }
    return EngravingItem::mimeData(dragOffset);
}

//---------------------------------------------------------
//   propertyDelegate
//---------------------------------------------------------

PropertyDelegate SpannerSegment::resolvePropertyDelegate(Pid pid) const
{
    switch (pid) {
    case Pid::PLAY:
    case Pid::COLOR:
    case Pid::Z:
    case Pid::VISIBLE:
    case Pid::PLACEMENT:
    case Pid::EXCLUDE_FROM_OTHER_PARTS:
    case Pid::POSITION_LINKED_TO_MASTER:
    case Pid::APPEARANCE_LINKED_TO_MASTER:
    case Pid::SPANNER_TICK:
    case Pid::SPANNER_TICKS:
    case Pid::SPANNER_TRACK2:
        return PropertyDelegate(spanner());
    default: break;
    }

    return PropertyDelegate();
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

engraving::PropertyValue SpannerSegment::getProperty(Pid pid) const
{
    if (const PropertyDelegate d = resolvePropertyDelegate(pid); d.hasDelegate) {
        return d.delegate ? d.delegate->getProperty(pid) : propertyDefault(pid);
    }
    switch (pid) {
    case Pid::OFFSET2:
        return m_offset2;
    default:
        return EngravingItem::getProperty(pid);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool SpannerSegment::setProperty(Pid pid, const PropertyValue& v)
{
    if (const PropertyDelegate d = resolvePropertyDelegate(pid); d.hasDelegate) {
        return d.delegate ? d.delegate->setProperty(pid, v) : false;
    }
    switch (pid) {
    case Pid::OFFSET2:
        m_offset2 = v.value<PointF>();
        triggerLayout();
        break;
    default:
        return EngravingItem::setProperty(pid, v);
    }
    return true;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue SpannerSegment::propertyDefault(Pid pid) const
{
    if (const PropertyDelegate d = resolvePropertyDelegate(pid); d.hasDelegate) {
        return d.delegate ? d.delegate->propertyDefault(pid) : PropertyValue();
    }
    switch (pid) {
    case Pid::OFFSET2:
        return PropertyValue();
    default:
        return EngravingItem::propertyDefault(pid);
    }
}

PointF SpannerSegment::defaultPos() const
{
    return spanner() ? spanner()->defaultPos() : PointF();
}

//---------------------------------------------------------
//   getPropertyStyle
//---------------------------------------------------------

Sid SpannerSegment::getPropertyStyle(Pid pid) const
{
    if (const PropertyDelegate d = resolvePropertyDelegate(pid); d.hasDelegate) {
        return d.delegate ? d.delegate->getPropertyStyle(pid) : Sid::NOSTYLE;
    }
    return EngravingItem::getPropertyStyle(pid);
}

//---------------------------------------------------------
//   resetProperty
//---------------------------------------------------------

void SpannerSegment::resetProperty(Pid pid)
{
    if (const PropertyDelegate d = resolvePropertyDelegate(pid); d.hasDelegate) {
        if (d.delegate) {
            d.delegate->resetProperty(pid);
        }
        return;
    }
    return EngravingItem::resetProperty(pid);
}

//---------------------------------------------------------
//   styleChanged
//---------------------------------------------------------

void SpannerSegment::styleChanged()
{
    spanner()->styleChanged();
}

//---------------------------------------------------------
//   reset
//---------------------------------------------------------

void SpannerSegment::reset()
{
    undoChangeProperty(Pid::OFFSET2, PointF());
    EngravingItem::reset();
    spanner()->reset();
}

//---------------------------------------------------------
//   undoChangeProperty
//---------------------------------------------------------

void SpannerSegment::undoChangeProperty(Pid pid, const PropertyValue& val, PropertyFlags ps)
{
    if (pid == Pid::AUTOPLACE && (val.toBool() == true && !autoplace())) {
        // Switching autoplacement on. Save user-defined
        // placement properties to undo stack.
        undoPushProperty(Pid::OFFSET2);
        // other will be saved in EngravingItem::undoChangeProperty
    }
    EngravingItem::undoChangeProperty(pid, val, ps);
}

//---------------------------------------------------------
//   setSelected
//---------------------------------------------------------

void SpannerSegment::setSelected(bool f)
{
    EngravingItem::setSelected(f);
    if (spanner()->selected() != f) {
        spanner()->setSelected(f);
    }
}

//---------------------------------------------------------
//   setVisible
//---------------------------------------------------------

void SpannerSegment::setVisible(bool f)
{
    if (Spanner* sp = spanner()) {
        sp->setVisible(f);
    }
    EngravingItem::setVisible(f);
}

//---------------------------------------------------------
//   setColor
//---------------------------------------------------------

void SpannerSegment::setColor(const Color& col)
{
    if (Spanner* sp = spanner()) {
        sp->setColor(col);
    }
    EngravingItem::setColor(col);
}

//---------------------------------------------------------
//   setZ
//---------------------------------------------------------

void SpannerSegment::setZ(int val)
{
    if (Spanner* sp = spanner()) {
        sp->setZ(val);
    }
    EngravingItem::setZ(val);
}

//---------------------------------------------------------
//   nextSegmentElement
//---------------------------------------------------------

EngravingItem* SpannerSegment::nextSegmentElement()
{
    return spanner()->nextSegmentElement();
}

//---------------------------------------------------------
//   prevSegmentElement
//---------------------------------------------------------

EngravingItem* SpannerSegment::prevSegmentElement()
{
    return spanner()->prevSegmentElement();
}

//---------------------------------------------------------
//   accessibleInfo
//---------------------------------------------------------

String SpannerSegment::accessibleInfo() const
{
    return spanner()->accessibleInfo();
}

//---------------------------------------------------------
//   triggerLayout
//---------------------------------------------------------

void SpannerSegment::triggerLayout() const
{
    if (Spanner* sp = spanner()) {
        sp->triggerLayout();
    }
}

std::list<EngravingObject*> SpannerSegment::linkListForPropertyPropagation() const
{
    std::list<EngravingObject*> result;
    result.push_back(const_cast<SpannerSegment*>(this));

    if (isMiddleType()) {
        return result;
    }

    const Spanner* sp = spanner();
    for (const EngravingObject* linkedSpanner : sp->linkList()) {
        if (linkedSpanner == sp || toSpanner(linkedSpanner)->placement() != sp->placement()) {
            continue;
        }
        const std::vector<SpannerSegment*>& linkedSegments = toSpanner(linkedSpanner)->spannerSegments();
        if (linkedSegments.empty()) {
            continue;
        }
        if (isSingleBeginType()) {
            result.push_back(linkedSegments.front());
        } else if (isSingleEndType()) {
            result.push_back(linkedSegments.back());
        }
    }

    return result;
}

bool SpannerSegment::isPropertyLinkedToMaster(Pid id) const
{
    bool linkedForSpannerSegment = EngravingItem::isPropertyLinkedToMaster(id);
    if (!linkedForSpannerSegment) {
        return false;
    }

    // The property is linked for the spanner segment, but may be unlinked for the spanner, in which case we consider it unlinked
    return spanner()->isPropertyLinkedToMaster(id);
}

bool SpannerSegment::isUserModified() const
{
    bool modified = !autoplace() || !visible()
                    || (propertyFlags(Pid::MIN_DISTANCE) == PropertyFlags::UNSTYLED
                        || getProperty(Pid::MIN_DISTANCE) != propertyDefault(Pid::MIN_DISTANCE))
                    || (!offset().isNull() || !userOff2().isNull());

    return modified;
}

bool SpannerSegment::allowTimeAnchor() const
{
    return spanner()->allowTimeAnchor();
}

int SpannerSegment::subtype() const
{
    return spanner()->subtype();
}

TranslatableString SpannerSegment::subtypeUserName() const
{
    return spanner()->subtypeUserName();
}

//---------------------------------------------------------
//   Spanner
//---------------------------------------------------------

Spanner::Spanner(const ElementType& type, EngravingObject* parent, ElementFlags f)
    : EngravingItem(type, parent, f)
{
}

Spanner::Spanner(const Spanner& s)
    : EngravingItem(s)
{
    m_playSpanner  = s.m_playSpanner;
    m_startElement = s.m_startElement;
    m_endElement   = s.m_endElement;
    m_tick         = s.m_tick;
    m_ticks        = s.m_ticks;
    m_track2       = s.m_track2;

    for (auto* segment : s.m_segments) {
        SpannerSegment* newSegment = toSpannerSegment(segment->clone());
        add(newSegment);   // reparents the clone to this spanner
    }
}

Spanner::~Spanner()
{
    // A spanner owns its segments (they are its DOM children), so it has to free
    // them. Without this they would only be unparented onto the dummy, where they
    // would sit until the score is destroyed - with a dangling spanner() pointer.
    eraseSpannerSegments();
}

//---------------------------------------------------------
//   mag
//---------------------------------------------------------

double Spanner::mag() const
{
    if (systemFlag()) {
        return 1.0;
    }
    return staff() ? staff()->staffMag(tick()) : 1.0;
}

//---------------------------------------------------------
//   add
//---------------------------------------------------------

void Spanner::add(EngravingItem* e)
{
    if (e->isParenthesis()) {
        e->setOwnershipParent(this);
        EngravingItem::add(e);
        e->added();
        return;
    }

    SpannerSegment* ls = toSpannerSegment(e);
    ls->setSpanner(this);
    ls->setSelected(selected());
    ls->setTrack(track());
//      ls->setAutoplace(autoplace());
    ls->EngravingItem::setZ(z());
    ls->EngravingItem::setVisible(visible());
    m_segments.push_back(ls);
    e->added();
}

//---------------------------------------------------------
//   remove
//---------------------------------------------------------

void Spanner::remove(EngravingItem* e)
{
    if (e->isParenthesis()) {
        toParenthesis(e)->setSpannerSegment(nullptr);
        EngravingItem::remove(e);
        e->removed();
        return;
    }

    SpannerSegment* ss = toSpannerSegment(e);
    if (ss->system()) {
        ss->system()->remove(ss);
    }
    m_segments.erase(std::remove(m_segments.begin(), m_segments.end(), ss), m_segments.end());
}

void Spanner::removed()
{
    if (Parenthesis* lp = leftParen()) {
        lp->setSpannerSegment(nullptr);
    }
    if (Parenthesis* rp = rightParen()) {
        rp->setSpannerSegment(nullptr);
    }

    for (SpannerSegment* seg : m_segments) {
        seg->moveToSystem(nullptr);
    }

    for (SpannerSegment* seg : m_unusedSegments) {
        seg->moveToSystem(nullptr);
    }
}

EngravingItemList Spanner::accessibleChildren() const
{
    // A segment placed on a system belongs to that system in the accessibility tree,
    // and canonical spanner parentheses anchored to a segment via non-owning m_spannerSegment
    // belong to that segment; see SpannerSegment::accessibleChildren().
    EngravingItemList children = EngravingItem::accessibleChildren();
    muse::remove_if(children, [](EngravingItem* item) {
        return (item->isSpannerSegment() && toSpannerSegment(item)->system())
               || (item->isParenthesis() && toParenthesis(item)->spannerSegment());
    });

    return children;
}

//---------------------------------------------------------
//   removeUnmanaged
//
//    Remove the Spanner and its segments from objects which may know about them
//
//    This method and the following are used for spanners which are contained within compound elements
//    which manage their parts themselves without using the standard management supplied by Score;
//    Example can be the LyricsLine within a Lyrics element or the FiguredBassLine within a FiguredBass
//    (not implemented yet).
//---------------------------------------------------------

void Spanner::removeUnmanaged()
{
    for (SpannerSegment* ss : spannerSegments()) {
        if (ss->system()) {
            ss->moveToSystem(nullptr);
        }
    }
    score()->removeUnmanagedSpanner(this);
}

//---------------------------------------------------------
//   insertTimeUnmanaged
//---------------------------------------------------------

void Spanner::insertTimeUnmanaged(const Fraction& fromTick, const Fraction& len)
{
    Fraction newTick1 = tick();
    Fraction newTick2 = tick2();

    // check spanner start and end point
    if (len > Fraction(0, 1)) {            // adding time
        if (tick() >= fromTick) {          // start after insertion point: shift start to right
            newTick1 += len;
        }
        if (tick2() > fromTick) {         // end after insertion point: shift end to right
            newTick2 += len;
        }
    }
    if (len < Fraction(0, 1)) {            // removing time
        Fraction toTick = fromTick - len;
        if (tick() > fromTick) {          // start after beginning of removed time
            if (tick() < toTick) {        // start within removed time: bring start at removing point
                if (ownershipParent()) {
                    ownershipParentItem()->remove(this);
                    return;
                } else {
                    newTick1 = fromTick;
                }
            } else {                      // start after removed time: shift start to left
                newTick1 += len;
            }
        }
        if (tick2() > fromTick) {         // end after start of removed time
            if (tick2() < toTick) {       // end within removed time: bring end at removing point
                newTick2 = fromTick;
            } else {                      // end after removed time: shift end to left
                newTick2 += len;
            }
        }
    }

    // update properties as required
    if (newTick2 <= newTick1) {                 // if no longer any span: remove it
        if (ownershipParent()) {
            ownershipParentItem()->remove(this);
        }
    } else {                                    // if either TICKS or TICK did change, update property
        if (newTick2 - newTick1 != tick2() - tick()) {
            setProperty(Pid::SPANNER_TICKS, newTick2 - newTick1);
        }
        if (newTick1 != tick()) {
            setProperty(Pid::SPANNER_TICK, newTick1);
        }
    }
}

//---------------------------------------------------------
//   isVisibleCR
//---------------------------------------------------------

static bool isVisibleCR(EngravingItem* e)
{
    if (!e || !e->isChordRest()) {
        return true;  // assume visible
    }
    ChordRest* cr = toChordRest(e);
    return cr->measure()->visible(cr->staffIdx());
}

//---------------------------------------------------------
//   eitherEndVisible
//---------------------------------------------------------

bool Spanner::eitherEndVisible() const
{
    if (isVolta()) {
        return true;
    }
    if (!score()->staff(staffIdx())->show()) {
        return false;
    }
    return isVisibleCR(startElement()) || isVisibleCR(endElement());
}

//---------------------------------------------------------
//   setScore
//---------------------------------------------------------

void Spanner::setScore(Score* s)
{
    EngravingItem::setScore(s);
    for (SpannerSegment* seg : m_segments) {
        seg->setScore(s);
    }
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue Spanner::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::PLAY:
        return m_playSpanner;
    case Pid::SPANNER_TICK:
        return m_tick;
    case Pid::SPANNER_TICKS:
        return m_ticks;
    case Pid::SPANNER_TRACK2:
        return track2();
    case Pid::LOCATION_STAVES:
        return (track2() / VOICES) - (track() / VOICES);
    case Pid::LOCATION_VOICES:
        return (track2() % VOICES) - (track() / VOICES);
    case Pid::LOCATION_FRACTIONS:
        return m_ticks;
    case Pid::LOCATION_MEASURES:
    case Pid::LOCATION_GRACE:
    case Pid::LOCATION_NOTE:
        return Location::getLocationProperty(propertyId, startElement(), endElement());
    default:
        break;
    }
    return EngravingItem::getProperty(propertyId);
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool Spanner::setProperty(Pid propertyId, const PropertyValue& v)
{
    switch (propertyId) {
    case Pid::PLAY:
        setPlaySpanner(v.toBool());
        break;
    case Pid::SPANNER_TICK:
        triggerLayout();           // spanner may have moved to another system
        setTick(v.value<Fraction>());
        if (score() && isInSpannerMap() && score()->spannerMap().removeSpanner(this)) {
            score()->addSpanner(this, /*computeStartEnd =*/ false);
        }
        break;
    case Pid::SPANNER_TICKS:
        triggerLayout();           // spanner may now span for a smaller number of systems
        setTicks(v.value<Fraction>());
        setEndElement(0);                 // invalidate
        break;
    case Pid::TRACK:
        setTrack(v.value<track_idx_t>());
        setStartElement(0);               // invalidate
        break;
    case Pid::SPANNER_TRACK2:
        setTrack2(v.value<track_idx_t>());
        setEndElement(0);                 // invalidate
        break;
    case Pid::POSITION_LINKED_TO_MASTER:
        setPositionLinkedToMaster(v.toBool());
        if (isPositionLinkedToMaster()) {
            for (SpannerSegment* seg : spannerSegments()) {
                seg->relinkPropertiesToMaster(PropertyGroup::POSITION);
            }
            relinkPropertiesToMaster(PropertyGroup::POSITION);
        }
        break;
    case Pid::APPEARANCE_LINKED_TO_MASTER:
        setAppearanceLinkedToMaster(v.toBool());
        if (isAppearanceLinkedToMaster()) {
            for (SpannerSegment* seg : spannerSegments()) {
                seg->relinkPropertiesToMaster(PropertyGroup::APPEARANCE);
            }
            relinkPropertiesToMaster(PropertyGroup::APPEARANCE);
        }
        break;
    default:
        return EngravingItem::setProperty(propertyId, v);
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue Spanner::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::PLAY:
        return true;
    default:
        break;
    }
    return EngravingItem::propertyDefault(propertyId);
}

//---------------------------------------------------------
//   computeStartElement
//---------------------------------------------------------

void Spanner::computeStartElement()
{
    EngravingItem* oldStartElement = m_startElement;

    doComputeStartElement();

    if (oldStartElement && oldStartElement->isChord()) {
        toChord(oldStartElement)->removeStartingSpanner(this);
    }

    Chord* startChord = m_startElement && m_startElement->isChord() ? toChord(m_startElement) : nullptr;
    if (startChord) {
        startChord->addStartingSpanner(this);
    }
}

void Spanner::doComputeStartElement()
{
    switch (anchor()) {
    case Anchor::SEGMENT: {
        Segment* startSeg = startSegment();
        if (!startSeg) {
            return;
        }
        if (systemFlag()) {
            m_startElement = startSegment();
        } else {
            EngravingItem* startEl = startSeg->element(track());
            if (startEl) {
                m_startElement = startEl;
            } else {
                m_startElement = startSeg->firstElement(track2staff(track()));
            }
        }
    }
    break;

    case Anchor::MEASURE:
        m_startElement = score()->tick2measure(tick());
        break;

    case Anchor::CHORDREST:
        m_startElement = startCR();
        break;
    case Anchor::NOTE:
        break;
    }
}

//---------------------------------------------------------
//   computeEndElement
//---------------------------------------------------------

void Spanner::computeEndElement()
{
    if (score()->isPaletteScore()) {
        m_endElement = nullptr;
        return;
    }

    EngravingItem* oldEndElement = m_endElement;

    doComputeEndElement();

    if (oldEndElement && oldEndElement->isChord()) {
        toChord(oldEndElement)->removeEndingSpanner(this);
    }

    Chord* endChord = m_endElement && m_endElement->isChord() ? toChord(m_endElement) : nullptr;
    if (endChord) {
        endChord->addEndingSpanner(this);
    }
}

void Spanner::doComputeEndElement()
{
    switch (anchor()) {
    case Anchor::SEGMENT: {
        Segment* endSeg = endSegment();
        if (!endSeg) {
            return;
        }
        if (systemFlag()) {
            m_endElement = endSeg;
        } else {
            track_idx_t trackIdx = effectiveTrack2();
            EngravingItem* endEl = endSeg->element(trackIdx);
            if (endEl) {
                m_endElement = endEl;
            } else {
                m_endElement = endSeg->firstElement(track2staff(trackIdx));
            }
        }
    }
    break;

    case Anchor::MEASURE:
        m_endElement = score()->tick2measure(tick2() - Fraction(1, 1920));
        break;

    case Anchor::NOTE:
        break;
    case Anchor::CHORDREST:
        m_endElement = endCR();
        break;
    }
}

bool Spanner::canBeCrossStaff() const
{
    switch (type()) {
    case ElementType::SLUR:
    case ElementType::TIE:
    case ElementType::ARPEGGIO:
    case ElementType::CHORD_BRACKET:
    case ElementType::GLISSANDO:
    case ElementType::NOTELINE:
        return true;
    default:
        return false;
    }
}

//---------------------------------------------------------
//   startElementFromSpanner
//
//    Given a Spanner and an end element, determines a start element suitable for the end
//    element of a new Spanner, so that it is 'parallel' to the old one.
//    Can be used while cloning a linked Spanner, to update the cloned spanner start and end elements
//    (Spanner(const Spanner&) copies start and end elements from the original to the copy).
//    NOTES:      Only spanners with Anchor::NOTE are currently supported.
//                Going back from end to start ensures the 'other' anchor of this is already set up
//                      (for instance, while cloning staves)
//---------------------------------------------------------

Note* Spanner::startElementFromSpanner(Spanner* sp, EngravingItem* newEnd)
{
    if (sp->anchor() != Anchor::NOTE) {
        return nullptr;
    }

    Note* oldStart   = toNote(sp->startElement());
    Note* oldEnd     = toNote(sp->endElement());
    if (oldStart == nullptr || oldEnd == nullptr) {
        return nullptr;
    }
    Note* newStart   = nullptr;
    Score* score      = newEnd->score();
    // determine the track where to expect the 'parallel' start element
    track_idx_t newTrack    = (newEnd->track() - oldEnd->track()) + oldStart->track();
    // look in notes linked to oldStart for a note with the
    // same score as new score and appropriate track
    for (EngravingObject* newEl : oldStart->linkList()) {
        if (toNote(newEl)->score() == score && toNote(newEl)->track() == newTrack) {
            newStart = toNote(newEl);
            break;
        }
    }
    return newStart;
}

//---------------------------------------------------------
//   endElementFromSpanner
//
//    Given a Spanner and a start element, determines an end element suitable for the start
//    element of a new Spanner, so that it is 'parallel' to the old one.
//    Can be used while cloning a linked Spanner, to update the cloned spanner start and end elements
//    (Spanner(const Spanner&) copies start and end elements from the original to the copy).
//    NOTES:      Only spanners with Anchor::NOTE are currently supported.
//---------------------------------------------------------

Note* Spanner::endElementFromSpanner(Spanner* sp, EngravingItem* newStart)
{
    if (sp->anchor() != Anchor::NOTE) {
        return nullptr;
    }

    Note* oldStart   = toNote(sp->startElement());
    Note* oldEnd     = toNote(sp->endElement());
    if (oldStart == nullptr || oldEnd == nullptr) {
        return nullptr;
    }
    Note* newEnd     = nullptr;
    Score* score      = newStart->score();
    // determine the track where to expect the 'parallel' start element
    track_idx_t newTrack    = newStart->track() + (oldEnd->track() - oldStart->track());
    // look in notes linked to oldEnd for a note with the
    // same score as new score and appropriate track
    for (EngravingObject* newEl : oldEnd->linkList()) {
        if (toNote(newEl)->score() == score && toNote(newEl)->track() == newTrack) {
            newEnd = toNote(newEl);
            break;
        }
    }
    return newEnd;
}

//---------------------------------------------------------
//   setNoteSpan
//
//    Sets up all the variables congruent with given start and end note anchors.
//---------------------------------------------------------

void Spanner::setNoteSpan(Note* startNote, Note* endNote)
{
    if (anchor() != Anchor::NOTE) {
        return;
    }

    Score* score = startNote ? startNote->score() : endNote->score();
    Note* parent = startNote ? startNote : endNote;
    Fraction tick = startNote ? startNote->tick() : endNote->tick();
    Fraction endTick = endNote ? endNote->tick() : startNote->tick();
    track_idx_t track = startNote ? startNote->track() : endNote->track();
    track_idx_t endTrack = endNote ? endNote->track() : startNote->track();

    setScore(score);
    setOwnershipParent(parent);
    setStartElement(startNote);
    setEndElement(endNote);
    setTick(tick);
    setTick2(endTick);
    setTrack(track);
    setTrack2(endTrack);
}

//---------------------------------------------------------
//   startChord
//---------------------------------------------------------

Chord* Spanner::startChord()
{
    if (anchor() != Anchor::CHORDREST) {
        return nullptr;
    }
    if (!m_startElement) {
        m_startElement = findStartChord();
    }

    if (m_startElement && m_startElement->isChord()) {
        return toChord(m_startElement);
    }

    return nullptr;
}

//---------------------------------------------------------
//   endChord
//---------------------------------------------------------

Chord* Spanner::endChord()
{
    if (anchor() != Anchor::CHORDREST) {
        return nullptr;
    }
    if (!m_endElement && type() == ElementType::SLUR) {
        m_endElement = findEndChord();
    }

    if (m_endElement && m_endElement->isChord()) {
        return toChord(m_endElement);
    }

    return nullptr;
}

//---------------------------------------------------------
//   startCR
//---------------------------------------------------------

ChordRest* Spanner::startCR()
{
    assert(anchor() == Anchor::SEGMENT || anchor() == Anchor::CHORDREST);
    if (!m_startElement || m_startElement->score() != score()) {
        // TODO: This is a bit weird and prevents this method from being const...
        m_startElement = findStartCR();
    }
    return (m_startElement && m_startElement->isChordRest()) ? toChordRest(m_startElement) : nullptr;
}

//---------------------------------------------------------
//   endCR
//---------------------------------------------------------

ChordRest* Spanner::endCR()
{
    assert(anchor() == Anchor::SEGMENT || anchor() == Anchor::CHORDREST);
    if ((!m_endElement || m_endElement->score() != score())) {
        // TODO: This is a bit weird and prevents this method from being const...
        m_endElement = findEndCR();
    }
    return (m_endElement && m_endElement->isChordRest()) ? toChordRest(m_endElement) : nullptr;
}

//---------------------------------------------------------
//   findStartChord
//---------------------------------------------------------

Chord* Spanner::findStartChord() const
{
    assert(anchor() == Anchor::CHORDREST);
    ChordRest* cr = score()->findCR(tick(), track());
    return cr && cr->isChord() ? toChord(cr) : nullptr;
}

//---------------------------------------------------------
//   findEndChord
//---------------------------------------------------------

Chord* Spanner::findEndChord() const
{
    assert(anchor() == Anchor::CHORDREST);
    Segment* s = score()->tick2segmentMM(tick2(), false, SegmentType::ChordRest);
    ChordRest* endCR = s ? toChordRest(s->element(track2())) : nullptr;
    if (endCR && !endCR->isChord()) {
        endCR = nullptr;
    }
    return toChord(endCR);
}

//---------------------------------------------------------
//   findStartCR
//---------------------------------------------------------

ChordRest* Spanner::findStartCR() const
{
    assert(anchor() == Anchor::SEGMENT || anchor() == Anchor::CHORDREST);
    return score()->findCR(tick(), track());
}

//---------------------------------------------------------
//   findEndCR
//---------------------------------------------------------

ChordRest* Spanner::findEndCR() const
{
    assert(anchor() == Anchor::SEGMENT || anchor() == Anchor::CHORDREST);
    Segment* s = score()->tick2segmentMM(tick2(), false, SegmentType::ChordRest);
    const track_idx_t tr2 = effectiveTrack2();
    ChordRest* endCR = s ? toChordRest(s->element(tr2)) : nullptr;
    return endCR;
}

//---------------------------------------------------------
//   startSegment
//---------------------------------------------------------

Segment* Spanner::startSegment() const
{
    assert(score() != NULL);

    bool mmRest = style().styleB(Sid::createMultiMeasureRests);
    Fraction startTick = tick();
    track_idx_t trackIdx = track();
    staff_idx_t staffIdx = track2staff(trackIdx);

    Segment* startSeg = score()->tick2segment(startTick, true, SegmentType::ChordRest, mmRest);

    if (!startSeg || !startSeg->hasElements(staffIdx) || (isVoiceSpecific() && !startSeg->element(trackIdx))) {
        startSeg = score()->tick2segment(startTick, true, SegmentType::TimeTick, mmRest);
    }

    // The TimeTick segment may already exist (created for another staff) without an anchor on this staff
    if (startSeg && startSeg->isTimeTickType() && !startSeg->element(staff2track(staffIdx))) {
        Measure* measure = startSeg->measure();
        EditTimeTickAnchors::createTimeTickAnchor(measure, startSeg->rtick(), staffIdx);
        EditTimeTickAnchors::updateLayout(measure);
    }

    if (!startSeg && startTick < score()->endTick()) {
        Measure* measure = mmRest ? score()->tick2measureMM(startTick) : score()->tick2measure(startTick);
        if (measure) {
            TimeTickAnchor* anchor = EditTimeTickAnchors::createTimeTickAnchor(measure, startTick - measure->tick(), track2staff(trackIdx));
            IF_ASSERT_FAILED(anchor) {
                return nullptr;
            }
            EditTimeTickAnchors::updateLayout(measure);
            return anchor->segment();
        }
    }

    if (!startSeg) {
        startSeg = score()->tick2rightSegment(startTick, mmRest);
    }

    return startSeg;
}

//---------------------------------------------------------
//   endSegment
//---------------------------------------------------------

Segment* Spanner::endSegment() const
{
    assert(score() != NULL);

    bool mmRest = style().styleB(Sid::createMultiMeasureRests);
    Fraction endTick = tick2();
    track_idx_t trackIdx = effectiveTrack2();
    staff_idx_t staffIdx = track2staff(trackIdx);

    Segment* endSeg = score()->tick2segment(endTick, true, SegmentType::ChordRest, mmRest);

    if (!endSeg || !endSeg->hasElements(staffIdx) || (isVoiceSpecific() && !endSeg->element(trackIdx))) {
        endSeg = score()->tick2segment(endTick, true, SegmentType::TimeTick, mmRest);
    }

    // The TimeTick segment may already exist (created for another staff) without an anchor on this staff
    if (endSeg && endSeg->isTimeTickType() && !endSeg->element(staff2track(staffIdx))) {
        Measure* measure = endSeg->measure();
        EditTimeTickAnchors::createTimeTickAnchor(measure, endSeg->rtick(), staffIdx);
        EditTimeTickAnchors::updateLayout(measure);
    }

    if (!endSeg && !endTick.isZero()) {
        Measure* measure = mmRest ? score()->tick2measureMM(endTick) : score()->tick2measure(endTick);
        if (measure) {
            TimeTickAnchor* anchor = EditTimeTickAnchors::createTimeTickAnchor(measure, endTick - measure->tick(), track2staff(trackIdx));
            EditTimeTickAnchors::updateLayout(measure);
            return anchor->segment();
        }
    }

    if (!endSeg) {
        endSeg = score()->tick2leftSegment(endTick, mmRest);
    }

    return endSeg;
}

bool Spanner::elementAppliesToTrack(const track_idx_t refTrack) const
{
    if (!hasVoiceAssignmentProperties()) {
        return refTrack == track() || refTrack == track2();
    }

    const VoiceAssignment voiceAssignment = getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();

    return EngravingItem::elementAppliesToTrack(track(), refTrack, voiceAssignment, part()) || EngravingItem::elementAppliesToTrack(
        track2(), refTrack, voiceAssignment, part());
}

//---------------------------------------------------------
//   startMeasure
//---------------------------------------------------------

Measure* Spanner::startMeasure() const
{
    return toMeasure(m_startElement);
}

//---------------------------------------------------------
//   endMeasure
//---------------------------------------------------------

Measure* Spanner::endMeasure() const
{
    assert(anchor() == Spanner::Anchor::MEASURE);
    return toMeasure(m_endElement);
}

Measure* Spanner::findStartMeasure() const
{
    if (!m_startElement) {
        return nullptr;
    }

    return toMeasure(m_startElement->findAncestor(ElementType::MEASURE));
}

Measure* Spanner::findEndMeasure() const
{
    if (!m_endElement) {
        return nullptr;
    }

    return toMeasure(m_endElement->findAncestor(ElementType::MEASURE));
}

//---------------------------------------------------------
//   setSelected
//---------------------------------------------------------

void Spanner::setSelected(bool f)
{
    EngravingItem::setSelected(f);

    for (SpannerSegment* ss : spannerSegments()) {
        if (ss->selected() != f) {
            ss->setSelected(f);
        }
    }
}

//---------------------------------------------------------
//   setVisible
//---------------------------------------------------------

void Spanner::setVisible(bool f)
{
    for (SpannerSegment* ss : spannerSegments()) {
        ss->EngravingItem::setVisible(f);
    }
    EngravingItem::setVisible(f);
}

//---------------------------------------------------------
//   setAutoplace
//---------------------------------------------------------

void Spanner::setAutoplace(bool f)
{
    for (SpannerSegment* ss : spannerSegments()) {
        ss->EngravingItem::setAutoplace(f);
    }
    EngravingItem::setAutoplace(f);
}

//---------------------------------------------------------
//   setColor
//---------------------------------------------------------

void Spanner::setColor(const Color& col)
{
    for (SpannerSegment* ss : spannerSegments()) {
        ss->EngravingItem::setColor(col);
    }
    EngravingItem::setColor(col);
}

//---------------------------------------------------------
//   setZ
//---------------------------------------------------------

void Spanner::setZ(int val)
{
    for (SpannerSegment* ss : spannerSegments()) {
        ss->EngravingItem::setZ(val);
    }
    EngravingItem::setZ(val);
}

//---------------------------------------------------------
//   setStartElement
//---------------------------------------------------------

void Spanner::setStartElement(EngravingItem* e)
{
#ifndef NDEBUG
    if (anchor() == Anchor::NOTE) {
        assert(!e || e->isNote());
    }
#endif
    m_startElement = e;
}

//---------------------------------------------------------
//   setEndElement
//---------------------------------------------------------

void Spanner::setEndElement(EngravingItem* e)
{
#ifndef NDEBUG
    if (anchor() == Anchor::NOTE) {
        assert(!e || e->isNote());
    }
#endif
    m_endElement = e;
}

//---------------------------------------------------------
//   nextSpanner
//---------------------------------------------------------

Spanner* Spanner::nextSpanner(EngravingItem* e, staff_idx_t activeStaff)
{
    std::multimap<int, Spanner*> mmap = score()->spanner();
    auto range = mmap.equal_range(tick().ticks());
    if (range.first != range.second) {       // range not empty
        for (auto i = range.first; i != range.second; ++i) {
            if (i->second == e) {
                while (i != range.second) {
                    ++i;
                    if (i == range.second) {
                        return nullptr;
                    }
                    Spanner* s = i->second;
                    if (s->startSegment() != toSpanner(e)->startSegment()) {
                        continue;
                    }
                    if (s->staffIdx() == activeStaff) {
                        return s;
                    }
                    EngravingItem* st = s->startElement();
                    if (st && st->isMeasure() && activeStaff == 0) {
                        return s;
                    }
                }
                break;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   prevSpanner
//---------------------------------------------------------

Spanner* Spanner::prevSpanner(EngravingItem* e, staff_idx_t activeStaff)
{
    std::multimap<int, Spanner*> mmap = score()->spanner();
    auto range = mmap.equal_range(tick().ticks());
    if (range.first != range.second) {   // range not empty
        for (auto i = range.first; i != range.second; ++i) {
            if (i->second == e) {
                if (i == range.first) {
                    return nullptr;
                }
                while (i != range.first) {
                    --i;
                    Spanner* s = i->second;
                    if (s->startSegment() != toSpanner(e)->startSegment()) {
                        continue;
                    }
                    if (s->staffIdx() == activeStaff) {
                        return s;
                    }
                    EngravingItem* st = s->startElement();
                    if (st && st->isMeasure() && activeStaff == 0) {
                        return s;
                    }
                }
                break;
            }
        }
    }
    return nullptr;
}

//---------------------------------------------------------
//   nextSegmentElement
//---------------------------------------------------------

EngravingItem* Spanner::nextSegmentElement()
{
    Segment* s = startSegment();
    if (s) {
        return s->firstElementForNavigation(staffIdx());
    }
    return Navigation::lastElement(score());
}

//---------------------------------------------------------
//   prevSegmentElement
//---------------------------------------------------------

EngravingItem* Spanner::prevSegmentElement()
{
    Segment* s = endSegment();
    if (s) {
        return s->lastElementForNavigation(staffIdx());
    }
    return Navigation::firstElement(score());
}

//---------------------------------------------------------
//   setTick
//---------------------------------------------------------

void Spanner::setTick(const Fraction& v)
{
    if (m_tick == v) {
        return;
    }

    m_tick = v;

    Score* score = this->score();

    if (score && isInSpannerMap()) {
        score->spannerMap().setDirty();
    }
}

//---------------------------------------------------------
//   setTick2
//---------------------------------------------------------

void Spanner::setTick2(const Fraction& f)
{
    Fraction ticks = f - m_tick;
    IF_ASSERT_FAILED(f >= m_tick) {
        ticks = m_tick - f;
        m_tick = f;
    }
    setTicks(ticks);
}

//---------------------------------------------------------
//   setTicks
//---------------------------------------------------------

void Spanner::setTicks(const Fraction& f)
{
    if (m_ticks == f) {
        return;
    }

    IF_ASSERT_FAILED(f.positive()) {
        m_ticks = -f;
    } else {
        m_ticks = f;
    }

    Score* score = this->score();

    if (score && isInSpannerMap()) {
        score->spannerMap().setDirty();
    }
}

bool Spanner::isVoiceSpecific() const
{
    static const std::unordered_set<ElementType> VOICE_SPECIFIC_SPANNERS {
        ElementType::TRILL,
        ElementType::HAIRPIN,
        ElementType::LET_RING,
    };

    return VOICE_SPECIFIC_SPANNERS.find(type()) != VOICE_SPECIFIC_SPANNERS.end();
}

track_idx_t Spanner::track2() const
{
    return canBeCrossStaff() ? m_track2 : m_track;
}

void Spanner::setTrack2(track_idx_t v)
{
    if (!canBeCrossStaff()) {
        return;
    }

    m_track2 = v;
}

track_idx_t Spanner::effectiveTrack2() const
{
    return canBeCrossStaff() && m_track2 != muse::nidx ? m_track2 : m_track;
}

//---------------------------------------------------------
//   triggerLayout
//---------------------------------------------------------

void Spanner::triggerLayout() const
{
    // Don't trigger layout until the tick is correctly set, otherwise is triggers layout of the entire score
    if (m_tick.numerator() < 0) {
        return;
    }

    // Spanners do not have parent even when added to a score, so can't check parent here
    const track_idx_t tr2 = effectiveTrack2();
    score()->setLayout(m_tick, m_tick + m_ticks, staffIdx(), track2staff(tr2), this);
}

//---------------------------------------------------------
//   pushUnusedSegment
//---------------------------------------------------------

void Spanner::pushUnusedSegment(SpannerSegment* seg)
{
    if (!seg) {
        return;
    }
    if (Parenthesis* lp = leftParen(); lp && lp->spannerSegment() == seg) {
        lp->setSpannerSegment(nullptr);
    }
    if (Parenthesis* rp = rightParen(); rp && rp->spannerSegment() == seg) {
        rp->setSpannerSegment(nullptr);
    }
    seg->moveToSystem(nullptr);
    m_unusedSegments.push_back(seg);
}

//---------------------------------------------------------
//   popUnusedSegment
//    Take the next unused segment for reusing it.
//    If there is no unused segments left returns nullptr.
//---------------------------------------------------------

SpannerSegment* Spanner::popUnusedSegment()
{
    if (m_unusedSegments.empty()) {
        return nullptr;
    }
    SpannerSegment* seg = m_unusedSegments.front();
    m_unusedSegments.pop_front();
    return seg;
}

//---------------------------------------------------------
//   reuse
//    called when segment from unusedSegments is added
//    back to the spanner.
//---------------------------------------------------------

void Spanner::reuse(SpannerSegment* seg)
{
    add(seg);
}

//---------------------------------------------------------
//   reuseSegments
//    Adds \p number segments from unusedSegments to this
//    spanner via reuse() call. Returns number of new
//    segments that still need to be created, that is,
//    returns (number - nMovedSegments).
//---------------------------------------------------------

int Spanner::reuseSegments(int number)
{
    while (number > 0) {
        SpannerSegment* seg = popUnusedSegment();
        if (!seg) {
            break;
        }
        reuse(seg);
        --number;
    }
    return number;
}

//---------------------------------------------------------
//   fixupSegments
//    Makes number of segments match targetNumber.
//    Tries to reuse unused segments. If there are no
//    unused segments left, uses \p createSegment to create
//    the needed segments.
//    Previously unused segments are added via reuse() call
//---------------------------------------------------------

void Spanner::fixupSegments(unsigned int targetNumber, std::function<SpannerSegment* ()> createSegment)
{
    const int diff = targetNumber - int(nsegments());
    if (diff == 0) {
        return;
    }
    if (diff > 0) {
        const int ncreate = reuseSegments(diff);
        for (int i = 0; i < ncreate; ++i) {
            add(createSegment());
        }
    } else { // diff < 0
        const int nremove = -diff;
        for (int i = 0; i < nremove; ++i) {
            SpannerSegment* seg = m_segments.back();
            m_segments.pop_back();
            pushUnusedSegment(seg);
        }
    }
}

bool Spanner::isUserModified() const
{
    for (SpannerSegment* seg : m_segments) {
        if (seg->isUserModified()) {
            return true;
        }
    }

    return false;
}

//---------------------------------------------------------
//   eraseSpannerSegments
//    Completely erase all spanner segments, both used and
//    unused.
//---------------------------------------------------------

void Spanner::eraseSpannerSegments()
{
    // Unplace the used segments explicitly, so that System::remove() calls removed()
    // on a fully alive segment. ~SpannerSegment would unplace them too, but from there
    // the virtual call no longer reaches overrides below SpannerSegment.
    // Unused segments were already unplaced on their way into m_unusedSegments.
    for (SpannerSegment* seg : m_segments) {
        if (System* system = seg->system()) {
            system->remove(seg);
        }
    }

    muse::DeleteAll(m_segments);
    muse::DeleteAll(m_unusedSegments);
    m_segments.clear();
    m_unusedSegments.clear();
}

String SpannerSegment::formatBarsAndBeats() const
{
    const Spanner* spanner = this->spanner();

    if (!spanner) {
        return EngravingItem::formatBarsAndBeats();
    }

    const Segment* endSegment = spanner->endSegment();

    if (!endSegment) {
        endSegment = score()->lastSegment()->prev1MM(SegmentType::ChordRest);
    }

    if (endSegment->tick() > Fraction(0, 1)
        && endSegment->tick() != score()->lastSegment()->prev1MM(SegmentType::ChordRest)->tick()
        && spanner->type() != ElementType::SLUR
        && spanner->type() != ElementType::HAMMER_ON_PULL_OFF
        && spanner->type() != ElementType::TIE) {
        endSegment = endSegment->prev1MM(SegmentType::ChordRest);
    }

    IF_ASSERT_FAILED(endSegment) {
        return EngravingItem::formatBarsAndBeats();
    }

    return formatStartBarsAndBeats(spanner->startSegment()) + u' ' + formatEndBarsAndBeats(endSegment);
}

String SpannerSegment::formatStartBarsAndBeats(const Segment* segment) const
{
    EngravingItem::BarBeat barbeat = segment->barbeat();
    String result = muse::mtrc("engraving", "Start measure: %1").arg(String::number(barbeat.bar));

    if (barbeat.displayedBar != barbeat.bar) {
        result += u"; " + muse::mtrc("engraving", "Start displayed measure: %1").arg(barbeat.displayedBar);
    }

    result += u"; " + muse::mtrc("engraving", "Start beat: %1").arg(barbeat.beat);
    return result;
}

String SpannerSegment::formatEndBarsAndBeats(const Segment* segment) const
{
    EngravingItem::BarBeat barbeat = segment->barbeat();
    String result = muse::mtrc("engraving", "End measure: %1").arg(String::number(barbeat.bar));

    if (barbeat.displayedBar != barbeat.bar) {
        result += u"; " + muse::mtrc("engraving", "End displayed measure: %1").arg(barbeat.displayedBar);
    }

    result += u"; " + muse::mtrc("engraving", "End beat: %1").arg(barbeat.beat);
    return result;
}

bool SpannerSegment::collectForDrawing() const
{
    return EngravingItem::collectForDrawing() && (spanner()->eitherEndVisible() || systemFlag());
}
}
