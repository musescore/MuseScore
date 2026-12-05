/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include <optional>
#include <string>

#include "global/types/ret.h"

#include "../engravingerrors.h"

namespace mu::engraving {
/// Why an edit could not be performed, to be explained to the user.
/// The values are the codes of the muse::Ret that carries the error (see make_ret),
/// between EDIT_ERROR_CODES_FIRST and EDIT_ERROR_CODES_LAST.
enum class EditError {
    MS_NO_ERROR = 0,
    NO_NOTE_SELECTED = EDIT_ERROR_CODES_FIRST,
    NO_CHORD_REST_SELECTED,
    NO_LYRICS_SELECTED,
    NO_NOTE_REST_SELECTED,
    NO_FLIPPABLE_SELECTED,
    NO_MEASURE_SELECTED,
    NO_STAFF_SELECTED,
    NO_NOTE_FIGUREDBASS_SELECTED,
    NO_NOTE_REST_HARMONY_SELECTED,
    CANNOT_INSERT_TUPLET,
    CANNOT_SPLIT_TUPLET,
    CANNOT_SPLIT_MEASURE_FIRST_BEAT,
    CANNOT_SPLIT_MEASURE_TUPLET,
    INSUFFICIENT_MEASURES,
    CANNOT_SPLIT_MEASURE_REPEAT,
    CANNOT_SPLIT_MEASURE_TOO_SHORT,
    CANNOT_REMOVE_TIME_TUPLET,
    CANNOT_REMOVE_TIME_MEASURE_REPEAT,
    NO_DEST,
    SOURCE_PARTIAL_TUPLET,
    DEST_TUPLET,
    TUPLET_CROSSES_BAR,
    DEST_LOCAL_TIME_SIGNATURE,
    SOURCE_PARTIAL_TREMOLO,
    DEST_TREMOLO,
    NO_MIME,
    DEST_NO_CR,
    CANNOT_CHANGE_LOCAL_TIMESIG_MEASURE_NOT_EMPTY,
    CANNOT_CHANGE_LOCAL_TIMESIG_HAS_EXCERPTS,
    CORRUPTED_MEASURE,
    CANNOT_REMOVE_KEY_SIG,
    CANNOT_JOIN_MEASURE_STAFFTYPE_CHANGE,
    CANNOT_REPEAT_SELECTION,
    TRANSPOSE_NO_FRET_DIAGRAM,
    CANNOT_EXPLODE_IMPLODE_LOCAL_TIMESIG,
    NO_SPACE_FOR_TUPLET,
    TUPLET_NOTE_VALUE_TOO_SHORT,
    TUPLET_RATIO_NOT_POSSIBLE,
};

/// A stable identifier, suitable for storing in settings
std::string editErrorToString(EditError error);

muse::Ret make_ret(EditError error);

/// A successful muse::Ret that still has something to tell the user
muse::Ret make_ok_with_warning(EditError warning);

/// The error that `ret` carries, or else its warning, if any
std::optional<EditError> editErrorFromRet(const muse::Ret& ret);
}
