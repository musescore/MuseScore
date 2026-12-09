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

#include "notationsceneview.h"

#include <QtMath>

using namespace mu::notation;
using namespace muse;
using namespace muse::draw;

NotationSceneView::NotationSceneView(QQuickPaintedItem* item, const muse::Contextable::GetContext& getContext)
    : NotationViewBase(getContext), m_item(item)
{
}

void NotationSceneView::scheduleRedraw(const muse::RectF& rect)
{
    if (!m_item) {
        return;
    }

    const muse::RectF redrawRect = correctDrawRect(rect);

    // Convert the floating-point rectangle to an integer QRect for the update() call,
    // ensuring that we cover the entire area of the original rect.
    const int left = floor(redrawRect.left());
    const int right = ceil(redrawRect.right());
    const int top = floor(redrawRect.top());
    const int bottom = ceil(redrawRect.bottom());
    const QRect updateRect(left, top, right - left, bottom - top);

    m_item->update(updateRect);
}

RectF NotationSceneView::correctDrawRect(const RectF& rect) const
{
    if (!rect.isValid() || rect.isNull()) {
        return RectF(0, 0, m_item->width(), m_item->height());
    }

    // Compensate for floating point precision issues resulting in occasional
    // thin unpainted lines at the edges of the update rectangle.
    return rect.padded(1);
}

Pixmap NotationSceneView::foregroundWallpaper() const
{
    return m_foregroundWallpaperLoader.pixmap(notationViewConfiguration()->foregroundWallpaperPath());
}
