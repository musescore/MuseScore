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

#include "appshellcommandsregister.h"

#include "../appshellcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::appshell;

static const std::vector<CommandInfo>& s_commandInfos()
{
    static const std::vector<CommandInfo> infos = {
        makeCommandInfo<QuitCommand>(),
        makeCommandInfo<RestartCommand>(),
        makeCommandInfo<FullScreenCommand>(),
        makeCommandInfo<AboutMuseScoreCommand>(),
        makeCommandInfo<AboutQtCommand>(),
        makeCommandInfo<AboutMusicXmlCommand>(),
        makeCommandInfo<OnlineHandbookCommand>(),
        makeCommandInfo<AskHelpCommand>(),
        makeCommandInfo<AccessibilityStatementCommand>(),
        makeCommandInfo<PreferencesCommand>(),
        makeCommandInfo<RevertToFactoryCommand>(),
        makeCommandInfo<ExtensionsCommand>(),

        // dock commands
        makeCommandInfo<ToggleDockCommand>(),
        makeCommandInfo<TogglePlaybackDockCommand>(),
        makeCommandInfo<ToggleNoteInputDockCommand>(),
        makeCommandInfo<TogglePalettesDockCommand>(),
        makeCommandInfo<ToggleInstrumentsDockCommand>(),
        makeCommandInfo<TogglePropertiesDockCommand>(),
        makeCommandInfo<ToggleSelectionFilterDockCommand>(),
        makeCommandInfo<ToggleUndoHistoryDockCommand>(),
        makeCommandInfo<ToggleNavigatorDockCommand>(),
        makeCommandInfo<ToggleBrailleDockCommand>(),
        makeCommandInfo<ToggleTimelineDockCommand>(),
        makeCommandInfo<ToggleMixerDockCommand>(),
        makeCommandInfo<TogglePianoKeyboardDockCommand>(),
        makeCommandInfo<ToggleImageCaptureDockCommand>(),
        makeCommandInfo<TogglePercussionDockCommand>(),
        makeCommandInfo<ToggleStatusBarDockCommand>(),
    };
    return infos;
}

std::string AppshellCommandsRegister::moduleName() const
{
    return "appshell";
}

const std::vector<muse::rcommand::Command>& AppshellCommandsRegister::commandList() const
{
    static std::vector<muse::rcommand::Command> commands;
    if (commands.empty()) {
        commands.reserve(s_commandInfos().size());
        for (const auto& info : s_commandInfos()) {
            commands.push_back(info.command);
        }
    }
    return commands;
}

const std::vector<CommandInfo>& AppshellCommandsRegister::commandInfoList() const
{
    return s_commandInfos();
}
