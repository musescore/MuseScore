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

#include "async/notification.h"
#include "draw/types/geometry.h"
#include "engraving/types/types.h"

#include "../inotation.h"
#include "elementpopuptypes.h"
#include "outgoingdrag.h"
#include "viewcursor.h"

namespace mu::notation {
//! NOTE The view of the notation, as the controllers of the zoom and the input see it.
//! The coordinates are the pixels of the view with the origin at the top left corner,
//! the logical coordinates are the coordinates of the score
class INotationView
{
public:
    virtual ~INotationView() = default;

    virtual INotationPtr notation() const = 0;
    virtual muse::async::Notification notationChanged() const = 0;

    virtual double viewWidth() const = 0;
    virtual double viewHeight() const = 0;

    virtual muse::PointF viewportTopLeft() const = 0;
    virtual muse::RectF notationContentRect() const = 0;

    virtual muse::PointF toLogical(const muse::PointF& point) const = 0;
    virtual muse::PointF fromLogical(const muse::PointF& point) const = 0;
    virtual muse::RectF fromLogical(const muse::RectF& rect) const = 0;

    virtual double currentScaling() const = 0;
    virtual void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) = 0;

    //! NOTE Returns true if the canvas has been moved
    virtual bool moveCanvas(double dx, double dy) = 0;
    virtual void moveCanvasHorizontal(double dx) = 0;
    virtual void moveCanvasVertical(double dy) = 0;

    virtual void scheduleRedraw(const muse::RectF& viewRect = muse::RectF()) = 0;

    virtual void setViewCursor(ViewCursor cursor) = 0;

    virtual void startOutgoingDrag(const OutgoingDrag& drag, const muse::PointF& hotSpot) = 0;
    virtual bool isOutgoingDragStarted() const = 0;
    virtual void endOutgoingDrag() = 0;

    virtual void showContextMenu(engraving::ElementType elementType, const muse::PointF& viewPos) = 0;
    virtual void hideContextMenu() = 0;

    virtual void showSearch() = 0;

    virtual void showElementPopup(engraving::ElementType elementType) = 0;
    //! NOTE Hides the open popup if it has the type, or any open popup if the type is Undefined
    virtual void hideElementPopup(ElementPopupType popupType = ElementPopupType::Undefined) = 0;
    virtual void toggleElementPopup(engraving::ElementType elementType) = 0;
    virtual bool isElementPopupOpen(ElementPopupType popupType) const = 0;
};
}
