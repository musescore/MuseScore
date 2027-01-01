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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <memory>

#include "global/async/asyncable.h"
#include "global/modularity/ioc.h"
#include "global/types/ret.h"
#include "rcommand/commandable.h"
#include "rcommand/icommanddispatcher.h"

#include "playback/playbackcommands.h"

namespace mu::playback {
class OnlineSoundsController;

class PlaybackCommandsScenario : public muse::Contextable, public muse::rcommand::Commandable, public muse::async::Asyncable
{
    muse::ContextInject<muse::rcommand::ICommandDispatcher> dispatcher = { this };

public:
    PlaybackCommandsScenario(const muse::modularity::ContextPtr& ctx);
    ~PlaybackCommandsScenario();

    void init();

private:
    muse::Ret togglePlay(const TogglePlayCommand& command);
    muse::Ret play(const PlayCommand& command);

    std::unique_ptr<OnlineSoundsController> m_onlineSoundsController;
};
}
