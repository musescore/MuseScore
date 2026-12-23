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

#include "harmonylayout.h"

#include "draw/fontmetrics.h"

#include "dom/factory.h"
#include "dom/fret.h"
#include "dom/harmony.h"
#include "dom/staff.h"

#include "parenthesislayout.h"
#include "textlayout.h"
#include "tlayout.h"

using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::engraving::rendering::score;

void HarmonyLayout::layoutHarmony(Harmony* item, Harmony::LayoutData* ldata,
                                  const LayoutContext& ctx)
{
    if (!item->ownershipParent()) {
        ldata->setPos(0.0, 0.0);
        const_cast<Harmony*>(item)->setOffset(0.0, 0.0);
    }

    if (!item->cursor()->editing()) {
        render(item, ldata, ctx);
    }

    if (ldata->layoutInvalid) {
        item->createBlocks(ldata);
    }

    if (ldata->blocks.empty()) {
        ldata->blocks.push_back(TextBlock());
    }

    PointF positionPoint = calculateBoundingRect(item, ldata, ctx);

    if (item->isPolychord()) {
        for (LineF& line : ldata->polychordDividerLines.mut_value()) {
            line.setP1(PointF(ldata->bbox().left(), line.y1()));
            line.setP2(PointF(ldata->bbox().right(), line.y2()));
        }
    }

    if (item->hasFrame()) {
        item->layoutFrame(ldata);
    }

    ldata->setPos(positionPoint);

    if (!item->cursor()->editing() && !ldata->renderItemList.value().empty()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

PointF HarmonyLayout::calculateBoundingRect(const Harmony* item, Harmony::LayoutData* ldata, const LayoutContext& ctx)
{
    const double ypos = (item->placeBelow() && item->staff()) ? item->staff()->staffHeight(item->tick()) : 0.0;
    const FretDiagram* fd = (item->ownershipParent() && item->ownershipParent()->isFretDiagram())
                            ? toFretDiagram(item->ownershipParent())
                            : nullptr;
    const bool alignToFretDiagram = fd && fd->visible();

    const double standardNoteWidth = item->symWidth(SymId::noteheadBlack);

    double newPosX = 0.0;
    double newPosY = 0.0;

    if (item->ldata()->renderItemList().empty()) {
        TextLayout::layoutBaseTextBase1(item, ldata);

        if (alignToFretDiagram) {
            newPosY = ldata->pos().y();
        } else {
            newPosY = ypos - ((item->align() == AlignV::BOTTOM) ? -ldata->bbox().height() : 0.0);
        }
    } else {
        RectF bb;
        RectF hAlignBox;
        for (HarmonyRenderItem* renderItem : item->ldata()->renderItemList()) {
            RectF tsBbox = renderItem->tightBoundingRect().translated(renderItem->x(), renderItem->y());
            bb.unite(tsBbox);

            if (renderItem->align()) {
                hAlignBox.unite(tsBbox);
            }
        }

        double xx = 0.0;
        if (alignToFretDiagram) {
            switch (ctx.conf().styleV(Sid::chordAlignmentToFretboard).value<AlignH>()) {
            case AlignH::LEFT:
            case AlignH::JUSTIFY:
                xx = -hAlignBox.left();
                break;
            case AlignH::HCENTER:
                xx = -(hAlignBox.center().x());
                break;
            case AlignH::RIGHT:
                xx = -hAlignBox.right();
                break;
            }
        } else {
            switch (item->position()) {
            case AlignH::LEFT:
            case AlignH::JUSTIFY:
                xx = -hAlignBox.left();
                break;
            case AlignH::HCENTER:
                xx = -(hAlignBox.center().x());
                break;
            case AlignH::RIGHT:
                xx = -hAlignBox.right();
                break;
            }
        }

        double yy = -bb.y();      // Align::TOP
        if (item->align() == AlignV::VCENTER) {
            yy = -bb.y() / 2.0;
        } else if (item->align() == AlignV::BASELINE) {
            yy = item->baseLine();
        } else if (item->align() == AlignV::BOTTOM) {
            yy = -bb.height() - bb.y();
        }

        if (alignToFretDiagram) {
            double nutLineWidth = fd->ldata()->nutLineWidth;
            newPosY = yy - ctx.conf().styleAbsolute(Sid::harmonyFretDist) - nutLineWidth;
        } else {
            newPosY = ypos;
        }

        for (HarmonyRenderItem* renderItem : item->ldata()->renderItemList()) {
            renderItem->setOffset(PointF(xx, yy));
            if (ChordSymbolParen* paren = dynamic_cast<ChordSymbolParen*>(renderItem)) {
                paren->parenItem->mutldata()->setPos(paren->pos());
            }
        }

        ldata->polychordDividerOffset = yy;

        ldata->setBbox(bb.translated(xx, yy));
        ldata->harmonyHeight = ldata->bbox().height();
    }

    if (alignToFretDiagram) {
        switch (ctx.conf().styleV(Sid::chordAlignmentToFretboard).value<AlignH>()) {
        case AlignH::LEFT:
        case AlignH::JUSTIFY:
            newPosX = 0.0;
            break;
        case AlignH::HCENTER:
            newPosX = 0.5 * fd->mainWidth();
            break;
        case AlignH::RIGHT:
            newPosX = fd->mainWidth();
            break;
        }
    } else {
        switch (item->position()) {
        case AlignH::LEFT:
        case AlignH::JUSTIFY:
            newPosX = 0.0;
            break;
        case AlignH::HCENTER:
            newPosX = standardNoteWidth * 0.5;
            break;
        case AlignH::RIGHT:
            newPosX = standardNoteWidth;
            break;
        }
    }

    if (fd && !fd->visible()) {
        // Translate to base position around note
        newPosX -= fd->pos().x();
    }

    PointF newPos = PointF(newPosX, newPosY);

    if (!alignToFretDiagram) {
        PointF defaultPos = item->defaultPos();
        newPos += defaultPos;
    }

    return newPos;
}

void HarmonyLayout::layoutModifierParentheses(const Harmony* item, const std::vector<HarmonyRenderItem*>& itemList,
                                              const LayoutContext& ctx)
{
    const double spatium = item->spatium();
    // Layout parentheses via shared ParenthesisLayout::layoutInternalParenthesis
    std::vector<ChordSymbolParen*> openingParenStack;
    double lastTextSegHeight = 0.0;
    double lastTextSegTop = 0.0;
    double rootRefHeight = 0.0;
    double parenExtension = 0.1 * spatium * (item->size() / 10.0);

    auto layoutSingleInternalParen = [&](ChordSymbolParen* parenRenderItem, double topY, double bottomY) {
        if (!parenRenderItem || !parenRenderItem->parenItem) {
            return;
        }
        double startY = topY - parenExtension;
        double height = (bottomY - topY) + 2 * parenExtension;
        if (!std::isfinite(height) || height <= 0.0) {
            height = lastTextSegHeight > 0.0 ? lastTextSegHeight
                     : (rootRefHeight > 0.0 ? rootRefHeight
                        : FontMetrics::capHeight(item->font()));
        }
        if (!std::isfinite(startY) || muse::RealIsEqual(DBL_MAX, topY)) {
            startY = lastTextSegTop;
        }
        ParenthesisLayout::layoutInternalParenthesis(parenRenderItem->parenItem, startY, startY + height,
                                                     item->mag(), 1.0, ctx);
        parenRenderItem->sety(parenRenderItem->parenItem->ldata()->pos().y());
    };

    for (HarmonyRenderItem* renderItem : itemList) {
        if (ChordSymbolParen* curParen = dynamic_cast<ChordSymbolParen*>(renderItem)) {
            if (curParen->parenItem->direction() == DirectionH::LEFT) {
                // Opening paren
                openingParenStack.push_back(curParen);
            } else {
                // Closing paren
                ChordSymbolParen* openingParen = openingParenStack.empty() ? nullptr : openingParenStack.back();
                if (!openingParen) {
                    layoutSingleInternalParen(curParen, lastTextSegTop, lastTextSegTop + lastTextSegHeight);
                    continue;
                }
                openingParenStack.pop_back();
                curParen->top = openingParen->top;
                curParen->bottom = openingParen->bottom;

                layoutSingleInternalParen(openingParen, openingParen->top, openingParen->bottom);
                layoutSingleInternalParen(curParen, openingParen->top, openingParen->bottom);

                double closingPos = openingParen->closingParenPos;
                if (muse::RealIsEqual(-DBL_MAX, closingPos)) {
                    closingPos = openingParen->x() + openingParen->boundingRect().width();
                }
                curParen->setx(closingPos);

                // Outer parens must always be the same length or longer than inner parens
                for (ChordSymbolParen* outerParen : openingParenStack) {
                    outerParen->top = std::min(openingParen->top, outerParen->top);
                    outerParen->bottom = std::max(openingParen->bottom, outerParen->bottom);
                    outerParen->closingParenPos = std::max(openingParen->closingParenPos, outerParen->closingParenPos);
                }
            }
        } else if (TextSegment* textSeg = dynamic_cast<TextSegment*>(renderItem)) {
            // Set top paren height
            lastTextSegHeight = textSeg->height();
            lastTextSegTop = textSeg->tightBoundingRect().translated(textSeg->pos()).y();
            if (muse::RealIsNull(rootRefHeight)) {
                double top = textSeg->tightBoundingRect().translated(textSeg->pos()).y();
                double bottom = textSeg->pos().y();
                rootRefHeight = (bottom - top) + 2 * parenExtension;
            }
            if (!openingParenStack.empty()) {
                ChordSymbolParen* topParen = openingParenStack.back();
                if (textSeg->font().type() != Font::Type::MusicSymbolText) {
                    topParen->top = std::min(topParen->top, textSeg->tightBoundingRect().translated(textSeg->pos()).y());
                    topParen->bottom = std::max(topParen->bottom, textSeg->pos().y());
                }
                topParen->closingParenPos = std::max(topParen->closingParenPos, textSeg->x() + textSeg->width());
                continue;
            }
        }
    }

    // Handle any unmatched opening parentheses (e.g. after isolated single-side deletion)
    for (ChordSymbolParen* unmatched : openingParenStack) {
        layoutSingleInternalParen(unmatched, unmatched->top, unmatched->bottom);
    }

    const bool hasCustomSmuflPad = !ctx.conf().style().isDefault(Sid::harmonyParenSmuflPadding);
    const double smuflInnerPad = ctx.conf().styleAbsolute(Sid::harmonyParenSmuflPadding) * item->mag();
    auto computePadding = [hasCustomSmuflPad, smuflInnerPad](HarmonyRenderItem* item1, HarmonyRenderItem* item2) {
        const ChordSymbolParen* p1 = dynamic_cast<const ChordSymbolParen*>(item1);
        const ChordSymbolParen* p2 = dynamic_cast<const ChordSymbolParen*>(item2);

        if (hasCustomSmuflPad) {
            if (p1 && !p2 && p1->parenItem->direction() == DirectionH::LEFT && p1->parenItem->useSmuflSymbol()) {
                return smuflInnerPad;
            }
            if (!p1 && p2 && p2->parenItem->direction() == DirectionH::RIGHT && p2->parenItem->useSmuflSymbol()) {
                return smuflInnerPad;
            }
        }

        double padding = 0.0;
        if (p1 && p2) {
            padding = std::min(item1->rightPadding(), item2->leftPadding());
        } else {
            padding = std::max(item1->rightPadding(), item2->leftPadding());
        }

        double scaling = (item1->height() + item2->height()) / 2;
        padding *= scaling;

        return padding;
    };

    // Create space in text for parentheses
    // TODO - STACKED C7((#11)#13)
    // C7(#11(#13))
    double additionalSpace = 0.0;
    bool prevParen = false;

    for (size_t i = 0; i < itemList.size(); i++) {
        HarmonyRenderItem* renderItem = itemList.at(i);
        double padding = i != 0 ? computePadding(itemList.at(i - 1), renderItem) : 0.0;

        if (ChordSymbolParen* paren = dynamic_cast<ChordSymbolParen*>(renderItem)) {
            const bool isSmufl = paren->parenItem->ldata()->symId() != SymId::noSym;
            const RectF pBbox = paren->parenItem->ldata()->bbox();
            const double leftOriginShift = -pBbox.left();
            if (paren->parenItem->direction() == DirectionH::LEFT) {
                const bool isRoundDrawn = !isSmufl && paren->parenItem->parenthesisStyle() == ParenthesisStyle::PARENTHESIS;
                const double heightToRefRatio = rootRefHeight > 0.0 ? std::max(paren->height(), rootRefHeight) / rootRefHeight : 1.0;
                const bool scaleParenWidth = isRoundDrawn && !prevParen && !muse::RealIsEqual(heightToRefRatio, 1.0);
                static constexpr double PAREN_PADDING_SCALER = 0.6;
                const double scaledParenWidth = pBbox.width() * PAREN_PADDING_SCALER / heightToRefRatio;
                const double parenWidth = scaleParenWidth ? scaledParenWidth : pBbox.width();

                const double parenAdjust = additionalSpace + padding + (scaleParenWidth ? parenWidth : leftOriginShift);
                paren->movex(parenAdjust);
                additionalSpace += parenWidth + padding;
            } else if (paren->parenItem->direction() == DirectionH::RIGHT) {
                paren->movex(additionalSpace + padding + leftOriginShift);
                additionalSpace += pBbox.width() + padding;
            }
            prevParen = true;
        } else if (TextSegment* ts = dynamic_cast<TextSegment*>(renderItem)) {
            additionalSpace += padding;
            ts->movex(additionalSpace);
            prevParen = false;
        }
    }
}

//---------------------------------------------------------
//   render
//    construct Chord Symbol
//---------------------------------------------------------

void HarmonyLayout::render(Harmony* item, Harmony::LayoutData* ldata, const LayoutContext& ctx)
{
    for (const HarmonyRenderItem* renderItem : ldata->renderItemList()) {
        delete renderItem;
    }
    ldata->renderItemList.mut_value().clear();
    item->internalParentheses()->resetLayoutData(/*skipDraw*/ true);
    if (item->harmonyType() == HarmonyType::ROMAN) {
        renderRomanNumeral(item, ldata);
        return;
    }

    // Render standard or Nashville chords

    ChordList* chordList = item->score()->chordList();

    ldata->fontList.mut_value().clear();
    for (const ChordFont& cf : chordList->fonts) {
        Font ff(item->font());
        ff.setFamily(item->family(), Font::Type::Harmony);

        double mag = item->mag() * cf.mag;
        ff.setPointSizeF(ff.pointSizeF() * mag);
        if (cf.musicSymbolText) {
            ff.setFamily(cf.family, Font::Type::MusicSymbolText);
        } else if (!(cf.family.isEmpty() || cf.family == "default")) {
            ff.setFamily(cf.family, Font::Type::Harmony);
        }
        ldata->fontList.mut_value().push_back(ff);
    }
    if (ldata->fontList.mut_value().empty()) {
        Font ff(item->font());
        ff.setFamily(item->family(), Font::Type::Harmony);

        ldata->fontList.mut_value().push_back(ff);
    }

    ldata->polychordDividerLines.reset();
    HarmonyRenderCtx harmonyCtx;

    // Map of text segments and their final width
    std::multimap<double, std::vector<HarmonyRenderItem*> > chordTextSegments;

    for (size_t i = item->chords().size(); i > 0; i--) {
        harmonyCtx.info = item->chords().at(i - 1);
        harmonyCtx.chordIdx = static_cast<int>(i - 1);
        harmonyCtx.internalParenCursor = 0;
        harmonyCtx.usePersistentParens = true;
        renderSingleHarmony(item, ldata, harmonyCtx, ctx);

        // Measure divider spacing from lowest baseline and highest cap-height in segments
        double rootBaseline = harmonyCtx.renderItemList.empty() ? -DBL_MAX : harmonyCtx.renderItemList.front()->y();
        double bottomBaseline = -DBL_MAX;
        for (const HarmonyRenderItem* renderItem : harmonyCtx.renderItemList) {
            if (const TextSegment* ts = dynamic_cast<const TextSegment*>(renderItem)) {
                bottomBaseline = std::max(bottomBaseline, ts->y());
            }
        }

        double diff = rootBaseline - bottomBaseline;
        if (bottomBaseline > rootBaseline) {
            for (HarmonyRenderItem* renderItem : harmonyCtx.renderItemList) {
                renderItem->movey(diff);
            }
        }
        if (i == item->chords().size()) {
            // Set baseline for bottom chord
            ldata->baseline = -diff;
        }

        // Lay out each polychord row's internal parentheses independently so horizontal space
        // adjustments stay isolated per row and polychord row alignment sees the final paren widths.
        layoutModifierParentheses(item, harmonyCtx.renderItemList, ctx);

        double rowRight = -DBL_MAX;
        for (const HarmonyRenderItem* renderItem : harmonyCtx.renderItemList) {
            const RectF r = renderItem->tightBoundingRect().translated(renderItem->x(), renderItem->y());
            if (r.isValid()) {
                rowRight = std::max(rowRight, r.right());
            }
        }
        const double rowWidth = (rowRight > -DBL_MAX) ? std::max(rowRight, harmonyCtx.x()) : harmonyCtx.x();

        chordTextSegments.emplace(std::pair<double, std::vector<HarmonyRenderItem*> > { rowWidth, harmonyCtx.renderItemList });
        ldata->renderItemList.mut_value().insert(ldata->renderItemList.mut_value().end(),
                                                 harmonyCtx.renderItemList.begin(), harmonyCtx.renderItemList.end());

        double topCapHeight = DBL_MAX;
        for (const HarmonyRenderItem* renderItem : harmonyCtx.renderItemList) {
            if (const TextSegment* ts = dynamic_cast<const TextSegment*>(renderItem)) {
                topCapHeight = std::min(topCapHeight, ts->y() - ts->capHeight());
            }
        }

        harmonyCtx.renderItemList.clear();
        if (item->chords().size() == 1 || i == 1) {
            break;
        }

        if (muse::RealIsEqual(topCapHeight, DBL_MAX)) {
            topCapHeight = harmonyCtx.y() - FontMetrics::capHeight(item->font());
        }

        harmonyCtx.setx(0);
        harmonyCtx.sety(topCapHeight);

        double lineY = harmonyCtx.y() - item->absoluteFromSpatium(ctx.conf().style().styleS(Sid::polychordDividerSpacing))
                       - item->absoluteFromSpatium(ctx.conf().style().styleS(Sid::polychordDividerThickness)) / 2;
        LineF line = LineF(PointF(0.0, lineY), PointF(0.0, lineY));
        ldata->polychordDividerLines.mut_value().push_back(line);

        harmonyCtx.movey(item->absoluteFromSpatium(-ctx.conf().style().styleS(Sid::polychordDividerSpacing)) * 2.0);
        harmonyCtx.movey(item->absoluteFromSpatium(-ctx.conf().style().styleS(Sid::polychordDividerThickness)));
    }

    // Align polychords

    if (item->align() == AlignH::LEFT) {
        return;
    }

    double longestLine = 0.0;

    for (const auto& [width, _] : chordTextSegments) {
        if (width > longestLine) {
            longestLine = width;
        }
    }

    for (auto& textSegs : chordTextSegments) {
        double width = textSegs.first;
        std::vector<HarmonyRenderItem*>& segs = textSegs.second;

        double diff = longestLine - width;

        if (muse::RealIsNull(diff)) {
            continue;
        }

        // For centre align adjust by .5* difference, for right align adjust by full difference
        if (item->align() == AlignH::HCENTER) {
            diff *= 0.5;
        }

        for (HarmonyRenderItem* seg : segs) {
            seg->movex(diff);
        }
    }
}

void HarmonyLayout::renderRomanNumeral(Harmony* item, Harmony::LayoutData* ldata)
{
    HarmonyRenderCtx harmonyCtx;
    if (item->chords().empty()) {
        return;
    }
    HarmonyInfo* info = item->chords().front();

    render(item, ldata, info->textName(), harmonyCtx);
    ldata->renderItemList.mut_value().insert(ldata->renderItemList.mut_value().end(), harmonyCtx.renderItemList.begin(),
                                             harmonyCtx.renderItemList.end());
    ldata->baseline = 0.0;
}

void HarmonyLayout::doRenderSingleHarmony(Harmony* item, Harmony::LayoutData* ldata, HarmonyRenderCtx& harmonyCtx, int rootTpc, int bassTpc,
                                          const LayoutContext& ctx)
{
    HarmonyInfo* info = harmonyCtx.info;
    ChordList* chordList = info->chordList();
    if (!chordList) {
        return;
    }

    const MStyle& style = ctx.conf().style();

    NoteCaseType rootCase = item->rootRenderCase(info);
    NoteCaseType bassCase = item->bassRenderCase();

    NoteSpellingType spelling = style.styleV(Sid::chordSymbolSpelling).value<NoteSpellingType>();

    const ChordDescription* cd = info->getDescription();
    const bool stackModifiers = style.styleB(Sid::verticallyStackModifiers) && !item->doNotStackModifiers();

    if (item->harmonyType() == HarmonyType::STANDARD && tpcIsValid(rootTpc)) {
        // render root
        render(item, ldata, chordList->renderListRoot, harmonyCtx, ctx, rootTpc, spelling, rootCase);
        // render extension
        if (cd) {
            render(item, ldata, stackModifiers ? cd->renderListStacked : cd->renderList, harmonyCtx, ctx, 0);
        }
    } else if (item->harmonyType() == HarmonyType::NASHVILLE && tpcIsValid(rootTpc)) {
        // render function
        render(item, ldata, chordList->renderListFunction, harmonyCtx, ctx, rootTpc, spelling, bassCase);
        double adjust = chordList->nominalAdjust();
        harmonyCtx.movey(adjust * item->magS() * item->spatium() * .2);
        // render extension
        if (cd) {
            render(item, ldata, stackModifiers ? cd->renderListStacked : cd->renderList, harmonyCtx, ctx, 0);
        }
    } else if (item->harmonyType() != HarmonyType::ROMAN && (info->textName().contains(u'(') || info->textName().contains(u')'))) {
        // Tokenize parentheses in unparsed/rootless chord text (e.g. polychord subchord "(#13)")
        // so they bind to Harmony's persistent internal parentheses just like parsed modifiers.
        const String& raw = info->textName();
        String chunk;
        auto flushChunk = [&]() {
            if (!chunk.isEmpty()) {
                render(item, ldata, chunk, harmonyCtx);
                chunk.clear();
            }
        };
        for (size_t idx = 0; idx < raw.size(); ++idx) {
            const Char ch = raw.at(idx);
            if (ch == u'(') {
                flushChunk();
                renderActionParen(item, std::make_shared<RenderActionParenLeft>(), harmonyCtx);
            } else if (ch == u')') {
                flushChunk();
                renderActionParen(item, std::make_shared<RenderActionParenRight>(), harmonyCtx);
            } else {
                chunk.append(ch);
            }
        }
        flushChunk();
    } else {
        render(item, ldata, info->textName(), harmonyCtx);
    }

    // render bass
    if (tpcIsValid(bassTpc)) {
        const std::vector<RenderActionPtr>& bassNoteChordList
            = style.styleB(Sid::chordBassNoteStagger) ? chordList->renderListBassOffset : chordList->renderListBass;

        static const std::wregex PATTERN_69 = std::wregex(L"6[,/]?9");
        const bool is69 = info->textName().contains(PATTERN_69);
        const bool hasModifierStack = stackModifiers && (info->parsedChord() ? info->parsedChord()->modifierList().size() > 1 : false);

        if (hasModifierStack || is69) {
            render(item, ldata, { std::make_shared<RenderActionMove>(0.05, 0.0) }, harmonyCtx, ctx,
                   bassTpc, spelling, bassCase, item->bassScale());
        }
        render(item, ldata, bassNoteChordList, harmonyCtx, ctx, bassTpc, spelling, bassCase, item->bassScale());
    }
}

void HarmonyLayout::renderSingleHarmony(Harmony* item, Harmony::LayoutData* ldata, HarmonyRenderCtx& harmonyCtx,
                                        const LayoutContext& ctx)
{
    harmonyCtx.hAlign = true;
    const MStyle& style = ctx.conf().style();
    HarmonyInfo* info = harmonyCtx.info;

    int rootTpc = info->rootTpc();
    int bassTpc = info->bassTpc();

    DisplayCapoChordType displayCapo = style.styleV(Sid::displayCapoChords).value<DisplayCapoChordType>();

    // render single if no capo or both

    if (displayCapo == DisplayCapoChordType::BOTH || displayCapo == DisplayCapoChordType::CONCERT) {
        doRenderSingleHarmony(item, ldata, harmonyCtx, rootTpc, bassTpc, ctx);
    }

    int capo = style.styleI(Sid::capoPosition);
    if (capo == 0) {
        return;
    }

    int capoRootTpc = Tpc::TPC_INVALID;
    int capoBassTpc = Tpc::TPC_INVALID;
    if (tpcIsValid(rootTpc) && capo > 0 && capo < 12) {
        int tpcOffset[] = { 0, 5, -2, 3, -4, 1, 6, -1, 4, -3, 2, -5 };
        capoRootTpc = rootTpc + tpcOffset[capo];
        capoBassTpc = bassTpc;

        if (tpcIsValid(capoBassTpc)) {
            capoBassTpc += tpcOffset[capo];
        }

        /*
         * For guitarists, avoid x and bb in Root or Bass,
         * and also avoid E#, B#, Cb and Fb in Root.
         */
        if (capoRootTpc < 8 || (tpcIsValid(capoBassTpc) && capoBassTpc < 6)) {
            capoRootTpc += 12;
            if (tpcIsValid(capoBassTpc)) {
                capoBassTpc += 12;
            }
        } else if (capoRootTpc > 24 || (tpcIsValid(capoBassTpc) && capoBassTpc > 26)) {
            capoRootTpc -= 12;
            if (tpcIsValid(capoBassTpc)) {
                capoBassTpc -= 12;
            }
        }
    }

    // Render parens if both (dual-capo parens and the secondary capo chord copy are layout-generated)
    const bool prevPersistent = harmonyCtx.usePersistentParens;
    if (displayCapo == DisplayCapoChordType::BOTH) {
        harmonyCtx.usePersistentParens = false;
        RenderActionParenPtr p = std::make_shared<RenderActionParenLeft>();
        renderActionParen(item, p, harmonyCtx);
    }
    if (displayCapo == DisplayCapoChordType::BOTH || displayCapo == DisplayCapoChordType::TRANSPOSED) {
        // render capo if both or capo
        doRenderSingleHarmony(item, ldata, harmonyCtx, capoRootTpc, capoBassTpc, ctx);
    }
    if (displayCapo == DisplayCapoChordType::BOTH) {
        RenderActionParenPtr p = std::make_shared<RenderActionParenRight>();
        renderActionParen(item, p, harmonyCtx);
    }
    harmonyCtx.usePersistentParens = prevPersistent;
}

//---------------------------------------------------------
//   render
//---------------------------------------------------------

void HarmonyLayout::render(Harmony* item, Harmony::LayoutData* ldata, const String& s, HarmonyRenderCtx& harmonyCtx)
{
    if (s.isEmpty()) {
        return;
    }

    Font f = item->harmonyType() != HarmonyType::ROMAN ? ldata->fontList.value().front() : item->font();
    TextSegment* ts = new TextSegment(s, f, harmonyCtx.x(), harmonyCtx.y(), harmonyCtx.hAlign);
    harmonyCtx.renderItemList.push_back(ts);
    harmonyCtx.movex(ts->width());
}

void HarmonyLayout::render(Harmony* item, Harmony::LayoutData* ldata, SymId sym, HarmonyRenderCtx& harmonyCtx, const LayoutContext& ctx)
{
    if (sym == SymId::noSym) {
        return;
    }

    Font f = item->harmonyType() != HarmonyType::ROMAN ? ldata->fontList.value().front() : item->font();
    f.setFamily(ctx.conf().style().styleSt(Sid::musicalTextFont), Font::Type::MusicSymbolText);

    String s = ctx.conf().engravingFont()->toString(sym);

    TextSegment* ts = new TextSegment(s, f, harmonyCtx.x(), harmonyCtx.y(), harmonyCtx.hAlign);
    harmonyCtx.renderItemList.push_back(ts);
    harmonyCtx.movex(ts->width());
}

void HarmonyLayout::render(Harmony* item, Harmony::LayoutData* ldata, const std::vector<RenderActionPtr>& renderList,
                           HarmonyRenderCtx& harmonyCtx, const LayoutContext& ctx,
                           int tpc,
                           NoteSpellingType noteSpelling,
                           NoteCaseType noteCase, double noteMag)
{
    harmonyCtx.stack = {};
    harmonyCtx.tpc = tpc;
    harmonyCtx.noteSpelling = noteSpelling;
    harmonyCtx.noteCase = noteCase;
    harmonyCtx.scale = noteMag;

    for (const RenderActionPtr& a : renderList) {
        renderAction(item, ldata, a, harmonyCtx, ctx);
    }
}

void HarmonyLayout::renderAction(Harmony* item, Harmony::LayoutData* ldata, const RenderActionPtr& a, HarmonyRenderCtx& harmonyCtx,
                                 const LayoutContext& ctx)
{
    switch (a->actionType()) {
    case RenderAction::RenderActionType::SET:
        renderActionSet(item, ldata, std::static_pointer_cast<RenderActionSet>(a), harmonyCtx, ctx);
        break;
    case RenderAction::RenderActionType::MOVE:
        renderActionMove(item, std::static_pointer_cast<RenderActionMove>(a), harmonyCtx);
        break;
    case RenderAction::RenderActionType::MOVEXHEIGHT:
        renderActionMoveXHeight(item, std::static_pointer_cast<RenderActionMoveXHeight>(a), harmonyCtx);
        break;
    case RenderAction::RenderActionType::PUSH:
        renderActionPush(harmonyCtx);
        break;
    case RenderAction::RenderActionType::POP:
        renderActionPop(std::static_pointer_cast<RenderActionPop>(a), harmonyCtx);
        break;
    case RenderAction::RenderActionType::NOTE:
        renderActionNote(item, ldata, harmonyCtx);
        break;
    case RenderAction::RenderActionType::ACCIDENTAL:
        renderActionAcc(item, ldata, harmonyCtx, ctx);
        break;
    case RenderAction::RenderActionType::STOPHALIGN:
        renderActionAlign(harmonyCtx);
        break;
    case RenderAction::RenderActionType::SCALE:
        renderActionScale(std::static_pointer_cast<RenderActionScale>(a), harmonyCtx);
        break;
    case RenderAction::RenderActionType::PAREN:
        renderActionParen(item, std::static_pointer_cast<RenderActionParen>(a), harmonyCtx);
        break;
    default:
        LOGD("unknown render action %d", static_cast<int>(a->actionType()));
    }
}

void HarmonyLayout::renderActionPush(HarmonyRenderCtx& harmonyCtx)
{
    harmonyCtx.stack.push(harmonyCtx.pos);
}

void HarmonyLayout::renderActionPop(const RenderActionPopPtr& a, HarmonyRenderCtx& harmonyCtx)
{
    if (harmonyCtx.stack.empty()) {
        LOGD("RenderAction::RenderActionType::POP: stack empty");
        return;
    }

    PointF pt = harmonyCtx.stack.top();
    harmonyCtx.stack.pop();
    harmonyCtx.pos = PointF(a->popX() ? pt.x() : harmonyCtx.x(), a->popY() ? pt.y() : harmonyCtx.y());
}

void HarmonyLayout::renderActionNote(Harmony* item, Harmony::LayoutData* ldata, HarmonyRenderCtx& harmonyCtx)
{
    if (!tpcIsValid(harmonyCtx.tpc)) {
        return;
    }
    const ChordList* chordList = item->score()->chordList();
    const Staff* st = item->staff();
    const Key key = st ? st->key(item->tick()) : Key::INVALID;

    String c;
    AccidentalVal acc;

    if (item->harmonyType() == HarmonyType::STANDARD) {
        tpc2name(harmonyCtx.tpc, harmonyCtx.noteSpelling, harmonyCtx.noteCase, c, acc);
    } else if (item->harmonyType() == HarmonyType::NASHVILLE) {
        String accStr;
        tpc2Function(harmonyCtx.tpc, key, accStr, c);
    }

    if (c.empty()) {
        return;
    }

    String lookup = u"note" + c;
    ChordSymbol cs = chordList->symbol(lookup);
    if (!cs.isValid()) {
        cs = chordList->symbol(c);
    }
    String text = cs.isValid() ? cs.value : c;
    muse::draw::Font font = cs.isValid() ? ldata->fontList.value()[cs.fontIdx] : ldata->fontList.value().front();
    font.setPointSizeF(font.pointSizeF() * harmonyCtx.scale);

    TextSegment* ts = new TextSegment(text, font, harmonyCtx.x(), harmonyCtx.y(), harmonyCtx.hAlign);
    harmonyCtx.renderItemList.push_back(ts);
    harmonyCtx.movex(ts->width());
}

void HarmonyLayout::renderActionAcc(Harmony* item, Harmony::LayoutData* ldata, HarmonyRenderCtx& harmonyCtx, const LayoutContext& ctx)
{
    if (!tpcIsValid(harmonyCtx.tpc)) {
        return;
    }
    const ChordList* chordList = item->score()->chordList();
    const Staff* st = item->staff();
    const Key key = st ? st->key(item->tick()) : Key::INVALID;

    String c;
    String acc;
    String context = u"accidental";

    if (item->harmonyType() == HarmonyType::STANDARD) {
        tpc2name(harmonyCtx.tpc, harmonyCtx.noteSpelling, harmonyCtx.noteCase, c, acc);
    } else if (item->harmonyType() == HarmonyType::NASHVILLE) {
        tpc2Function(harmonyCtx.tpc, key, acc, c);
    }

    if (acc.empty()) {
        return;
    }

    // Try to find token & execute renderlist
    ChordToken tok = chordList->token(acc, ChordTokenClass::ACCIDENTAL);
    if (tok.isValid()) {
        for (const RenderActionPtr& a : tok.renderList) {
            renderAction(item, ldata, a, harmonyCtx, ctx);
        }
        return;
    }

    // No valid token, find symbol

    // German spelling - use special symbol for accidental in TPC_B_B
    // to allow it to be rendered as either Bb or B
    if (harmonyCtx.tpc == Tpc::TPC_B_B && harmonyCtx.noteSpelling == NoteSpellingType::GERMAN) {
        context = u"german_B";
    }
    String lookup = context + acc;
    ChordSymbol cs = chordList->symbol(lookup);
    if (!cs.isValid()) {
        cs = chordList->symbol(acc);
    }
    String text = cs.isValid() ? cs.value : c;
    muse::draw::Font font = cs.isValid() ? ldata->fontList.value()[cs.fontIdx] : ldata->fontList.value().front();
    font.setPointSizeF(font.pointSizeF() * harmonyCtx.scale);

    TextSegment* ts = new TextSegment(text, font, harmonyCtx.x(), harmonyCtx.y(), harmonyCtx.hAlign);
    harmonyCtx.renderItemList.push_back(ts);
    harmonyCtx.movex(ts->width());
}

void HarmonyLayout::renderActionAlign(HarmonyRenderCtx& harmonyCtx)
{
    harmonyCtx.hAlign = false;
}

void HarmonyLayout::renderActionScale(const RenderActionScalePtr& a, HarmonyRenderCtx& harmonyCtx)
{
    harmonyCtx.scale *= a->scale();
}

void HarmonyLayout::renderActionParen(Harmony* item, const RenderActionParenPtr& a, HarmonyRenderCtx& harmonyCtx)
{
    if (harmonyCtx.usePersistentParens) {
        const auto& entries = item->internalParentheses()->items();
        for (size_t idx = harmonyCtx.internalParenCursor; idx < entries.size(); ++idx) {
            const InternalParenthesisSlot& slot = entries[idx];
            if (slot.paren && slot.section == harmonyCtx.chordIdx && slot.paren->direction() == a->direction()) {
                harmonyCtx.internalParenCursor = idx + 1;
                ChordSymbolParen* parenItem = new ChordSymbolParen(slot.paren, harmonyCtx.hAlign, harmonyCtx.x(), harmonyCtx.y(),
                                                                   /*owns*/ false);
                harmonyCtx.renderItemList.push_back(parenItem);
                return;
            }
        }
    }

    Parenthesis* p = Factory::createParenthesis(item);
    p->setDirection(a->direction());
    p->setColor(item->color());
    p->setFollowParentColor(true);
    p->setGenerated(true);
    p->styleChanged();

    ChordSymbolParen* parenItem = new ChordSymbolParen(p, harmonyCtx.hAlign, harmonyCtx.x(), harmonyCtx.y(), /*owns*/ true);
    harmonyCtx.renderItemList.push_back(parenItem);
}

void HarmonyLayout::kernCharacters(const Harmony* item, const String& text, HarmonyRenderCtx& harmonyCtx, const LayoutContext& ctx)
{
    if (harmonyCtx.renderItemList.empty()) {
        return;
    }
    // Character pair and distance to move the second
    // Blank strings will apply the kerning no matter the following character
    // TODO - move this information to the XML file
    static const std::map<std::pair<String, String>, double> KERNED_CHARACTERS {
        { { u"A", u"\uE870" }, -0.4 },  // dim
        { { u"A", u"\uE871" }, -0.3 },  // half-dim
        { { u"\uE873", u"\uE870" }, -0.4 }, // triangle - dim
        { { u"\uE873", u"\uE871" }, -0.3 }, // triangle - half-dim
        { { u"A", u"/" }, 0.1 },

        { { u"A", u"\uE18E" }, -0.15 },  // dim JAZZ
        { { u"A", u"\uE18F" }, -0.15 },  // half-dim JAZZ
        { { u"\uE18A", u"\uE18E" }, -0.15 },  // triangle - dim JAZZ
        { { u"\uE18A", u"\uE18F" }, -0.15 },  // triangle - half-dim JAZZ

        { { u"\u266D", u"" }, -0.15 },  // b JAZZ
        { { u"\u266E", u"" }, -0.15 },  // natural JAZZ
        { { u"\u266F", u"" }, -0.15 },  // # JAZZ
        { { u"\u1D12A", u"" }, -0.15 }, // ## JAZZ
        { { u"\u1D12B", u"" }, -0.15 }, // bb JAZZ
    };

    HarmonyRenderItem* prevSeg = harmonyCtx.renderItemList.back();
    TextSegment* ts = dynamic_cast<TextSegment*>(prevSeg);
    if (!ts) {
        return;
    }

    for (auto& kernInfo : KERNED_CHARACTERS) {
        const std::pair<String, String> kernPair = kernInfo.first;
        bool endChar = ts->text().endsWith(kernPair.first);
        bool startChar = text.startsWith(kernPair.second);
        // VERY DIRTY HACK ALERT
        // "Match any" should only be applied to the Jazz preset currently.
        // Remove the jazz condition when these kern values are moved to the XML files
        if (kernPair.second.isEmpty() && ctx.conf().styleV(Sid::chordStyle).value<ChordStylePreset>() != ChordStylePreset::JAZZ) {
            continue;
        }
        bool startMatchAny = kernPair.second.isEmpty();
        if ((endChar && startChar) || (endChar && startMatchAny)) {
            const FontMetrics fm = FontMetrics(item->font());
            const double scale = harmonyCtx.scale * item->mag();
            harmonyCtx.pos = harmonyCtx.pos + PointF(kernInfo.second, 0.0) * FontMetrics::capHeight(item->font()) * scale;
            break;
        }
    }
}

void HarmonyLayout::renderActionSet(Harmony* item, Harmony::LayoutData* ldata, const RenderActionSetPtr& a, HarmonyRenderCtx& harmonyCtx,
                                    const LayoutContext& ctx)
{
    const ChordList* chordList = item->score()->chordList();
    const ChordSymbol cs = chordList->symbol(a->text());
    const String text = cs.isValid() ? cs.value : a->text();
    muse::draw::Font font = cs.isValid() ? ldata->fontList.value()[cs.fontIdx] : ldata->fontList.value().front();
    font.setPointSizeF(font.pointSizeF() * harmonyCtx.scale);
    if (item->harmonyType() == HarmonyType::NASHVILLE) {
        double nmag = chordList->nominalMag();
        font.setPointSizeF(font.pointSizeF() * nmag);
    }

    kernCharacters(item, text, harmonyCtx, ctx);

    TextSegment* ts = new TextSegment(text, font, harmonyCtx.x(), harmonyCtx.y(), harmonyCtx.hAlign);
    harmonyCtx.movex(ts->width());

    if (a->renderText()) {
        harmonyCtx.renderItemList.push_back(ts);
        return;
    }

    delete ts;
}

void HarmonyLayout::renderActionMove(Harmony* item, const RenderActionMovePtr& a, HarmonyRenderCtx& harmonyCtx)
{
    const double scale = (a->scaled() ? harmonyCtx.scale : 1.0) * item->mag();
    harmonyCtx.pos = harmonyCtx.pos + a->vec() * FontMetrics::capHeight(item->font()) * scale;
}

void HarmonyLayout::renderActionMoveXHeight(Harmony* item, const RenderActionMoveXHeightPtr& a, HarmonyRenderCtx& harmonyCtx)
{
    const int direction = a->up() ? -1 : 1;
    const double scale = a->scaled() ? harmonyCtx.scale : 1.0;
    const FontMetrics fm = FontMetrics(item->font());
    harmonyCtx.movey(direction * fm.xHeight() * scale);
}
