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

#include "modularity/ioc.h"

#include "../../inotationconfiguration.h"
#include "../inotationview.h"
#include "../inotationviewinputcontroller.h"

namespace mu::notation {
class NotationViewController;

//! NOTE The input of the view itself: the scroll and the zoom by the wheel and the pinch, and the dragging of the canvas.
//! Works only through INotationView, so it doesn't depend on the platform of the view.
//! The plain view passes its events here. The scene uses the same controller for these gestures
class NotationViewInputController : public INotationViewInputController, public muse::Contextable
{
public:
    muse::GlobalInject<INotationConfiguration> configuration;

public:

    NotationViewInputController(INotationView* view, const muse::modularity::ContextPtr& iocCtx);
    ~NotationViewInputController() override;

    void init();
    void deinit();

    //! NOTE Scrolls the view by the wheel, or zooms it with Ctrl (e.g. the pinch of the touch pad)
    void wheelEvent(const WheelEvent& event) override;

    //! NOTE Scales the view by the pinch, within the possible zoom
    void pinchEvent(PinchEvent& event) override;

    //! NOTE The plain view: the pointer drags the canvas
    void mousePressEvent(const PointerEvent& event) override;
    void mouseMoveEvent(const PointerEvent& event) override;
    void mouseReleaseEvent(const PointerEvent& event) override;

    //! NOTE Moves the canvas so the logical point where the drag started stays under the pointer.
    //! The scene calls it when its own gesture is a canvas drag (the begin point is the scene's)
    void dragCanvas(const muse::PointF& logicalBeginPoint, const muse::PointF& currentViewPos) override;
    void endCanvasDrag() override;
    bool isCanvasDragged() const override;

private:
    INotationView* m_view = nullptr;

    bool m_isPointerPressed = false;
    bool m_isCanvasDragged = false;
    muse::PointF m_pressPosition;
    muse::PointF m_logicalPressPosition;
};
}
