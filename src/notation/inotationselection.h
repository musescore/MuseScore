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

#include <vector>

#include "types/bytearray.h"
#include "types/ret.h"

#include "inotationselectionrange.h"

namespace mu::engraving {
class EngravingItem;
class MeasureBase;
class Note;
class Page;
class Parenthesis;
class System;
enum class SelState : char;
}

namespace mu::notation {
using SelectionState = mu::engraving::SelState;

enum class NoteFilter : unsigned char
{
    All,
    WithTie,
    WithSlur
};

class INotationSelection
{
public:
    virtual ~INotationSelection() = default;

    virtual bool isNone() const = 0;
    virtual bool isSingle() const = 0;
    virtual bool isRange() const = 0;
    virtual SelectionState state() const = 0;

    virtual muse::Ret canCopy() const = 0;
    virtual muse::ByteArray mimeData() const = 0;
    virtual muse::String mimeType() const = 0;

    virtual engraving::EngravingItem* element() const = 0;
    virtual const std::vector<engraving::EngravingItem*>& elements() const = 0;

    virtual std::vector<engraving::Note*> notes(NoteFilter filter = NoteFilter::All) const = 0;

    virtual muse::RectF canvasBoundingRect() const = 0;

    virtual INotationSelectionRangePtr range() const = 0;

    virtual engraving::EngravingItem* lastElementHit() const = 0;

    virtual mu::engraving::MeasureBase* startMeasureBase() const = 0;
    virtual mu::engraving::MeasureBase* endMeasureBase() const = 0;
    virtual std::vector<mu::engraving::MeasureBase*> measureBasesInSelection() const = 0;
    virtual std::vector<mu::engraving::System*> selectedSystems() const = 0;
    virtual std::vector<mu::engraving::Page*> pagesContainingSelection() const = 0;

    virtual bool elementsSelected(const mu::engraving::ElementTypeSet& types) const = 0;
    virtual bool isOnSharedStave() const = 0;

    virtual bool hasIsolatedParentheses() const = 0;
    virtual bool isParenthesisIsolated(const mu::engraving::Parenthesis* paren) const = 0;
    virtual void setParenthesisIsolated(const mu::engraving::Parenthesis* paren, bool isolated = true) = 0;
    virtual void clearParenthesisIsolation() = 0;
};

using INotationSelectionPtr = std::shared_ptr<INotationSelection>;
}
