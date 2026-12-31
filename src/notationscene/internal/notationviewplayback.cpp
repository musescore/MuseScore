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

#include <algorithm>

#include <QGuiApplication>
#include <QKeySequence>

#include "notationscene/internal/qt/qtconvert.h"
#include "playback/playbackcommands.h"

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

bool NotationViewPlayback::isScrubbing() const
{
    return playbackController()->isScrubbing();
}

muse::async::Notification NotationViewPlayback::isScrubbingChanged() const
{
    return playbackController()->isScrubbingChanged();
}

void NotationViewPlayback::scrubAt(const engraving::Fraction& tick)
{
    playbackController()->scrubAt(tick);
}

void NotationViewPlayback::stopScrub()
{
    playbackController()->stopScrub();
}

INotationViewPlayback::ScrubShortcut NotationViewPlayback::scrubShortcut() const
{
    std::vector<QKeyCombination> combinations;
    for (const std::string& sequence : commandShortcutsRegister()->shortcut(playback::ScrubCommand::id).sequences) {
        const QKeySequence keySequence = QKeySequence::fromString(QString::fromStdString(sequence), QKeySequence::PortableText);
        if (!keySequence.isEmpty()) {
            combinations.push_back(keySequence[0]);
        }
    }

    //! NOTE With several shortcuts, the one with the held modifiers started the scrub, so only its keys stop it
    const KeyboardModifiers heldModifiers = fromQtModifiers(QGuiApplication::queryKeyboardModifiers());
    const bool anyMatches = std::any_of(combinations.cbegin(), combinations.cend(), [heldModifiers](const QKeyCombination& c) {
        return fromQtModifiers(c.keyboardModifiers()) == heldModifiers;
    });

    ScrubShortcut shortcut;
    for (const QKeyCombination& combination : combinations) {
        const KeyboardModifiers modifiers = fromQtModifiers(combination.keyboardModifiers());
        if (anyMatches && modifiers != heldModifiers) {
            continue;
        }

        shortcut.keys.insert(combination.key());
        shortcut.modifiers |= modifiers;
    }

    return shortcut;
}
