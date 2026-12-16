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

#include <gmock/gmock.h>

#include "notation/iexcerptnotation.h"

namespace mu::notation {
class ExcerptNotationMock : public IExcerptNotation
{
public:
    MOCK_METHOD(bool, isInited, (), (const, override));
    MOCK_METHOD(bool, isCustom, (), (const, override));
    MOCK_METHOD(bool, isEmpty, (), (const, override));

    MOCK_METHOD(muse::String, name, (), (const, override));
    MOCK_METHOD(void, setName, (const muse::String& name), (override));
    MOCK_METHOD(void, undoSetName, (const muse::String& name), (override));
    MOCK_METHOD(muse::async::Notification, nameChanged, (), (const, override));

    MOCK_METHOD(bool, hasFileName, (), (const, override));
    MOCK_METHOD(const muse::String&, fileName, (), (const, override));

    MOCK_METHOD(INotationPtr, notation, (), (override));
    MOCK_METHOD(IExcerptNotationPtr, clone, (), (const, override));
};
}
