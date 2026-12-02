/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "modularity/ioc.h"

#include "notation/view/inotationviewconfiguration.h"
#include "ui/iuiconfiguration.h"

namespace muse::draw {
class Painter;
}

namespace mu::engraving {
class InputState;
}

namespace mu::notation {
class NotationRuler : public muse::Contextable
{
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;

public:
    NotationRuler(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void paint(muse::draw::Painter* painter, const engraving::InputState& state);

private:
    enum LineType {
        CurrentPosition,
        MainBeat,
        Subdivision,
    };

    static LineType lineType(int lineTicks, int inputTicks, size_t lineIdx);

    void paintLine(muse::draw::Painter* painter, LineType type, const muse::PointF& point, double spatium, engraving::voice_idx_t voiceIdx);
};
}
