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

#include <optional>
#include <vector>

#include "modularity/ioc.h"

#include "../../inotationconfiguration.h"
#include "../../inotationcontextconfiguration.h"
#include "../../inotationinteraction.h"
#include "../inotationviewcontroller.h"
#include "../inotationview.h"

namespace mu::notation {
//! NOTE The zoom and the navigation of the view.
//! Works only through INotationView, so it doesn't depend on the platform of the view.
//! The commands of the UI (the context menu of the selection, the search, the popups) go to the scene, if the view has it
class NotationViewController : public INotationViewController, public muse::Contextable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<INotationContextConfiguration> contextConfiguration = { this };

public:
    NotationViewController(INotationView* view, const muse::modularity::ContextPtr& iocCtx);

    void init();
    void deinit();

    void initZoom();
    void initCanvasPos();
    void updateZoomAfterSizeChange();

    //! NOTE Shows the requested element: the rect is shrunk to the element if it is larger than the view, then the canvas is moved
    void showItem(const INotationInteraction::ShowItemRequest& request);

    //! NOTE The type and the position (logical) of the element for the context menu of the selection
    engraving::ElementType selectionType() const override;
    std::optional<muse::PointF> selectionElementLogicPos() const override;
    std::optional<muse::PointF> selectionElementViewPos() const override;

    // INotationViewController
    void zoomIn() override;
    void zoomOut() override;
    void zoomToPageWidth() override;
    void zoomToWholePage() override;
    void zoomToTwoPages() override;
    void setZoom(int zoomPercentage) override;

    void setViewMode(ViewMode viewMode) override;

    void nextScreen() override;
    void previousScreen() override;
    void nextPage() override;
    void previousPage() override;
    void startOfScore() override;
    void endOfScore() override;

    bool adjustCanvasPosition(const muse::RectF& logicRect, bool adjustVertically) override;

    void redrawView() override;

private:
    INotationPtr notation() const;
    INotationStylePtr notationStyle() const;
    INotationInteractionPtr interaction() const;

    void doZoomToPageWidth();
    void doZoomToWholePage();
    void doZoomToTwoPages();
    size_t currentZoomIndex() const;
    int currentZoomPercentage() const;
    muse::PointF findZoomFocusPoint() const;
    void doSetZoom(int zoomPercentage, const muse::PointF& pos);
    double scalingFromZoomPercentage(int zoomPercentage) const;
    int zoomPercentageFromScaling(double scaling) const;
    void setScaling(double scaling, const muse::PointF& pos = muse::PointF(), bool overrideZoomType = true);

    void moveScreen(int direction);
    void movePage(int direction);

    muse::PointF alignToCurrentPageBorder(const muse::RectF& showRect, const muse::PointF& pos) const;

    INotationView* m_view = nullptr;
    std::vector<int> m_possibleZoomPercentages;
};
}
