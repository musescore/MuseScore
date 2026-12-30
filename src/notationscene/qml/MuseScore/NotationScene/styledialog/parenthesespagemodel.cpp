/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#include "parenthesespagemodel.h"

using namespace mu::notation;

namespace {
const std::vector<StyleId> CATEGORY_STYLE_IDS {
    StyleId::parenthesisStyleNotesAndRests,
    StyleId::parenthesisStyleAccidentals,
    StyleId::parenthesisStyleArticulations,
    StyleId::parenthesisStyleDynamics,
    StyleId::parenthesisStyleTempoAndExpression,
    StyleId::parenthesisStyleLinesAndSlurs,
    StyleId::parenthesisStyleClefsSignaturesAndBarlines,
    StyleId::parenthesisStyleChordSymbolsAndFretboards,
    StyleId::parenthesisStyleOther,
};

std::set<StyleId> allParenthesesPageStyleIds()
{
    std::set<StyleId> ids(CATEGORY_STYLE_IDS.cbegin(), CATEGORY_STYLE_IDS.cend());
    ids.insert({
            StyleId::parenthesisInternalPadding,
            StyleId::parenthesisExternalPadding,
            StyleId::parenthesisVerticalExtension,
            StyleId::parenthesisMinHeight,

            StyleId::parenthesisMidWidth,
            StyleId::parenthesisEndWidth,
            StyleId::parenthesisCurvature,
            StyleId::parenthesisBracketLineWidth,
            StyleId::parenthesisBracketHookLen,
            StyleId::parenthesisScaleWithHeight,

            StyleId::parenthesisAccidentalUseSmuflSym,
            StyleId::bracketedAccidentalPadding,
            StyleId::parenthesisTimeSigUseSmuflSym,
            StyleId::parenthesisTimeSigSmuflPadding,
            StyleId::harmonyParenUseSmuflSym,
            StyleId::harmonyParenSmuflPadding,

            StyleId::smallParens,
            StyleId::parenthesisRepeatAtSystemBreak,
        });
    return ids;
}
} // namespace

ParenthesesPageModel::ParenthesesPageModel(QObject* parent)
    : AbstractStyleDialogModel(parent, allParenthesesPageStyleIds())
{
}

StyleItem* ParenthesesPageModel::styleNotesAndRests() const
{
    return styleItem(StyleId::parenthesisStyleNotesAndRests);
}

StyleItem* ParenthesesPageModel::styleAccidentals() const
{
    return styleItem(StyleId::parenthesisStyleAccidentals);
}

StyleItem* ParenthesesPageModel::styleArticulations() const
{
    return styleItem(StyleId::parenthesisStyleArticulations);
}

StyleItem* ParenthesesPageModel::styleDynamics() const
{
    return styleItem(StyleId::parenthesisStyleDynamics);
}

StyleItem* ParenthesesPageModel::styleTempoAndExpression() const
{
    return styleItem(StyleId::parenthesisStyleTempoAndExpression);
}

StyleItem* ParenthesesPageModel::styleLinesAndSlurs() const
{
    return styleItem(StyleId::parenthesisStyleLinesAndSlurs);
}

StyleItem* ParenthesesPageModel::styleClefsSignaturesAndBarlines() const
{
    return styleItem(StyleId::parenthesisStyleClefsSignaturesAndBarlines);
}

StyleItem* ParenthesesPageModel::styleChordSymbolsAndFretboards() const
{
    return styleItem(StyleId::parenthesisStyleChordSymbolsAndFretboards);
}

StyleItem* ParenthesesPageModel::styleOther() const
{
    return styleItem(StyleId::parenthesisStyleOther);
}

StyleItem* ParenthesesPageModel::internalPadding() const
{
    return styleItem(StyleId::parenthesisInternalPadding);
}

StyleItem* ParenthesesPageModel::externalPadding() const
{
    return styleItem(StyleId::parenthesisExternalPadding);
}

StyleItem* ParenthesesPageModel::verticalExtension() const
{
    return styleItem(StyleId::parenthesisVerticalExtension);
}

StyleItem* ParenthesesPageModel::minHeight() const
{
    return styleItem(StyleId::parenthesisMinHeight);
}

StyleItem* ParenthesesPageModel::midWidth() const
{
    return styleItem(StyleId::parenthesisMidWidth);
}

StyleItem* ParenthesesPageModel::endWidth() const
{
    return styleItem(StyleId::parenthesisEndWidth);
}

StyleItem* ParenthesesPageModel::curvature() const
{
    return styleItem(StyleId::parenthesisCurvature);
}

StyleItem* ParenthesesPageModel::bracketLineWidth() const
{
    return styleItem(StyleId::parenthesisBracketLineWidth);
}

StyleItem* ParenthesesPageModel::bracketHookLen() const
{
    return styleItem(StyleId::parenthesisBracketHookLen);
}

StyleItem* ParenthesesPageModel::scaleWithHeight() const
{
    return styleItem(StyleId::parenthesisScaleWithHeight);
}

StyleItem* ParenthesesPageModel::accidentalUseSmufl() const
{
    return styleItem(StyleId::parenthesisAccidentalUseSmuflSym);
}

StyleItem* ParenthesesPageModel::accidentalSmuflPadding() const
{
    return styleItem(StyleId::bracketedAccidentalPadding);
}

StyleItem* ParenthesesPageModel::timeSigUseSmufl() const
{
    return styleItem(StyleId::parenthesisTimeSigUseSmuflSym);
}

StyleItem* ParenthesesPageModel::timeSigSmuflPadding() const
{
    return styleItem(StyleId::parenthesisTimeSigSmuflPadding);
}

StyleItem* ParenthesesPageModel::chordSymbolUseSmufl() const
{
    return styleItem(StyleId::harmonyParenUseSmuflSym);
}

StyleItem* ParenthesesPageModel::chordSymbolSmuflPadding() const
{
    return styleItem(StyleId::harmonyParenSmuflPadding);
}

StyleItem* ParenthesesPageModel::smallParens() const
{
    return styleItem(StyleId::smallParens);
}

StyleItem* ParenthesesPageModel::repeatAtSystemBreak() const
{
    return styleItem(StyleId::parenthesisRepeatAtSystemBreak);
}

void ParenthesesPageModel::setAllCategoryStyles(int style)
{
    for (StyleId id : CATEGORY_STYLE_IDS) {
        StyleItem* item = styleItem(id);
        if (item && item->value().toInt() != style) {
            item->modifyValue(style);
        }
    }
}

void ParenthesesPageModel::resetAllCategoryStyles()
{
    if (currentNotationStyle()) {
        currentNotationStyle()->resetStyleValues(CATEGORY_STYLE_IDS);
    }
}
