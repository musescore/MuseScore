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

#include "../editing/edithairpin.h"
#include "../editing/textedit.h"
#include "../editing/transaction/transaction.h"
#include "../types/typesconv.h"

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
    m_repeatPlaybackLevels = d.m_repeatPlaybackLevels;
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
//   setXmlText
//---------------------------------------------------------

void Dynamic::setXmlText(const String& text)
{
    const auto dynamicInfo = parseDynamicText(text);
    if (dynamicInfo.first != DynamicType::OTHER) {
        setDynamicType(dynamicInfo.first);
        TextBase::setXmlText(dynamicInfo.second);

        const auto repeatLevels = parseRepeatPlaybackLevels(text, DYN_LIST);
        if (repeatLevels && repeatLevels->size() > 1) {
            m_repeatPlaybackLevels.levels = *repeatLevels;
        }
        return;
    }

    TextBase::setXmlText(text);
    m_repeatPlaybackLevels.levels.clear();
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

    const auto repeatLevels = parseRepeatPlaybackLevels(tag, DYN_LIST);
    if (repeatLevels && repeatLevels->size() > 1) {
        m_repeatPlaybackLevels.levels = *repeatLevels;
    } else {
        m_repeatPlaybackLevels.levels.clear();
    }
}

DynamicType Dynamic::dynamicTypeForPlayback(int playbackCount) const
{
    // Return a dynamic type based on playback count if true, DynamicType::OTHER if false
    return hasRepeatPlaybackLevels() ? m_repeatPlaybackLevels.levelForPass(playbackCount) : dynamicType();
}

std::string trimString(const std::string& value)
{
    const auto begin = value.find_first_not_of(" \n\r\t");
    if (begin == std::string::npos) {
        return {};
    }

    const auto end = value.find_last_not_of(" \n\r\t");
    return value.substr(begin, end - begin + 1);
}

std::optional<std::vector<DynamicType>> Dynamic::parseRepeatPlaybackLevels(const String& levels, const std::vector<Dyn>& dynamicList) const
{
    if (levels.empty()) {
        return std::nullopt;
    }

    const std::string encoded = levels.toStdString();
    std::string _levels;

    // Append dynamic levels and <sym> elements from DYN_LIST
    for (size_t pos = 0; pos < encoded.size();) {
        if (encoded.compare(pos, 5, "<sym>") == 0) {
            const size_t end = encoded.find("</sym>", pos + 5);
            if (end == std::string::npos) {
                return std::nullopt;
            }
            _levels.append(encoded, pos, end + 6 - pos);
            pos = end + 6;
        } else if (encoded[pos] == '<') {
            const size_t end = encoded.find('>', pos + 1);
            if (end == std::string::npos) {
                return std::nullopt;
            }
            pos = end + 1;
        } else {
            _levels += encoded[pos++];
        }
    }

    std::vector<DynamicType> parsed;
    std::string token;
    const auto appendToken = [&parsed, &dynamicList](const std::string& value) {
        const std::string trimmed = trimString(value);
        if (trimmed.empty()) {
            return false;
        }

        DynamicType type = TConv::dynamicType(AsciiStringView(trimmed));
        if (type == DynamicType::OTHER) {
            for (const Dyn& dynamic : dynamicList) {
                if (dynamic.text && dynamic.text == trimmed) {
                    type = dynamic.type;
                    break;
                }
            }
            if (type == DynamicType::OTHER) {
                return false;
            }
        }

        parsed.push_back(type);
        return true;
    };

    for (const char ch : _levels) {
        if (ch == '-') {
            if (!appendToken(token)) {
                return std::nullopt;
            }
            token.clear();
            continue;
        }

        token += ch;
    }

    if (!appendToken(token)) {
        return std::nullopt;
    }

    return parsed;
}

void Dynamic::setRepeatPlaybackLevels(const String& levels)
{
    const auto parsed = parseRepeatPlaybackLevels(levels, DYN_LIST);
    if (!parsed) {
        m_repeatPlaybackLevels.levels.clear();
        return;
    }

    m_repeatPlaybackLevels.levels = *parsed;
}

String Dynamic::repeatPlaybackLevelsAsString() const
{
    std::string encoded;
    for (DynamicType type : m_repeatPlaybackLevels.levels) {
        if (!encoded.empty()) {
            encoded += '-';
        }
        encoded += TConv::toXml(type).ascii();
    }
    return String::fromStdString(encoded);
}

std::pair<DynamicType, String> Dynamic::parseDynamicText(const String& tag) const
{
    const auto repeatLevels = parseRepeatPlaybackLevels(tag, DYN_LIST);
    String xmlText = String(u"<b>");
    bool italics = tag.contains(u"<i>") && tag.contains(u"</i>");
    if (repeatLevels && repeatLevels->size() > 1) {
        for (size_t i = 0; i < repeatLevels->size(); ++i) {
            if (i > 0) {
                xmlText += String(u"-");
            }
            xmlText += String::fromUtf8(DYN_LIST[int((*repeatLevels)[i])].text);
        }
        xmlText += String(u"</b>");
        if (italics) {
            xmlText = String(u"<i>") + xmlText + String(u"</i>");
        }
        return { (*repeatLevels)[0], xmlText };
    }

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

TranslatableString Dynamic::subtypeUserName() const
{
    if (dynamicType() == DynamicType::OTHER) {
        String s = plainText().simplified();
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
    case Pid::REPEAT_DYNAMIC_LEVELS:
        return repeatPlaybackLevelsAsString();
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
            m_repeatPlaybackLevels.levels.clear();
            break;
        }
        setDynamicType(v.value<String>());
        break;
    case Pid::REPEAT_DYNAMIC_LEVELS:
        setRepeatPlaybackLevels(v.value<String>());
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
    case Pid::REPEAT_DYNAMIC_LEVELS:
        return String();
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
        s = plainText().simplified();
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
