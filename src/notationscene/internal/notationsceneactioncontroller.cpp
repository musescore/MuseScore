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
#include "notationsceneactioncontroller.h"

#include "notation/notationcommands.h"

using namespace mu::notation;
using namespace muse;

void NotationSceneActionController::init()
{
    registerCommandWithParams(PIANO_KEYBOARD_SET_NUMBER_OF_KEYS_COMMAND, &NotationSceneActionController::setPianoKeyboardNumberOfKeys);
}

void NotationSceneActionController::registerCommandWithParams(const rcommand::Command& command,
                                                              Ret (NotationSceneActionController::* handler)(const rcommand::Params&))
{
    commandDispatcher()->onRequest(this, command, [this, command, handler](const rcommand::Request& request) {
        if (!commandsState()->commandState(command).enabled) {
            return rcommand::make_response(request, make_ret(Ret::Code::NotSupported));
        }

        Ret ret = (this->*handler)(request.params);
        return rcommand::make_response(request, ret);
    });
}

Ret NotationSceneActionController::setPianoKeyboardNumberOfKeys(const rcommand::Params& params)
{
    if (!params.contains("keys")) {
        return make_ret(Ret::Code::BadArgs);
    }

    int numberOfKeys = params.at("keys").toInt();
    sceneConfiguration()->setPianoKeyboardNumberOfKeys(numberOfKeys);
    return make_ok();
}
