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

#pragma once

#include "../types/types.h"
#include "line.h"
#include "textbase.h"

namespace mu::engraving {
class Transaction;

//---------------------------------------------------------
//   Lyrics
//---------------------------------------------------------

class LyricsLine;

class Lyrics final : public TextBase
{
    OBJECT_ALLOCATOR(engraving, Lyrics)
    DECLARE_CLASSOF(ElementType::LYRICS)

public:

    // MELISMA FIRST UNDERSCORE:
    // used as_ticks value to mark a melisma for which only the first chord has been spanned so far
    // and to give the user a visible feedback that the underscore has been actually entered;
    // it should be cleared to 0 at some point, so that it will not be carried over
    // if the melisma is not extended beyond a single chord, but no suitable place to do this
    // has been identified yet.
    static constexpr Fraction TEMP_MELISMA_TICKS = Fraction::eps(); // THIS WAS A HORRIBLE HACK. At some point we must remove it and replace it with a proper solution. (M.S.)

    ~Lyrics();

    Lyrics* clone() const override { return new Lyrics(*this); }
    void setOwnershipParent(DummyParentOr<ChordRest> parent) { EngravingItem::setOwnershipParent(parent); }
    bool acceptDrop(EditData&) const override;
    EngravingItem* drop(Transaction& tx, EditData&) override;

    Segment* segment() const { return toSegment(ownershipParent()->ownershipParent()); }
    Measure* measure() const { return toMeasure(ownershipParent()->ownershipParent()->ownershipParent()); }
    ChordRest* chordRest() const { return toChordRest(ownershipParent()); }

    int subtype() const override { return m_verse; }
    TranslatableString subtypeUserName() const override;
    void setVerse(int n) { m_verse = n; }
    int verse() const { return m_verse; }
    bool isEven() const { return m_verse % 2; }
    void setSyllabic(LyricsSyllabic s) { m_syllabic = s; }
    LyricsSyllabic syllabic() const { return m_syllabic; }
    void add(EngravingItem*) override;
    void remove(EngravingItem*) override;
    bool isEditAllowed(EditData&) const override;
    void endEdit(EditData&) override;

    bool positionRelativeToNoteheadRest() const override { return true; }

    const Fraction& ticks() const { return m_ticks; }
    void setTicks(const Fraction& tick) { m_ticks = tick; }
    Fraction endTick() const;
    void removeFromScore();

    void adjustPrevious();

    bool needRemoveInvalidSegments() const { return m_needRemoveInvalidSegments; }
    void setNeedRemoveInvalidSegments();
    void removeInvalidSegments();

    LyricsLine* separator() const { return m_separator; }
    void setSeparator(LyricsLine* s) { m_separator = s; }

    bool isMelisma() const;

    bool allowTimeAnchor() const override { return false; }

    using EngravingObject::undoChangeProperty;
    void paste(const String& txt) override;

    PropertyValue getProperty(Pid propertyId) const override;
    bool setProperty(Pid propertyId, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid id) const override;
    void undoChangeProperty(Pid id, const PropertyValue&, PropertyFlags ps) override;
    void reset() override;
    void triggerLayout() const override;

    double yRelativeToStaff() const;
    void setYRelativeToStaff(double y);

    bool avoidBarlines() const { return m_avoidBarlines; }
    void setAvoidBarlines(bool v) { m_avoidBarlines = v; }

private:

    friend class Factory;
    Lyrics(DummyParentOr<ChordRest> parent);
    Lyrics(const Lyrics&);

    int m_verse = 0;              // row index
    Fraction m_ticks;          // if > 0 then draw an underline to tick() + _ticks (melisma)
    LyricsSyllabic m_syllabic = LyricsSyllabic::SINGLE;
    LyricsLine* m_separator = nullptr;
    bool m_needRemoveInvalidSegments = false;
    bool m_avoidBarlines = true;
};

//---------------------------------------------------------
//   LyricsLine
///   \cond PLUGIN_API \private \endcond
//---------------------------------------------------------

class LyricsLine : public SLine
{
    OBJECT_ALLOCATOR(engraving, LyricsLine)
    DECLARE_CLASSOF(ElementType::LYRICSLINE)

public:
    LyricsLine(DummyParentOr<Lyrics> parent);
    LyricsLine(const LyricsLine&);

    LyricsLine* clone() const override { return new LyricsLine(*this); }
    void setOwnershipParent(DummyParentOr<Lyrics> parent) { EngravingItem::setOwnershipParent(parent); }

    Anchor anchor() const override { return Anchor::SEGMENT; }

    LineSegment* createLineSegment() override;
    void removeUnmanaged() override;

    virtual Lyrics* lyrics() const { return toLyrics(ownershipParent()); }
    Lyrics* nextLyrics() const { return m_nextLyrics; }
    void setNextLyrics(Lyrics* l) { m_nextLyrics = l; }
    virtual bool isEndMelisma() const { return lyrics() && lyrics()->ticks().isNotZero(); }
    bool isDash() const { return !isEndMelisma(); }

    // The chord or rest the line ends on, or nullptr if it ends on something else (e.g. a time tick segment before a repeat)
    ChordRest* endChordRest() const;
    // The lyric of the given verse on the line's end chord or rest, if any
    Lyrics* endLyrics(int verse) const;

    bool setProperty(Pid propertyId, const PropertyValue& v) override;
    PropertyValue propertyDefault(Pid id) const override;
    Sid getPropertyStyle(Pid) const override;

    Sid defaultPosSid() const override;

protected:
    LyricsLine(const ElementType& type, DummyParentOr<Lyrics> parent, ElementFlags = ElementFlag::NOTHING);

    bool isInSpannerMap() const override { return false; }

    Lyrics* m_nextLyrics = nullptr;

    void doComputeEndElement() override;
};

//---------------------------------------------------------
//   LyricsLineSegment
///   \cond PLUGIN_API \private \endcond
//---------------------------------------------------------

class LyricsLineSegment : public LineSegment
{
    OBJECT_ALLOCATOR(engraving, LyricsLineSegment)
    DECLARE_CLASSOF(ElementType::LYRICSLINE_SEGMENT)

public:
    LyricsLineSegment(LyricsLine*);

    LyricsLineSegment* clone() const override { return new LyricsLineSegment(*this); }

    LyricsLine* lyricsLine() const { return toLyricsLine(spanner()); }
    virtual Lyrics* lyrics() const { return lyricsLine()->lyrics(); }

    virtual double baseLineShift() const;

    // The syllable whose settings this segment follows: its own lyric or, if it has none, the lyric its line starts from
    virtual const Lyrics* effectiveYLyrics() const;

    virtual int verse() const { return lyrics()->verse(); }
    virtual bool lyricsPlaceAbove() const { return lyrics()->placeAbove(); }
    virtual bool lyricsAddToSkyline() const { return effectiveYLyrics()->addToSkyline(); }
    virtual double lineSpacing() const { return effectiveYLyrics()->lineSpacing(); }
    Color color() const override { return lyrics()->color(); }

    // A lyrics line follows the lyric it takes its y from, so it also gets that lyric's offset on top of its own
    const PointF pos() const override { return LineSegment::pos() + PointF(0.0, ldata()->yLyricsOffset); }
    double y() const override { return LineSegment::y() + ldata()->yLyricsOffset; }

    PropertyValue getProperty(Pid propertyId) const override;
    bool setProperty(Pid propertyId, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid propertyId) const override;
    PropertyDelegate resolvePropertyDelegate(Pid propertyId) const override;

    bool allowTimeAnchor() const override { return false; }

    virtual bool isEditAllowed(EditData&) const override { return false; }

    struct LayoutData : public LineSegment::LayoutData {
    public:
        const std::vector<LineF>& dashes() const { return m_dashes; }
        void clearDashes() { m_dashes.clear(); }
        void addDash(const LineF& dash) { m_dashes.push_back(dash); }

        // The lyrics this segment's position was calculated from (if any), so it moves with them
        const Lyrics* startXLyrics = nullptr;
        const Lyrics* endXLyrics = nullptr;
        const Lyrics* yLyrics = nullptr;
        double yLyricsOffset = 0.0; // Saved separately so that it will be harmless to use if stale, instead of dereferencing yLyrics
        void clearReferenceLyrics()
        {
            startXLyrics = nullptr;
            endXLyrics = nullptr;
            yLyrics = nullptr;
            yLyricsOffset = 0.0;
        }

    private:
        std::vector<LineF> m_dashes;
    };
    DECLARE_LAYOUTDATA_METHODS(LyricsLineSegment)

protected:
    LyricsLineSegment(const ElementType& type, LyricsLine* sp, ElementFlags f = ElementFlag::NOTHING);
    void rebaseAnchors(EditData&, Grip) override;
    void dragGrip(EditData&) override;
};

class PartialLyricsLine final : public LyricsLine
{
    OBJECT_ALLOCATOR(engraving, PartialLyricsLine)
    DECLARE_CLASSOF(ElementType::PARTIAL_LYRICSLINE)

public:
    PartialLyricsLine(DummyParent* parent);
    PartialLyricsLine(const PartialLyricsLine&);
    PartialLyricsLine* clone() const override { return new PartialLyricsLine(*this); }
    void setOwnershipParent(EngravingObject*) = delete;
    LineSegment* createLineSegment() override;

    Lyrics* lyrics() const override { return nullptr; }

    void setIsEndMelisma(bool val) { m_isEndMelisma = val; }
    bool isEndMelisma() const override { return m_isEndMelisma; }

    void setVerse(int val) { m_verse = val; }
    int verse() const { return m_verse; }

    void setCenterBetweenStaves(AutoOnOff v) { m_centerBetweenStaves = v; }
    AutoOnOff centerBetweenStaves() const { return m_centerBetweenStaves; }

    PropertyValue getProperty(Pid propertyId) const override;
    bool setProperty(Pid propertyId, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid propertyId) const override;
    Sid getPropertyStyle(Pid propertyId) const override;
    void undoChangeProperty(Pid id, const PropertyValue&, PropertyFlags ps) override;
    void reset() override;

    Lyrics* findLyricsInPreviousRepeatSeg() const;
    Lyrics* findAdjacentLyricsOrDefault() const;

protected:
    void doComputeEndElement() override;
    bool isInSpannerMap() const override { return true; }

private:
    bool m_isEndMelisma = false;
    int m_verse = 0;
    AutoOnOff m_centerBetweenStaves = AutoOnOff::AUTO;
};

class PartialLyricsLineSegment final : public LyricsLineSegment
{
    OBJECT_ALLOCATOR(engraving, PartialLyricsLineSegment)
    DECLARE_CLASSOF(ElementType::PARTIAL_LYRICSLINE_SEGMENT)

public:
    PartialLyricsLineSegment(PartialLyricsLine*);

    LyricsLineSegment* clone() const override { return new PartialLyricsLineSegment(*this); }

    PartialLyricsLine* lyricsLine() const { return toPartialLyricsLine(spanner()); }
    Lyrics* lyrics() const override { return nullptr; }
    const Lyrics* effectiveYLyrics() const override { return nullptr; }

    int verse() const override { return lyricsLine()->verse(); }
    double lineSpacing() const override;
    bool lyricsPlaceAbove() const override { return lyricsLine()->placeAbove(); }// Delegate?
    bool lyricsAddToSkyline() const override { return addToSkyline(); }
    Color color() const override { return lyricsLine()->color(); }
    double baseLineShift() const override;

    PropertyDelegate resolvePropertyDelegate(Pid) const override;
};
} // namespace mu::engraving
