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

#ifndef MU_BRAILLE_BRAILLEWRITER_H
#define MU_BRAILLE_BRAILLEWRITER_H

#include "project/inotationwriter.h"
#include "modularity/ioc.h"
#include "braille/ibrailleconfiguration.h"

namespace mu::engraving {
class BrailleWriter : public project::INotationWriter
{
    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;

public:
    std::vector<UnitType> supportedUnitTypes() const override;
    bool supportsUnitType(UnitType unitType) const override;

    muse::Ret writeSync(notation::INotationPtr notation, muse::io::IODevice& dstDevice, const Options& options = Options()) override;
    muse::Ret writeListSync(const notation::INotationPtrList& notations, muse::io::IODevice& dstDevice,
                            const Options& options = Options()) override;
};
}

#endif // MU_BRAILLE_BRAILLEWRITER_H
