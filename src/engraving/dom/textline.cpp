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
#include "textline.h"

#include "score.h"
#include "system.h"
#include "text.h"
#include "../editing/editproperty.h"

using namespace mu;

namespace mu::engraving {
//---------------------------------------------------------
//   textLineSegmentStyle
//---------------------------------------------------------

static const ElementStyle textLineSegmentStyle {
    { Sid::textLineMinDistance,   Pid::MIN_DISTANCE },
};

//---------------------------------------------------------
//   systemTextLineSegmentStyle
//---------------------------------------------------------

static const ElementStyle systemTextLineSegmentStyle {
    { Sid::systemTextLineMinDistance,   Pid::MIN_DISTANCE },
};

//---------------------------------------------------------
//   textLineStyle
//---------------------------------------------------------

static const ElementStyle textLineStyle {
    { Sid::textLineFontFace,                   Pid::BEGIN_FONT_FACE },
    { Sid::textLineFontFace,                   Pid::CONTINUE_FONT_FACE },
    { Sid::textLineFontFace,                   Pid::END_FONT_FACE },
    { Sid::textLineFontSize,                   Pid::BEGIN_FONT_SIZE },
    { Sid::textLineFontSize,                   Pid::CONTINUE_FONT_SIZE },
    { Sid::textLineFontSize,                   Pid::END_FONT_SIZE },
    { Sid::textLineFontStyle,                  Pid::BEGIN_FONT_STYLE },
    { Sid::textLineFontStyle,                  Pid::CONTINUE_FONT_STYLE },
    { Sid::textLineFontStyle,                  Pid::END_FONT_STYLE },
    { Sid::textLineTextAlign,                  Pid::BEGIN_TEXT_ALIGN },
    { Sid::textLineTextAlign,                  Pid::CONTINUE_TEXT_ALIGN },
    { Sid::textLineTextAlign,                  Pid::END_TEXT_ALIGN },
    { Sid::textLinePosition,                   Pid::BEGIN_TEXT_POSITION },
    { Sid::textLinePosition,                   Pid::CONTINUE_TEXT_POSITION },
    { Sid::textLinePosition,                   Pid::END_TEXT_POSITION },
    { Sid::textLineHookHeight,                 Pid::BEGIN_HOOK_HEIGHT },
    { Sid::textLineHookHeight,                 Pid::END_HOOK_HEIGHT },
    { Sid::textLineLineWidth,                  Pid::LINE_WIDTH },
    { Sid::textLineDashLineLen,                Pid::DASH_LINE_LEN },
    { Sid::textLineDashGapLen,                 Pid::DASH_GAP_LEN },
    { Sid::textLinePlacement,                  Pid::PLACEMENT },
    { Sid::textLineLineStyle,                  Pid::LINE_STYLE },
    { Sid::textLineFontSpatiumDependent,       Pid::TEXT_SIZE_SPATIUM_DEPENDENT },
    { Sid::textLineEndLineArrowHeight,         Pid::END_LINE_ARROW_HEIGHT },
    { Sid::textLineEndLineArrowWidth,          Pid::END_LINE_ARROW_WIDTH },
    { Sid::textLineBeginLineArrowHeight,       Pid::BEGIN_LINE_ARROW_HEIGHT },
    { Sid::textLineBeginLineArrowWidth,        Pid::BEGIN_LINE_ARROW_WIDTH },
    { Sid::textLineEndFilledArrowHeight,       Pid::END_FILLED_ARROW_HEIGHT },
    { Sid::textLineEndFilledArrowWidth,        Pid::END_FILLED_ARROW_WIDTH },
    { Sid::textLineBeginFilledArrowHeight,     Pid::BEGIN_FILLED_ARROW_HEIGHT },
    { Sid::textLineBeginFilledArrowWidth,      Pid::BEGIN_FILLED_ARROW_WIDTH },
    { Sid::textLineMusicalSymbolSize,          Pid::BEGIN_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::textLineMusicalSymbolSize,          Pid::CONTINUE_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::textLineMusicalSymbolSize,          Pid::END_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::dummyMusicalSymbolsScale,           Pid::BEGIN_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::dummyMusicalSymbolsScale,           Pid::CONTINUE_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::dummyMusicalSymbolsScale,           Pid::END_TEXT_MUSICAL_SYMBOLS_SCALE },
};

//---------------------------------------------------------
//   systemTextLineStyle
//---------------------------------------------------------

static const ElementStyle systemTextLineStyle {
    { Sid::systemTextLineFontFace,             Pid::BEGIN_FONT_FACE },
    { Sid::systemTextLineFontFace,             Pid::CONTINUE_FONT_FACE },
    { Sid::systemTextLineFontFace,             Pid::END_FONT_FACE },
    { Sid::systemTextLineFontSize,             Pid::BEGIN_FONT_SIZE },
    { Sid::systemTextLineFontSize,             Pid::CONTINUE_FONT_SIZE },
    { Sid::systemTextLineFontSize,             Pid::END_FONT_SIZE },
    { Sid::systemTextLineFontStyle,            Pid::BEGIN_FONT_STYLE },
    { Sid::systemTextLineFontStyle,            Pid::CONTINUE_FONT_STYLE },
    { Sid::systemTextLineFontStyle,            Pid::END_FONT_STYLE },
    { Sid::systemTextLineTextAlign,            Pid::BEGIN_TEXT_ALIGN },
    { Sid::systemTextLineTextAlign,            Pid::CONTINUE_TEXT_ALIGN },
    { Sid::systemTextLineTextAlign,            Pid::END_TEXT_ALIGN },
    { Sid::systemTextLineHookHeight,           Pid::BEGIN_HOOK_HEIGHT },
    { Sid::systemTextLineHookHeight,           Pid::END_HOOK_HEIGHT },
    { Sid::systemTextLineLineWidth,            Pid::LINE_WIDTH },
    { Sid::systemTextLineDashLineLen,          Pid::DASH_LINE_LEN },
    { Sid::systemTextLineDashGapLen,           Pid::DASH_GAP_LEN },
    { Sid::systemTextLinePlacement,            Pid::PLACEMENT },
    { Sid::systemTextLineLineStyle,            Pid::LINE_STYLE },
    { Sid::systemTextLineMusicalSymbolSize,    Pid::BEGIN_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::systemTextLineMusicalSymbolSize,    Pid::CONTINUE_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::systemTextLineMusicalSymbolSize,    Pid::END_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::dummyMusicalSymbolsScale,           Pid::BEGIN_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::dummyMusicalSymbolsScale,           Pid::CONTINUE_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::dummyMusicalSymbolsScale,           Pid::END_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::systemTextLineFontSpatiumDependent, Pid::TEXT_SIZE_SPATIUM_DEPENDENT },
};

//---------------------------------------------------------
//   TextLineSegment
//---------------------------------------------------------

TextLineSegment::TextLineSegment(TextLine* sp, bool system)
    : TextLineBaseSegment(ElementType::TEXTLINE_SEGMENT, sp, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
    setSystemFlag(system);
    initStyle();

    m_text->setTextStyleType(propertyDefault(Pid::TEXT_STYLE).value<TextStyleType>());
    m_endText->setTextStyleType(propertyDefault(Pid::TEXT_STYLE).value<TextStyleType>());
}

//---------------------------------------------------------
//   propertyDelegate
//---------------------------------------------------------

PropertyDelegate TextLineSegment::resolvePropertyDelegate(Pid pid) const
{
    switch (pid) {
    case Pid::SYSTEM_FLAG:
    case Pid::CENTER_ON_STAFF:
        return PropertyDelegate(static_cast<TextLine*>(spanner()));
    default:
        return TextLineBaseSegment::resolvePropertyDelegate(pid);
    }
}

bool TextLineSegment::autoplaceApplies() const
{
    return textLine()->autoplaceApplies();
}

//---------------------------------------------------------
//   TextLine
//---------------------------------------------------------

TextLine::TextLine(DummyParentOr<Note> parent, bool system)
    : TextLineBase(ElementType::TEXTLINE, parent)
{
    setSystemFlag(system);

    initStyle();

    setBeginText(u"");
    setContinueText(u"");
    setEndText(u"");
    setBeginTextOffset(PointF(0, 0));
    setContinueTextOffset(PointF(0, 0));
    setEndTextOffset(PointF(0, 0));
    setLineVisible(true);

    setBeginHookType(HookType::NONE);
    setEndHookType(HookType::NONE);
    setBeginHookHeight(1.5_sp);
    setEndHookHeight(1.5_sp);
    setGapBetweenTextAndLine(0.5_sp);

    setBeginFilledArrowHeight(1.0_sp);
    setBeginFilledArrowWidth(0.85_sp);
    setEndFilledArrowHeight(1.0_sp);
    setEndFilledArrowWidth(0.85_sp);

    setBeginLineArrowHeight(1.0_sp);
    setBeginLineArrowWidth(0.5_sp);
    setEndLineArrowHeight(1.0_sp);
    setEndLineArrowWidth(0.5_sp);

    resetProperty(Pid::BEGIN_TEXT_PLACE);
    resetProperty(Pid::CONTINUE_TEXT_PLACE);
    resetProperty(Pid::END_TEXT_PLACE);
}

TextLine::TextLine(const TextLine& tl)
    : TextLineBase(tl)
{
    m_centerOnStaff = tl.m_centerOnStaff;
}

//---------------------------------------------------------
//   initStyle
//---------------------------------------------------------

void TextLine::initStyle()
{
    if (systemFlag()) {
        initElementStyle(&systemTextLineStyle);
    } else {
        initElementStyle(&textLineStyle);
    }
}

void TextLineSegment::initStyle()
{
    if (systemFlag()) {
        initElementStyle(&systemTextLineSegmentStyle);
    } else {
        initElementStyle(&textLineSegmentStyle);
    }
}

//---------------------------------------------------------
//   createLineSegment
//---------------------------------------------------------

LineSegment* TextLine::createLineSegment()
{
    TextLineSegment* seg = new TextLineSegment(this, systemFlag());
    seg->setTrack(track());
    // note-anchored line segments are relative to system not to staff
    if (anchor() == Spanner::Anchor::NOTE) {
        seg->setFlag(ElementFlag::ON_STAFF, false);
    }
    seg->initStyle();

    return seg;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue TextLine::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::BEGIN_TEXT:
    case Pid::CONTINUE_TEXT:
    case Pid::END_TEXT:
        return "";
    case Pid::LINE_VISIBLE:
        return true;
    case Pid::BEGIN_TEXT_OFFSET:
    case Pid::CONTINUE_TEXT_OFFSET:
    case Pid::END_TEXT_OFFSET:
        return PointF(0, 0);
    case Pid::BEGIN_HOOK_TYPE:
    case Pid::END_HOOK_TYPE:
        return HookType::NONE;
    case Pid::BEGIN_TEXT_PLACE:
    case Pid::CONTINUE_TEXT_PLACE:
    case Pid::END_TEXT_PLACE:
        return TextPlace::LEFT;
    case Pid::TEXT_STYLE:
        return systemFlag() ? TextStyleType::SYSTEM_TEXTLINE : TextStyleType::TEXTLINE;
    case Pid::CENTER_ON_STAFF:
        return false;
    default:
        return TextLineBase::propertyDefault(propertyId);
    }
}

//---------------------------------------------------------
//   allowTimeAnchor
//---------------------------------------------------------
bool TextLine::allowTimeAnchor() const
{
    return !(anchor() == Spanner::Anchor::NOTE);
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool TextLine::setProperty(Pid id, const engraving::PropertyValue& v)
{
    switch (id) {
    case Pid::PLAY:
        break;
    case Pid::PLACEMENT:
        setPlacement(v.value<PlacementV>());
        break;
    case Pid::CENTER_ON_STAFF:
        if (!setCenterOnStaff(v.toBool())) {
            return false;
        }
        break;
    default:
        return TextLineBase::setProperty(id, v);
    }
    triggerLayout();
    return true;
}

bool TextLine::setCenterOnStaff(bool v)
{
    if (v && !canCenterOnStaff()) {
        return false;
    }
    m_centerOnStaff = v;
    return true;
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue TextLine::getProperty(Pid id) const
{
    switch (id) {
    case Pid::PLAY:
        return PropertyValue();
    case Pid::CENTER_ON_STAFF:
        return centerOnStaff();
    default:
        break;
    }
    return TextLineBase::getProperty(id);
}

//---------------------------------------------------------
//   reset
//---------------------------------------------------------

void TextLine::reset()
{
    TextLineBase::reset();
    undoResetProperty(Pid::CENTER_ON_STAFF);
}

//---------------------------------------------------------
//   defaultPos
//---------------------------------------------------------

PointF TextLine::defaultPos() const
{
    if (centerOnStaff()) {
        return PointF();
    }
    return TextLineBase::defaultPos();
}

//---------------------------------------------------------
//   undoChangeProperty
//---------------------------------------------------------

void TextLine::undoChangeProperty(Pid id, const engraving::PropertyValue& v, PropertyFlags ps)
{
    if (id == Pid::SYSTEM_FLAG) {
        if (v.toBool() && centerOnStaff()) {
            undoChangeProperty(Pid::CENTER_ON_STAFF, false, PropertyFlags::NOSTYLE);
        }
        score()->undo(new ChangeTextLineProperty(this, v));
        for (SpannerSegment* s : spannerSegments()) {
            score()->undo(new ChangeTextLineProperty(s, v));
            triggerLayout();
        }
        return;
    }
    TextLineBase::undoChangeProperty(id, v, ps);
}

Sid TextLine::defaultPosSid() const
{
    if (systemFlag()) {
        return placeAbove() ? Sid::systemTextLinePosAbove : Sid::systemTextLinePosBelow;
    }
    return placeAbove() ? Sid::textLinePosAbove : Sid::textLinePosBelow;
}
} // namespace mu::engraving
