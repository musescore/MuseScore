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

#include "inotationaccessibility.h"

#include "async/asyncable.h"
#include "types/string.h"

namespace mu::engraving {
class Score;
class Selection;
}

namespace mu::notation {
class IGetScore;
class Notation;
class NotationAccessibility : public INotationAccessibility, public muse::async::Asyncable
{
public:
    NotationAccessibility(const Notation* notation);

    muse::ValCh<std::string> accessibilityInfo() const override;

    void setMapToScreenFunc(const mu::engraving::AccessibleMapToScreenFunc& func) override;

    void setEnabled(bool enabled) override;

private:
    const engraving::Score* score() const;
    const engraving::Selection* selection() const;

    void updateAccessibilityInfo();

    void setAccessibilityInfo(const muse::String& info);

    muse::String rangeAccessibilityInfo() const;
    muse::String singleElementAccessibilityInfo() const;

    const IGetScore* m_getScore = nullptr;
    const Notation* m_notation = nullptr;
    muse::ValCh<std::string> m_accessibilityInfo;
};
}
