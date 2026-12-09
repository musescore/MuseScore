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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include "draw/types/geometry.h"
#include "draw/types/transform.h"

namespace mu::notation {
//! NOTE Follows the view without extending it (the scene is the client of its view).
//! The view calls it at the moments of its own work: the notation, the matrix, the canvas
class INotationViewClient
{
public:
    virtual ~INotationViewClient() = default;

    virtual void onNotationSet() {}
    virtual void onNotationSubscribed() {}
    virtual void onNotationUnsubscribing() {}
    virtual void onNotationChanged(const muse::RectF& logicRect) { (void)logicRect; }
    virtual void onScoreChanged() {}

    virtual void onMatrixChanged(const muse::draw::Transform& oldMatrix, const muse::draw::Transform& newMatrix, bool overrideZoomType)
    {
        (void)oldMatrix;
        (void)newMatrix;
        (void)overrideZoomType;
    }

    virtual void onCanvasMoved() {}
    virtual void onBeforeScaling() {}
    virtual void onBeforeResetMatrix() {}

    //! NOTE The width of the panel over the left side of the view in the continuous view, the area under it is not visible
    virtual double continuousPanelWidth() { return 0.0; }
};
}
