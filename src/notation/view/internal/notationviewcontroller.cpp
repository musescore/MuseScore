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
#include "notationviewcontroller.h"

#include <algorithm>
#include <cmath>

#include "global/realfn.h"

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/page.h"

#include "../../inotationelements.h"
#include "../../inotationinteraction.h"
#include "../../inotationpainting.h"
#include "../../inotationselection.h"
#include "../../inotationstyle.h"
#include "../inotationviewstate.h"

#include "log.h"

using namespace muse;
using namespace mu::notation;
using namespace mu::engraving;

static constexpr double SCROLL_STEP = 0.8;
static constexpr double NOTATION_SCREEN_PADDING = 25.0;

NotationViewController::NotationViewController(INotationView* view, const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_view(view)
{
}

void NotationViewController::init()
{
    m_possibleZoomPercentages = configuration()->possibleZoomPercentageList();
}

void NotationViewController::deinit()
{
}

INotationPtr NotationViewController::notation() const
{
    return m_view->notation();
}

INotationStylePtr NotationViewController::notationStyle() const
{
    return notation() ? notation()->style() : nullptr;
}

INotationInteractionPtr NotationViewController::interaction() const
{
    return notation() ? notation()->interaction() : nullptr;
}

void NotationViewController::initZoom()
{
    IF_ASSERT_FAILED(notation()) {
        return;
    }

    ZoomType defaultZoomType = configuration()->defaultZoomType();

    notation()->viewState()->setZoomType(defaultZoomType);

    switch (defaultZoomType) {
    case ZoomType::Percentage:
        doSetZoom(configuration()->defaultZoom(), {});
        break;
    case ZoomType::PageWidth:
        doZoomToPageWidth();
        break;
    case ZoomType::WholePage:
        doZoomToWholePage();
        break;
    case ZoomType::TwoPages:
        doZoomToTwoPages();
        break;
    }

    notation()->viewState()->setMatrixInited(true);
}

void NotationViewController::initCanvasPos()
{
    RectF notationContentRect = m_view->notationContentRect();
    double totalScoreWidth = notationContentRect.width();
    double totalScoreHeight = notationContentRect.height();

    double curScaling = m_view->currentScaling();
    const SizeF viewSize = m_view->viewSize();
    double viewWidth = viewSize.width() / curScaling;
    double viewHeight = viewSize.height() / curScaling;

    const double canvasMargin = MScore::horizontalPageGapOdd;

    bool centerHorizontally = totalScoreWidth < viewWidth - 2 * canvasMargin;
    bool centerVertically = totalScoreHeight < viewHeight - 2 * canvasMargin;

    double xMove = centerHorizontally ? 0.5 * (viewWidth - totalScoreWidth) : canvasMargin;
    double yMove = centerVertically ? 0.5 * (viewHeight - totalScoreHeight) : canvasMargin;

    m_view->moveCanvas(xMove, yMove);
}

void NotationViewController::showItem(const INotationInteraction::ShowItemRequest& request)
{
    IF_ASSERT_FAILED(request.item) {
        return;
    }

    const RectF viewRect = m_view->viewport();

    RectF showRect = request.showRect;
    const RectF itemBoundingRect = request.item->canvasBoundingRect();

    if (viewRect.width() < showRect.width()) {
        showRect.setLeft(itemBoundingRect.x());
        showRect.setWidth(itemBoundingRect.width());
    }

    if (viewRect.height() < showRect.height()) {
        showRect.setTop(itemBoundingRect.y());
        showRect.setHeight(itemBoundingRect.height());
    }

    adjustCanvasPosition(showRect, true);
}

bool NotationViewController::adjustCanvasPosition(const RectF& logicRect, bool adjustVertically)
{
    TRACEFUNC;

    if (!notation() || !notationStyle()) {
        return false;
    }

    RectF viewRect = m_view->viewport();
    PointF pos = viewRect.topLeft();

    // The left side covered by the scene (e.g. the continuous panel) is not visible
    const double panelWidth = m_view->leftInset();
    viewRect.adjust(panelWidth, 0, 0, 0);

    const double viewArea = viewRect.width() * viewRect.height();
    const double logicRectArea = logicRect.width() * logicRect.height();

    if (viewArea < logicRectArea) {
        return false;
    }

    if (viewRect.contains(logicRect)) {
        return false;
    }

    constexpr int BORDER_SPACING_RATIO = 3;

    const double spatium = notationStyle()->styleValue(StyleId::spatium).toDouble();
    const double border = spatium * BORDER_SPACING_RATIO;
    double scale = m_view->currentScaling();
    if (muse::RealIsNull(scale)) {
        scale = 1;
    }

    const PointF oldPos = pos;

    const RectF& showRect = logicRect;
    const SizeF viewSize = m_view->viewSize();

    if (showRect.left() < viewRect.left()) {
        pos.setX(showRect.left() - border - panelWidth);
    } else if (showRect.left() > viewRect.right()) {
        pos.setX(showRect.right() - viewSize.width() / scale + border);
    } else if (viewRect.width() >= showRect.width() && showRect.right() > viewRect.right()) {
        pos.setX(showRect.left() - border - panelWidth);
    }

    if (adjustVertically) {
        if (showRect.top() < viewRect.top() && showRect.bottom() < viewRect.bottom()) {
            pos.setY(showRect.top() - border);
        } else if (showRect.top() > viewRect.bottom()) {
            pos.setY(showRect.bottom() - viewSize.height() / scale + border);
        } else if (viewRect.height() >= showRect.height() && showRect.bottom() > viewRect.bottom()) {
            pos.setY(showRect.top() - border);
        }
    }

    pos = alignToCurrentPageBorder(showRect, pos);

    if (pos == oldPos) {
        return false;
    }

    return m_view->moveCanvasToPosition(pos);
}

PointF NotationViewController::alignToCurrentPageBorder(const RectF& showRect, const PointF& pos) const
{
    TRACEFUNC;

    PointF result = pos;
    const Page* page = m_view->pageByPoint(showRect.topLeft());
    if (!page) {
        return result;
    }

    const RectF viewRect = m_view->viewport();

    if (result.x() < page->x() || viewRect.width() >= page->width()) {
        result.setX(page->x());
    } else if (viewRect.width() < page->width() && viewRect.width() + pos.x() > page->width() + page->x()) {
        result.setX((page->width() + page->x()) - viewRect.width());
    }
    if (result.y() < page->y() || viewRect.height() >= page->height()) {
        result.setY(page->y());
    } else if (viewRect.height() < page->height() && viewRect.height() + pos.y() > page->height() + page->y()) {
        result.setY((page->height() + page->y()) - viewRect.height());
    }

    return result;
}

void NotationViewController::updateZoomAfterSizeChange()
{
    IF_ASSERT_FAILED(notation()) {
        return;
    }

    switch (notation()->viewState()->zoomType().val) {
    case ZoomType::Percentage:
        break;
    case ZoomType::PageWidth:
        doZoomToPageWidth();
        break;
    case ZoomType::WholePage:
        doZoomToWholePage();
        break;
    case ZoomType::TwoPages:
        doZoomToTwoPages();
        break;
    }
}

void NotationViewController::zoomIn()
{
    size_t maxIndex = m_possibleZoomPercentages.size() > 0 ? m_possibleZoomPercentages.size() - 1 : 0;
    size_t currentIndex = std::min(currentZoomIndex() + 1, maxIndex);
    int zoom = m_possibleZoomPercentages[currentIndex];
    doSetZoom(zoom, findZoomFocusPoint());
}

void NotationViewController::zoomOut()
{
    size_t minIndex = currentZoomIndex() > 0 ? currentZoomIndex() - 1 : 0;
    size_t currentIndex = std::max(minIndex, static_cast<size_t>(0));
    int zoom = m_possibleZoomPercentages[currentIndex];
    doSetZoom(zoom, findZoomFocusPoint());
}

PointF NotationViewController::findZoomFocusPoint() const
{
    double resultX = 0.0;
    double resultY = 0.0;

    INotationSelectionPtr selection = interaction()->selection();
    const SizeF viewSize = m_view->viewSize();

    if (selection->isNone()) {
        // No selection: zoom at the center of the view
        resultX = viewSize.width() / 2.0;
        resultY = viewSize.height() / 2.0;
    } else {
        // Selection: zoom at the center of the selection
        PointF result = m_view->fromLogical(selection->canvasBoundingRect().center());
        resultX = result.x();
        resultY = result.y();
    }

    return PointF(std::clamp(resultX, 0.0, viewSize.width()),
                  std::clamp(resultY, 0.0, viewSize.height()));
}

void NotationViewController::zoomToPageWidth()
{
    IF_ASSERT_FAILED(notation()) {
        return;
    }

    notation()->viewState()->setZoomType(ZoomType::PageWidth);
    doZoomToPageWidth();
}

void NotationViewController::doZoomToPageWidth()
{
    if (!notationStyle()) {
        return;
    }

    const SizeF viewSize = m_view->viewSize();

    double pageWidth = notationStyle()->styleValue(Sid::pageWidth).toDouble() * engraving::DPI
                       + 2 * MScore::horizontalPageGapOdd;
    double viewWidth = viewSize.width();

    double scale = viewWidth / pageWidth;
    setScaling(scale, PointF(), false);
}

void NotationViewController::zoomToWholePage()
{
    IF_ASSERT_FAILED(notation()) {
        return;
    }

    notation()->viewState()->setZoomType(ZoomType::WholePage);
    doZoomToWholePage();
}

void NotationViewController::doZoomToWholePage()
{
    if (!notationStyle()) {
        return;
    }

    double pageWidth = notationStyle()->styleValue(Sid::pageWidth).toDouble() * engraving::DPI
                       + 2 * MScore::horizontalPageGapOdd;
    double pageHeight = notationStyle()->styleValue(Sid::pageHeight).toDouble() * engraving::DPI
                        + 2 * MScore::horizontalPageGapOdd;

    const SizeF viewSize = m_view->viewSize();

    double pageWidthScale = viewSize.width() / pageWidth;
    double pageHeightScale = viewSize.height() / pageHeight;

    double scale = std::min(pageWidthScale, pageHeightScale);
    setScaling(scale, PointF(), false);
}

void NotationViewController::zoomToTwoPages()
{
    IF_ASSERT_FAILED(notation()) {
        return;
    }

    notation()->viewState()->setZoomType(ZoomType::TwoPages);
    doZoomToTwoPages();
}

void NotationViewController::doZoomToTwoPages()
{
    if (!notationStyle()) {
        return;
    }

    const SizeF viewSize = m_view->viewSize();
    double viewWidth = viewSize.width();
    double viewHeight = viewSize.height();
    double pageWidth = notationStyle()->styleValue(Sid::pageWidth).toDouble() * engraving::DPI
                       + 2 * MScore::horizontalPageGapOdd;
    double pageHeight = notationStyle()->styleValue(Sid::pageHeight).toDouble() * engraving::DPI
                        + 2 * MScore::horizontalPageGapOdd;

    double pageHeightScale = 0.0;
    double pageWidthScale = 0.0;

    if (configuration()->canvasOrientation().val == muse::Orientation::Vertical) {
        constexpr double VERTICAL_PAGE_GAP = 5.0;
        pageHeightScale = viewHeight / (pageHeight * 2.0 + VERTICAL_PAGE_GAP);
        pageWidthScale = viewWidth / pageWidth;
    } else {
        constexpr double HORIZONTAL_PAGE_GAP = 50.0;
        pageHeightScale = viewHeight / pageHeight;
        pageWidthScale = viewWidth / (pageWidth * 2.0 + HORIZONTAL_PAGE_GAP);
    }

    double scale = std::min(pageHeightScale, pageWidthScale);
    setScaling(scale, PointF(), false);
}

size_t NotationViewController::currentZoomIndex() const
{
    for (size_t index = 0; index < m_possibleZoomPercentages.size(); ++index) {
        if (m_possibleZoomPercentages[index] >= currentZoomPercentage()) {
            return index;
        }
    }

    return m_possibleZoomPercentages.empty() ? 0 : m_possibleZoomPercentages.size() - 1;
}

int NotationViewController::currentZoomPercentage() const
{
    return zoomPercentageFromScaling(m_view->currentScaling());
}

void NotationViewController::setScaling(double scaling, const PointF& pos, bool overrideZoomType)
{
    double minScaling = scalingFromZoomPercentage(m_possibleZoomPercentages.front());
    double maxScaling = scalingFromZoomPercentage(m_possibleZoomPercentages.back());
    double correctedScaling = std::clamp(scaling, minScaling, maxScaling);

    m_view->setScaling(correctedScaling, pos, overrideZoomType);
}

void NotationViewController::setZoom(int zoomPercentage)
{
    doSetZoom(zoomPercentage, findZoomFocusPoint());
}

void NotationViewController::doSetZoom(int zoomPercentage, const PointF& pos)
{
    int minZoom = m_possibleZoomPercentages.front();
    int maxZoom = m_possibleZoomPercentages.back();
    int correctedZoom = std::clamp(zoomPercentage, minZoom, maxZoom);

    double scaling = scalingFromZoomPercentage(correctedZoom);
    m_view->setScaling(scaling, pos);
}

double NotationViewController::scalingFromZoomPercentage(int zoomPercentage) const
{
    return contextConfiguration()->scalingFromZoomPercentage(zoomPercentage);
}

int NotationViewController::zoomPercentageFromScaling(double scaling) const
{
    return contextConfiguration()->zoomPercentageFromScaling(scaling);
}

void NotationViewController::setViewMode(ViewMode viewMode)
{
    INotationPtr notation = this->notation();
    if (notation) {
        notation->viewState()->setViewMode(viewMode);
        notation->painting()->setViewMode(viewMode);
    }
}

void NotationViewController::moveScreen(int direction)
{
    const SizeF viewSize = m_view->viewSize();
    INotationPtr notation = this->notation();
    if (!notation || muse::RealIsNull(viewSize.width())) {
        return;
    }
    double scale = m_view->currentScaling();
    if (notation->viewMode() == ViewMode::LINE) {
        m_view->moveCanvasHorizontal(viewSize.width() * direction * SCROLL_STEP / scale);
    } else {
        PointF offset = m_view->toLogical(PointF());
        RectF rect = m_view->notationContentRect();
        if (direction > 0 && offset.y() <= 0.0) {
            if (offset.x() >= -NOTATION_SCREEN_PADDING) {
                m_view->moveCanvas(viewSize.width() * direction * SCROLL_STEP / scale,
                                   offset.y() - NOTATION_SCREEN_PADDING - (rect.height() - viewSize.height() / scale));
            }
        } else if (direction < 0 && offset.y() >= (rect.height() - viewSize.height() / scale)) {
            double dx = viewSize.width() * direction * SCROLL_STEP / scale;
            if (offset.x() < rect.width() + NOTATION_SCREEN_PADDING + dx) {
                m_view->moveCanvas(dx, offset.y() + NOTATION_SCREEN_PADDING);
            }
        } else {
            m_view->moveCanvasVertical(viewSize.height() * direction * SCROLL_STEP / scale);
        }
    }
}

void NotationViewController::movePage(int direction)
{
    INotationPtr notation = this->notation();
    if (!notation) {
        return;
    }
    if (notation->viewMode() != ViewMode::PAGE) {
        moveScreen(direction);
        return;
    }
    Page* page = notation->elements()->msScore()->pages().back();
    if (configuration()->canvasOrientation().val == muse::Orientation::Vertical) {
        double offset = std::min((page->height() + NOTATION_SCREEN_PADDING) * direction,
                                 m_view->toLogical(PointF()).y() + NOTATION_SCREEN_PADDING);
        m_view->moveCanvasVertical(offset);
    } else {
        double offset = std::min((page->width() + NOTATION_SCREEN_PADDING) * direction,
                                 m_view->toLogical(PointF()).x() + NOTATION_SCREEN_PADDING);
        m_view->moveCanvasHorizontal(offset);
    }
}

void NotationViewController::nextScreen()
{
    moveScreen(-1);
}

void NotationViewController::previousScreen()
{
    moveScreen(1);
}

void NotationViewController::nextPage()
{
    movePage(-1);
}

void NotationViewController::previousPage()
{
    movePage(1);
}

void NotationViewController::startOfScore()
{
    PointF offset = m_view->toLogical(PointF());
    m_view->moveCanvas(offset.x() + NOTATION_SCREEN_PADDING, offset.y() + NOTATION_SCREEN_PADDING);
}

void NotationViewController::endOfScore()
{
    INotationPtr notation = this->notation();
    if (!notation) {
        return;
    }
    const SizeF viewSize = m_view->viewSize();
    MeasureBase* lastMeasure = notation->elements()->msScore()->lastMeasureMM();
    RectF lmRect = lastMeasure->canvasBoundingRect();
    double scale = m_view->currentScaling();
    double desiredX = std::max(-NOTATION_SCREEN_PADDING, lmRect.right() + NOTATION_SCREEN_PADDING - viewSize.width() / scale);
    double desiredY = std::max(-NOTATION_SCREEN_PADDING, lmRect.bottom()
                               + lastMeasure->score()->style().styleD(Sid::spatium) * 5 - viewSize.height() / scale);
    PointF offset = m_view->toLogical(PointF());
    m_view->moveCanvas(offset.x() - desiredX, offset.y() - desiredY);
}

ElementType NotationViewController::selectionType() const
{
    auto selection = interaction()->selection();
    if (!selection) {
        return ElementType::INVALID;
    }

    if (auto hitElement = interaction()->hitElementContext().element) {
        return hitElement->type();
    } else if (selection->isRange()) {
        return ElementType::MEASURE;
    } else if (auto selectedElement = selection->element()) {
        return selectedElement->type();
    }

    return ElementType::PAGE;
}

std::optional<PointF> NotationViewController::selectionElementLogicPos() const
{
    auto selection = interaction()->selection();
    if (!selection) {
        return std::nullopt;
    }

    if (auto hitElement = interaction()->hitElementContext().element) {
        return hitElement->canvasBoundingRect().center();
    } else if (selection->isRange()) {
        auto range = selection->range();
        return range->boundingArea().front().center();
    } else if (auto selectedElement = selection->element()) {
        return selectedElement->canvasBoundingRect().center();
    }

    return std::nullopt;
}

std::optional<PointF> NotationViewController::selectionElementViewPos() const
{
    const std::optional<PointF> logicPos = selectionElementLogicPos();
    return logicPos ? std::optional<PointF>(m_view->fromLogical(*logicPos)) : std::nullopt;
}

void NotationViewController::redrawView()
{
    m_view->scheduleRedraw();
}
