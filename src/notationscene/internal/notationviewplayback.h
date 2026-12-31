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

#include "modularity/ioc.h"
#include "notation/view/inotationviewplayback.h"
#include "playback/iplaybackcontroller.h"
#include "shortcuts/icommandshortcutsregister.h"

namespace mu::notation {
//! NOTE The playback of the view by the playback module
class NotationViewPlayback : public INotationViewPlayback, public muse::Contextable
{
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };
    muse::GlobalInject<muse::shortcuts::ICommandShortcutsRegister> commandShortcutsRegister;

public:
    NotationViewPlayback(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    bool isPlaying() const override;
    muse::async::Channel<bool> isPlayingChanged() const override;

    muse::secs_t playbackPosition() const override;
    muse::async::Channel<muse::secs_t> playbackPositionChanged() const override;

    void seekElement(const engraving::EngravingItem* element) override;
    void playElements(const std::vector<const engraving::EngravingItem*>& elements) override;

    bool isScrubbing() const override;
    muse::async::Notification isScrubbingChanged() const override;
    void scrubAt(const engraving::Fraction& tick) override;
    void stopScrub() override;
    ScrubShortcut scrubShortcut() const override;
};
}
