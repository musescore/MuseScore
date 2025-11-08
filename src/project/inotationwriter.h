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

#include <map>

#include "global/types/ret.h"
#include "global/types/val.h"
#include "global/io/iodevice.h"
#include "global/async/promise.h"
#include "global/progress.h"
#include "notation/inotation_fwd.h"

namespace mu::project {
class INotationWriter
{
public:

    virtual ~INotationWriter() = default;

    enum class UnitType {
        PER_PAGE,
        PER_PART,
        MULTI_PART
    };

    enum class OptionKey {
        UNIT_TYPE,
        PAGE_NUMBER,
        TRANSPARENT_BACKGROUND,
        BEATS_COLORS,
        WAIT_FOR_COMPLETION,

        WITH_AUDIO,

        LEADING_SILENCE_SEC,
        TRAILING_SILENCE_SEC,

        CAPTURE_RECT,
        CAPTURE_RECT_X,
        CAPTURE_RECT_Y,
        CAPTURE_RECT_W,
        CAPTURE_RECT_H
    };

    using Options = std::map<OptionKey, muse::Val>;

    virtual std::vector<UnitType> supportedUnitTypes() const = 0;
    virtual bool supportsUnitType(UnitType unitType) const = 0;

    virtual muse::Ret writeSync(notation::INotationPtr notation, muse::io::IODevice& device, const Options& options = Options()) = 0;

    virtual muse::async::Promise<muse::Ret> write(notation::INotationPtr notation, muse::io::IODevice& device,
                                                  const Options& options = Options())
    {
        const muse::Ret ret = writeSync(notation, device, options);
        return muse::async::make_promise<muse::Ret>([ret](auto resolve) {
            return resolve(ret);
        });
    }

    virtual muse::Ret writeListSync(const notation::INotationPtrList& notations, muse::io::IODevice& device,
                                    const Options& options = Options()) = 0;

    virtual muse::Progress* progress() { return nullptr; }
    virtual void abort() {}
};

using INotationWriterPtr = std::shared_ptr<INotationWriter>;
}
