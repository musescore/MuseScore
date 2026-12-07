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

#include "inotationscenecontrol.h"

namespace mu::notation {
//! NOTE The panel of the continuous view stays at the left edge of the view: it is painted in the logical coordinates
//! of the current frame, so its geometry changes when the view is moved
class IContinuousPanelControl : public INotationSceneControl
{
public:
    virtual double width() const = 0;
};

using IContinuousPanelControlPtr = std::shared_ptr<IContinuousPanelControl>;
}
