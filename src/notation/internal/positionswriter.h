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

#include <unordered_map>

#include "modularity/ioc.h"
#include "importexport/imagesexport/iimagesexportconfiguration.h"
#include "project/inotationwriter.h"

namespace muse {
class XmlStreamWriter;
}

namespace mu::engraving {
class Score;
}

namespace mu::notation {
class PositionsWriter : public project::INotationWriter
{
    muse::GlobalInject<iex::imagesexport::IImagesExportConfiguration> imagesExportConfiguration;

public:
    enum class ElementType {
        SEGMENT,
        MEASURE
    };

    explicit PositionsWriter() = default;
    explicit PositionsWriter(ElementType elementType);

    std::vector<UnitType> supportedUnitTypes() const override;
    bool supportsUnitType(UnitType unitType) const override;

    muse::Ret writeSync(notation::INotationPtr notation, muse::io::IODevice& device, const Options& options = Options()) override;
    muse::Ret writeListSync(const INotationPtrList& notations, muse::io::IODevice& device, const Options& options = Options()) override;

private:
    double pngDpiResolution() const;
    std::unordered_map<void*, int> elementIds(const mu::engraving::Score* score) const;

    void writeElementsPositions(muse::XmlStreamWriter& writer, const mu::engraving::Score* score) const;
    void writeSegmentsPositions(muse::XmlStreamWriter& writer, const mu::engraving::Score* score) const;
    void writeMeasuresPositions(muse::XmlStreamWriter& writer, const mu::engraving::Score* score) const;

    void writeEventsPositions(muse::XmlStreamWriter& writer, const mu::engraving::Score* score) const;

    ElementType m_elementType = ElementType::SEGMENT;
};
}
