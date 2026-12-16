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

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "draw/types/pixmap.h"
#include "types/bytearray.h"
#include "types/string.h"

#include "engraving/infrastructure/imimedata.h"

namespace mu::notation {
//! NOTE A set of data in different mime formats, like QMimeData. It is the data that notation gives to the view
//! to put to the clipboard or to drag, and it is the simple implementation of IMimeData
class MimeData : public engraving::IMimeData
{
public:
    static constexpr const char* TEXT_FORMAT = "text/plain";

    std::vector<std::string> formats() const override
    {
        std::vector<std::string> ret;
        for (const auto& [format, _] : m_data) {
            ret.push_back(format);
        }
        return ret;
    }

    bool hasFormat(const std::string& format) const override { return m_data.find(format) != m_data.end(); }

    muse::ByteArray data(const std::string& format) const override
    {
        auto it = m_data.find(format);
        return it != m_data.end() ? it->second : muse::ByteArray();
    }

    bool hasImage() const override { return m_image != nullptr; }
    std::shared_ptr<muse::draw::Pixmap> imageData() const override { return m_image; }

    void setData(const std::string& format, const muse::ByteArray& data) { m_data[format] = data; }
    void setImageData(const std::shared_ptr<muse::draw::Pixmap>& image) { m_image = image; }

    //! NOTE The plain text, it is the data of the text format
    muse::String text() const { return muse::String::fromUtf8(data(TEXT_FORMAT)); }
    void setText(const muse::String& text) { setData(TEXT_FORMAT, text.toUtf8()); }

private:
    std::map<std::string, muse::ByteArray> m_data;
    std::shared_ptr<muse::draw::Pixmap> m_image;
};
}
