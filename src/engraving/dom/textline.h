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

#ifndef MU_ENGRAVING_TEXTLINE_H
#define MU_ENGRAVING_TEXTLINE_H

#include "textlinebase.h"

namespace mu::engraving {
class Note;

//---------------------------------------------------------
//   @@ TextLineSegment
//---------------------------------------------------------

class TextLineSegment final : public TextLineBaseSegment
{
    OBJECT_ALLOCATOR(engraving, TextLineSegment)
    DECLARE_CLASSOF(ElementType::TEXTLINE_SEGMENT)

public:
    TextLineSegment(TextLine* sp, bool system=false);

    TextLineSegment* clone() const override { return new TextLineSegment(*this); }

    void initStyle();

    PropertyDelegate resolvePropertyDelegate(Pid) const override;

    bool autoplaceApplies() const override;

    TextLine* textLine() const { return toTextLine(spanner()); }
};

//---------------------------------------------------------
//   @@ TextLine
//---------------------------------------------------------

class TextLine final : public TextLineBase
{
    OBJECT_ALLOCATOR(engraving, TextLine)
    DECLARE_CLASSOF(ElementType::TEXTLINE)

public:
    TextLine(DummyParentOr<Note> parent, bool system=false);
    TextLine(const TextLine&);
    ~TextLine() {}

    void undoChangeProperty(Pid id, const PropertyValue&, PropertyFlags ps) override;

    TextLine* clone() const override { return new TextLine(*this); }
    void setOwnershipParent(DummyParentOr<Note> parent) { EngravingItem::setOwnershipParent(parent); }

    Anchor anchor() const override { return Anchor::SEGMENT; }

    void initStyle();

    LineSegment* createLineSegment() override;

    bool allowTimeAnchor() const override;

    PropertyValue propertyDefault(Pid) const override;
    bool setProperty(Pid id, const PropertyValue&) override;
    PropertyValue getProperty(Pid id) const override;

    void reset() override;

    PointF defaultPos() const override;

    bool autoplaceApplies() const override { return TextLineBase::autoplaceApplies() && !m_centerOnStaff; }

    bool centerOnStaff() const { return m_centerOnStaff; }
    bool setCenterOnStaff(bool v);

    bool canCenterOnStaff() const { return !systemFlag(); }

protected:
    Sid defaultPosSid() const override;

private:
    bool m_centerOnStaff = false; // When true, every segment is vertically centred on its staff and placement is ignored
};
} // namespace mu::engraving
#endif
