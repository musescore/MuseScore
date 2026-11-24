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

#include "stafftextbase.h"

namespace mu::engraving {
class StaveSharingLabel final : public StaffTextBase
{
    OBJECT_ALLOCATOR(engraving, StaveSharingLabel)
    DECLARE_CLASSOF(ElementType::STAVE_SHARING_LABEL)

public:
    StaveSharingLabel(DummyParentOr<Segment> parent, TextStyleType tid = TextStyleType::STAVE_SHARING);

    bool isEditAllowed(EditData&) const override { return false; }

    StaveSharingLabel* clone() const override { return new StaveSharingLabel(*this); }

    // Names who plays in the other voice of a shared stave while a unison label applies
    bool isNonUnison() const { return m_nonUnison; }
    void setNonUnison(bool v) { m_nonUnison = v; }

private:
    bool m_nonUnison = false;
};
} // namespace mu::engraving
