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

#include "rcommand/typedcommand.h"

namespace mu::palette {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Presence;
using muse::rcommand::Availability;
using muse::rcommand::Decoration;
using muse::rcommand::Checkable;

struct ToggleMasterPaletteCommand {
    cprop_decl id = Command("command://palette/toggle-master-palette");
    cprop_decl title = MnemonicString("palette", "&Master palette…");
    cprop_decl description = TranslatableString("palette", "Open master palette");
    cprop_decl availabilities = Availability::UI;

    std::string paletteName;

    cprop_decl input = FieldsScheme {
        Field{ "palette_name", &ToggleMasterPaletteCommand::paletteName, "Selected palette name", Presence::Optional },
    };
};

struct ToggleSpecialCharactersCommand {
    cprop_decl id = Command("command://palette/toggle-special-characters");
    cprop_decl title = MnemonicString("palette", "Insert special characters…");
    cprop_decl description = TranslatableString("palette", "Insert special characters");
    cprop_decl availabilities = Availability::UI;
};

struct OpenTimeSignaturePropertiesCommand {
    cprop_decl id = Command("command://palette/open-time-signature-properties");
    cprop_decl title = MnemonicString("palette", "&Time signature properties…");
    cprop_decl description = TranslatableString("palette", "Open time signature properties");
    cprop_decl availabilities = Availability::UI;
};

struct OpenCustomizeKitCommand {
    cprop_decl id = Command("command://palette/open-customize-kit");
    cprop_decl title = MnemonicString("palette", "&Customize kit…");
    cprop_decl description = TranslatableString("palette", "Open customize kit");
    cprop_decl availabilities = Availability::UI;
};

struct SearchCommand {
    cprop_decl id = Command("command://palette/search");
    cprop_decl title = MnemonicString("palette", "Palette search");
    cprop_decl description = TranslatableString("palette", "Search palettes");
    cprop_decl availabilities = Availability::UI;
};

struct ApplyCurrentElementCommand {
    cprop_decl id = Command("command://palette/apply-current-element");
    cprop_decl title = MnemonicString("palette", "Apply current palette element");
    cprop_decl description = TranslatableString("palette", "Apply current palette element");
    cprop_decl availabilities = Availability::UI;
};

struct ToggleSingleClickToOpenCommand {
    cprop_decl id = Command("command://palette/toggle-single-click-to-open");
    cprop_decl title = MnemonicString("palette", "Single-click to open a palette");
    cprop_decl description = TranslatableString("palette", "Toggle single click to open a palette");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
};

struct ToggleSinglePaletteCommand {
    cprop_decl id = Command("command://palette/toggle-single-palette");
    cprop_decl title = MnemonicString("palette", "Open only one palette at a time");
    cprop_decl description = TranslatableString("palette", "Toggle open only one palette at a time");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
};

struct ToggleDragEnabledCommand {
    cprop_decl id = Command("command://palette/toggle-drag-enabled");
    cprop_decl title = MnemonicString("palette", "Allow reordering palettes");
    cprop_decl description = TranslatableString("palette", "Toggle allow reordering palettes by dragging");
    cprop_decl decoration = Decoration(Checkable::Yes);
    cprop_decl availabilities = Availability::UI;
};

struct ExpandAllCommand {
    cprop_decl id = Command("command://palette/expand-all");
    cprop_decl title = MnemonicString("palette", "Expand all palettes");
    cprop_decl description = TranslatableString("palette", "Expand all palettes");
    cprop_decl availabilities = Availability::UI;
};

struct CollapseAllCommand {
    cprop_decl id = Command("command://palette/collapse-all");
    cprop_decl title = MnemonicString("palette", "Collapse all palettes");
    cprop_decl description = TranslatableString("palette", "Collapse all palettes");
    cprop_decl availabilities = Availability::UI;
};
}
