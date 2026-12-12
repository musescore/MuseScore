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

#include <QString>

#include "modularity/imoduleinterface.h"

namespace mu::engraving {
class Score;

class IEngravingPluginAPIHelper : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IEngravingPluginAPIHelper)
public:
    virtual ~IEngravingPluginAPIHelper() = default;

    virtual bool writeScore(const QString& name, const QString& ext) = 0;
    virtual Score* readScore(const QString& name) = 0;
    //! Closes the current score when the operation is run, or does nothing if \a expected is given and is not the current one
    virtual void closeScore(Score* expected) = 0;
};
}
