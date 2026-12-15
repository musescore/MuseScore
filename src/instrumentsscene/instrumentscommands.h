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

namespace mu::instrumentsscene {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::Availability;

struct SelectInstrumentsCommand {
    cprop_decl id = Command("command://instruments/select");
    cprop_decl title = MnemonicString("action", "Add/remove instruments…");
    cprop_decl description = TranslatableString("action", "Add/remove instruments");
    cprop_decl availabilities = Availability::All;
};

struct ChangeInstrumentCommand {
    cprop_decl id = Command("command://instruments/change");
    cprop_decl title = MnemonicString("action", "Select instrument…");
    cprop_decl description = TranslatableString("action", "Select instrument");
    cprop_decl availabilities = Availability::All;
};
}
