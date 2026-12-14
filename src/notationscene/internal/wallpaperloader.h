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

#include "global/modularity/ioc.h"
#include "global/io/file.h"
#include "global/io/path.h"

#include "draw/iimageprovider.h"
#include "draw/types/pixmap.h"

namespace mu::notation {
//! NOTE Loads the wallpaper from the file, keeps the loaded image until the path is changed.
//! Pixmap holds the shared image data, so it is cheap to copy and stays valid for the one who is painting with it
class WallpaperLoader
{
    muse::GlobalInject<muse::draw::IImageProvider> imageProvider;

public:
    muse::draw::Pixmap pixmap(const muse::io::path_t& path)
    {
        if (path == m_path) {
            return m_pixmap;
        }

        m_path = path;
        m_pixmap = muse::draw::Pixmap();

        if (path.empty()) {
            return m_pixmap;
        }

        muse::ByteArray data;
        if (muse::io::File::readFile(path, data)) {
            if (std::shared_ptr<muse::draw::Pixmap> px = imageProvider()->createPixmap(data)) {
                m_pixmap = *px;
            }
        }

        return m_pixmap;
    }

private:
    muse::io::path_t m_path;
    muse::draw::Pixmap m_pixmap;
};
}
