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

#pragma once

#include <memory>

#include "async/notification.h"

#include "draw/painter.h"
#include "engraving/rendering/iscorerenderer.h"

#include "types/viewmode.h"

namespace mu::notation {
class INotationPainting
{
public:
    virtual ~INotationPainting() = default;

    using Options = engraving::rendering::IScoreRenderer::ScorePaintOptions;

    virtual void setViewMode(const ViewMode& vm) = 0;
    virtual ViewMode viewMode() const = 0;
    virtual muse::async::Notification viewModeChanged() const = 0;

    virtual int pageCount() const = 0;
    virtual muse::SizeF pageSizeInch() const = 0;
    virtual muse::SizeF pageSizeInch(const Options& opt) const = 0;

    struct ViewOptions {
        muse::RectF frameRect;
        bool isPrinting = false;
        bool isAutomation = false;
        muse::draw::Pixmap pageWallpaper; // the page background is filled with the color if it is not set
        bool isPaintInteraction = true; // if false, only the score is painted, the interaction is painted by paintInteraction
    };

    virtual void paintView(muse::draw::Painter* painter, const ViewOptions& opt) = 0;

    //! NOTE Paints the interaction over the score of the view: the selection, the grips, the shadow note, the lasso, the drop target...
    //! The same as paintView paints after the score, so the score can be painted separately (e.g. cached)
    //! frameRect is the visible area in the coordinates of the score, what lies outside of it is not painted. Empty means everything
    virtual void paintInteraction(muse::draw::Painter* painter, const muse::RectF& frameRect = muse::RectF()) = 0;
    virtual void paintPdf(muse::draw::Painter* painter, const Options& opt) = 0;
    virtual void paintPrint(muse::draw::Painter* painter, const Options& opt) = 0;
    virtual void paintPng(muse::draw::Painter* painter, const Options& opt) = 0;
};

using INotationPaintingPtr = std::shared_ptr<INotationPainting>;
}
