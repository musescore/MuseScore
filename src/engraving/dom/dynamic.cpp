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
#include "dynamic.h"

#include <map>

#include "iengravingfont.h"

#include "../editing/edithairpin.h"
#include "../editing/textedit.h"
#include "../editing/transaction/transaction.h"
#include "../types/typesconv.h"
#include "../types/symnames.h"

#include "dynamichairpingroup.h"
#include "expression.h"
#include "hairpin.h"
#include "measure.h"
#include "score.h"
#include "segment.h"
#include "staff.h"
#include "system.h"

#include "log.h"

using namespace muse::draw;
using namespace mu::engraving;

namespace mu::engraving {
//-----------------------------------------------------------------------------
//   Dyn
//    see: http://en.wikipedia.org/wiki/File:Dynamic's_Note_Velocity.svg
//-----------------------------------------------------------------------------

// variant with ligatures, works for both emmentaler and bravura:
const std::vector<Dyn> Dynamic::DYN_LIST = {
    // dynamic:
    { DynamicType::OTHER,  -1, 0,   true, "" },
    { DynamicType::PPPPPP,  1, 0,   false,
      "<sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },
    { DynamicType::PPPPP,   5, 0,   false,
      "<sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },
    { DynamicType::PPPP,    10, 0,  false,
      "<sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },
    { DynamicType::PPP,     16, 0,  false,
      "<sym>dynamicPiano</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },
    { DynamicType::PP,      33, 0,  false,  "<sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },
    { DynamicType::P,       49, 0,  false,  "<sym>dynamicPiano</sym>" },

    { DynamicType::MP,      64, 0,   false, "<sym>dynamicMezzo</sym><sym>dynamicPiano</sym>" },
    { DynamicType::MF,      80, 0,   false, "<sym>dynamicMezzo</sym><sym>dynamicForte</sym>" },

    { DynamicType::F,       96, 0,   false, "<sym>dynamicForte</sym>" },
    { DynamicType::FF,      112, 0,  false, "<sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::FFF,     126, 0,  false, "<sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::FFFF,    127, 0,  false,
      "<sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::FFFFF,   127, 0,  false,
      "<sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::FFFFFF,  127, 0,  false,
      "<sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },

    { DynamicType::FP,      96, -47,  true, "<sym>dynamicForte</sym><sym>dynamicPiano</sym>" },
    { DynamicType::PF,      49, 47,   true, "<sym>dynamicPiano</sym><sym>dynamicForte</sym>" },

    { DynamicType::SF,      112, -18, true, "<sym>dynamicSforzando</sym><sym>dynamicForte</sym>" },
    { DynamicType::SFZ,     112, -18, true, "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicZ</sym>" },
    { DynamicType::SFF,     126, -18, true, "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::SFFZ,    126, -18, true,
      "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicZ</sym>" },
    { DynamicType::SFFF,    127, -18, true,
      "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym>" },
    { DynamicType::SFFFZ,   127, -18, true,
      "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicForte</sym><sym>dynamicZ</sym>" },
    { DynamicType::SFP,     112, -47, true, "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicPiano</sym>" },
    { DynamicType::SFPP,    112, -79, true,
      "<sym>dynamicSforzando</sym><sym>dynamicForte</sym><sym>dynamicPiano</sym><sym>dynamicPiano</sym>" },

    { DynamicType::RFZ,     112, -18, true, "<sym>dynamicRinforzando</sym><sym>dynamicForte</sym><sym>dynamicZ</sym>" },
    { DynamicType::RF,      112, -18, true, "<sym>dynamicRinforzando</sym><sym>dynamicForte</sym>" },
    { DynamicType::FZ,      112, -18, true, "<sym>dynamicForte</sym><sym>dynamicZ</sym>" },

    { DynamicType::M,       96, -16,  true, "<sym>dynamicMezzo</sym>" },
    { DynamicType::R,       112, -18, true, "<sym>dynamicRinforzando</sym>" },
    { DynamicType::S,       112, -18, true, "<sym>dynamicSforzando</sym>" },
    { DynamicType::Z,       80, 0,    true, "<sym>dynamicZ</sym>" },
    { DynamicType::N,       49, -48,  true, "<sym>dynamicNiente</sym>" }
};

//---------------------------------------------------------
//   dynamicsStyle
//---------------------------------------------------------

static const ElementStyle dynamicsStyle {
    { Sid::dynamicsMinDistance, Pid::MIN_DISTANCE },
    { Sid::avoidBarLines, Pid::AVOID_BARLINES },
    { Sid::centerOnNotehead, Pid::CENTER_ON_NOTEHEAD },
};

//---------------------------------------------------------
//   Dynamic
//---------------------------------------------------------

Dynamic::Dynamic(DummyParentOr<Segment> parent)
    : TextBase(ElementType::DYNAMIC, parent, TextStyleType::DYNAMICS, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
    m_velocity    = -1;
    m_dynamicType = DynamicType::OTHER;
    m_changeInVelocity = 128;
    m_velChangeSpeed = DynamicSpeed::NORMAL;
    initElementStyle(&dynamicsStyle);
}

Dynamic::Dynamic(const Dynamic& d)
    : TextBase(d)
{
    m_dynamicType = d.m_dynamicType;
    m_velocity    = d.m_velocity;
    m_changeInVelocity = d.m_changeInVelocity;
    m_velChangeSpeed = d.m_velChangeSpeed;
    _avoidBarLines = d._avoidBarLines;
    _centerOnNotehead = d._centerOnNotehead;
}

//---------------------------------------------------------
//   velocity
//---------------------------------------------------------

int Dynamic::velocity() const
{
    return m_velocity <= 0 ? DYN_LIST[int(dynamicType())].velocity : m_velocity;
}

//---------------------------------------------------------
//   changeInVelocity
//---------------------------------------------------------

int Dynamic::changeInVelocity() const
{
    return m_changeInVelocity >= 128 ? DYN_LIST[int(dynamicType())].changeInVelocity : m_changeInVelocity;
}

//---------------------------------------------------------
//   setChangeInVelocity
//---------------------------------------------------------

void Dynamic::setChangeInVelocity(int val)
{
    if (DYN_LIST[int(dynamicType())].changeInVelocity == val) {
        m_changeInVelocity = 128;
    } else {
        m_changeInVelocity = val;
    }
}

//---------------------------------------------------------
//   velocityChangeLength
//    the time over which the velocity change occurs
//---------------------------------------------------------

static Fraction velocityChangeLengthForSpeed(BeatsPerSecond tempo, DynamicSpeed speed)
{
    double ratio = tempo.val / Constants::DEFAULT_TEMPO.val;
    double speedMult;
    switch (speed) {
    case DynamicSpeed::SLOW:
        speedMult = 1.3;
        break;
    case DynamicSpeed::FAST:
        speedMult = 0.5;
        break;
    case DynamicSpeed::NORMAL:
    default:
        speedMult = 0.8;
        break;
    }

    return Fraction::fromTicks(int(ratio * (speedMult * double(Constants::DIVISION))));
}

Fraction Dynamic::velocityChangeLength(BeatsPerSecond tempo) const
{
    if (changeInVelocity() == 0) {
        return Fraction::fromTicks(0);
    }

    return velocityChangeLengthForSpeed(tempo, velChangeSpeed());
}

Fraction Dynamic::maxVelocityChangeLength(BeatsPerSecond tempo)
{
    return velocityChangeLengthForSpeed(tempo, DynamicSpeed::SLOW);
}

//---------------------------------------------------------
//   isVelocityChangeAvailable
//---------------------------------------------------------

bool Dynamic::isVelocityChangeAvailable() const
{
    switch (dynamicType()) {
    case DynamicType::FP:
    case DynamicType::SF:
    case DynamicType::SFZ:
    case DynamicType::SFF:
    case DynamicType::SFFZ:
    case DynamicType::SFFF:
    case DynamicType::SFFFZ:
    case DynamicType::SFP:
    case DynamicType::SFPP:
    case DynamicType::RFZ:
    case DynamicType::RF:
    case DynamicType::FZ:
    case DynamicType::M:
    case DynamicType::R:
    case DynamicType::S:
        return true;
    default:
        return false;
    }
}

//---------------------------------------------------------
//   setDynamicType
//---------------------------------------------------------

void Dynamic::setDynamicType(const String& tag)
{
    const auto dynamicInfo = parseDynamicText(tag);

    if (dynamicInfo.first == DynamicType::OTHER) {
        LOGD("setDynamicType: other <%s>", muPrintable(tag));
    }

    setDynamicType(dynamicInfo.first);
    setXmlText(dynamicInfo.second);
}

static const std::map<std::string, SymId> compoundSymbols {
    { "s", SymId::dynamicSforzando }, { "z", SymId::dynamicZ },
    { "sf", SymId::dynamicSforzando1 }, { "sfz", SymId::dynamicSforzato },
    { "sffz", SymId::dynamicSforzatoFF },
    { "f", SymId::dynamicForte }, { "ff", SymId::dynamicFF },
    { "fff", SymId::dynamicFFF }, { "ffff", SymId::dynamicFFFF },
    { "fffff", SymId::dynamicFFFFF }, { "ffffff", SymId::dynamicFFFFFF },
    { "p", SymId::dynamicPiano }, { "pp", SymId::dynamicPP },
    { "ppp", SymId::dynamicPPP }, { "pppp", SymId::dynamicPPPP },
    { "ppppp", SymId::dynamicPPPPP }, { "pppppp", SymId::dynamicPPPPPP },
    { "m", SymId::dynamicMezzo }, { "mp", SymId::dynamicMP }, { "mf", SymId::dynamicMF }
};

/** Recognizes standard dynamics first, then styles supported compound tokens as custom dynamics. */
std::pair<DynamicType, String> Dynamic::parseDynamicText(const String& tag) const
{
    std::string utf8Tag = tag.toStdString();
    const std::regex dynamicRegex(R"((?:<sym>.*?</sym>)+|(?:\b)[fmnprsz]+(?:\b(?=[^>]|$)))");
    auto begin = std::sregex_iterator(utf8Tag.begin(), utf8Tag.end(), dynamicRegex);
    for (auto it = begin; it != std::sregex_iterator(); ++it) {
        const std::smatch match = *it;
        const std::string matchStr = match.str();
        size_t n = DYN_LIST.size();
        for (size_t i = 0; i < n; ++i) {
            if (TConv::toXml(DynamicType(i)).ascii() == matchStr || DYN_LIST[i].text == matchStr) {
                utf8Tag.replace(match.position(0), match.length(0), DYN_LIST[i].text);
                return { DynamicType(i), String::fromStdString(utf8Tag) };
            }
        }
    }
    const std::regex compoundRegex(R"(s(f{1,6})(z?)(p{1,6}|f{1,6}|m[pf])|s(f{4,6})z)");
    for (auto it = begin; it != std::sregex_iterator(); ++it) {
        const std::smatch match = *it;
        const std::string token = match.str();
        const size_t tagStart = utf8Tag.rfind('<', match.position(0));
        const size_t tagEnd = utf8Tag.rfind('>', match.position(0));
        if (tagStart != std::string::npos && (tagEnd == std::string::npos || tagStart > tagEnd)) {
            continue;
        }
        std::smatch parts;
        if (!std::regex_match(token, parts, compoundRegex)) {
            continue;
        }
        std::string symbols;
        const auto appendSymbol = [&symbols](const std::string& group) {
            symbols += "<sym>";
            symbols += SymNames::nameForSymId(compoundSymbols.at(group)).ascii();
            symbols += "</sym>";
        };
        const std::string forte = parts[4].matched ? parts[4].str() : parts[1].str();
        const std::string z = parts[4].matched ? "z" : parts[2].str();
        const std::string attack = "s" + forte + z;
        // Explicit group glyphs prevent font ligatures from crossing the attack/sustain boundary.
        if (compoundSymbols.count(attack)) {
            appendSymbol(attack);
        } else {
            appendSymbol("s");
            appendSymbol(forte);
            if (!z.empty()) {
                appendSymbol(z);
            }
        }
        if (parts[3].matched) {
            appendSymbol(parts[3].str());
        }
        utf8Tag.replace(match.position(0), match.length(0), symbols);
        return { DynamicType::OTHER, String::fromStdString(utf8Tag) };
    }
    return { DynamicType::OTHER, tag };
}

String Dynamic::dynamicText(DynamicType t)
{
    return String::fromUtf8(DYN_LIST[int(t)].text);
}

Expression* Dynamic::snappedExpression() const
{
    EngravingItem* item = ldata()->itemSnappedAfter();
    return item && item->isExpression() ? toExpression(item) : nullptr;
}

HairpinSegment* Dynamic::findSnapBeforeHairpinAcrossSystemBreak() const
{
    /* Normally it is the hairpin which looks for a snappable dynamic. Except if this dynamic
     * is on the first beat of next system, in which case it needs to look back for a hairpin. */
    Segment* seg = segment();
    Measure* measure = seg ? seg->measure() : nullptr;
    System* system = measure ? measure->system() : nullptr;
    bool isOnFirstBeatOfSystem = system && system->firstMeasure() == measure && seg->rtick().isZero();
    if (!isOnFirstBeatOfSystem) {
        return nullptr;
    }

    Measure* prevMeasure = measure->prevMeasure();
    System* prevSystem = prevMeasure ? prevMeasure->system() : nullptr;
    if (!prevSystem) {
        return nullptr;
    }

    for (SpannerSegment* spannerSeg : prevSystem->spannerSegments()) {
        if (!spannerSeg->isHairpinSegment() || spannerSeg->track() != track() || spannerSeg->spanner()->tick2() != tick()) {
            continue;
        }
        HairpinSegment* hairpinSeg = toHairpinSegment(spannerSeg);
        if (hairpinSeg->findElementToSnapAfter() == this) {
            return hairpinSeg;
        }
    }

    return nullptr;
}

bool Dynamic::acceptDrop(EditData& ed) const
{
    ElementType droppedType = ed.dropElement->type();
    return droppedType == ElementType::DYNAMIC || droppedType == ElementType::EXPRESSION || droppedType == ElementType::HAIRPIN;
}

EngravingItem* Dynamic::drop(Transaction& tx, EditData& ed)
{
    EngravingItem* item = ed.dropElement;

    if (item->isHairpin()) {
        EditHairpin::addHairpinToDynamic(tx, score(), toHairpin(item), this);
        return item;
    }

    if (item->isDynamic()) {
        Dynamic* dynamic = toDynamic(item);
        undoChangeProperty(Pid::DYNAMIC_TYPE, dynamic->dynamicType());
        undoChangeProperty(Pid::TEXT, dynamic->xmlText());
        delete dynamic;
        ed.dropElement = this;
        return this;
    }

    if (item->isExpression()) {
        item->setTrack(track());
        item->setOwnershipParent(segment());
        toExpression(item)->setVoiceAssignment(voiceAssignment());
        score()->undoAddElement(item);
        return item;
    }

    return nullptr;
}

int Dynamic::dynamicVelocity(DynamicType t)
{
    return DYN_LIST[int(t)].velocity;
}

void Dynamic::startEdit(EditData& ed)
{
    if (ed.curGrip != Grip::NO_GRIP) {
        EngravingItem::startEdit(ed);
    } else {
        TextBase::startEdit(ed);
    }
}

void Dynamic::endEdit(EditData& ed)
{
    if (cursor() && cursor()->editing()) {
        TextBase::endEdit(ed);
    } else {
        EngravingItem::endEdit(ed);
    }
}

/** Returns a readable, translatable label for compound dynamics and the existing names otherwise. */
TranslatableString Dynamic::subtypeUserName() const
{
    if (dynamicType() == DynamicType::OTHER) {
        String s = plainText().simplified();
        for (const auto& entry : compoundSymbols) {
            s.replace(score()->engravingFont()->toString(entry.second), String::fromStdString(entry.first));
        }
        const std::string text = s.toStdString();
        const std::regex compoundRegex(R"(\bs(f{1,6})z?(p{1,6}|f{1,6}|m[pf])\b)");
        std::smatch match;
        if (std::regex_search(text, match, compoundRegex)) {
            const std::string level = match[2].str();
            if (match[1].length() > 1) {
                const TranslatableString attack = match[1].length() == 2
                                                  ? TranslatableString("engraving/dynamictype", "fortissimo")
                                                  : match[1].length() == 3
                                                  ? TranslatableString("engraving/dynamictype", "forte fortissimo")
                                                  : TranslatableString::untranslatable(String::fromStdString(match[1].str()));
                TranslatableString sustain = TranslatableString::untranslatable(String::fromStdString(level));
                static const std::map<std::string, TranslatableString> levels {
                    { "p", TranslatableString("engraving/dynamictype", "piano") },
                    { "pp", TranslatableString("engraving/dynamictype", "pianissimo") },
                    { "ppp", TranslatableString("engraving/dynamictype", "piano pianissimo") },
                    { "mp", TranslatableString("engraving/dynamictype", "mezzo piano") },
                    { "mf", TranslatableString("engraving/dynamictype", "mezzo forte") },
                    { "f", TranslatableString("engraving/dynamictype", "forte") },
                    { "ff", TranslatableString("engraving/dynamictype", "fortissimo") },
                    { "fff", TranslatableString("engraving/dynamictype", "forte fortissimo") }
                };
                if (auto it = levels.find(level); it != levels.end()) {
                    sustain = it->second;
                }
                return TranslatableString("engraving/dynamictype", "%1 (sforzando %2, then %3)").arg(s, attack, sustain);
            }
            if (level == "p") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando piano)").arg(s);
            } else if (level == "pp") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando pianissimo)").arg(s);
            } else if (level == "ppp") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando piano pianissimo)").arg(s);
            } else if (level == "mp") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando mezzo piano)").arg(s);
            } else if (level == "mf") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando mezzo forte)").arg(s);
            } else if (level == "f") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando forte)").arg(s);
            } else if (level == "ff") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando fortissimo)").arg(s);
            } else if (level == "fff") {
                return TranslatableString("engraving/dynamictype", "%1 (sforzando forte fortissimo)").arg(s);
            }
            return TranslatableString("engraving/dynamictype", "%1 (sforzando, then %2)").arg(s, String::fromStdString(level));
        }
        if (s.size() > 20) {
            s.truncate(20);
            s += u"…";
        }
        return TranslatableString::untranslatable(s);
    } else {
        return TConv::userName(dynamicType());
    }
}

void Dynamic::dragGrip(EditData& ed)
{
    const bool hasLeftGrip = this->hasLeftGrip();
    const bool hasRightGrip = this->hasRightGrip();

    // Right grip (when two grips/when single grip)
    if ((int(ed.curGrip) == 1 && hasLeftGrip && hasRightGrip) || (int(ed.curGrip) == 0 && !hasLeftGrip && hasRightGrip)) {
        m_rightDragOffset += ed.evtDelta.x();
        if (m_rightDragOffset < 0) {
            m_rightDragOffset = 0;
        }
        return;
    }

    // Left grip (when two grips or single grip)
    if (int(ed.curGrip) == 0 && hasLeftGrip) {
        m_leftDragOffset += ed.evtDelta.x();
        if (m_leftDragOffset > 0) {
            m_leftDragOffset = 0;
        }
        return;
    }

    UNREACHABLE;
}

void Dynamic::endDragGrip(EditData& ed)
{
    m_leftDragOffset = m_rightDragOffset = 0.0;

    TextBase::endDragGrip(ed);
}

//---------------------------------------------------------
//   reset
//---------------------------------------------------------

void Dynamic::reset()
{
    undoResetProperty(Pid::DIRECTION);
    undoResetProperty(Pid::CENTER_BETWEEN_STAVES);
    TextBase::reset();
    Expression* snappedExp = snappedExpression();
    if (snappedExp && !snappedExp->offset().isNull()) {
        snappedExp->reset();
    }
}

//---------------------------------------------------------
//   getDragGroup
//---------------------------------------------------------

std::unique_ptr<ElementGroup> Dynamic::getDragGroup(std::function<bool(const EngravingItem*)> isDragged)
{
    if (auto g = HairpinWithDynamicsDragGroup::detectFor(this, isDragged)) {
        return g;
    }
    if (auto g = DynamicNearHairpinsDragGroup::detectFor(this, isDragged)) {
        return g;
    }
    if (auto g = DynamicExpressionDragGroup::detectFor(this, isDragged)) {
        return g;
    }
    return TextBase::getDragGroup(isDragged);
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue Dynamic::getProperty(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::DYNAMIC_TYPE:
        return m_dynamicType;
    case Pid::VELOCITY:
        return velocity();
    case Pid::VELO_CHANGE:
        if (isVelocityChangeAvailable()) {
            return changeInVelocity();
        } else {
            return PropertyValue();
        }
    case Pid::VELO_CHANGE_SPEED:
        return m_velChangeSpeed;
    case Pid::AVOID_BARLINES:
        return avoidBarLines();
    case Pid::CENTER_ON_NOTEHEAD:
        return _centerOnNotehead;
    case Pid::PLAY:
        return playDynamic();
    case Pid::ANCHOR_TO_END_OF_PREVIOUS:
        return anchorToEndOfPrevious();
    default:
        return TextBase::getProperty(propertyId);
    }
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool Dynamic::setProperty(Pid propertyId, const PropertyValue& v)
{
    switch (propertyId) {
    case Pid::DYNAMIC_TYPE:
        if (v.type() == P_TYPE::DYNAMIC_TYPE) {
            setDynamicType(v.value<DynamicType>());
            break;
        }
        setDynamicType(v.value<String>());
        break;
    case Pid::VELOCITY:
        m_velocity = v.toInt();
        break;
    case Pid::VELO_CHANGE:
        if (isVelocityChangeAvailable()) {
            setChangeInVelocity(v.toInt());
        }
        break;
    case Pid::VELO_CHANGE_SPEED:
        m_velChangeSpeed = v.value<DynamicSpeed>();
        break;
    case Pid::AVOID_BARLINES:
        setAvoidBarLines(v.toBool());
        break;
    case Pid::CENTER_ON_NOTEHEAD:
        _centerOnNotehead = v.toBool();
        break;
    case Pid::PLAY:
        setPlayDynamic(v.toBool());
        break;
    case Pid::ANCHOR_TO_END_OF_PREVIOUS:
        setAnchorToEndOfPrevious(v.toBool());
        break;
    default:
        if (!TextBase::setProperty(propertyId, v)) {
            return false;
        }
        break;
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue Dynamic::propertyDefault(Pid id) const
{
    switch (id) {
    case Pid::TEXT_STYLE:
        return TextStyleType::DYNAMICS;
    case Pid::VELOCITY:
        return -1;
    case Pid::VELO_CHANGE:
        if (isVelocityChangeAvailable()) {
            return DYN_LIST[int(dynamicType())].changeInVelocity;
        } else {
            return PropertyValue();
        }
    case Pid::VELO_CHANGE_SPEED:
        return DynamicSpeed::NORMAL;
    case Pid::PLAY:
        return true;
    case Pid::ANCHOR_TO_END_OF_PREVIOUS:
        return false;
    default:
        return TextBase::propertyDefault(id);
    }
}

Sid Dynamic::getPropertyStyle(Pid pid) const
{
    switch (pid) {
    case Pid::PLACEMENT:
        return Sid::dynamicsPlacement;
    default:
        return TextBase::getPropertyStyle(pid);
    }
}

//---------------------------------------------------------
//   accessibleInfo
//---------------------------------------------------------

String Dynamic::accessibleInfo() const
{
    return String(u"%1: %2").arg(EngravingItem::accessibleInfo(), translatedSubtypeUserName());
}

//---------------------------------------------------------
//   screenReaderInfo
//---------------------------------------------------------

String Dynamic::screenReaderInfo() const
{
    String s;

    if (dynamicType() == DynamicType::OTHER) {
        s = translatedSubtypeUserName();
    } else {
        s = TConv::translatedUserName(dynamicType());
    }
    return String(u"%1: %2").arg(EngravingItem::accessibleInfo(), s);
}
}

bool Dynamic::isEditAllowed(EditData& ed) const
{
    if (!dynamic_cast<TextEditData*>(ed.getData(this).get())) {
        return EngravingItem::isEditAllowed(ed);
    }

    return TextBase::isEditAllowed(ed);
}

//---------------------------------------------------------
//   hasLeftHairpin
//---------------------------------------------------------

bool Dynamic::hasLeftGrip() const
{
    if (segment()->tick().isZero()) {
        return false; // Don't show the left grip for the leftmost dynamic with tick zero
    }
    return m_leftHairpin == nullptr;
}

//---------------------------------------------------------
//   hasRightHairpin
//---------------------------------------------------------

bool Dynamic::hasRightGrip() const
{
    return m_rightHairpin == nullptr;
}

//---------------------------------------------------------
//   findAdjacentHairpins
//---------------------------------------------------------

void Dynamic::findAdjacentHairpins()
{
    m_leftHairpin = nullptr;
    m_rightHairpin = nullptr;

    const Fraction tick = segment()->tick();
    const int intTick = tick.ticks();

    const auto& spanners = score()->spannerMap().findOverlapping(intTick - 1, intTick + 1);
    for (auto i : spanners) {
        Spanner* sp = i.value;
        if (sp->track() == track() && sp->isHairpin()) {
            Hairpin* hp = toHairpin(sp);
            if (hp->tick() == tick) {
                m_rightHairpin = hp;
            } else if (hp->tick2() == tick) {
                m_leftHairpin = hp;
            }
        }
    }
}

Shape Dynamic::symShapeWithCutouts(SymId id) const
{
    Staff* stf = staff();
    double staffMag = stf ? stf->staffMag(tick()) : 1.0;
    Shape shape = score()->engravingFont()->shapeWithCutouts(id, magS() * staffMag * symbolScale());
    for (ShapeElement& element : shape.elements()) {
        element.setItem(this);
    }

    return shape;
}

Dyn Dynamic::dynInfo(DynamicType type)
{
    return DYN_LIST[static_cast<int>(type)];
}

//---------------------------------------------------------
//   gripsCount
//---------------------------------------------------------

int Dynamic::gripsCount() const
{
    if (empty()) {
        return 0;
    }

    const bool hasLeftGrip = this->hasLeftGrip();
    const bool hasRightGrip = this->hasRightGrip();

    if (hasLeftGrip && hasRightGrip) {
        return 2;
    } else if (hasLeftGrip || hasRightGrip) {
        return 1;
    } else {
        return 0;
    }
}

//---------------------------------------------------------
//   gripsPositions
//---------------------------------------------------------

std::vector<PointF> Dynamic::gripsPositions(const EditData&) const
{
    const RectF bbox = ldata()->bbox();
    const PointF pagePos = this->pagePos();
    const double horizontalPadding = absoluteFromSpatium(score()->style().styleS(Sid::hairpinMinDistance));

    // Based on rendering::score::AlignmentLayout::yOpticalCenter
    const double yOpticalCenter = [&] {
        switch (align().vertical) {
        case AlignV::TOP:
            return 0.5 * bbox.height();
        case AlignV::VCENTER:
            return 0.0;
        case AlignV::BOTTOM:
            return -0.5 * bbox.height();
        case AlignV::BASELINE:
            return -halfXHeight();
        }
        return 0.0;
    }();

    PointF leftOffset(bbox.left() - horizontalPadding + m_leftDragOffset, yOpticalCenter);
    PointF rightOffset(bbox.right() + horizontalPadding + m_rightDragOffset, yOpticalCenter);

    const bool hasLeftGrip = this->hasLeftGrip();
    const bool hasRightGrip = this->hasRightGrip();

    if (hasLeftGrip && hasRightGrip) {
        return { pagePos + leftOffset, pagePos + rightOffset };
    } else if (hasLeftGrip) {
        return { pagePos + leftOffset };
    } else if (hasRightGrip) {
        return { pagePos + rightOffset };
    } else {
        return {};
    }
}
