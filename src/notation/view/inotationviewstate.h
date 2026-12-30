/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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

#include "async/channel.h"
#include "io/path.h"
#include "types/retval.h"

#include "notation/types/viewmode.h"
#include "notation/types/zoomtype.h"

namespace muse::draw {
class Transform;
}

namespace mu::engraving {
class MscReader;
class MscWriter;
}

namespace mu::notation {
class INotationViewState
{
public:
    virtual ~INotationViewState() = default;

    virtual muse::Ret read(const engraving::MscReader& reader, const muse::io::path_t& pathPrefix = "") = 0;
    virtual muse::Ret write(engraving::MscWriter& writer, const muse::io::path_t& pathPrefix = "") = 0;

    virtual bool isMatrixInited() const = 0;
    virtual void setMatrixInited(bool inited) = 0;

    virtual const muse::draw::Transform& matrix() const = 0;
    //! NOTE The sender is the view that set the matrix, so it can skip its own change. It is only compared, never dereferenced
    virtual muse::async::Channel<muse::draw::Transform /*newMatrix*/, const void* /*sender*/> matrixChanged() const = 0;
    virtual void setMatrix(const muse::draw::Transform& matrix, const void* sender) = 0;

    virtual muse::ValCh<int> zoomPercentage() const = 0;
    virtual void setZoomPercentage(int percentage) = 0;

    virtual muse::ValCh<ZoomType> zoomType() const = 0;
    virtual void setZoomType(ZoomType type) = 0;

    virtual ViewMode viewMode() const = 0;
    virtual void setViewMode(const ViewMode& mode) = 0;

    // Style dialog
    virtual int styleDialogLastPageIndex() const = 0;
    virtual void setStyleDialogLastPageIndex(int value) = 0;
    virtual int styleDialogLastSubPageIndex() const = 0;
    virtual void setStyleDialogLastSubPageIndex(int value) = 0;

    virtual muse::async::Notification stateChanged() const = 0;

    virtual void makeDefault() = 0;
};

using INotationViewStatePtr = std::shared_ptr<INotationViewState>;
}
