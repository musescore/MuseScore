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

#pragma once

#include <optional>
#include <vector>

#include "engravingitem.h"

namespace mu::engraving {
class ParenthesisGroup;
class SpannerSegment;

class Parenthesis : public EngravingItem
{
    OBJECT_ALLOCATOR(engraving, Parenthesis)

public:
    static constexpr Spatium DEFAULT_INTERNAL_PADDING = 0.15_sp;
    static constexpr Spatium DEFAULT_EXTERNAL_PADDING = 0.35_sp;
    static constexpr Spatium DEFAULT_VERTICAL_EXTENSION = 0.20_sp;
    static constexpr Spatium DEFAULT_MIN_HEIGHT = 0.75_sp;
    static constexpr Spatium DEFAULT_MID_WIDTH = 0.15_sp;
    static constexpr Spatium DEFAULT_END_WIDTH = 0.05_sp;
    static constexpr double DEFAULT_CURVATURE = 0.20;
    static constexpr Spatium DEFAULT_BRACKET_LINE_WIDTH = 0.12_sp;
    static constexpr Spatium DEFAULT_BRACKET_HOOK_LEN = 0.35_sp;
    static constexpr Spatium DEFAULT_SMUFL_PADDING = 0.20_sp;

    static constexpr Spatium MIN_CLAMPED_HEIGHT = 0.25_sp;
    static constexpr Spatium MIN_LINE_WIDTH = 0.01_sp;
    static constexpr Spatium UNBOUNDED_MIN_EXTENSION = -99.99_sp;

    Parenthesis(DummyParentOr<EngravingItem> parent);
    Parenthesis(const Parenthesis& p);

    Parenthesis* clone() const override { return new Parenthesis(*this); }

    DirectionH direction() const { return m_direction; }
    void setDirection(DirectionH val) { m_direction = val; }

    ParenthesisStyle parenthesisStyle() const { return m_parenthesisStyle; }
    void setParenthesisStyle(ParenthesisStyle style) { m_parenthesisStyle = style; }

    Spatium topExtension() const { return m_topExtension; }
    void setTopExtension(Spatium val) { m_topExtension = val; }
    Spatium bottomExtension() const { return m_bottomExtension; }
    void setBottomExtension(Spatium val) { m_bottomExtension = val; }

    Spatium minTopExtension() const;
    Spatium minBottomExtension() const;

    Spatium midWidth() const { return m_midWidth; }
    void setMidWidth(Spatium val) { m_midWidth = val; }
    Spatium endWidth() const { return m_endWidth; }
    void setEndWidth(Spatium val) { m_endWidth = val; }
    double curvature() const { return m_curvature; }
    void setCurvature(double val) { m_curvature = val; }
    Spatium bracketLineWidth() const { return m_bracketLineWidth; }
    void setBracketLineWidth(Spatium val) { m_bracketLineWidth = val; }
    Spatium bracketHookLen() const { return m_bracketHookLen; }
    void setBracketHookLen(Spatium val) { m_bracketHookLen = val; }
    DirectionV bracketHookPos() const { return m_bracketHookPos; }
    void setBracketHookPos(DirectionV val) { m_bracketHookPos = val; }

    bool useSmuflSymbol() const { return m_useSmuflSymbol; }
    void setUseSmuflSymbol(bool val) { m_useSmuflSymbol = val; }
    bool supportsSmuflSymbol() const;
    bool isInternalParenthesis() const;

    bool syncPair() const { return m_syncPair; }
    void setSyncPair(bool val) { m_syncPair = val; }

    bool spanStaff() const { return m_spanStaff; }
    void setSpanStaff(bool val) { m_spanStaff = val; }
    int spanStavesAbove() const { return m_spanStavesAbove; }
    void setSpanStavesAbove(int val) { m_spanStavesAbove = val > 0 ? val : 0; }
    int spanStavesBelow() const { return m_spanStavesBelow; }
    void setSpanStavesBelow(int val) { m_spanStavesBelow = val > 0 ? val : 0; }
    void clampSpanStavesToTarget(const Score* targetScore, staff_idx_t anchorStaffIdx, bool singleLinkedStaff);

    bool repeatAtSystemBreak() const { return m_repeatAtSystemBreak; }
    void setRepeatAtSystemBreak(bool val) { m_repeatAtSystemBreak = val; }
    bool supportsRepeatAtSystemBreak() const;

    //! Non-owning layout anchor when owned by a Spanner (cleared in ~SpannerSegment).
    SpannerSegment* spannerSegment() const { return m_spannerSegment; }
    void setSpannerSegment(SpannerSegment* seg) { m_spannerSegment = seg; }

    //! Palette prototype metadata. Regular score parentheses keep the defaults (so no XML tags are written);
    //! standalone palette/clipboard prototypes serialize non-default values.
    ParenthesesMode paletteMode() const { return m_paletteMode; }
    void setPaletteMode(ParenthesesMode mode) { m_paletteMode = mode; }
    ElementType paletteTargetType() const { return m_paletteTargetType; }
    void setPaletteTargetType(ElementType type) { m_paletteTargetType = type; }

    const ParenthesisGroup* enclosingGroup() const;
    ParenthesisGroup* enclosingGroup();

    //! Resolves the semantic target enclosed by this parenthesis:
    //! first element of enclosing group -> direct ownership parent.
    const EngravingItem* targetItem() const;

    ParenthesesMode effectiveApplyMode(std::optional<ParenthesesMode> overrideMode = std::nullopt) const;

    Parenthesis* matchingParenthesis();
    const Parenthesis* matchingParenthesis() const;

    EID partnerEid() const { return m_partnerEid; }
    void setPartnerEid(EID eid) { m_partnerEid = eid; }

    bool isIsolatedInSelection() const;
    void commitIsolationUnlinkIfNeeded();

    struct ScopedPairSyncGuard {
        ScopedPairSyncGuard();
        ~ScopedPairSyncGuard();
        ScopedPairSyncGuard(const ScopedPairSyncGuard&) = delete;
        ScopedPairSyncGuard& operator=(const ScopedPairSyncGuard&) = delete;
    private:
        bool m_prev = false;
    };

    PropertyValue getProperty(Pid) const override;
    bool setProperty(Pid, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid) const override;
    Sid getPropertyStyle(Pid) const override;
    void undoChangeProperty(Pid pid, const PropertyValue& val, PropertyFlags ps) override;
    using EngravingItem::undoChangeProperty;
    EngravingItem* layoutParent() const override;
    EngravingItem* accessibleParentItem() const override;
    void triggerLayout() const override;
    staff_idx_t effectiveStaffIdx() const override;
    bool collectForDrawing() const override;

    bool isEditable() const override { return true; }
    bool needStartEditingAfterSelecting() const override { return true; }
    int gripsCount() const override { return 3; }
    Grip initialEditModeGrip() const override { return Grip::END; }
    Grip defaultGrip() const override { return Grip::MIDDLE; }
    std::vector<PointF> gripsPositions(const EditData& = EditData()) const override;

    void startEdit(EditData& ed) override;
    void startDrag(EditData& ed) override;
    RectF drag(EditData& ed) override;
    void endDrag(EditData& ed) override;
    void startDragGrip(EditData& ed) override;
    void dragGrip(EditData& ed) override;
    void endDragGrip(EditData& ed) override;

    void reset() override;

    String accessibleInfo() const override;

    bool followParentCurColor() const;
    void setFollowParentColor(bool val);

    Color curColor(const rendering::PaintOptions& opt) const override;

    struct PaletteGhostSymbol {
        SymId symId = SymId::noSym;
        PointF pos;
    };

    struct LayoutData : public EngravingItem::LayoutData
    {
        ld_field<muse::draw::PainterPath> path = "[Parenthesis] path";
        ld_field<double> startY = { "[Parenthesis] startY", 0.0 };
        ld_field<double> height = { "[Parenthesis] height", 0.0 };
        ld_field<double> baseHeight = { "[Parenthesis] baseHeight", 0.0 };
        ld_field<double> midPointThickness = { "[Parenthesis] midPointThickness", 0.0 };
        ld_field<double> endPointThickness = { "[Parenthesis] endPointThickness", 0.0 };
        ld_field<double> shoulderWidth = { "[Parenthesis] shoulderWidth", 0.0 };
        bool hasShoulderWidth = false;
        ld_field<double> intrinsicMag = { "[Parenthesis] intrinsicMag", 1.0 };      // Mag separate from staff scale
        ld_field<SymId> symId = { "[Parenthesis] symId", SymId::noSym };
        ld_field<double> symScale = { "[Parenthesis] symScale", 1.0 };
        ld_field<std::vector<PaletteGhostSymbol> > paletteGhostSymbols = { "[Parenthesis] paletteGhostSymbols", {} };
        ld_field<double> paletteGhostScale = { "[Parenthesis] paletteGhostScale", 1.0 };
        PointF anchorOriginInMeasure = PointF();

        // Reset derived rendering outputs only: startY, height, baseHeight, midPointThickness, and intrinsicMag
        // may be pre-populated by MeasureLayout before ParenthesisLayout::layoutParentheses() runs.
        void reset() override
        {
            EngravingItem::LayoutData::reset();
            path.reset();
            endPointThickness.reset();
            shoulderWidth.reset();
            hasShoulderWidth = false;
            symId.reset();
            symScale.reset();
            paletteGhostSymbols.reset();
            paletteGhostScale.reset();
            anchorOriginInMeasure = PointF();
        }
    };
    DECLARE_LAYOUTDATA_METHODS(Parenthesis);

private:
    Spatium minExtension(Spatium oppositeExtension) const;
    double unextendedHeightSp() const;

    DirectionH m_direction = DirectionH::LEFT;
    ParenthesisStyle m_parenthesisStyle = ParenthesisStyle::PARENTHESIS;
    Spatium m_topExtension = 0.0_sp;
    Spatium m_bottomExtension = 0.0_sp;
    Spatium m_midWidth = DEFAULT_MID_WIDTH;
    Spatium m_endWidth = DEFAULT_END_WIDTH;
    double m_curvature = DEFAULT_CURVATURE;
    Spatium m_bracketLineWidth = DEFAULT_BRACKET_LINE_WIDTH;
    Spatium m_bracketHookLen = DEFAULT_BRACKET_HOOK_LEN;
    DirectionV m_bracketHookPos = DirectionV::AUTO;
    bool m_useSmuflSymbol = false;
    bool m_syncPair = true;
    bool m_spanStaff = false;
    int m_spanStavesAbove = 0;
    int m_spanStavesBelow = 0;
    bool m_repeatAtSystemBreak = false;
    bool m_followParentColor = false;
    ParenthesesMode m_paletteMode = ParenthesesMode::NONE;
    ElementType m_paletteTargetType = ElementType::INVALID;
    EID m_partnerEid = EID::invalid();
    SpannerSegment* m_spannerSegment = nullptr; // non-owning layout anchor for Spanner-owned parens
};

class ParenthesisGroup
{
    OBJECT_ALLOCATOR(engraving, ParenthesisGroup)

public:
    ParenthesisGroup(Parenthesis* leftParen, Parenthesis* rightParen, std::vector<EngravingItem*> elements);
    ~ParenthesisGroup();

    Parenthesis* leftParen() const { return m_leftParen; }
    Parenthesis* rightParen() const { return m_rightParen; }
    Parenthesis* anyParen() const { return m_leftParen ? m_leftParen : m_rightParen; }
    bool hasParen(const Parenthesis* paren) const { return paren && (paren == m_leftParen || paren == m_rightParen); }
    void setLeftParen(Parenthesis* paren);
    void setRightParen(Parenthesis* paren);

    ParenthesesMode parenthesesMode() const;
    ParenthesisStyle parenthesisStyle() const { return anyParen() ? anyParen()->parenthesisStyle() : ParenthesisStyle::PARENTHESIS; }

    const std::vector<EngravingItem*>& elements() const { return m_elements; }
    bool contains(const EngravingItem* item) const;
    bool hasVisibleElements(const EngravingItem* ignoreItem = nullptr) const;
    bool empty() const { return m_elements.empty(); }
    size_t size() const { return m_elements.size(); }

    void insertElement(EngravingItem* item);
    void removeElement(EngravingItem* item);

    static bool elementIsBefore(const EngravingItem* a, const EngravingItem* b);

private:
    Parenthesis* m_leftParen = nullptr;
    Parenthesis* m_rightParen = nullptr;
    std::vector<EngravingItem*> m_elements;
};

using ParenthesisGroupList = std::vector<ParenthesisGroup*>;

struct InternalParenthesisSpec {
    DirectionH direction = DirectionH::LEFT;
    ParenthesisStyle defaultStyle = ParenthesisStyle::PARENTHESIS;
    size_t stringIndex = 0;
    int section = 0;
    int pairId = -1;
};

struct InternalParenthesisSlot {
    Parenthesis* paren = nullptr;
    ParenthesisStyle defaultStyle = ParenthesisStyle::PARENTHESIS;
    size_t stringIndex = 0;
    int section = 0;
    int pairId = -1;

    bool hasCustomProperties(const EngravingItem* host) const;
};

class InternalParenthesisList
{
public:
    InternalParenthesisList() = default;
    ~InternalParenthesisList();

    InternalParenthesisList(const InternalParenthesisList&) = delete;
    InternalParenthesisList& operator=(const InternalParenthesisList&) = delete;

    bool empty() const { return m_items.empty(); }
    size_t size() const { return m_items.size(); }
    const std::vector<InternalParenthesisSlot>& items() const { return m_items; }
    std::vector<InternalParenthesisSlot>& items() { return m_items; }

    const InternalParenthesisSlot* findSlot(const Parenthesis* paren) const;
    Parenthesis* matchingParenthesis(const Parenthesis* paren) const;
    bool contains(const Parenthesis* paren) const { return findSlot(paren) != nullptr; }
    //! Removes the character(s) corresponding to `paren` (and its same-section partner if `removePair`) from `inOutSectionStr`,
    //! deselecting affected parentheses on `score`.
    bool eraseCharsForParenthesis(Score* score, Parenthesis* paren, bool removePair, String& inOutSectionStr) const;

    void clear();
    void cloneFrom(const InternalParenthesisList& other, EngravingItem* newOwner);
    void sync(EngravingItem* owner, const std::vector<InternalParenthesisSpec>& specs);
    void setSerializedOverride(size_t idx, Parenthesis* loadedParen);

    void setScore(Score* s);
    void setTrack(track_idx_t track);
    void setColor(const Color& color);
    void undoUnlink();
    void scanElements(std::function<void(EngravingItem*)> func);
    void resetLayoutData(bool skipDraw = false);

    //! Scan a string for '(' / ')' (and optionally '[' / ']') and append stack-matched specs.
    static void collectSpecsFromString(const String& str, int section, std::vector<InternalParenthesisSpec>& outSpecs,
                                       bool includeSquareBrackets = true);

private:
    void applyPendingOverrides();

    std::vector<InternalParenthesisSlot> m_items;
    std::vector<std::pair<size_t, Parenthesis*> > m_pendingOverrides;
};
} // namespace mu::engraving
