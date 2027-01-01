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

#include "../inotation.h"

namespace muse::draw {
class Painter;
}

namespace mu::engraving {
class Page;
}

namespace mu::notation {
//! NOTE The view of the notation: the score on the screen, its matrix (the zoom, the scrolling) and its painting.
//! The coordinates are the pixels of the view with the origin at the top left corner,
//! the logical coordinates are the coordinates of the score.
//! The controller of the zoom and the navigation works only through it
class INotationViewController;
class INotationView
{
public:
    virtual ~INotationView() = default;

    virtual INotationPtr notation() const = 0;
    virtual muse::async::Notification notationChanged() const = 0;

    virtual std::shared_ptr<INotationViewController> controller() const = 0;

    virtual void setViewSize(const muse::SizeF& size) = 0;
    virtual muse::SizeF viewSize() const = 0;

    virtual muse::PointF viewportTopLeft() const = 0;
    virtual muse::RectF notationContentRect() const = 0;

    virtual muse::PointF toLogical(const muse::PointF& point) const = 0;
    virtual muse::PointF fromLogical(const muse::PointF& point) const = 0;
    virtual muse::RectF fromLogical(const muse::RectF& rect) const = 0;

    virtual double currentScaling() const = 0;
    //! NOTE The scaling at which the score has its physical size on the screen of the view, i.e. the zoom is 100%
    virtual double physicalSizeScaling() const = 0;
    virtual int zoomPercentage() const = 0;
    virtual void setScaling(double scaling, const muse::PointF& pos, bool overrideZoomType = true) = 0;
    //! NOTE Scales the view by the factor at the position of the view (e.g. pinch or wheel with Ctrl), within the possible zoom
    virtual void scaleBy(double factor, const muse::PointF& viewPos) = 0;

    //! NOTE Returns true if the canvas has been moved
    virtual bool moveCanvas(double dx, double dy) = 0;
    virtual void moveCanvasHorizontal(double dx) = 0;
    virtual void moveCanvasVertical(double dy) = 0;
    //! NOTE Moves the canvas to the logical position, returns true if the matrix is changed
    virtual bool moveCanvasToPosition(const muse::PointF& logicPos) = 0;

    virtual muse::RectF viewport() const = 0;

    //! NOTE The width of the left side covered by the scene (e.g. the continuous panel), in the logical coordinates
    virtual double leftInset() const = 0;

    //! NOTE The page at the logical point, cached until the notation is changed
    virtual const engraving::Page* pageByPoint(const muse::PointF& point) const = 0;

    //! NOTE Paints the view in its matrix, the painter is in the coordinates of the view
    virtual void paintView(muse::draw::Painter* painter, const muse::RectF& viewRect) = 0;
    virtual void scheduleRedraw(const muse::RectF& viewRect = muse::RectF()) = 0;
};
}
