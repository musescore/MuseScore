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

#include "playbackcommandsscenario.h"

#include "playback/internal/onlinesoundscontroller.h"
#include "playback/playbackret.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::playback;

PlaybackCommandsScenario::PlaybackCommandsScenario(const muse::modularity::ContextPtr& ctx)
    : muse::Contextable(ctx), m_onlineSoundsController(std::make_unique<OnlineSoundsController>(ctx))
{
}

PlaybackCommandsScenario::~PlaybackCommandsScenario() = default;

void PlaybackCommandsScenario::init()
{
    using Scenario = PlaybackCommandsScenario;

    OnRequestRegistrator r(dispatcher(), this, RequestType::UI);
    r.onRequest<TogglePlayCommand>(&Scenario::togglePlay);
    r.onRequest<PlayCommand>(&Scenario::play);
}

muse::Ret PlaybackCommandsScenario::togglePlay(const TogglePlayCommand& command)
{
    dispatcher()->dispatch(command, RequestType::API)
    .onResolve(this, [this, command](const Response& response) {
        if (response.ret.code() != OnlineSoundsProcessingErrorCode) {
            return; //! TODO Show error to user?
        }

        m_onlineSoundsController->showOnlineSoundsProcessingError([this, command]() {
            auto newCommand = command;
            newCommand.ignoreOnlineSoundsError = true;
            dispatcher()->dispatch(newCommand, RequestType::API);
        });
    });

    return muse::make_ok();
}

muse::Ret PlaybackCommandsScenario::play(const PlayCommand& command)
{
    dispatcher()->dispatch(command, RequestType::API)
    .onResolve(this, [this, command](const Response& response) {
        if (response.ret.code() != OnlineSoundsProcessingErrorCode) {
            return; //! TODO Show error to user?
        }

        m_onlineSoundsController->showOnlineSoundsProcessingError([this, command]() {
            auto newCommand = command;
            newCommand.ignoreOnlineSoundsError = true;
            dispatcher()->dispatch(newCommand, RequestType::API);
        });
    });

    return muse::make_ok();
}
