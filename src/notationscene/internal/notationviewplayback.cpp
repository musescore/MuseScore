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
#include "notationviewplayback.h"

using namespace mu::notation;

bool NotationViewPlayback::isPlaying() const
{
    return playbackController()->isPlaying();
}

muse::async::Channel<bool> NotationViewPlayback::isPlayingChanged() const
{
    return playbackController()->isPlayingChanged();
}

muse::secs_t NotationViewPlayback::playbackPosition() const
{
    return playbackController()->playbackPosition();
}

muse::async::Channel<muse::secs_t> NotationViewPlayback::playbackPositionChanged() const
{
    return playbackController()->playbackPositionChanged();
}

void NotationViewPlayback::seekElement(const engraving::EngravingItem* element)
{
    playbackController()->seekElement(element);
}

void NotationViewPlayback::playElements(const std::vector<const engraving::EngravingItem*>& elements)
{
    playbackController()->playElements(elements);
}
