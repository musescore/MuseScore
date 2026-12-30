/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include "parenthesis.h"

#include <algorithm>

#include "containers.h"

#include "articulation.h"
#include "chord.h"
#include "editing/elementeditdata.h"
#include "editing/editparentheses.h"
#include "eidregister.h"
#include "factory.h"
#include "iengravingconfiguration.h"
#include "masterscore.h"
#include "note.h"
#include "part.h"
#include "score.h"
#include "segment.h"
#include "select.h"
#include "spanner.h"
#include "staff.h"
#include "types/typesconv.h"
#include "utils.h"

using namespace mu::engraving;

namespace {
constexpr double CURVE_APEX_GRIP_FACTOR = 0.75;
constexpr double PARTNER_TINT_VISIBLE = 0.55;
constexpr double PARTNER_TINT_INVISIBLE = 0.80;

class ParenthesisEditData : public ElementEditData
{
    OBJECT_ALLOCATOR(engraving, ParenthesisEditData)

public:
    Spatium startTopExtension = 0.0_sp;
    Spatium startBottomExtension = 0.0_sp;
    PointF startOffset;
    bool startAutoplace = true;
    double startHeight = 0.0;
    bool hasDragData = false;

    Parenthesis* syncedPartner = nullptr;
    Spatium partnerStartTopExtension = 0.0_sp;
    Spatium partnerStartBottomExtension = 0.0_sp;
    PointF partnerStartOffset;
    bool partnerStartAutoplace = true;
};

bool isExcludedFromPairSync(Pid pid)
{
    switch (pid) {
    case Pid::HORIZONTAL_DIRECTION:
    case Pid::GENERATED:
    case Pid::EXCLUDE_FROM_OTHER_PARTS:
    case Pid::SELECTED:
    case Pid::TRACK:
    case Pid::VOICE:
        return true;
    default:
        return false;
    }
}

thread_local bool s_pairSyncGuardActive = false;

std::shared_ptr<ParenthesisEditData> ensureParenthesisEditData(Parenthesis* paren, EditData& ed)
{
    std::shared_ptr<ParenthesisEditData> ped = std::dynamic_pointer_cast<ParenthesisEditData>(ed.getData(paren));
    if (!ped) {
        ped = std::make_shared<ParenthesisEditData>();
        ped->e = paren;
        ed.addData(ped);
    }
    return ped;
}

Parenthesis* findMatchingParenthesis(const Parenthesis* self)
{
    const EngravingItem* owner = self ? self->ownershipParentItem() : nullptr;
    if (!owner) {
        return nullptr;
    }

    if (const ParenthesisGroup* group = self->enclosingGroup()) {
        if (self == group->leftParen() && group->rightParen()) {
            return group->rightParen();
        }
        if (self == group->rightParen() && group->leftParen()) {
            return group->leftParen();
        }
    } else {
        if (self == owner->leftParen() && owner->rightParen()) {
            return owner->rightParen();
        }
        if (self == owner->rightParen() && owner->leftParen()) {
            return owner->leftParen();
        }
        if (Parenthesis* internalMatch = owner->matchingInternalParenthesis(self)) {
            return internalMatch;
        }
    }

    if (self->partnerEid().isValid() && self->score() && self->score()->masterScore()) {
        EIDRegister* eidReg = self->score()->masterScore()->eidRegister();
        EngravingObject* obj = eidReg ? eidReg->itemFromEID(self->partnerEid()) : nullptr;
        if (obj && obj->isEngravingItem() && toEngravingItem(obj)->isParenthesis()) {
            Parenthesis* partner = toParenthesis(toEngravingItem(obj));
            const EngravingItem* partnerOwner = partner->ownershipParentItem();
            if (partner != self
                && partner->score() == self->score()
                && partnerOwner != nullptr
                && partnerOwner->type() != ElementType::DUMMY
                && (!self->eid().isValid() || partner->partnerEid() == self->eid())) {
                return partner;
            }
        }
    }

    return nullptr;
}

Sid parenthesisStyleSidForOwner(const Parenthesis* paren)
{
    const EngravingItem* target = paren ? paren->targetItem() : nullptr;
    if (!target) {
        return Sid::NOSTYLE;
    }

    if (target->isArticulationFamily()) {
        return Sid::parenthesisStyleArticulations;
    }

    switch (target->type()) {
    case ElementType::NOTE:
    case ElementType::REST:
    case ElementType::MMREST:
    case ElementType::CHORD:
    case ElementType::STEM:
    case ElementType::NOTEDOT:
        return Sid::parenthesisStyleNotesAndRests;

    case ElementType::ACCIDENTAL:
        return Sid::parenthesisStyleAccidentals;

    case ElementType::FERMATA:
    case ElementType::BREATH:
        return Sid::parenthesisStyleArticulations;

    case ElementType::DYNAMIC:
        return Sid::parenthesisStyleDynamics;

    case ElementType::TEMPO_TEXT:
    case ElementType::EXPRESSION:
    case ElementType::TRIPLET_FEEL:
    case ElementType::GRADUAL_TEMPO_CHANGE:
    case ElementType::GRADUAL_TEMPO_CHANGE_SEGMENT:
        return Sid::parenthesisStyleTempoAndExpression;

    case ElementType::ARPEGGIO:
    case ElementType::CHORD_BRACKET:
    case ElementType::TUPLET:
        return Sid::parenthesisStyleLinesAndSlurs;

    case ElementType::CLEF:
    case ElementType::KEYSIG:
    case ElementType::TIMESIG:
    case ElementType::BAR_LINE:
        return Sid::parenthesisStyleClefsSignaturesAndBarlines;

    case ElementType::HARMONY:
    case ElementType::FRET_DIAGRAM:
        return Sid::parenthesisStyleChordSymbolsAndFretboards;

    default:
        break;
    }

    if (target->isSpanner() || target->isSpannerSegment()) {
        return Sid::parenthesisStyleLinesAndSlurs;
    }

    return Sid::parenthesisStyleOther;
}

Sid parenthesisSmuflSidForOwner(const Parenthesis* paren)
{
    if (!paren) {
        return Sid::NOSTYLE;
    }

    const EngravingItem* target = paren->targetItem();
    if (!target) {
        return Sid::NOSTYLE;
    }

    if (target->isAccidental()) {
        return Sid::parenthesisAccidentalUseSmuflSym;
    }

    if (target->isHarmony()) {
        return Sid::harmonyParenUseSmuflSym;
    }

    // For TimeSig, SMuFL rendering applies exclusively to internal string parentheses.
    if (paren->isInternalParenthesis() && target->isTimeSig()) {
        return Sid::parenthesisTimeSigUseSmuflSym;
    }

    return Sid::NOSTYLE;
}

const ElementStyle parenthesisElementStyle {
    { Sid::NOSTYLE, Pid::PARENTHESIS_STYLE },
    { Sid::NOSTYLE, Pid::PARENTHESIS_USE_SMUFL_SYMBOL },
    { Sid::parenthesisMidWidth, Pid::PARENTHESIS_MID_WIDTH },
    { Sid::parenthesisEndWidth, Pid::PARENTHESIS_END_WIDTH },
    { Sid::parenthesisCurvature, Pid::PARENTHESIS_CURVATURE },
    { Sid::parenthesisBracketLineWidth, Pid::PARENTHESIS_BRACKET_LINE_WIDTH },
    { Sid::parenthesisBracketHookLen, Pid::PARENTHESIS_BRACKET_HOOK_LEN },
    { Sid::parenthesisRepeatAtSystemBreak, Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK },
};
} // namespace

Parenthesis::Parenthesis(DummyParentOr<EngravingItem> parent)
    : EngravingItem(ElementType::PARENTHESIS, parent, ElementFlag::MOVABLE)
{
    initElementStyle(&parenthesisElementStyle);
}

Parenthesis::Parenthesis(const Parenthesis& p)
    : EngravingItem(p)
    , m_direction(p.m_direction)
    , m_parenthesisStyle(p.m_parenthesisStyle)
    , m_topExtension(p.m_topExtension)
    , m_bottomExtension(p.m_bottomExtension)
    , m_midWidth(p.m_midWidth)
    , m_endWidth(p.m_endWidth)
    , m_curvature(p.m_curvature)
    , m_bracketLineWidth(p.m_bracketLineWidth)
    , m_bracketHookLen(p.m_bracketHookLen)
    , m_bracketHookPos(p.m_bracketHookPos)
    , m_useSmuflSymbol(p.m_useSmuflSymbol)
    , m_syncPair(p.m_syncPair)
    , m_spanStaff(p.m_spanStaff)
    , m_spanStavesAbove(p.m_spanStavesAbove)
    , m_spanStavesBelow(p.m_spanStavesBelow)
    , m_repeatAtSystemBreak(p.m_repeatAtSystemBreak)
    , m_followParentColor(p.m_followParentColor)
    , m_paletteMode(p.m_paletteMode)
    , m_paletteTargetType(p.m_paletteTargetType)
{
}

Spatium Parenthesis::minTopExtension() const
{
    return minExtension(m_bottomExtension);
}

Spatium Parenthesis::minBottomExtension() const
{
    return minExtension(m_topExtension);
}

bool Parenthesis::supportsSmuflSymbol() const
{
    return parenthesisSmuflSidForOwner(this) != Sid::NOSTYLE;
}

bool Parenthesis::isInternalParenthesis() const
{
    const EngravingItem* owner = ownershipParentItem();
    if (!owner) {
        return false;
    }
    const InternalParenthesisList* list = owner->internalParentheses();
    return list && list->contains(this);
}

void Parenthesis::clampSpanStavesToTarget(const Score* targetScore, staff_idx_t anchorStaffIdx, bool singleLinkedStaff)
{
    if (!m_spanStaff || !targetScore || anchorStaffIdx == muse::nidx || anchorStaffIdx >= targetScore->nstaves()) {
        return;
    }

    int maxAbove = 0;
    int maxBelow = 0;
    if (!singleLinkedStaff) {
        const Staff* anchorStaff = targetScore->staff(anchorStaffIdx);
        if (const Part* targetPart = anchorStaff ? anchorStaff->part() : nullptr) {
            staff_idx_t partFirst = anchorStaffIdx;
            staff_idx_t partLast = anchorStaffIdx;
            for (const Staff* st : targetPart->staves()) {
                const staff_idx_t si = st ? st->idx() : muse::nidx;
                if (si != muse::nidx) {
                    partFirst = std::min(partFirst, si);
                    partLast = std::max(partLast, si);
                }
            }
            maxAbove = (anchorStaffIdx > partFirst) ? static_cast<int>(anchorStaffIdx - partFirst) : 0;
            maxBelow = (partLast > anchorStaffIdx) ? static_cast<int>(partLast - anchorStaffIdx) : 0;
        }
    }

    setSpanStavesAbove(std::min(m_spanStavesAbove, maxAbove));
    setSpanStavesBelow(std::min(m_spanStavesBelow, maxBelow));
}

bool Parenthesis::supportsRepeatAtSystemBreak() const
{
    if (generated() || isInternalParenthesis() || m_spanStaff) {
        return false;
    }

    auto isRepeatableHeaderSignature = [](const EngravingItem* el) -> bool {
        if (!el || (!el->isClef() && !el->isKeySig())) {
            return false;
        }
        if (el->isKeySig() && el->getProperty(Pid::IS_COURTESY).toBool()) {
            return false;
        }
        const EngravingObject* par = el->ownershipParent();
        if (par && par->isSegment()) {
            const Segment* seg = toSegment(par);
            if (seg->isType(SegmentType::ClefRepeatAnnounce
                            | SegmentType::ClefStartRepeatAnnounce
                            | SegmentType::CourtesyKeySigTypes)) {
                return false;
            }
        }
        return true;
    };

    if (const ParenthesisGroup* group = enclosingGroup()) {
        return std::any_of(group->elements().begin(), group->elements().end(), isRepeatableHeaderSignature);
    }

    const EngravingItem* target = targetItem();
    if (!target) {
        return false;
    }

    if (target->isSpanner()) {
        return !target->isLaissezVib() && !target->isPartialTie() && matchingParenthesis() != nullptr;
    }

    return isRepeatableHeaderSignature(target);
}

const ParenthesisGroup* Parenthesis::enclosingGroup() const
{
    const EngravingItem* owner = ownershipParentItem();
    if (!owner || owner->type() == ElementType::DUMMY) {
        return nullptr;
    }

    return owner->findParenthesisGroup(this);
}

ParenthesisGroup* Parenthesis::enclosingGroup()
{
    EngravingItem* owner = ownershipParentItem();
    if (!owner || owner->type() == ElementType::DUMMY) {
        return nullptr;
    }

    return owner->findParenthesisGroup(this);
}

const EngravingItem* Parenthesis::targetItem() const
{
    const EngravingItem* owner = ownershipParentItem();
    if (!owner || owner->type() == ElementType::DUMMY) {
        return nullptr;
    }

    if (const ParenthesisGroup* group = owner->findParenthesisGroup(this); group && !group->empty()) {
        return group->elements().front();
    }

    if (owner->isSpannerSegment()) {
        return toSpannerSegment(owner)->spanner();
    }

    return owner;
}

ParenthesesMode Parenthesis::effectiveApplyMode(std::optional<ParenthesesMode> overrideMode) const
{
    if (overrideMode.has_value() && *overrideMode != ParenthesesMode::NONE) {
        return *overrideMode;
    }
    if (m_paletteMode != ParenthesesMode::NONE) {
        return m_paletteMode;
    }
    if (m_syncPair) {
        return ParenthesesMode::BOTH;
    }
    return m_direction == DirectionH::RIGHT ? ParenthesesMode::RIGHT : ParenthesesMode::LEFT;
}

Parenthesis* Parenthesis::matchingParenthesis()
{
    return findMatchingParenthesis(this);
}

const Parenthesis* Parenthesis::matchingParenthesis() const
{
    return findMatchingParenthesis(this);
}

bool Parenthesis::isIsolatedInSelection() const
{
    return score() && score()->selection().isParenthesisIsolated(this);
}

void Parenthesis::commitIsolationUnlinkIfNeeded()
{
    if (!isIsolatedInSelection()) {
        return;
    }

    score()->selection().setParenthesisIsolated(this, false);
    if (m_syncPair) {
        undoChangeProperty(Pid::PARENTHESIS_SYNC_PAIR, false);
    }
}

Parenthesis::ScopedPairSyncGuard::ScopedPairSyncGuard()
    : m_prev(s_pairSyncGuardActive)
{
    s_pairSyncGuardActive = true;
}

Parenthesis::ScopedPairSyncGuard::~ScopedPairSyncGuard()
{
    s_pairSyncGuardActive = m_prev;
}

PropertyValue Parenthesis::getProperty(Pid pid) const
{
    switch (pid) {
    case Pid::HORIZONTAL_DIRECTION:
        return direction();
    case Pid::PARENTHESIS_STYLE:
        return parenthesisStyle();
    case Pid::PARENTHESIS_TOP_EXTENSION:
        return topExtension();
    case Pid::PARENTHESIS_BOTTOM_EXTENSION:
        return bottomExtension();
    case Pid::PARENTHESIS_MID_WIDTH:
        return midWidth();
    case Pid::PARENTHESIS_END_WIDTH:
        return endWidth();
    case Pid::PARENTHESIS_CURVATURE:
        return curvature();
    case Pid::PARENTHESIS_BRACKET_LINE_WIDTH:
        return bracketLineWidth();
    case Pid::PARENTHESIS_BRACKET_HOOK_LEN:
        return bracketHookLen();
    case Pid::BRACKET_HOOK_POS:
        return bracketHookPos();
    case Pid::PARENTHESIS_USE_SMUFL_SYMBOL:
        return useSmuflSymbol();
    case Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK:
        return repeatAtSystemBreak();
    case Pid::PARENTHESIS_SYNC_PAIR:
        return syncPair();
    case Pid::PARENTHESIS_SPAN_STAFF:
        return spanStaff();
    case Pid::PARENTHESIS_SPAN_STAVES_ABOVE:
        return spanStavesAbove();
    case Pid::PARENTHESIS_SPAN_STAVES_BELOW:
        return spanStavesBelow();
    case Pid::PLAY:
    case Pid::SMALL:
        return PropertyValue();
    default:
        return EngravingItem::getProperty(pid);
    }
}

bool Parenthesis::setProperty(Pid pid, const PropertyValue& v)
{
    switch (pid) {
    case Pid::HORIZONTAL_DIRECTION:
        setDirection(v.value<DirectionH>());
        break;
    case Pid::PARENTHESIS_STYLE:
        setParenthesisStyle(v.isValid() ? v.value<ParenthesisStyle>() : ParenthesisStyle::PARENTHESIS);
        break;
    case Pid::PARENTHESIS_TOP_EXTENSION:
        setTopExtension(v.value<Spatium>());
        break;
    case Pid::PARENTHESIS_BOTTOM_EXTENSION:
        setBottomExtension(v.value<Spatium>());
        break;
    case Pid::PARENTHESIS_MID_WIDTH:
        setMidWidth(v.value<Spatium>());
        break;
    case Pid::PARENTHESIS_END_WIDTH:
        setEndWidth(v.value<Spatium>());
        break;
    case Pid::PARENTHESIS_CURVATURE:
        setCurvature(v.toReal());
        break;
    case Pid::PARENTHESIS_BRACKET_LINE_WIDTH:
        setBracketLineWidth(v.value<Spatium>());
        break;
    case Pid::PARENTHESIS_BRACKET_HOOK_LEN:
        setBracketHookLen(v.value<Spatium>());
        break;
    case Pid::BRACKET_HOOK_POS:
        setBracketHookPos(v.value<DirectionV>());
        break;
    case Pid::PARENTHESIS_USE_SMUFL_SYMBOL:
        setUseSmuflSymbol(v.toBool());
        break;
    case Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK:
        setRepeatAtSystemBreak(v.toBool());
        break;
    case Pid::PARENTHESIS_SYNC_PAIR:
        setSyncPair(v.toBool());
        break;
    case Pid::PARENTHESIS_SPAN_STAFF:
        setSpanStaff(v.toBool());
        break;
    case Pid::PARENTHESIS_SPAN_STAVES_ABOVE:
        setSpanStavesAbove(v.toInt());
        break;
    case Pid::PARENTHESIS_SPAN_STAVES_BELOW:
        setSpanStavesBelow(v.toInt());
        break;
    case Pid::PLAY:
    case Pid::SMALL:
        return false;
    default:
        return EngravingItem::setProperty(pid, v);
    }

    triggerLayout();
    return true;
}

PropertyValue Parenthesis::propertyDefault(Pid pid) const
{
    switch (pid) {
    case Pid::HORIZONTAL_DIRECTION:
        return DirectionH::LEFT;
    case Pid::PARENTHESIS_STYLE: {
        Sid sid = getPropertyStyle(pid);
        return sid != Sid::NOSTYLE ? styleValue(pid, sid) : PropertyValue(ParenthesisStyle::PARENTHESIS);
    }
    case Pid::PARENTHESIS_TOP_EXTENSION:
    case Pid::PARENTHESIS_BOTTOM_EXTENSION:
        return 0.0_sp;
    case Pid::PARENTHESIS_MID_WIDTH:
    case Pid::PARENTHESIS_END_WIDTH:
    case Pid::PARENTHESIS_CURVATURE:
    case Pid::PARENTHESIS_BRACKET_LINE_WIDTH:
    case Pid::PARENTHESIS_BRACKET_HOOK_LEN:
    case Pid::PARENTHESIS_REPEAT_AT_SYSTEM_BREAK:
        return styleValue(pid, getPropertyStyle(pid));
    case Pid::BRACKET_HOOK_POS:
        return DirectionV::AUTO;
    case Pid::PARENTHESIS_USE_SMUFL_SYMBOL: {
        Sid sid = getPropertyStyle(pid);
        return sid != Sid::NOSTYLE ? styleValue(pid, sid) : PropertyValue(false);
    }
    case Pid::PARENTHESIS_SYNC_PAIR:
        return true;
    case Pid::PARENTHESIS_SPAN_STAFF:
        return false;
    case Pid::PARENTHESIS_SPAN_STAVES_ABOVE:
    case Pid::PARENTHESIS_SPAN_STAVES_BELOW:
        return 0;
    case Pid::PLAY:
    case Pid::SMALL:
        return PropertyValue();
    default:
        return EngravingItem::propertyDefault(pid);
    }
}

Sid Parenthesis::getPropertyStyle(Pid pid) const
{
    if (pid == Pid::PARENTHESIS_STYLE) {
        return parenthesisStyleSidForOwner(this);
    }
    if (pid == Pid::PARENTHESIS_USE_SMUFL_SYMBOL) {
        return parenthesisSmuflSidForOwner(this);
    }

    return EngravingItem::getPropertyStyle(pid);
}

void Parenthesis::undoChangeProperty(Pid pid, const PropertyValue& val, PropertyFlags ps)
{
    const bool willChange = (getProperty(pid) != val) || (propertyFlags(pid) != ps);
    if (willChange && !s_pairSyncGuardActive && !isExcludedFromPairSync(pid)) {
        if (pid == Pid::PARENTHESIS_SYNC_PAIR) {
            if (isIsolatedInSelection()) {
                score()->selection().setParenthesisIsolated(this, false);
            }
        } else {
            commitIsolationUnlinkIfNeeded();
        }
    }

    EngravingItem::undoChangeProperty(pid, val, ps);

    if (s_pairSyncGuardActive || isExcludedFromPairSync(pid)) {
        return;
    }

    Parenthesis* partner = matchingParenthesis();
    if (!partner) {
        return;
    }

    if (pid == Pid::PARENTHESIS_SYNC_PAIR || m_syncPair) {
        ScopedPairSyncGuard guard;
        partner->undoChangeProperty(pid, val, ps);
    }
}

EngravingItem* Parenthesis::layoutParent() const
{
    const EngravingItem* owner = ownershipParentItem();
    if (owner && owner->isSpanner()) {
        return m_spannerSegment;
    }

    return EngravingItem::layoutParent();
}

EngravingItem* Parenthesis::accessibleParentItem() const
{
    // Mirrors SpannerSegment::accessibleParentItem(): while unplaced, the Spanner lists this parenthesis.
    EngravingItem* owner = ownershipParentItem();
    if (owner && owner->isSpanner() && !m_spannerSegment) {
        return owner;
    }

    return EngravingItem::accessibleParentItem();
}

void Parenthesis::triggerLayout() const
{
    if (const EngravingItem* owner = ownershipParentItem()) {
        if (const ParenthesisGroup* group = enclosingGroup()) {
            EditParentheses::triggerLayoutForGroup(owner, group);
        } else {
            owner->triggerLayout();
        }
        return;
    }

    EngravingItem::triggerLayout();
}

staff_idx_t Parenthesis::effectiveStaffIdx() const
{
    const EngravingItem* owner = ownershipParentItem();
    if (const EngravingItem* lp = layoutParent(); lp && (lp->systemFlag() || (owner && owner->systemFlag()))) {
        return lp->effectiveStaffIdx();
    }

    return EngravingItem::effectiveStaffIdx();
}

bool Parenthesis::collectForDrawing() const
{
    if (!EngravingItem::collectForDrawing()) {
        return false;
    }

    const EngravingItem* owner = ownershipParentItem();
    if (owner && owner->isSpanner() && !m_spannerSegment) {
        return false;
    }

    if (const EngravingItem* lp = layoutParent()) {
        if (lp->ldata()->isSkipDraw()) {
            return false;
        }
        // System-object parentheses follow their host's effective visibility under Hide Empty Staves
        if (lp->systemFlag() || (owner && owner->systemFlag())) {
            return lp->collectForDrawing() && lp->effectiveStaffIdx() != muse::nidx;
        }
        if (lp->isSpannerSegment()) {
            return lp->collectForDrawing();
        }
    }

    return true;
}

std::vector<PointF> Parenthesis::gripsPositions(const EditData&) const
{
    const LayoutData* ld = ldata();
    const RectF bbox = ld->bbox();
    const PointF pp(pagePos());

    // SMuFL glyphs have font-dependent origins (centered or baseline-anchored); anchor grips uniformly on bbox centerline
    if (ld->symId() != SymId::noSym) {
        const double centerX = bbox.center().x();
        return {
            PointF(centerX, bbox.top()) + pp,
            PointF(centerX, bbox.bottom()) + pp,
            PointF(centerX, bbox.center().y()) + pp,
        };
    }

    const double dir = (direction() == DirectionH::LEFT) ? -1.0 : 1.0;

    if (m_parenthesisStyle == ParenthesisStyle::BRACKET) {
        const double lineWidth = ld->midPointThickness();
        const double outerX = (direction() == DirectionH::LEFT) ? bbox.left() : bbox.right();
        const double spineX = outerX - dir * 0.5 * lineWidth;
        const double centerY = 0.5 * (bbox.top() + bbox.bottom());
        return {
            PointF(spineX, bbox.top()) + pp,
            PointF(spineX, bbox.bottom()) + pp,
            PointF(spineX, centerY) + pp,
        };
    }

    const double height = ld->height() > 0.0 ? ld->height() : bbox.height();
    const double halfStroke = 0.5 * ld->endPointThickness() * spatium() * ld->intrinsicMag();
    const double tipX = 0.0;
    const double apexX = dir * CURVE_APEX_GRIP_FACTOR * ld->shoulderWidth();

    return {
        PointF(tipX, -halfStroke) + pp,
        PointF(tipX, height + halfStroke) + pp,
        PointF(apexX, 0.5 * height) + pp,
    };
}

void Parenthesis::startEdit(EditData& ed)
{
    ensureParenthesisEditData(this, ed);
}

void Parenthesis::startDrag(EditData& ed)
{
    if (!isMovable()) {
        return;
    }

    std::shared_ptr<ParenthesisEditData> ped = ensureParenthesisEditData(this, ed);
    ped->startOffset = offset();
    ped->startAutoplace = autoplace();
    ped->hasDragData = true;

    const bool isolated = isIsolatedInSelection();
    Parenthesis* partner = (m_syncPair && !isolated) ? matchingParenthesis() : nullptr;
    // Skip live partner sync when partner is also selected (dragged by its own group) to avoid double-applying evtDelta
    ped->syncedPartner = (partner && !partner->selected()) ? partner : nullptr;
    if (ped->syncedPartner) {
        ped->partnerStartOffset = ped->syncedPartner->offset();
        ped->partnerStartAutoplace = ped->syncedPartner->autoplace();
    }

    const bool skipAltAutoplaceDisable = isolated
                                         || (score() && score()->selection().hasIsolatedParentheses() && (ed.modifiers & ControlModifier));
    if (!skipAltAutoplaceDisable && (ed.modifiers & AltModifier)) {
        setAutoplace(false);
        if (ped->syncedPartner) {
            ped->syncedPartner->setAutoplace(false);
        }
    }
}

RectF Parenthesis::drag(EditData& ed)
{
    if (!isMovable()) {
        return RectF();
    }

    std::shared_ptr<ParenthesisEditData> ped = std::dynamic_pointer_cast<ParenthesisEditData>(ed.getData(this));
    Parenthesis* partner = (ped && ped->hasDragData) ? ped->syncedPartner : nullptr;
    const RectF partnerR0 = partner ? partner->canvasBoundingRect() : RectF();

    RectF r = EngravingItem::drag(ed);
    if (partner) {
        partner->setOffset(offset());
        r = r.united(partnerR0).united(partner->canvasBoundingRect());
    }
    return r;
}

void Parenthesis::endDrag(EditData& ed)
{
    if (!isMovable()) {
        return;
    }

    std::shared_ptr<ParenthesisEditData> ped = std::dynamic_pointer_cast<ParenthesisEditData>(ed.getData(this));
    if (ped && ped->hasDragData) {
        const PointF finalOffset = offset();
        const bool finalAutoplace = autoplace();

        setOffset(ped->startOffset);
        setAutoplace(ped->startAutoplace);

        if (Parenthesis* partner = ped->syncedPartner) {
            partner->setOffset(ped->partnerStartOffset);
            partner->setAutoplace(ped->partnerStartAutoplace);
        }

        ped->hasDragData = false;
        ped->syncedPartner = nullptr;

        if (finalOffset != ped->startOffset) {
            undoChangeProperty(Pid::OFFSET, finalOffset);
        }
        if (finalAutoplace != ped->startAutoplace) {
            undoChangeProperty(Pid::AUTOPLACE, finalAutoplace);
        }
    }

    score()->hideAnchors();
}

void Parenthesis::startDragGrip(EditData& ed)
{
    std::shared_ptr<ParenthesisEditData> ped = ensureParenthesisEditData(this, ed);
    ped->startTopExtension = m_topExtension;
    ped->startBottomExtension = m_bottomExtension;
    ped->startOffset = offset();
    ped->startAutoplace = autoplace();
    ped->startHeight = ldata()->height > 0.0 ? ldata()->height.value() : ldata()->bbox().height();
    ped->hasDragData = true;

    const bool isolated = isIsolatedInSelection();
    ped->syncedPartner = (m_syncPair && !isolated) ? matchingParenthesis() : nullptr;
    if (ped->syncedPartner) {
        ped->partnerStartTopExtension = ped->syncedPartner->topExtension();
        ped->partnerStartBottomExtension = ped->syncedPartner->bottomExtension();
        ped->partnerStartOffset = ped->syncedPartner->offset();
        ped->partnerStartAutoplace = ped->syncedPartner->autoplace();
    }

    if (!isolated && ed.curGrip == Grip::MIDDLE && (ed.modifiers & AltModifier)) {
        setAutoplace(false);
        if (ped->syncedPartner) {
            ped->syncedPartner->setAutoplace(false);
        }
    }
}

void Parenthesis::dragGrip(EditData& ed)
{
    std::shared_ptr<ParenthesisEditData> ped = std::dynamic_pointer_cast<ParenthesisEditData>(ed.getData(this));
    Parenthesis* partner = (ped && ped->hasDragData)
                           ? ped->syncedPartner
                           : ((m_syncPair && !isIsolatedInSelection()) ? matchingParenthesis() : nullptr);

    if (ed.curGrip == Grip::MIDDLE) {
        setOffset(offset() + ed.delta);
        if (partner) {
            partner->setOffset(offset());
        }
        triggerLayout();
        return;
    }

    const double scale = spatium() * ldata()->intrinsicMag();
    if (muse::RealIsNull(scale) || scale <= 0.0) {
        return;
    }

    const double minClampedHeightSp = MIN_CLAMPED_HEIGHT.val();
    auto clampExtension = [&](double nextExt, const Spatium& curExt, const Spatium& startExt,
                              const Spatium& otherExt, const Spatium& otherStartExt) {
        if (ped && ped->hasDragData && ped->startHeight > 0.0) {
            const double minExt = startExt.val()
                                  + (minClampedHeightSp - ped->startHeight / scale)
                                  - (otherExt.val() - otherStartExt.val());
            return std::max(nextExt, minExt);
        }
        if (ldata()->height > 0.0) {
            const double minExt = curExt.val() + (minClampedHeightSp - ldata()->height / scale);
            return std::max(nextExt, minExt);
        }
        return nextExt;
    };

    if (ed.curGrip == Grip::START) {
        const double nextTop = clampExtension(m_topExtension.val() - ed.delta.y() / scale, m_topExtension,
                                              ped ? ped->startTopExtension : 0.0_sp,
                                              m_bottomExtension, ped ? ped->startBottomExtension : 0.0_sp);
        m_topExtension = Spatium(nextTop);
        if (partner) {
            partner->setTopExtension(m_topExtension);
        }
    } else if (ed.curGrip == Grip::END) {
        const double nextBottom = clampExtension(m_bottomExtension.val() + ed.delta.y() / scale, m_bottomExtension,
                                                 ped ? ped->startBottomExtension : 0.0_sp,
                                                 m_topExtension, ped ? ped->startTopExtension : 0.0_sp);
        m_bottomExtension = Spatium(nextBottom);
        if (partner) {
            partner->setBottomExtension(m_bottomExtension);
        }
    } else {
        UNREACHABLE;
        return;
    }

    triggerLayout();
}

void Parenthesis::endDragGrip(EditData& ed)
{
    std::shared_ptr<ParenthesisEditData> ped = std::dynamic_pointer_cast<ParenthesisEditData>(ed.getData(this));
    if (ped && ped->hasDragData) {
        const Spatium finalTopExtension = m_topExtension;
        const Spatium finalBottomExtension = m_bottomExtension;
        const PointF finalOffset = offset();
        const bool finalAutoplace = autoplace();

        m_topExtension = ped->startTopExtension;
        m_bottomExtension = ped->startBottomExtension;
        setOffset(ped->startOffset);
        setAutoplace(ped->startAutoplace);

        if (Parenthesis* partner = ped->syncedPartner) {
            partner->setTopExtension(ped->partnerStartTopExtension);
            partner->setBottomExtension(ped->partnerStartBottomExtension);
            partner->setOffset(ped->partnerStartOffset);
            partner->setAutoplace(ped->partnerStartAutoplace);
        }

        ped->hasDragData = false;
        ped->syncedPartner = nullptr;

        if (finalTopExtension != ped->startTopExtension) {
            undoChangeProperty(Pid::PARENTHESIS_TOP_EXTENSION, finalTopExtension);
        }
        if (finalBottomExtension != ped->startBottomExtension) {
            undoChangeProperty(Pid::PARENTHESIS_BOTTOM_EXTENSION, finalBottomExtension);
        }
        if (finalOffset != ped->startOffset) {
            undoChangeProperty(Pid::OFFSET, finalOffset);
        }
        if (finalAutoplace != ped->startAutoplace) {
            undoChangeProperty(Pid::AUTOPLACE, finalAutoplace);
        }
    }

    score()->hideAnchors();
}

void Parenthesis::reset()
{
    undoResetProperty(Pid::PARENTHESIS_TOP_EXTENSION);
    undoResetProperty(Pid::PARENTHESIS_BOTTOM_EXTENSION);
    EngravingItem::reset();
}

String Parenthesis::accessibleInfo() const
{
    return String(u"%1: %2").arg(EngravingItem::accessibleInfo(), TConv::translatedUserName(direction()));
}

bool Parenthesis::followParentCurColor() const
{
    return m_followParentColor;
}

void Parenthesis::setFollowParentColor(bool val)
{
    m_followParentColor = val;
}

Color Parenthesis::curColor(const rendering::PaintOptions& opt) const
{
    const EngravingItem* host = layoutParent();
    // Internal parentheses follow the selected host's highlight when clicked via the host,
    // while direct selection uses regular Parenthesis selection / partner-tint colors.
    if (m_followParentColor && host && host->selected() && !selected()) {
        return host->curColor(opt);
    }

    const bool isVisible = getProperty(Pid::VISIBLE).toBool();

    if (!opt.isPrinting && !selected() && !flag(ElementFlag::DROP_TARGET) && m_syncPair) {
        if (const Parenthesis* partner = matchingParenthesis();
            partner&& partner->syncPair() && partner->selected() && !partner->isIsolatedInSelection()) {
            const voice_idx_t voiceIdx = track() == muse::nidx ? 0 : voice();
            Color secondaryColor = configuration()->selectionColor(voiceIdx, true, isUnlinkedFromMaster());
            secondaryColor.applyTint(isVisible ? PARTNER_TINT_VISIBLE : PARTNER_TINT_INVISIBLE);
            if (opt.overrideItemColor) {
                return opt.overrideItemColor(this, secondaryColor);
            }
            return secondaryColor;
        }
    }

    if (m_followParentColor && host && !selected() && !flag(ElementFlag::DROP_TARGET)
        && color() == propertyDefault(Pid::COLOR).value<Color>() && isVisible) {
        return host->curColor(opt);
    }

    return EngravingItem::curColor(isVisible,
                                   getProperty(Pid::COLOR).value<Color>(),
                                   opt);
}

Spatium Parenthesis::minExtension(Spatium oppositeExtension) const
{
    const double baseHeightSp = unextendedHeightSp();
    if (baseHeightSp <= 0.0) {
        return UNBOUNDED_MIN_EXTENSION;
    }

    return Spatium(MIN_CLAMPED_HEIGHT.val() - baseHeightSp - oppositeExtension.val());
}

double Parenthesis::unextendedHeightSp() const
{
    const LayoutData* ld = ldata();
    const double scale = spatium() * ld->intrinsicMag();
    if (muse::RealIsNull(scale) || scale <= 0.0) {
        return 0.0;
    }

    if (ld->baseHeight() > 0.0) {
        return ld->baseHeight() / scale;
    }

    const double currentHeight = ld->height() > 0.0 ? ld->height() : ld->bbox().height();
    if (currentHeight > 0.0) {
        return currentHeight / scale - m_topExtension.val() - m_bottomExtension.val();
    }

    return 0.0;
}

ParenthesisGroup::ParenthesisGroup(Parenthesis* leftParen, Parenthesis* rightParen, std::vector<EngravingItem*> elements)
    : m_leftParen(leftParen), m_rightParen(rightParen), m_elements(std::move(elements))
{
    std::sort(m_elements.begin(), m_elements.end(), elementIsBefore);
    m_elements.erase(std::unique(m_elements.begin(), m_elements.end()), m_elements.end());
}

ParenthesisGroup::~ParenthesisGroup()
{
    Parenthesis* lp = m_leftParen;
    Parenthesis* rp = m_rightParen;
    m_leftParen = nullptr;
    m_rightParen = nullptr;
    delete lp;
    delete rp;
}

void ParenthesisGroup::setLeftParen(Parenthesis* paren)
{
    m_leftParen = paren;
    if (m_leftParen) {
        m_leftParen->styleChanged();
    }
}

void ParenthesisGroup::setRightParen(Parenthesis* paren)
{
    m_rightParen = paren;
    if (m_rightParen) {
        m_rightParen->styleChanged();
    }
}

ParenthesesMode ParenthesisGroup::parenthesesMode() const
{
    ParenthesesMode mode = ParenthesesMode::NONE;
    if (m_leftParen) {
        mode |= ParenthesesMode::LEFT;
    }
    if (m_rightParen) {
        mode |= ParenthesesMode::RIGHT;
    }
    return mode;
}

bool ParenthesisGroup::contains(const EngravingItem* item) const
{
    return std::find(m_elements.begin(), m_elements.end(), item) != m_elements.end();
}

bool ParenthesisGroup::hasVisibleElements(const EngravingItem* ignoreItem) const
{
    for (const EngravingItem* el : m_elements) {
        if (el && el != ignoreItem && el->visible()) {
            return true;
        }
    }
    return false;
}

void ParenthesisGroup::insertElement(EngravingItem* item)
{
    if (!item || contains(item)) {
        return;
    }
    m_elements.insert(std::upper_bound(m_elements.begin(), m_elements.end(), item, elementIsBefore), item);
}

void ParenthesisGroup::removeElement(EngravingItem* item)
{
    muse::remove(m_elements, item);
}

bool ParenthesisGroup::elementIsBefore(const EngravingItem* a, const EngravingItem* b)
{
    if (a == b) {
        return false;
    }
    if (!a || !b) {
        return a < b;
    }

    if (a->isNote() && b->isNote()) {
        const Note* n1 = toNote(a);
        const Note* n2 = toNote(b);
        if (n1->staffIdx() != n2->staffIdx()) {
            return n1->staffIdx() < n2->staffIdx();
        }
        if (noteIsBefore(n1, n2)) {
            return true;
        }
        if (noteIsBefore(n2, n1)) {
            return false;
        }
        return a < b;
    }

    // Keep chord articulations ordered consistently with their stacking order in Chord::articulations()
    if (a->isArticulationFamily() && b->isArticulationFamily()
        && a->ownershipParent() && a->ownershipParent() == b->ownershipParent()
        && a->ownershipParent()->isChord()) {
        const std::vector<Articulation*>& artics = toChord(a->ownershipParent())->articulations();
        auto itA = std::find(artics.begin(), artics.end(), a);
        auto itB = std::find(artics.begin(), artics.end(), b);
        if (itA != artics.end() && itB != artics.end()) {
            return itA < itB;
        }
        if (itA != artics.end() || itB != artics.end()) {
            return itA != artics.end();
        }
    }

    if (a->tick() != b->tick()) {
        return a->tick() < b->tick();
    }
    // Order elements at the same tick across different segments (e.g. Clef, KeySig, TimeSig, BarLine) by Measure segment order
    const Segment* segA = toSegment(a->findAncestor(ElementType::SEGMENT));
    const Segment* segB = toSegment(b->findAncestor(ElementType::SEGMENT));
    if (segA && segB && segA != segB && segA->measure() && segA->measure() == segB->measure()) {
        for (const Segment* s = segA->next(); s; s = s->next()) {
            if (s == segB) {
                return true;
            }
        }
        return false;
    }
    if (a->staffIdx() != b->staffIdx()) {
        return a->staffIdx() < b->staffIdx();
    }
    if (a->track() != b->track()) {
        return a->track() < b->track();
    }
    return a < b;
}

namespace {
void copyParenthesisOverrides(Parenthesis* dst, const Parenthesis* src)
{
    if (!dst || !src) {
        return;
    }
    auto copyStyled = [dst, src](Pid pid) {
        dst->setPropertyFlags(pid, src->propertyFlags(pid));
        if (!src->isStyled(pid)) {
            dst->setProperty(pid, src->getProperty(pid));
        }
    };

    dst->setVisible(src->visible());
    dst->setAutoplace(src->autoplace());
    dst->setOffset(src->offset());
    if (src->color() != src->propertyDefault(Pid::COLOR).value<Color>()) {
        dst->setColor(src->color());
    }
    if (src->z() != src->propertyDefault(Pid::Z).toInt()) {
        dst->setZ(src->z());
    }
    dst->setTopExtension(src->topExtension());
    dst->setBottomExtension(src->bottomExtension());
    dst->setBracketHookPos(src->bracketHookPos());
    dst->setSyncPair(src->syncPair());

    copyStyled(Pid::PARENTHESIS_STYLE);
    copyStyled(Pid::PARENTHESIS_USE_SMUFL_SYMBOL);
    copyStyled(Pid::PARENTHESIS_MID_WIDTH);
    copyStyled(Pid::PARENTHESIS_END_WIDTH);
    copyStyled(Pid::PARENTHESIS_CURVATURE);
    copyStyled(Pid::PARENTHESIS_BRACKET_LINE_WIDTH);
    copyStyled(Pid::PARENTHESIS_BRACKET_HOOK_LEN);
    dst->styleChanged();
}
} // namespace

bool InternalParenthesisSlot::hasCustomProperties(const EngravingItem* host) const
{
    if (!paren) {
        return false;
    }

    const Color expectedColor = (host && paren->followParentCurColor())
                                ? host->color()
                                : paren->propertyDefault(Pid::COLOR).value<Color>();
    if (paren->topExtension() != 0.0_sp
        || paren->bottomExtension() != 0.0_sp
        || !paren->offset().isNull()
        || !paren->syncPair()
        || !paren->autoplace()
        || paren->bracketHookPos() != DirectionV::AUTO
        || (paren->color() != expectedColor && paren->color() != paren->propertyDefault(Pid::COLOR).value<Color>())
        || paren->z() != paren->propertyDefault(Pid::Z).toInt()) {
        return true;
    }

    const bool expectedVisible = host ? host->visible() : true;
    if (paren->visible() != expectedVisible) {
        return true;
    }

    if (defaultStyle == ParenthesisStyle::BRACKET) {
        if (paren->parenthesisStyle() != ParenthesisStyle::BRACKET) {
            return true;
        }
    } else if (!paren->isStyled(Pid::PARENTHESIS_STYLE)) {
        return true;
    }

    return !paren->isStyled(Pid::PARENTHESIS_USE_SMUFL_SYMBOL)
           || !paren->isStyled(Pid::PARENTHESIS_MID_WIDTH)
           || !paren->isStyled(Pid::PARENTHESIS_END_WIDTH)
           || !paren->isStyled(Pid::PARENTHESIS_CURVATURE)
           || !paren->isStyled(Pid::PARENTHESIS_BRACKET_LINE_WIDTH)
           || !paren->isStyled(Pid::PARENTHESIS_BRACKET_HOOK_LEN);
}

InternalParenthesisList::~InternalParenthesisList()
{
    clear();
}

const InternalParenthesisSlot* InternalParenthesisList::findSlot(const Parenthesis* paren) const
{
    if (!paren) {
        return nullptr;
    }
    for (const InternalParenthesisSlot& slot : m_items) {
        if (slot.paren == paren) {
            return &slot;
        }
    }
    return nullptr;
}

Parenthesis* InternalParenthesisList::matchingParenthesis(const Parenthesis* paren) const
{
    const InternalParenthesisSlot* selfSlot = findSlot(paren);
    if (!selfSlot || selfSlot->pairId < 0) {
        return nullptr;
    }
    for (const InternalParenthesisSlot& other : m_items) {
        if (other.paren && other.paren != paren && other.section == selfSlot->section && other.pairId == selfSlot->pairId) {
            return other.paren;
        }
    }
    return nullptr;
}

bool InternalParenthesisList::eraseCharsForParenthesis(Score* score, Parenthesis* paren, bool removePair, String& inOutSectionStr) const
{
    const InternalParenthesisSlot* slot = findSlot(paren);
    if (!slot) {
        return false;
    }

    std::vector<size_t> indicesToErase { slot->stringIndex };
    Parenthesis* partner = removePair ? matchingParenthesis(paren) : nullptr;
    if (partner) {
        if (const InternalParenthesisSlot* partnerSlot = findSlot(partner);
            partnerSlot && partnerSlot->section == slot->section) {
            indicesToErase.push_back(partnerSlot->stringIndex);
        }
    }

    std::sort(indicesToErase.begin(), indicesToErase.end(), std::greater<size_t>());
    indicesToErase.erase(std::unique(indicesToErase.begin(), indicesToErase.end()), indicesToErase.end());
    for (size_t idx : indicesToErase) {
        if (idx < inOutSectionStr.size()) {
            inOutSectionStr.remove(idx, 1);
        }
    }

    if (score) {
        if (paren->selected()) {
            score->deselect(paren);
        }
        if (partner && partner->selected()) {
            score->deselect(partner);
        }
    }

    return true;
}

void InternalParenthesisList::clear()
{
    for (InternalParenthesisSlot& slot : m_items) {
        delete slot.paren;
    }
    m_items.clear();
    for (auto& [idx, loadedParen] : m_pendingOverrides) {
        delete loadedParen;
    }
    m_pendingOverrides.clear();
}

void InternalParenthesisList::cloneFrom(const InternalParenthesisList& other, EngravingItem* newOwner)
{
    clear();
    m_items.reserve(other.m_items.size());
    for (const InternalParenthesisSlot& src : other.m_items) {
        if (!src.paren) {
            continue;
        }
        Parenthesis* copy = src.paren->clone();
        copy->setOwnershipParent(newOwner);
        copy->setTrack(newOwner->track());
        copy->setFollowParentColor(true);
        m_items.push_back({ copy, src.defaultStyle, src.stringIndex, src.section, src.pairId });
    }
}

// Token-stable synchronization: reuse existing persistent Parenthesis instances per (section, direction)
// so local overrides (style, extensions, offset, SMuFL toggle) survive host re-parses and re-layouts.
void InternalParenthesisList::sync(EngravingItem* owner, const std::vector<InternalParenthesisSpec>& specs)
{
    if (!owner) {
        return;
    }

    std::vector<bool> reused(m_items.size(), false);
    std::vector<InternalParenthesisSlot> nextItems;
    nextItems.reserve(specs.size());

    std::vector<std::pair<Parenthesis*, ParenthesisStyle> > newlyCreated;
    std::vector<std::pair<Parenthesis*, ParenthesisStyle> > restyled;
    for (const InternalParenthesisSpec& spec : specs) {
        Parenthesis* paren = nullptr;
        for (size_t i = 0; i < m_items.size(); ++i) {
            if (!reused[i] && m_items[i].paren
                && m_items[i].section == spec.section
                && m_items[i].paren->direction() == spec.direction) {
                reused[i] = true;
                paren = m_items[i].paren;
                if (m_items[i].defaultStyle != spec.defaultStyle) {
                    restyled.emplace_back(paren, spec.defaultStyle);
                }
                break;
            }
        }

        if (!paren) {
            paren = Factory::createParenthesis(owner);
            paren->setTrack(owner->track());
            paren->setDirection(spec.direction);
            paren->setFollowParentColor(true);
            paren->setGenerated(false);
            paren->setVisible(owner->visible());
            newlyCreated.emplace_back(paren, spec.defaultStyle);
        }

        nextItems.push_back({ paren, spec.defaultStyle, spec.stringIndex, spec.section, spec.pairId });
    }

    for (size_t i = 0; i < m_items.size(); ++i) {
        if (!reused[i] && m_items[i].paren) {
            Parenthesis* oldParen = m_items[i].paren;
            if (oldParen->selected() && owner->score()) {
                owner->score()->deselect(oldParen);
            }
            if (owner->score() && owner->score()->dummy()) {
                oldParen->moveToDummy();
            } else {
                delete oldParen;
            }
        }
    }

    m_items = std::move(nextItems);

    // Run styleChanged() after inserting into m_items so isInternalParenthesis() resolves category SMuFL Sids.
    auto applyDefaultStyle = [](Parenthesis* paren, ParenthesisStyle defaultStyle, bool resetStyledFlag) {
        if (defaultStyle == ParenthesisStyle::BRACKET) {
            if (!resetStyledFlag) {
                paren->styleChanged();
            }
            paren->setParenthesisStyle(ParenthesisStyle::BRACKET);
            paren->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::UNSTYLED);
        } else {
            if (resetStyledFlag) {
                paren->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::STYLED);
            }
            paren->styleChanged();
        }
    };
    for (const auto& [paren, defaultStyle] : newlyCreated) {
        applyDefaultStyle(paren, defaultStyle, /*resetStyledFlag*/ false);
    }
    for (const auto& [paren, defaultStyle] : restyled) {
        applyDefaultStyle(paren, defaultStyle, /*resetStyledFlag*/ true);
    }

    applyPendingOverrides();
}

void InternalParenthesisList::setSerializedOverride(size_t idx, Parenthesis* loadedParen)
{
    if (!loadedParen) {
        return;
    }
    if (idx < m_items.size() && m_items[idx].paren) {
        copyParenthesisOverrides(m_items[idx].paren, loadedParen);
        delete loadedParen;
        return;
    }
    m_pendingOverrides.emplace_back(idx, loadedParen);
}

void InternalParenthesisList::applyPendingOverrides()
{
    if (m_pendingOverrides.empty() || m_items.empty()) {
        return;
    }

    std::vector<std::pair<size_t, Parenthesis*> > remaining;
    for (auto& [idx, loadedParen] : m_pendingOverrides) {
        if (idx < m_items.size() && m_items[idx].paren) {
            copyParenthesisOverrides(m_items[idx].paren, loadedParen);
            delete loadedParen;
        } else {
            remaining.emplace_back(idx, loadedParen);
        }
    }
    m_pendingOverrides = std::move(remaining);
}

void InternalParenthesisList::setScore(Score* s)
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (slot.paren) {
            slot.paren->setScore(s);
        }
    }
}

void InternalParenthesisList::setTrack(track_idx_t track)
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (slot.paren) {
            slot.paren->setTrack(track);
        }
    }
}

void InternalParenthesisList::setColor(const Color& color)
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (slot.paren) {
            slot.paren->setColor(color);
        }
    }
}

void InternalParenthesisList::undoUnlink()
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (slot.paren) {
            slot.paren->undoUnlink();
        }
    }
}

void InternalParenthesisList::scanElements(std::function<void(EngravingItem*)> func)
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (slot.paren) {
            slot.paren->scanElements(func);
        }
    }
}

void InternalParenthesisList::resetLayoutData(bool skipDraw)
{
    for (InternalParenthesisSlot& slot : m_items) {
        if (!slot.paren) {
            continue;
        }
        slot.paren->mutldata()->reset();
        slot.paren->mutldata()->setPos(PointF());
        slot.paren->mutldata()->setShape(Shape());
        slot.paren->mutldata()->setIsSkipDraw(skipDraw);
    }
}

void InternalParenthesisList::collectSpecsFromString(const String& str, int section,
                                                     std::vector<InternalParenthesisSpec>& outSpecs,
                                                     bool includeSquareBrackets)
{
    std::vector<size_t> openRoundIndices;
    std::vector<size_t> openSquareIndices;
    int nextPairId = 0;

    for (size_t i = 0; i < str.size(); ++i) {
        const Char ch = str.at(i);
        if (ch == u'(') {
            openRoundIndices.push_back(outSpecs.size());
            outSpecs.push_back({ DirectionH::LEFT, ParenthesisStyle::PARENTHESIS, i, section, -1 });
        } else if (ch == u')') {
            int pairId = -1;
            if (!openRoundIndices.empty()) {
                pairId = nextPairId++;
                outSpecs[openRoundIndices.back()].pairId = pairId;
                openRoundIndices.pop_back();
            }
            outSpecs.push_back({ DirectionH::RIGHT, ParenthesisStyle::PARENTHESIS, i, section, pairId });
        } else if (includeSquareBrackets && ch == u'[') {
            openSquareIndices.push_back(outSpecs.size());
            outSpecs.push_back({ DirectionH::LEFT, ParenthesisStyle::BRACKET, i, section, -1 });
        } else if (includeSquareBrackets && ch == u']') {
            int pairId = -1;
            if (!openSquareIndices.empty()) {
                pairId = nextPairId++;
                outSpecs[openSquareIndices.back()].pairId = pairId;
                openSquareIndices.pop_back();
            }
            outSpecs.push_back({ DirectionH::RIGHT, ParenthesisStyle::BRACKET, i, section, pairId });
        }
    }
}
