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

#include <QPixmap>

#include "draw/types/pixmap.h"
#include "io/path.h"

namespace mu::notation {
//! NOTE Loads the wallpaper from the file, keeps it until the path is changed.
//! The wallpaper is shared, so it stays valid for the one who is painting with it even if the path is changed meanwhile
class QtWallpaperCache
{
public:
    std::shared_ptr<const muse::draw::Pixmap> pixmap(const muse::io::path_t& path)
    {
        if (path == m_path) {
            return m_pixmap;
        }

        m_path = path;
        m_pixmap
            = path.empty() ? nullptr : std::make_shared<muse::draw::Pixmap>(muse::draw::Pixmap::fromQPixmap(QPixmap(path.toQString())));

        return m_pixmap;
    }

private:
    muse::io::path_t m_path;
    std::shared_ptr<const muse::draw::Pixmap> m_pixmap;
};
}
