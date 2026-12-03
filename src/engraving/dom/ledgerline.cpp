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

#include "ledgerline.h"

#include "chord.h"
#include "staff.h"
#include "stafftype.h"

#include "log.h"

using namespace mu;

namespace mu::engraving {
//---------------------------------------------------------
//   LedgerLine
//---------------------------------------------------------

LedgerLine::LedgerLine(DummyParentOr<EngravingItem> s)
    : EngravingItem(ElementType::LEDGER_LINE, s, ElementFlag::ON_STAFF)
{
    setSelectable(false);
    m_len        = 0.;
}

LedgerLine::~LedgerLine()
{
}

Color LedgerLine::color() const
{
    const Staff* st = staff();
    const StaffType* stt = st ? st->staffType(tick()) : nullptr;
    return stt ? stt->color() : EngravingItem::color();
}

//---------------------------------------------------------
//   spatiumChanged
//---------------------------------------------------------

void LedgerLine::spatiumChanged(double oldValue, double newValue)
{
    m_len   = (m_len / oldValue) * newValue;
}
}
