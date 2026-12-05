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

#include "editerror.h"

using namespace mu::engraving;

static const std::string WARNING_KEY = "editWarning";

std::string mu::engraving::editErrorToString(EditError error)
{
    switch (error) {
    case EditError::MS_NO_ERROR: return "MS_NO_ERROR";
    case EditError::NO_NOTE_SELECTED: return "NO_NOTE_SELECTED";
    case EditError::NO_CHORD_REST_SELECTED: return "NO_CHORD_REST_SELECTED";
    case EditError::NO_LYRICS_SELECTED: return "NO_LYRICS_SELECTED";
    case EditError::NO_NOTE_REST_SELECTED: return "NO_NOTE_REST_SELECTED";
    case EditError::NO_FLIPPABLE_SELECTED: return "NO_FLIPPABLE_SELECTED";
    case EditError::NO_MEASURE_SELECTED: return "NO_MEASURE_SELECTED";
    case EditError::NO_STAFF_SELECTED: return "NO_STAFF_SELECTED";
    case EditError::NO_NOTE_FIGUREDBASS_SELECTED: return "NO_NOTE_FIGUREDBASS_SELECTED";
    case EditError::NO_NOTE_REST_HARMONY_SELECTED: return "NO_NOTE_REST_HARMONY_SELECTED";
    case EditError::CANNOT_INSERT_TUPLET: return "CANNOT_INSERT_TUPLET";
    case EditError::CANNOT_SPLIT_TUPLET: return "CANNOT_SPLIT_TUPLET";
    case EditError::CANNOT_SPLIT_MEASURE_FIRST_BEAT: return "CANNOT_SPLIT_MEASURE_FIRST_BEAT";
    case EditError::CANNOT_SPLIT_MEASURE_TUPLET: return "CANNOT_SPLIT_MEASURE_TUPLET";
    case EditError::INSUFFICIENT_MEASURES: return "INSUFFICIENT_MEASURES";
    case EditError::CANNOT_SPLIT_MEASURE_REPEAT: return "CANNOT_SPLIT_MEASURE_REPEAT";
    case EditError::CANNOT_SPLIT_MEASURE_TOO_SHORT: return "CANNOT_SPLIT_MEASURE_TOO_SHORT";
    case EditError::CANNOT_REMOVE_TIME_TUPLET: return "CANNOT_REMOVE_TIME_TUPLET";
    case EditError::CANNOT_REMOVE_TIME_MEASURE_REPEAT: return "CANNOT_REMOVE_TIME_MEASURE_REPEAT";
    case EditError::NO_DEST: return "NO_DEST";
    case EditError::SOURCE_PARTIAL_TUPLET: return "SOURCE_PARTIAL_TUPLET";
    case EditError::DEST_TUPLET: return "DEST_TUPLET";
    case EditError::TUPLET_CROSSES_BAR: return "TUPLET_CROSSES_BAR";
    case EditError::DEST_LOCAL_TIME_SIGNATURE: return "DEST_LOCAL_TIME_SIGNATURE";
    case EditError::SOURCE_PARTIAL_TREMOLO: return "SOURCE_PARTIAL_TREMOLO";
    case EditError::DEST_TREMOLO: return "DEST_TREMOLO";
    case EditError::NO_MIME: return "NO_MIME";
    case EditError::DEST_NO_CR: return "DEST_NO_CR";
    case EditError::CANNOT_CHANGE_LOCAL_TIMESIG_MEASURE_NOT_EMPTY: return "CANNOT_CHANGE_LOCAL_TIMESIG_MEASURE_NOT_EMPTY";
    case EditError::CANNOT_CHANGE_LOCAL_TIMESIG_HAS_EXCERPTS: return "CANNOT_CHANGE_LOCAL_TIMESIG_HAS_EXCERPTS";
    case EditError::CORRUPTED_MEASURE: return "CORRUPTED_MEASURE";
    case EditError::CANNOT_REMOVE_KEY_SIG: return "CANNOT_REMOVE_KEY_SIG";
    case EditError::CANNOT_JOIN_MEASURE_STAFFTYPE_CHANGE: return "CANNOT_JOIN_MEASURE_STAFFTYPE_CHANGE";
    case EditError::CANNOT_REPEAT_SELECTION: return "CANNOT_REPEAT_SELECTION";
    case EditError::TRANSPOSE_NO_FRET_DIAGRAM: return "TRANSPOSE_NO_FRET_DIAGRAM";
    case EditError::CANNOT_EXPLODE_IMPLODE_LOCAL_TIMESIG: return "CANNOT_EXPLODE_IMPLODE_LOCAL_TIMESIG";
    case EditError::NO_SPACE_FOR_TUPLET: return "NO_SPACE_FOR_TUPLET";
    case EditError::TUPLET_NOTE_VALUE_TOO_SHORT: return "TUPLET_NOTE_VALUE_TOO_SHORT";
    case EditError::TUPLET_RATIO_NOT_POSSIBLE: return "TUPLET_RATIO_NOT_POSSIBLE";
    }

    return {};
}

muse::Ret mu::engraving::make_ret(EditError error)
{
    if (error == EditError::MS_NO_ERROR) {
        return muse::make_ok();
    }

    return muse::Ret(static_cast<int>(error), editErrorToString(error));
}

muse::Ret mu::engraving::make_ok_with_warning(EditError warning)
{
    muse::Ret ret = muse::make_ok();
    ret.setData(WARNING_KEY, warning);
    return ret;
}

std::optional<EditError> mu::engraving::editErrorFromRet(const muse::Ret& ret)
{
    if (ret.success()) {
        const EditError warning = ret.data<EditError>(WARNING_KEY, EditError::MS_NO_ERROR);
        if (warning == EditError::MS_NO_ERROR) {
            return std::nullopt;
        }
        return warning;
    }

    if (ret.code() < EDIT_ERROR_CODES_FIRST || ret.code() > EDIT_ERROR_CODES_LAST) {
        return std::nullopt;
    }

    const EditError error = static_cast<EditError>(ret.code());
    if (editErrorToString(error).empty()) {
        return std::nullopt;
    }

    return error;
}
