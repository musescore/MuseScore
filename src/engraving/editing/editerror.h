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

#include "global/types/ret.h"

namespace mu::engraving {
/// Codes of a failed muse::Ret, for why an edit could not be performed, to be explained to the user.
inline constexpr muse::RetCode NoNoteSelectedCode("engraving/no-note-selected");
inline constexpr muse::RetCode NoChordRestSelectedCode("engraving/no-chord-rest-selected");
inline constexpr muse::RetCode NoLyricsSelectedCode("engraving/no-lyrics-selected");
inline constexpr muse::RetCode NoNoteRestSelectedCode("engraving/no-note-rest-selected");
inline constexpr muse::RetCode NoFlippableSelectedCode("engraving/no-flippable-selected");
inline constexpr muse::RetCode NoMeasureSelectedCode("engraving/no-measure-selected");
inline constexpr muse::RetCode NoStaffSelectedCode("engraving/no-staff-selected");
inline constexpr muse::RetCode NoNoteFiguredbassSelectedCode("engraving/no-note-figuredbass-selected");
inline constexpr muse::RetCode NoNoteRestHarmonySelectedCode("engraving/no-note-rest-harmony-selected");
inline constexpr muse::RetCode CannotInsertTupletCode("engraving/cannot-insert-tuplet");
inline constexpr muse::RetCode CannotSplitTupletCode("engraving/cannot-split-tuplet");
inline constexpr muse::RetCode CannotSplitMeasureFirstBeatCode("engraving/cannot-split-measure-first-beat");
inline constexpr muse::RetCode CannotSplitMeasureTupletCode("engraving/cannot-split-measure-tuplet");
inline constexpr muse::RetCode InsufficientMeasuresCode("engraving/insufficient-measures");
inline constexpr muse::RetCode CannotSplitMeasureRepeatCode("engraving/cannot-split-measure-repeat");
inline constexpr muse::RetCode CannotSplitMeasureTooShortCode("engraving/cannot-split-measure-too-short");
inline constexpr muse::RetCode CannotRemoveTimeTupletCode("engraving/cannot-remove-time-tuplet");
inline constexpr muse::RetCode CannotRemoveTimeMeasureRepeatCode("engraving/cannot-remove-time-measure-repeat");
inline constexpr muse::RetCode NoDestCode("engraving/no-dest");
inline constexpr muse::RetCode SourcePartialTupletCode("engraving/source-partial-tuplet");
inline constexpr muse::RetCode DestTupletCode("engraving/dest-tuplet");
inline constexpr muse::RetCode TupletCrossesBarCode("engraving/tuplet-crosses-bar");
inline constexpr muse::RetCode DestLocalTimeSignatureCode("engraving/dest-local-time-signature");
inline constexpr muse::RetCode SourcePartialTremoloCode("engraving/source-partial-tremolo");
inline constexpr muse::RetCode DestTremoloCode("engraving/dest-tremolo");
inline constexpr muse::RetCode NoMimeCode("engraving/no-mime");
inline constexpr muse::RetCode DestNoCrCode("engraving/dest-no-cr");
inline constexpr muse::RetCode CannotChangeLocalTimesigMeasureNotEmptyCode("engraving/cannot-change-local-timesig-measure-not-empty");
inline constexpr muse::RetCode CannotChangeLocalTimesigHasExcerptsCode("engraving/cannot-change-local-timesig-has-excerpts");
inline constexpr muse::RetCode CorruptedMeasureCode("engraving/corrupted-measure");
inline constexpr muse::RetCode CannotRemoveKeySigCode("engraving/cannot-remove-key-sig");
inline constexpr muse::RetCode CannotJoinMeasureStafftypeChangeCode("engraving/cannot-join-measure-stafftype-change");
inline constexpr muse::RetCode CannotRepeatSelectionCode("engraving/cannot-repeat-selection");
inline constexpr muse::RetCode TransposeNoFretDiagramCode("engraving/transpose-no-fret-diagram");
inline constexpr muse::RetCode CannotExplodeImplodeLocalTimesigCode("engraving/cannot-explode-implode-local-timesig");
inline constexpr muse::RetCode NoSpaceForTupletCode("engraving/no-space-for-tuplet");
inline constexpr muse::RetCode TupletNoteValueTooShortCode("engraving/tuplet-note-value-too-short");
inline constexpr muse::RetCode TupletRatioNotPossibleCode("engraving/tuplet-ratio-not-possible");

/// A successful muse::Ret that still has something to tell the user
muse::Ret make_ok_with_warning(const muse::RetCode& warning);

/// The warning that a successful `ret` carries, if any
std::optional<muse::RetCode> warningFromRet(const muse::Ret& ret);
}
