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

#include "global/io/ifilesystem.h"
#include "global/io/path.h"
#include "global/modularity/ioc.h"
#include "global/types/bytearray.h"

namespace mu::engraving {
class Score;

class ScoreComp
{
    static inline muse::GlobalInject<muse::io::IFileSystem> fileSystem;

public:
    static bool saveCompareScore(Score*, const muse::io::path_t& saveName, const muse::io::path_t& compareWith,
                                 bool compareWithSavedFile = false);
    static bool saveCompareMimeData(muse::ByteArray mimeData, const muse::io::path_t& saveName,
                                    const muse::io::path_t& compareWithLocalPath);
    static bool compareFiles(const muse::io::path_t& fullPath1, const muse::io::path_t& fullPath2);
};
}
