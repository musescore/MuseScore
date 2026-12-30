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
#pragma once

#include <qqmlintegration.h>

#include "abstractstyledialogmodel.h"
#include "engraving/types/types.h"

namespace mu::notation {
class ParenthesesPageModel : public AbstractStyleDialogModel
{
    Q_OBJECT

    Q_PROPERTY(mu::notation::StyleItem * styleNotesAndRests READ styleNotesAndRests CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleAccidentals READ styleAccidentals CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleArticulations READ styleArticulations CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleDynamics READ styleDynamics CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleTempoAndExpression READ styleTempoAndExpression CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleLinesAndSlurs READ styleLinesAndSlurs CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleClefsSignaturesAndBarlines READ styleClefsSignaturesAndBarlines CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleChordSymbolsAndFretboards READ styleChordSymbolsAndFretboards CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * styleOther READ styleOther CONSTANT)

    Q_PROPERTY(mu::notation::StyleItem * internalPadding READ internalPadding CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * externalPadding READ externalPadding CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * verticalExtension READ verticalExtension CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * minHeight READ minHeight CONSTANT)

    Q_PROPERTY(mu::notation::StyleItem * midWidth READ midWidth CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * endWidth READ endWidth CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * curvature READ curvature CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * bracketLineWidth READ bracketLineWidth CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * bracketHookLen READ bracketHookLen CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * scaleWithHeight READ scaleWithHeight CONSTANT)

    Q_PROPERTY(mu::notation::StyleItem * accidentalUseSmufl READ accidentalUseSmufl CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * accidentalSmuflPadding READ accidentalSmuflPadding CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * timeSigUseSmufl READ timeSigUseSmufl CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * timeSigSmuflPadding READ timeSigSmuflPadding CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * chordSymbolUseSmufl READ chordSymbolUseSmufl CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * chordSymbolSmuflPadding READ chordSymbolSmuflPadding CONSTANT)

    Q_PROPERTY(mu::notation::StyleItem * smallParens READ smallParens CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * repeatAtSystemBreak READ repeatAtSystemBreak CONSTANT)

    QML_ELEMENT

public:
    enum Style {
        STYLE_PARENTHESIS = static_cast<int>(engraving::ParenthesisStyle::PARENTHESIS),
        STYLE_BRACKET = static_cast<int>(engraving::ParenthesisStyle::BRACKET),
    };
    Q_ENUM(Style)

    explicit ParenthesesPageModel(QObject* parent = nullptr);

    StyleItem* styleNotesAndRests() const;
    StyleItem* styleAccidentals() const;
    StyleItem* styleArticulations() const;
    StyleItem* styleDynamics() const;
    StyleItem* styleTempoAndExpression() const;
    StyleItem* styleLinesAndSlurs() const;
    StyleItem* styleClefsSignaturesAndBarlines() const;
    StyleItem* styleChordSymbolsAndFretboards() const;
    StyleItem* styleOther() const;

    StyleItem* internalPadding() const;
    StyleItem* externalPadding() const;
    StyleItem* verticalExtension() const;
    StyleItem* minHeight() const;

    StyleItem* midWidth() const;
    StyleItem* endWidth() const;
    StyleItem* curvature() const;
    StyleItem* bracketLineWidth() const;
    StyleItem* bracketHookLen() const;
    StyleItem* scaleWithHeight() const;

    StyleItem* accidentalUseSmufl() const;
    StyleItem* accidentalSmuflPadding() const;
    StyleItem* timeSigUseSmufl() const;
    StyleItem* timeSigSmuflPadding() const;
    StyleItem* chordSymbolUseSmufl() const;
    StyleItem* chordSymbolSmuflPadding() const;

    StyleItem* smallParens() const;
    StyleItem* repeatAtSystemBreak() const;

    Q_INVOKABLE void setAllCategoryStyles(int style);
    Q_INVOKABLE void resetAllCategoryStyles();
};
}
