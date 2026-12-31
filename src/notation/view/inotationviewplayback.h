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

#include <set>
#include <vector>

#include "async/channel.h"
#include "async/notification.h"
#include "global/types/secs.h"
#include "modularity/imoduleinterface.h"

#include "engraving/editing/editdata.h"
#include "engraving/types/fraction.h"

namespace mu::engraving {
class EngravingItem;
}

namespace mu::notation {
//! NOTE The playback as the view and its input see it: the view shows the playback position,
//! the input seeks and plays the clicked or dragged elements.
//! The application implements it by its audio (in MuseScore Studio by the playback module)
class INotationViewPlayback : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(INotationViewPlayback)

public:
    virtual ~INotationViewPlayback() = default;

    virtual bool isPlaying() const = 0;
    virtual muse::async::Channel<bool> isPlayingChanged() const = 0;

    virtual muse::secs_t playbackPosition() const = 0;
    virtual muse::async::Channel<muse::secs_t> playbackPositionChanged() const = 0;

    virtual void seekElement(const engraving::EngravingItem* element) = 0;
    virtual void playElements(const std::vector<const engraving::EngravingItem*>& elements) = 0;

    //! NOTE The scrub: while its shortcut is held, the score under the pointer is played
    virtual bool isScrubbing() const = 0;
    virtual muse::async::Notification isScrubbingChanged() const = 0;
    virtual void scrubAt(const engraving::Fraction& tick) = 0;
    virtual void stopScrub() = 0;

    //! NOTE The keys of the shortcut that holds the scrub: the release of one of them stops it
    struct ScrubShortcut {
        std::set<int> keys;
        engraving::KeyboardModifiers modifiers;
    };

    //! NOTE The shortcut that started the scrub (of the assigned ones, the one with the held modifiers).
    //! No keys if it is not known: then the release of any key stops the scrub
    virtual ScrubShortcut scrubShortcut() const = 0;
};
}
