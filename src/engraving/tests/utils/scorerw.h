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

#ifndef MU_ENGRAVING_SCORERW_H
#define MU_ENGRAVING_SCORERW_H

#include <functional>

#include "modularity/ioc.h"
#include "types/bytearray.h"
#include "io/path.h"

#include "engraving/engravingerrors.h"
#include "engraving/dom/masterscore.h"

namespace mu::engraving {
class ScoreRW
{
public:
    ScoreRW() = default;

    static void setRootPath(const muse::io::path_t& path);
    static muse::io::path_t rootPath();

    using ImportFunc = std::function<Err (MasterScore* score, const muse::io::path_t& path)>;
    using ExportFunc = std::function<Err (Score* score, const muse::io::path_t& path)>;

    static MasterScore* readScore(const muse::io::path_t& path, bool isAbsolutePath = false, ImportFunc importFunc = nullptr,
                                  const muse::modularity::ContextPtr& iocCtx = nullptr);
    static bool saveScore(Score* score, const muse::io::path_t& path);
    static bool saveScore(Score* score, const muse::io::path_t& path, ExportFunc exportFunc);
    static muse::ByteArray writeElement(const EngravingItem* element);
    static EngravingItem* writeReadElement(EngravingItem* element);
    static bool saveMimeData(muse::ByteArray mimeData, const muse::io::path_t& savePath);

private:
    static muse::io::path_t m_rootPath;
};
}

#endif // MU_ENGRAVING_SCORERW_H
