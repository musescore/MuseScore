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

#include "draw/types/geometry.h"
#include "project/inotationwriter.h"

namespace mu::engraving {
class Page;
}

namespace mu::iex::imagesexport {
class AbstractImageWriter : public project::INotationWriter
{
public:
    std::vector<UnitType> supportedUnitTypes() const override;
    bool supportsUnitType(UnitType unitType) const override;

    muse::Ret writeSync(notation::INotationPtr notation, muse::io::IODevice& dstDevice, const Options& options = Options()) override;
    muse::Ret writeListSync(const notation::INotationPtrList& notations, muse::io::IODevice& dstDevice,
                            const Options& options = Options()) override;

protected:
    UnitType unitTypeFromOptions(const Options& options) const;

    //! NOTE The capture rectangle is in canvas coordinates, where the pages are laid out next to each other.
    //! Empty if the options don't ask for a capture
    static muse::RectF captureRectFromOptions(const Options& options);
    static std::vector<mu::engraving::Page*> pagesInRect(const std::vector<mu::engraving::Page*>& pages, const muse::RectF& canvasRect);
};
}
