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

#include <memory>

#include "modularity/imoduleinterface.h"

#include "types/string.h"

#include "engraving/infrastructure/imimedata.h"
#include "types/mimedata.h"

namespace mu::notation {
//! NOTE The clipboard of the platform. Its implementation is provided by the host:
//! Qt one in notationscene, the others in the other hosts
class IClipboard : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IClipboard)

public:
    virtual ~IClipboard() = default;

    //! The current content, it is a copy
    virtual std::shared_ptr<engraving::IMimeData> mimeData() const = 0;

    //! Replaces the content
    virtual void setMimeData(const engraving::IMimeData& data) = 0;

    muse::String text() const
    {
        const std::shared_ptr<engraving::IMimeData> data = mimeData();
        return data ? muse::String::fromUtf8(data->data(MimeData::TEXT_FORMAT)) : muse::String();
    }

    void setText(const muse::String& text)
    {
        MimeData data;
        data.setText(text);
        setMimeData(data);
    }
};
}
