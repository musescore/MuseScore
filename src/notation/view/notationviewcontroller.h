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

#include "../inotationcommandscontroller.h"
#include "../inotationconfiguration.h"
#include "../inotationcontextconfiguration.h"
#include "../inotationviewcontroller.h"
#include "inotationscene.h"
#include "inotationview.h"
#include "viewtypes.h"

namespace mu::notation {
//! NOTE The zoom and the navigation of the view, and the commands of the view (INotationViewController).
//! Works only through INotationView, so it doesn't depend on the platform of the view.
//! The commands of the UI (the context menu of the selection, the search, the popups) go to the scene, if the view has it
class NotationViewController : public INotationViewController, public muse::Contextable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<INotationContextConfiguration> contextConfiguration = { this };
    muse::ContextInject<INotationCommandsController> commandsController = { this };

public:
    NotationViewController(INotationView* view, const muse::modularity::ContextPtr& iocCtx);

    //! NOTE Not readonly view receives the commands of the view (e.g. zoom)
    void init();
    void deinit();

    //! NOTE The scene of the view, nullptr if the view has no scene (e.g. the navigator): then the commands of the UI do nothing
    void setScene(INotationScene* scene);

    bool readonly() const;
    void setReadonly(bool readonly);

    void initZoom();
    void initCanvasPos();
    void updateZoomAfterSizeChange();

    //! NOTE Scrolls the view by the wheel, or zooms it with Ctrl (e.g. the pinch of the touch pad)
    void wheelEvent(const WheelEvent& event);

    //! NOTE Scales the view by the factor at the position of the view (e.g. pinch or wheel with Ctrl), within the possible zoom
    void scaleBy(double factor, const muse::PointF& viewPos);

    //! NOTE The type and the position (logical) of the element for the context menu of the selection
    engraving::ElementType selectionType() const;
    std::optional<muse::PointF> selectionElementPos() const;
    std::optional<muse::PointF> selectionElementViewPos() const;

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

    void openContextMenuOfSelection() override;

    void togglePopupForItemIfSupports(const engraving::EngravingItem* item) override;
    bool elementHasEditPopup(const engraving::EngravingItem* item) const override;

    void showSearch() override;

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

    INotationView* m_view = nullptr;
    INotationScene* m_scene = nullptr;
    std::vector<int> m_possibleZoomPercentages;
    bool m_readonly = false;
};
}
