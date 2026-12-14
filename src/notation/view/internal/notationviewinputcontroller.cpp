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
#include "notationviewinputcontroller.h"

#include <cmath>

#include "notationviewcontroller.h"

#include "log.h"

using namespace muse;
using namespace mu::notation;

static constexpr int PIXELS_STEPS_FACTOR = 5;
static constexpr double CANVAS_DRAG_THRESHOLD = 4;

NotationViewInputController::NotationViewInputController(INotationView* view, NotationViewController* viewController,
                                                         const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_view(view), m_viewController(viewController)
{
    IF_ASSERT_FAILED(m_view) {
        return;
    }
    IF_ASSERT_FAILED(m_viewController) {
        return;
    }
}

NotationViewInputController::~NotationViewInputController()
{
}

void NotationViewInputController::init()
{
}

void NotationViewInputController::deinit()
{
}

void NotationViewInputController::wheelEvent(const WheelEvent& event)
{
    const muse::Point pixelsScrolled = event.pixelDelta;
    const muse::Point stepsScrolled = event.angleDelta;
    const bool hasPixelsScrolled = pixelsScrolled.x() != 0 || pixelsScrolled.y() != 0;
    const bool hasStepsScrolled = stepsScrolled.x() != 0 || stepsScrolled.y() != 0;

    int dx = 0;
    int dy = 0;
    double stepsX = 0.0;
    double stepsY = 0.0;

    if (hasPixelsScrolled) {
        dx = pixelsScrolled.x();
        dy = pixelsScrolled.y();
        stepsX = dx / static_cast<double>(PIXELS_STEPS_FACTOR);
        stepsY = dy / static_cast<double>(PIXELS_STEPS_FACTOR);
    } else if (hasStepsScrolled) {
        const SizeF viewSize = m_view->viewSize();
        dx = (stepsScrolled.x() * std::max(2.0, viewSize.width() / 10.0)) / static_cast<double>(WheelEvent::DefaultDeltasPerStep);
        dy = (stepsScrolled.y() * std::max(2.0, viewSize.height() / 10.0)) / static_cast<double>(WheelEvent::DefaultDeltasPerStep);
        stepsX = static_cast<double>(stepsScrolled.x()) / static_cast<double>(WheelEvent::DefaultDeltasPerStep);
        stepsY = static_cast<double>(stepsScrolled.y()) / static_cast<double>(WheelEvent::DefaultDeltasPerStep);
    }

    const notation::KeyboardModifiers keyState = event.modifiers;

    // Windows touch pad pinches also execute this
    if (keyState & notation::ControlModifier) {
        IF_ASSERT_FAILED(m_viewController) {
            return;
        }

        const double zoomSpeed = std::pow(2.0, 1.0 / configuration()->mouseZoomPrecision());
        const double absSteps = std::sqrt(stepsX * stepsX + stepsY * stepsY) * (stepsY > -stepsX ? 1 : -1);
        m_viewController->scaleBy(std::pow(zoomSpeed, absSteps), event.position);
    } else {
        const double correction = 1.0 / m_view->currentScaling();
        if (keyState & notation::ShiftModifier) {
            const int distance = std::sqrt(dx * dx + dy * dy) * (dy > -dx ? 1 : -1);
            m_view->moveCanvasHorizontal(distance * correction);
        } else {
            m_view->moveCanvas(dx * correction, dy * correction);
        }
    }
}

void NotationViewInputController::pinchEvent(PinchEvent& event)
{
    if (event.type == PinchEvent::Type::Update) {
        IF_ASSERT_FAILED(m_viewController) {
            return;
        }
        m_viewController->scaleBy(event.scaleFactor, event.position);
    }

    event.accept();
}

void NotationViewInputController::mousePressEvent(const PointerEvent& event)
{
    m_isPointerPressed = true;
    m_isCanvasDragged = false;
    m_pressPosition = event.position;
    m_logicalPressPosition = m_view->toLogical(m_pressPosition);
}

void NotationViewInputController::mouseMoveEvent(const PointerEvent& event)
{
    if (!m_isPointerPressed) {
        return;
    }

    // The canvas is dragged only after a minimum of movement
    if (!m_isCanvasDragged && (event.position - m_pressPosition).manhattanLength() <= CANVAS_DRAG_THRESHOLD) {
        return;
    }

    dragCanvas(m_logicalPressPosition, event.position);
}

void NotationViewInputController::mouseReleaseEvent(const PointerEvent&)
{
    m_isPointerPressed = false;
    endCanvasDrag();
}

void NotationViewInputController::dragCanvas(const PointF& logicalBeginPoint, const PointF& currentViewPos)
{
    const PointF logicalDelta = m_view->toLogical(currentViewPos) - logicalBeginPoint;
    m_view->moveCanvas(logicalDelta.x(), logicalDelta.y());
    m_isCanvasDragged = true;
}

void NotationViewInputController::endCanvasDrag()
{
    m_isCanvasDragged = false;
}

bool NotationViewInputController::isCanvasDragged() const
{
    return m_isCanvasDragged;
}
