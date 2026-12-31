/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include "global/async/promise.h"
#include "global/modularity/ioc.h"
#include "rcommand/icommandsregister.h"
#include "shortcuts/icommandshortcutsregister.h"
#include "interactive/iinteractive.h"
#include "engraving/ipalettescoreprovider.h"

#include "engraving/rendering/isinglerenderer.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/drumset.h"

namespace mu::notation {
class PercussionUtilities : public muse::Contextable
{
    muse::GlobalInject<mu::engraving::rendering::ISingleRenderer> engravingRender;
    muse::GlobalInject<muse::shortcuts::ICommandShortcutsRegister> commandShortcutsRegister;
    muse::GlobalInject<muse::rcommand::ICommandsRegister> commandsRegister;
    muse::ContextInject<mu::engraving::IPaletteScoreProvider> paletteScoreProvider = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };

public:

    PercussionUtilities(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx)
    {
    }

    static void readDrumset(const muse::ByteArray& drumMapping, mu::engraving::Drumset& drumset);
    std::shared_ptr<mu::engraving::Chord> getDrumNoteForPreview(const mu::engraving::Drumset* drumset, int pitch);

    //! Resolves with the shortcut the user saves, to apply with applyPercussionShortcut
    muse::async::Promise<muse::Val> openPercussionShortcutDialog(const mu::engraving::Drumset& drumset, int originPitch);
    static void applyPercussionShortcut(mu::engraving::Drumset& drumset, int originPitch, const muse::Val& dialogResult);

private:
    QVariantMap drumToQVariantMap(int pitch, const engraving::DrumInstrument& drum);
};
}
