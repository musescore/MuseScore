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

#include "notation/view/inotationview.h"

namespace mu::notation {
class NotationViewMock : public INotationView
{
public:
    MOCK_METHOD(INotationPtr, notation, (), (const, override));
    MOCK_METHOD(muse::async::Notification, notationChanged, (), (const, override));

    MOCK_METHOD(std::shared_ptr<INotationViewController>, controller, (), (const, override));

    MOCK_METHOD(muse::SizeF, viewSize, (), (const, override));
    MOCK_METHOD(void, setViewSize, (const muse::SizeF&), (override));

    MOCK_METHOD(muse::PointF, viewportTopLeft, (), (const, override));
    MOCK_METHOD(muse::RectF, notationContentRect, (), (const, override));

    MOCK_METHOD(muse::PointF, toLogical, (const muse::PointF&), (const, override));
    MOCK_METHOD(muse::PointF, fromLogical, (const muse::PointF&), (const, override));
    MOCK_METHOD(muse::RectF, fromLogical, (const muse::RectF&), (const, override));

    MOCK_METHOD(double, currentScaling, (), (const, override));
    MOCK_METHOD(double, physicalSizeScaling, (), (const, override));
    MOCK_METHOD(int, zoomPercentage, (), (const, override));
    MOCK_METHOD(void, setScaling, (double, const muse::PointF&, bool), (override));
    MOCK_METHOD(void, scaleBy, (double, const muse::PointF&), (override));

    MOCK_METHOD(bool, moveCanvas, (double, double), (override));
    MOCK_METHOD(void, moveCanvasHorizontal, (double), (override));
    MOCK_METHOD(void, moveCanvasVertical, (double), (override));
    MOCK_METHOD(bool, moveCanvasToPosition, (const muse::PointF&), (override));

    MOCK_METHOD(muse::RectF, viewport, (), (const, override));
    MOCK_METHOD(double, leftInset, (), (const, override));
    MOCK_METHOD(const mu::engraving::Page*, pageByPoint, (const muse::PointF&), (const, override));

    MOCK_METHOD(void, paintView, (muse::draw::Painter*, const muse::RectF&), (override));
    MOCK_METHOD(void, scheduleRedraw, (const muse::RectF&), (override));
};
}
