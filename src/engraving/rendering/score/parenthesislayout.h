/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "../../dom/parenthesis.h"
#include "layoutcontext.h"

namespace mu::engraving {
class KeySig;
class Measure;
class Spanner;
}

namespace mu::engraving::rendering::score {
class ParenthesisLayout
{
public:
    static void layoutParentheses(const EngravingItem* parent, const LayoutContext& ctx);
    static void layoutSpannerParentheses(Spanner* spanner, const LayoutContext& ctx);
    static void layoutElementParenthesisGroups(const EngravingItem* owner, const LayoutContext& ctx);
    static void layoutMeasureAccidentalParenthesisGroups(const Measure* measure, const LayoutContext& ctx);
    static void layoutPlacedAccidentalGroups(const std::vector<Chord*>& chords, const std::vector<Accidental*>& allAccidentals,
                                             const std::vector<std::pair<Measure*, const ParenthesisGroup*> >& accidentalGroups,
                                             const LayoutContext& ctx);
    static void expandAccidentalShapeForParentheses(Accidental* acc);
    static void removeSystemHeaderParentheses(Measure* measure);
    static void syncSystemHeaderParentheses(Measure* measure);
    static void layoutMeasureParenthesisGroups(const Measure* measure, const LayoutContext& ctx);
    static void layoutParenthesisGroup(const EngravingItem* owner, const ParenthesisGroup* group, const LayoutContext& ctx);
    static void layoutChordParentheses(const Chord* chord, const LayoutContext& ctx);
    static void layoutParenthesis(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void layoutPaletteParenthesis(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void layoutInternalParenthesis(Parenthesis* paren, double top, double bottom, double mag, double intrinsicMag,
                                          const LayoutContext& ctx);

    static double computeParenthesisPadding(const EngravingItem* item1, const EngravingItem* item2);
    static double computeInternalParenthesisPadding(const EngravingItem* item1, const EngravingItem* item2);
    static void createPathAndShape(Parenthesis* item, Parenthesis::LayoutData* ldata);
    static void createSmuflShape(Parenthesis* item, Parenthesis::LayoutData* ldata);

private:
    static void setLayoutValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void setGroupValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const EngravingItem* owner, const ParenthesisGroup* group,
                               const LayoutContext& ctx);
    static void setNoteRestGroupValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const EngravingItem* owner,
                                       const ParenthesisGroup* group, const LayoutContext& ctx);
    static void setAccidentalValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const Shape& targetShape, double mag,
                                    double intrinsicMag, bool isMultiGroup, const LayoutContext& ctx);
    static void setStemValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void setTupletValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void setDefaultValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void setHarmonyValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx);
    static void setSignatureGroupValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const EngravingItem* owner,
                                        const std::vector<EngravingItem*>& elements, const LayoutContext& ctx);
    static void setBarLineGroupValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const EngravingItem* owner,
                                      const std::vector<EngravingItem*>& elements, const LayoutContext& ctx);
    static void applyShapeToLayoutValues(Parenthesis* item, Parenthesis::LayoutData* ldata, const Shape& targetShape, double mag,
                                         double intrinsicMag, const LayoutContext& ctx);
    static void applyVerticalExtensions(const Parenthesis* item, Parenthesis::LayoutData* ldata);
    static void populateStyleLayoutValues(Parenthesis* item, Parenthesis::LayoutData* ldata, double mag, double intrinsicMag);

    static void createBracketPathAndShape(Parenthesis* item, Parenthesis::LayoutData* ldata);
    static void layoutParentheses(Parenthesis* leftParen, Parenthesis* rightParen, Shape& dummyItemShape, bool itemAddToSkyline,
                                  const LayoutContext& ctx);
    static Shape getParentShape(const EngravingItem* parent);
    static Shape getKeySigShape(const KeySig* keySig);

    static Shape getGroupShape(const EngravingItem* owner, const ParenthesisGroup* group);
    static Shape getGroupCollisionShape(const EngravingItem* owner, const ParenthesisGroup* group);
    static Shape getNoteShape(const Note* note, Parenthesis* paren);
    static bool isInternalParenPadding(const EngravingItem* item1, const EngravingItem* item2);
    static double computeExternalParenthesisPadding(const EngravingItem* item1, const EngravingItem* item2);
    static double computeIntrinsicMag(const EngravingItem* parent);
};
}
