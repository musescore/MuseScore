/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) MuseScore Limited and others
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

#include "global/modularity/imoduleinterface.h"

#include "global/async/notification.h"
#include "global/types/ret.h"

namespace mu::playback {
class IPlaybackCommandsController : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IPlaybackCommandsController)

public:
    virtual ~IPlaybackCommandsController() = default;

    virtual muse::Ret isPlayAllowed() const = 0;
    virtual muse::async::Notification isPlayAllowedChanged() const = 0;

    virtual muse::Ret isPlaySelectionAllowed() const = 0;
    virtual muse::async::Notification isPlaySelectionAllowedChanged() const = 0;

    virtual bool isPlaying() const = 0;
    virtual muse::async::Notification isPlayingChanged() const = 0;

    virtual bool isLoopEnabled() const = 0;
    virtual muse::async::Notification loopEnabledChanged() const = 0;

    virtual bool isMetronomeEnabled() const = 0;
    virtual muse::async::Notification isMetronomeEnabledChanged() const = 0;

    virtual bool isMidiInputEnabled() const = 0;
    virtual muse::async::Notification isMidiInputEnabledChanged() const = 0;

    virtual bool midiUseWrittenPitch() const = 0;
    virtual muse::async::Notification midiUseWrittenPitchChanged() const = 0;

    virtual bool isPlayRepeatsEnabled() const = 0;
    virtual muse::async::Notification isPlayRepeatsChanged() const = 0;

    virtual bool isPlayChordSymbolsEnabled() const = 0;
    virtual muse::async::Notification isPlayChordSymbolsChanged() const = 0;

    virtual bool playNotesWhenEditing() const = 0;
    virtual muse::async::Notification playNotesWhenEditingChanged() const = 0;

    virtual bool isAutomaticallyPanEnabled() const = 0;
    virtual muse::async::Notification isAutomaticallyPanEnabledChanged() const = 0;

    virtual bool isCountInEnabled() const = 0;
    virtual muse::async::Notification isCountInEnabledChanged() const = 0;

    virtual bool hasOnlineSounds() const = 0;
    virtual muse::async::Notification onlineSoundsChanged() const = 0;
};
}
