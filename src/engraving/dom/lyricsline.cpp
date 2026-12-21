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

#include "lyrics.h"

#include "../editing/navigation.h"

#include "chord.h"
#include "chordrest.h"
#include "dummyparent.h"
#include "factory.h"
#include "measure.h"
#include "note.h"
#include "score.h"
#include "segment.h"
#include "system.h"
#include "utils.h"

namespace mu::engraving {
//---------------------------------------------------------
//   LyricsLine
//---------------------------------------------------------

static const ElementStyle lyricsLineElementStyle {
    { Sid::lyricsDashLineThickness, Pid::LINE_WIDTH }
};

LyricsLine::LyricsLine(DummyParentOr<Lyrics> parent)
    : SLine(ElementType::LYRICSLINE, parent)
{
    setDiagonal(false);
    initElementStyle(&lyricsLineElementStyle);
    m_nextLyrics = 0;
}

LyricsLine::LyricsLine(const ElementType& type, DummyParentOr<Lyrics> parent, ElementFlags f)
    : SLine(type, parent, f)
{
    setDiagonal(false);
    initElementStyle(&lyricsLineElementStyle);
    m_nextLyrics = 0;
}

LyricsLine::LyricsLine(const LyricsLine& g)
    : SLine(g)
{
    m_nextLyrics = 0;
}

//---------------------------------------------------------
//   createLineSegment
//---------------------------------------------------------

LineSegment* LyricsLine::createLineSegment()
{
    LyricsLineSegment* seg = new LyricsLineSegment(this);
    seg->setTrack(track());
    seg->setColor(color());
    return seg;
}

//---------------------------------------------------------
//   removeUnmanaged
//    same as Spanner::removeUnmanaged(), but in addition, remove from hosting Lyrics
//---------------------------------------------------------

void LyricsLine::removeUnmanaged()
{
    Spanner::removeUnmanaged();
    if (lyrics()) {
        lyrics()->remove(this);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool LyricsLine::setProperty(Pid propertyId, const engraving::PropertyValue& v)
{
    switch (propertyId) {
    case Pid::SPANNER_TICKS:
    {
        // if parent lyrics has a melisma, change its length too
        if (ownershipParent() && ownershipParent()->isLyrics()
            && isEndMelisma()) {
            Fraction newTicks   = toLyrics(ownershipParent())->ticks() + v.value<Fraction>() - ticks();
            ownershipParent()->undoChangeProperty(Pid::LYRIC_TICKS, newTicks);
        }
        setTicks(v.value<Fraction>());
    }
    break;
    default:
        if (!SLine::setProperty(propertyId, v)) {
            return false;
        }
        break;
    }
    triggerLayout();
    return true;
}

PropertyValue LyricsLine::propertyDefault(Pid id) const
{
    switch (id) {
    case Pid::LINE_WIDTH:
        return styleValue(Pid::LINE_WIDTH, getPropertyStyle(Pid::LINE_WIDTH));
    default:
        return SLine::propertyDefault(id);
    }
}

Sid LyricsLine::getPropertyStyle(Pid propertyId) const
{
    if (propertyId == Pid::LINE_WIDTH) {
        return isEndMelisma() ? Sid::lyricsLineThickness : Sid::lyricsDashLineThickness;
    }

    return SLine::getPropertyStyle(propertyId);
}

void LyricsLine::doComputeEndElement()
{
    if (!isEndMelisma()) {
        Spanner::doComputeEndElement();
        return;
    }

    setEndElement(score()->findChordRestEndingBeforeTickInTrack(tick2(), track()));

    if (!endElement()) {
        setEndElement(score()->findChordRestEndingBeforeTickInStaff(tick2(), track2staff(track())));
    }
}

ChordRest* LyricsLine::endChordRest() const
{
    return endElement() && endElement()->isChordRest() ? toChordRest(endElement()) : nullptr;
}

Lyrics* LyricsLine::endLyrics(int verse) const
{
    const ChordRest* endCR = endChordRest();
    if (!endCR) {
        return nullptr;
    }
    if (isPartialLyricsLine()) {
        return endCR->lyrics(verse, placement());
    }
    return lyrics() ? endCR->lyrics(verse, lyrics()->placement()) : nullptr;
}

Sid LyricsLine::defaultPosSid() const
{
    const bool above = isPartialLyricsLine() ? placeAbove() : lyrics()->placeAbove();
    return above ? Sid::lyricsPosAbove : Sid::lyricsPosBelow;
}

//=========================================================
//   LyricsLineSegment
//=========================================================

void LyricsLineSegment::rebaseAnchors(EditData&, Grip)
{
    // Don't rebase lyric line anchors on drag
    return;
}

void LyricsLineSegment::dragGrip(EditData& ed)
{
    LineSegment::dragGrip(ed);

    // For other lines OFFSET2 is relative to the start, so moving the start grip compensates it to keep the end in place.
    // Dashes instead take OFFSET2 as the end's own shift (see LyricsLayout::layoutDashes), so undo that compensation.
    if (ed.curGrip == Grip::START && !lyricsLine()->isEndMelisma()) {
        setUserXoffset2(userOff2().x() + ed.evtDelta.x());
    }
}

LyricsLineSegment::LyricsLineSegment(LyricsLine* sp)
    : LineSegment(ElementType::LYRICSLINE_SEGMENT, sp, ElementFlag::ON_STAFF)
{
}

LyricsLineSegment::LyricsLineSegment(const ElementType& type, LyricsLine* sp, ElementFlags f)
    : LineSegment(type, sp, f)
{
}

double LyricsLineSegment::baseLineShift() const
{
    if (lyricsLine()->isEndMelisma()) {
        return -0.5 * absoluteFromSpatium(lineWidth());
    }

    return -style().styleD(Sid::lyricsDashYposRatio) * effectiveYLyrics()->fontMetrics().xHeight();
}

const Lyrics* LyricsLineSegment::effectiveYLyrics() const
{
    return ldata()->yLyrics ? ldata()->yLyrics : lyrics();
}

PropertyValue LyricsLineSegment::getProperty(Pid propertyId) const
{
    if (const PropertyDelegate d = resolvePropertyDelegate(propertyId); d.hasDelegate) {
        return d.delegate ? d.delegate->getProperty(propertyId) : propertyDefault(propertyId);
    }

    return LineSegment::getProperty(propertyId);
}

bool LyricsLineSegment::setProperty(Pid propertyId, const PropertyValue& val)
{
    if (const PropertyDelegate d = resolvePropertyDelegate(propertyId); d.hasDelegate) {
        return d.delegate ? d.delegate->setProperty(propertyId, val) : false;
    }

    return LineSegment::setProperty(propertyId, val);
}

PropertyValue LyricsLineSegment::propertyDefault(Pid propertyId) const
{
    if (const PropertyDelegate d = resolvePropertyDelegate(propertyId); d.hasDelegate) {
        return d.delegate ? d.delegate->propertyDefault(propertyId) : PropertyValue();
    }

    return LineSegment::propertyDefault(propertyId);
}

PropertyDelegate LyricsLineSegment::resolvePropertyDelegate(Pid propertyId) const
{
    if (propertyId == Pid::GENERATED) {
        return PropertyDelegate(lyricsLine());
    }

    return LineSegment::resolvePropertyDelegate(propertyId);
}

//=========================================================
//   PartialLyricsLine
//=========================================================

static const ElementStyle partialLyricsLineElementStyle {
    { Sid::lyricsDashLineThickness, Pid::LINE_WIDTH },
    { Sid::lyricsPlacement,         Pid::PLACEMENT },
};

PartialLyricsLine::PartialLyricsLine(DummyParent* parent)
    : LyricsLine(ElementType::PARTIAL_LYRICSLINE, parent)
{
    setGenerated(false);
    initElementStyle(&partialLyricsLineElementStyle);
}

PartialLyricsLine::PartialLyricsLine(const PartialLyricsLine& other)
    : LyricsLine(other)
{
    m_isEndMelisma = other.m_isEndMelisma;
    m_centerBetweenStaves = other.m_centerBetweenStaves;
}

LineSegment* PartialLyricsLine::createLineSegment()
{
    PartialLyricsLineSegment* seg = new PartialLyricsLineSegment(this);
    seg->setTrack(track());
    seg->setColor(color());
    return seg;
}

PropertyValue PartialLyricsLine::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::VERSE:
        return m_verse;
    case Pid::CENTER_BETWEEN_STAVES:
        return centerBetweenStaves();
    default:
        return LyricsLine::getProperty(propertyId);
    }
}

bool PartialLyricsLine::setProperty(Pid propertyId, const PropertyValue& val)
{
    switch (propertyId) {
    case Pid::VERSE:
        setVerse(val.toInt());
        break;
    case Pid::CENTER_BETWEEN_STAVES:
        setCenterBetweenStaves(val.value<AutoOnOff>());
        break;
    default:
        return LyricsLine::setProperty(propertyId, val);
    }

    triggerLayout();

    return true;
}

PropertyValue PartialLyricsLine::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::VERSE:
        return 0;
    case Pid::CENTER_BETWEEN_STAVES:
        return AutoOnOff::AUTO;
    default:
        return LyricsLine::propertyDefault(propertyId);
    }
}

void PartialLyricsLine::reset()
{
    undoResetProperty(Pid::CENTER_BETWEEN_STAVES);
    LyricsLine::reset();
}

Sid PartialLyricsLine::getPropertyStyle(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::PLACEMENT:
        return Sid::lyricsPlacement;
    default:
        return LyricsLine::getPropertyStyle(propertyId);
    }
}

void PartialLyricsLine::undoChangeProperty(Pid id, const PropertyValue& v, PropertyFlags ps)
{
    if (id == Pid::VERSE && verse() != v.toInt()) {
        Lyrics* lyricsAtEnd = endLyrics(verse());

        LyricsLine::undoChangeProperty(id, v, ps);
        if (lyricsAtEnd && lyricsAtEnd->verse() != v.toInt()) {
            lyricsAtEnd->undoChangeProperty(id, v, ps);
        }
        return;
    }

    LyricsLine::undoChangeProperty(id, v, ps);
}

void PartialLyricsLine::doComputeEndElement()
{
    LyricsLine::doComputeEndElement();

    if (startElement() && endElement() && startElement()->tick() > endElement()->tick()) {
        setEndElement(startElement());
    }
}

//=========================================================
//   PartialLyricsLineSegment
//=========================================================

static const ElementStyle partialLyricsLineSegmentElementStyle {
    { Sid::lyricsMinTopDistance, Pid::MIN_DISTANCE },
};

PartialLyricsLineSegment::PartialLyricsLineSegment(PartialLyricsLine* line)
    : LyricsLineSegment(ElementType::PARTIAL_LYRICSLINE_SEGMENT, line, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
    setGenerated(false);
    initElementStyle(&partialLyricsLineSegmentElementStyle);
}

double PartialLyricsLineSegment::lineSpacing() const
{
    const Lyrics* lyrics = lyricsLine()->findAdjacentLyricsOrDefault();

    if (!lyrics) {
        return 0.0;
    }

    return lyrics->lineSpacing();
}

double PartialLyricsLineSegment::baseLineShift() const
{
    if (lyricsLine()->isEndMelisma()) {
        return -0.5 * absoluteFromSpatium(lineWidth());
    }

    const Lyrics* lyrics = lyricsLine()->findAdjacentLyricsOrDefault();
    if (!lyrics) {
        return 0.0;
    }

    return -style().styleD(Sid::lyricsDashYposRatio) * lyrics->fontMetrics().xHeight();
}

PropertyDelegate PartialLyricsLineSegment::resolvePropertyDelegate(Pid pid) const
{
    switch (pid) {
    case Pid::VERSE:
    case Pid::CENTER_BETWEEN_STAVES:
        return PropertyDelegate(lyricsLine());
    default:
        return LyricsLineSegment::resolvePropertyDelegate(pid);
    }
}

Lyrics* PartialLyricsLine::findLyricsInPreviousRepeatSeg() const
{
    const std::vector<Measure*> measures = findPreviousRepeatMeasures(findStartMeasure());

    for (const Measure* measure : measures) {
        Lyrics* prev = Navigation::lastLyricsInMeasure(measure->last(SegmentType::ChordRest), staffIdx(), verse(), placement());

        if (!prev) {
            continue;
        }

        return prev;
    }

    return nullptr;
}

Lyrics* PartialLyricsLine::findAdjacentLyricsOrDefault() const
{
    Lyrics* prev = findLyricsInPreviousRepeatSeg();
    if (prev) {
        return prev;
    }

    Lyrics* next = nextLyrics();
    if (next) {
        return next;
    }

    // If there are no adjacent lyrics, create dummy lyrics using the odd lyrics text style to get font information
    Lyrics* dummyLyr = Factory::createLyrics(score()->dummy());
    dummyLyr->setTextStyleType(TextStyleType::LYRICS_ODD);
    return dummyLyr;
}
}
