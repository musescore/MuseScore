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
#include "abstractimagewriter.h"

#include "engraving/dom/page.h"

#include "log.h"

using namespace muse;
using namespace mu::iex::imagesexport;
using namespace mu::project;
using namespace mu::notation;

std::vector<INotationWriter::UnitType> AbstractImageWriter::supportedUnitTypes() const
{
    return { UnitType::PER_PART };
}

bool AbstractImageWriter::supportsUnitType(UnitType unitType) const
{
    std::vector<UnitType> unitTypes = supportedUnitTypes();
    return std::find(unitTypes.cbegin(), unitTypes.cend(), unitType) != unitTypes.cend();
}

Ret AbstractImageWriter::writeSync(INotationPtr, io::IODevice&, const Options& options)
{
    IF_ASSERT_FAILED(unitTypeFromOptions(options) != UnitType::MULTI_PART) {
        return Ret(Ret::Code::NotSupported);
    }

    if (supportsUnitType(muse::value(options, OptionKey::UNIT_TYPE, Val(UnitType::PER_PAGE)).toEnum<UnitType>())) {
        NOT_IMPLEMENTED;
        return Ret(Ret::Code::NotImplemented);
    }

    NOT_SUPPORTED;
    return Ret(Ret::Code::NotSupported);
}

Ret AbstractImageWriter::writeListSync(const INotationPtrList&, io::IODevice&, const Options& options)
{
    IF_ASSERT_FAILED(unitTypeFromOptions(options) == UnitType::MULTI_PART) {
        return Ret(Ret::Code::NotSupported);
    }

    if (supportsUnitType(muse::value(options, OptionKey::UNIT_TYPE, Val(UnitType::PER_PAGE)).toEnum<UnitType>())) {
        NOT_IMPLEMENTED;
        return Ret(Ret::Code::NotImplemented);
    }

    NOT_SUPPORTED;
    return Ret(Ret::Code::NotSupported);
}

INotationWriter::UnitType AbstractImageWriter::unitTypeFromOptions(const Options& options) const
{
    std::vector<UnitType> supported = supportedUnitTypes();
    IF_ASSERT_FAILED(!supported.empty()) {
        return UnitType::PER_PART;
    }

    UnitType defaultUnitType = supported.front();
    UnitType unitType = muse::value(options, OptionKey::UNIT_TYPE, Val(defaultUnitType)).toEnum<UnitType>();
    if (!supportsUnitType(unitType)) {
        return defaultUnitType;
    }

    return unitType;
}

RectF AbstractImageWriter::captureRectFromOptions(const Options& options)
{
    for (OptionKey key : { OptionKey::CAPTURE_RECT_X, OptionKey::CAPTURE_RECT_Y,
                           OptionKey::CAPTURE_RECT_W, OptionKey::CAPTURE_RECT_H }) {
        if (!muse::contains(options, key)) {
            return RectF();
        }
    }

    return RectF(options.at(OptionKey::CAPTURE_RECT_X).toDouble(), options.at(OptionKey::CAPTURE_RECT_Y).toDouble(),
                 options.at(OptionKey::CAPTURE_RECT_W).toDouble(), options.at(OptionKey::CAPTURE_RECT_H).toDouble());
}

std::vector<mu::engraving::Page*> AbstractImageWriter::pagesInRect(const std::vector<mu::engraving::Page*>& pages,
                                                                   const RectF& canvasRect)
{
    std::vector<mu::engraving::Page*> result;
    for (mu::engraving::Page* page : pages) {
        if (page->ldata()->bbox().translated(page->pos()).intersects(canvasRect)) {
            result.push_back(page);
        }
    }

    return result;
}
