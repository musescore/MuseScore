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

#include "draw/types/transform.h"

#include "notation/view/inotationviewstate.h"

namespace mu::notation {
class NotationViewStateMock : public INotationViewState
{
public:
    MOCK_METHOD(muse::Ret, read, (const engraving::MscReader&, const muse::io::path_t&), (override));
    MOCK_METHOD(muse::Ret, write, (engraving::MscWriter&, const muse::io::path_t&), (override));

    MOCK_METHOD(bool, isMatrixInited, (), (const, override));
    MOCK_METHOD(void, setMatrixInited, (bool), (override));

    MOCK_METHOD(const muse::draw::Transform&, matrix, (), (const, override));
    MOCK_METHOD((muse::async::Channel<muse::draw::Transform, const void*>), matrixChanged, (), (const, override));
    MOCK_METHOD(void, setMatrix, (const muse::draw::Transform&, const void*), (override));

    MOCK_METHOD(muse::ValCh<int>, zoomPercentage, (), (const, override));
    MOCK_METHOD(void, setZoomPercentage, (int), (override));

    MOCK_METHOD(muse::ValCh<ZoomType>, zoomType, (), (const, override));
    MOCK_METHOD(void, setZoomType, (ZoomType), (override));

    MOCK_METHOD(ViewMode, viewMode, (), (const, override));
    MOCK_METHOD(void, setViewMode, (const ViewMode&), (override));

    MOCK_METHOD(int, styleDialogLastPageIndex, (), (const, override));
    MOCK_METHOD(void, setStyleDialogLastPageIndex, (int), (override));
    MOCK_METHOD(int, styleDialogLastSubPageIndex, (), (const, override));
    MOCK_METHOD(void, setStyleDialogLastSubPageIndex, (int), (override));

    MOCK_METHOD(muse::async::Notification, stateChanged, (), (const, override));

    MOCK_METHOD(void, makeDefault, (), (override));
};
}
