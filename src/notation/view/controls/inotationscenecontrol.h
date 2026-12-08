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
#include "draw/types/pixmap.h"
#include "engraving/rendering/paintoptions.h"

#include "../../inotation.h"

namespace muse::draw {
class Painter;
}

namespace mu::notation {
class ViewTransform;

//! NOTE What a control needs to paint a frame
struct SceneControlContext {
    const ViewTransform* transform = nullptr;
    engraving::rendering::PaintOptions paintOptions;

    //! NOTE The panel of the continuous view fills its background with it, if it is set
    muse::draw::Pixmap foregroundWallpaper;
};

//! NOTE A control of the scene of the notation: the cursors, the markers, the panel...
//! The geometry is in the logical coordinates of the score, unless the slot of the control says otherwise
class INotationSceneControl
{
public:
    virtual ~INotationSceneControl() = default;

    virtual void setNotation(INotationPtr notation) = 0;

    //! NOTE The scene decides when the control is visible
    virtual bool visible() const = 0;
    virtual void setVisible(bool visible) = 0;

    virtual muse::RectF geometry() const = 0;
    virtual bool contains(const muse::PointF& pos) const { return visible() && geometry().contains(pos); }

    virtual void paint(muse::draw::Painter* painter, const SceneControlContext& ctx) = 0;

    //! NOTE The geometry or the look of the control is changed
    virtual muse::async::Notification changed() const = 0;
};

using INotationSceneControlPtr = std::shared_ptr<INotationSceneControl>;
}
