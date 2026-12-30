/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "notationpainting.h"

#include <cassert>

#include "engraving/dom/score.h"

#include "notation.h"
#include "notationinteraction.h"

#include "log.h"

using namespace mu::notation;
using namespace mu::engraving;
using namespace muse::draw;

NotationPainting::NotationPainting(Notation* notation)
    : muse::Contextable(notation->iocContext())
    , m_notation(notation)
{
}

mu::engraving::Score* NotationPainting::score() const
{
    return m_notation->score();
}

void NotationPainting::setViewMode(const ViewMode& viewMode)
{
    if (!score()) {
        return;
    }

    if (score()->layoutMode() == viewMode) {
        return;
    }

    score()->setLayoutMode(viewMode);
    score()->doLayout();

    m_viewModeChanged.notify();
    m_notation->notifyAboutNotationChanged();
}

ViewMode NotationPainting::viewMode() const
{
    if (!score()) {
        return ViewMode::PAGE;
    }

    return score()->layoutMode();
}

muse::async::Notification NotationPainting::viewModeChanged() const
{
    return m_viewModeChanged;
}

int NotationPainting::pageCount() const
{
    if (!score()) {
        return 0;
    }

    return static_cast<int>(score()->npages());
}

SizeF NotationPainting::pageSizeInch() const
{
    return scoreRenderer()->pageSizeInch(score());
}

SizeF NotationPainting::pageSizeInch(const Options& opt) const
{
    return scoreRenderer()->pageSizeInch(score(), opt);
}

bool NotationPainting::isPaintPageBorder() const
{
    switch (score()->layoutMode()) {
    case engraving::LayoutMode::LINE:
    case engraving::LayoutMode::HORIZONTAL_FIXED:
    case engraving::LayoutMode::SYSTEM:
        return false;
    case engraving::LayoutMode::FLOAT:
    case engraving::LayoutMode::PAGE: {
        return !score()->printing();
    }
    }
    return false;
}

void NotationPainting::doPaint(Painter* painter, const Options& opt, const muse::draw::Pixmap& pageWallpaper)
{
    TRACEFUNC;
    if (!score()) {
        return;
    }

    Options myopt = opt;
    bool printPageBackground = myopt.printPageBackground;
    myopt.onPaintPageSheet = [this, printPageBackground, pageWallpaper](Painter* painter, const Page* page, const RectF& pageRect) {
        paintPageSheet(painter, page, pageRect, printPageBackground, pageWallpaper);
    };

    scoreRenderer()->paintScore(painter, score(), myopt);
}

void NotationPainting::doPaintInteraction(Painter* painter, bool invertColors, double viewScaling)
{
    rendering::PaintOptions eopt;
    eopt.isPrinting = false;
    eopt.invertColors = invertColors;
    eopt.viewScaling = viewScaling;

    static_cast<NotationInteraction*>(m_notation->interaction().get())->paint(painter, eopt);
}

void NotationPainting::paintPageSheet(Painter* painter, const Page* page, const RectF& pageRect, bool printPageBackground,
                                      const muse::draw::Pixmap& pageWallpaper) const
{
    TRACEFUNC;
    if (score()->printing()) {
        if (!printPageBackground) {
            return;
        }

        painter->fillRect(pageRect, Color::WHITE);
        return;
    }

    if (notationViewConfiguration()->foregroundUseColor()) {
        painter->fillRect(pageRect, notationViewConfiguration()->foregroundColor());
    } else {
        if (!pageWallpaper.isNull()) {
            painter->drawTiledPixmap(pageRect, pageWallpaper);
        } else {
            //! NOTE We can use the color from the configuration,
            //! but in this case I believe it is better to use the "unassigned" color
            painter->fillRect(pageRect, Color::WHITE);
        }
    }

    if (!isPaintPageBorder()) {
        return;
    }

    const double strokeWidth = 0.07 * DPMM;
    painter->setBrush(BrushStyle::NoBrush);
    painter->setPen(Pen(notationViewConfiguration()->borderColor(), strokeWidth));
    painter->drawRect(pageRect);

    if (!score()->showPageborders()) {
        return;
    }

    RectF pageContentRect = page->ldata()->bbox().adjusted(page->lm(), page->tm(), -page->rm(), -page->bm());

    painter->setBrush(BrushStyle::NoBrush);
    painter->setPen(Pen(engravingConfiguration()->scoreGreyColor(), strokeWidth));
    painter->drawRect(pageContentRect);

    if (!page->isOdd()) {
        painter->drawLine(pageContentRect.right(), 0.0, pageContentRect.right(), pageContentRect.bottom());
    }
}

void NotationPainting::paintView(Painter* painter, const ViewOptions& viewOpt)
{
    Options opt;
    opt.isSetViewport = false;
    opt.isMultiPage = true;
    opt.frameRect = viewOpt.frameRect;
    opt.viewScaling = viewOpt.viewScaling;
    opt.isPrinting = viewOpt.isPrinting;
    opt.invertColors = notationViewConfiguration()->shouldInvertScore();

    if (viewOpt.isAutomation) {
        opt.overrideItemColor = [](const EngravingItem* item, Color defaultColor) {
            if (item->isDynamic() || item->isHairpinSegment()) {
                return defaultColor;
            }
            defaultColor.setAlpha(defaultColor.alpha() * 0.4f);
            return defaultColor;
        };
    }

    doPaint(painter, opt, viewOpt.pageWallpaper);

    if (score() && viewOpt.isPaintInteraction && !viewOpt.isPrinting) {
        doPaintInteraction(painter, opt.invertColors, opt.viewScaling);
    }
}

void NotationPainting::paintInteraction(Painter* painter, double viewScaling)
{
    TRACEFUNC;
    if (!score()) {
        return;
    }

    doPaintInteraction(painter, notationViewConfiguration()->shouldInvertScore(), viewScaling);
}

void NotationPainting::paintPdf(Painter* painter, const Options& opt)
{
    assert(opt.deviceDpi > 0);
    Options myopt = opt;
    myopt.isSetViewport = true;
    myopt.isMultiPage = false;
    myopt.isPrinting = true;
    doPaint(painter, myopt);
}

void NotationPainting::paintPrint(Painter* painter, const Options& opt)
{
    assert(opt.deviceDpi > 0);
    Options myopt = opt;
    myopt.isSetViewport = true;
    myopt.isMultiPage = false;
    myopt.isPrinting = true;
    doPaint(painter, myopt);
}

void NotationPainting::paintPng(Painter* painter, const Options& opt)
{
    assert(opt.deviceDpi > 0);
    Options myopt = opt;
    myopt.isSetViewport = true;
    myopt.isMultiPage = false;
    myopt.isPrinting = true;
    doPaint(painter, myopt);
}
