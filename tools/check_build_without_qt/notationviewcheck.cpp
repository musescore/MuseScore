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
//! NOTE Checks that the view and the base scene of the notation are linked and work without Qt:
//! the geometry and the matrix of the view, the scene keeps the view, the popups

#include <cmath>
#include <iostream>

#include "modularity/ioc.h"

#include "notation/view/notationscenebase.h"
#include "notation/view/notationviewbase.h"

using namespace muse;
using namespace mu::notation;

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FAILED: " << what << std::endl;
        ++failures;
    }
}

bool equal(double a, double b)
{
    return std::abs(a - b) < 1e-9;
}

class CheckScene : public NotationSceneBase
{
public:
    using NotationSceneBase::NotationSceneBase;

    int openedPopups = 0;
    int closedPopups = 0;

protected:
    void openElementPopup(ElementPopupType) override { ++openedPopups; }
    void closeElementPopup() override { ++closedPopups; }
};
}

int main()
{
    auto ctx = std::make_shared<modularity::Context>(1);

    // The view of the notation, without the scene
    NotationViewBase view(ctx);
    view.setViewSize(SizeF(800, 600));
    view.setMatrix(draw::Transform().scale(2.0, 2.0));
    check(equal(view.currentScaling(), 2.0), "the scaling of the view");

    // The scene keeps the view, it does not extend it
    CheckScene scene(ctx);
    auto* sceneView = new NotationViewBase(ctx);
    scene.setView(sceneView);

    sceneView->setViewSize(SizeF(800, 600));
    check(equal(sceneView->viewWidth(), 800) && equal(sceneView->viewHeight(), 600), "the size of the view");
    check(scene.view() == sceneView, "the scene gives its view");

    sceneView->setMatrix(draw::Transform().scale(2.0, 2.0));
    check(equal(sceneView->currentScaling(), 2.0), "the scaling of the matrix");

    const PointF logical = sceneView->toLogical(PointF(100, 50));
    check(equal(logical.x(), 50) && equal(logical.y(), 25), "the view to the logical coordinates");
    check(sceneView->fromLogical(logical) == PointF(100, 50), "the logical to the view coordinates");

    check(!sceneView->moveCanvas(10, 10), "the canvas is not moved without the notation");

    scene.showElementPopup(mu::engraving::ElementType::DYNAMIC);
    scene.showElementPopup(mu::engraving::ElementType::DYNAMIC);
    scene.hideElementPopup();
    check(scene.openedPopups == 1 && scene.closedPopups == 1, "the popup is opened once and closed");

    check(!scene.nextAdvanceTime().has_value(), "the scene doesn't need the time without the playback");

    modularity::removeIoC(ctx);

    if (failures > 0) {
        std::cerr << failures << " checks failed" << std::endl;
        return 1;
    }

    std::cout << "The view and the base scene of the notation work without Qt" << std::endl;
    return 0;
}
