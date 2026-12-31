/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#include "editerrorscontroller.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "types/translatablestring.h"

#include "engraving/editing/editerror.h"

#include "log.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

namespace {
struct ErrorTexts {
    RetCode code;
    TranslatableString title;
    TranslatableString message;
};
}

static const ErrorTexts* findErrorTexts(const RetCode& code)
{
    static const std::vector<ErrorTexts> ERROR_TEXTS {
        { NoNoteSelectedCode,
          TranslatableString("notation", "No note selected"),
          TranslatableString("notation", "Please select a note and retry") },
        { NoChordRestSelectedCode,
          TranslatableString("notation", "No chord/rest selected"),
          TranslatableString("notation", "Please select a chord or rest and retry") },
        { NoLyricsSelectedCode,
          TranslatableString("notation", "No note or lyrics selected"),
          TranslatableString("notation", "Please select a note or lyrics and retry") },
        { NoNoteRestSelectedCode,
          TranslatableString("notation", "No note or rest selected"),
          TranslatableString("notation", "Please select a note or rest and retry") },
        { NoFlippableSelectedCode,
          TranslatableString("notation", "No flippable element selected"),
          TranslatableString("notation", "Please select an element that can be flipped and retry") },
        { NoMeasureSelectedCode,
          TranslatableString("notation", "No measure selected"),
          TranslatableString("notation", "Please select a measure and retry") },
        { NoStaffSelectedCode,
          TranslatableString("notation", "No staff selected"),
          TranslatableString("notation", "Please select one or more staves and retry") },
        { NoNoteFiguredbassSelectedCode,
          TranslatableString("notation", "No note or figured bass selected"),
          TranslatableString("notation", "Please select a note or figured bass and retry") },
        { NoNoteRestHarmonySelectedCode,
          TranslatableString("notation", "No note or rest or chord symbol selected"),
          TranslatableString("notation", "Please select a note or rest or chord symbol and retry") },
        { CannotInsertTupletCode,
          TranslatableString("notation", "Cannot insert chord/rest in tuplet"),
          {} },
        { CannotSplitTupletCode,
          TranslatableString("notation", "Cannot split tuplet"),
          {} },
        { CannotSplitMeasureFirstBeatCode,
          TranslatableString("notation", "Cannot split measure at the first beat"),
          {} },
        { CannotSplitMeasureTupletCode,
          TranslatableString("notation", "Cannot split measure here"),
          TranslatableString("notation", "Cannot split tuplet") },
        { InsufficientMeasuresCode,
          TranslatableString("notation", "Cannot create measure repeat here"),
          TranslatableString("notation", "Insufficient or unequal measures") },
        { CannotSplitMeasureRepeatCode,
          TranslatableString("notation", "Cannot split measure repeat"),
          TranslatableString("notation", "Please select a note or rest and retry") },
        { CannotSplitMeasureTooShortCode,
          TranslatableString("notation", "This measure is too short to be split"),
          {} },
        { CannotRemoveTimeTupletCode,
          TranslatableString("notation", "Cannot remove time from tuplet"),
          TranslatableString("notation", "Please select the complete tuplet and retry") },
        { CannotRemoveTimeMeasureRepeatCode,
          TranslatableString("notation", "Cannot remove time from measure repeat"),
          TranslatableString("notation", "Please select the complete measure repeat and retry") },
        { NoDestCode,
          TranslatableString("notation", "No destination to paste"),
          {} },
        { SourcePartialTupletCode,
          TranslatableString("notation", "This selection cannot be copied"),
          TranslatableString("notation", "Please select all notes that are part of this tuplet and try again.") },
        { DestTupletCode,
          TranslatableString("notation", "Cannot paste into tuplet"),
          {} },
        { TupletCrossesBarCode,
          TranslatableString("notation", "Tuplet cannot cross barlines"),
          {} },
        { DestLocalTimeSignatureCode,
          TranslatableString("notation", "Cannot paste between different local time signatures"),
          {} },
        { SourcePartialTremoloCode,
          TranslatableString("notation", "This selection cannot be copied"),
          TranslatableString("notation", "Please select all notes that are part of this tremolo and try again.") },
        { DestTremoloCode,
          TranslatableString("notation", "Cannot paste in tremolo"),
          {} },
        { NoMimeCode,
          TranslatableString("notation", "Nothing to paste"),
          {} },
        { DestNoCrCode,
          TranslatableString("notation", "Destination is not a chord or rest"),
          {} },
        { CannotChangeLocalTimesigMeasureNotEmptyCode,
          TranslatableString("notation", "Cannot change local time signature"),
          TranslatableString("notation", "Measure is not empty") },
        { CannotChangeLocalTimesigHasExcerptsCode,
          TranslatableString("notation", "Cannot change local time signature"),
          TranslatableString("notation", "This score already has part scores. Changing local time "
                                         "signatures while part scores are present is not yet supported.") },
        { CorruptedMeasureCode,
          TranslatableString("notation", "Cannot change time signature in front of a corrupted measure"),
          {} },
        { CannotRemoveKeySigCode,
          TranslatableString("notation", "This key signature cannot be deleted"),
          TranslatableString("notation", "Please replace it with a key signature from the palettes instead.") },
        { CannotJoinMeasureStafftypeChangeCode,
          TranslatableString("notation", "These measures cannot be joined"),
          TranslatableString("notation", "Please remove the staff type change and retry.") },
        { CannotRepeatSelectionCode,
          TranslatableString("notation", "Can’t repeat this selection"),
          TranslatableString("notation",
                             "Make a list selection of notes or rests on the same beat or any range selection and retry.") },
        { TransposeNoFretDiagramCode,
          TranslatableString("notation", "Some fretboard diagrams could not be transposed"),
          TranslatableString("notation",
                             "Fretboard diagrams that could not be transposed have been left blank. You can undo this action if required.") },
        { CannotExplodeImplodeLocalTimesigCode,
          TranslatableString("notation", "Can’t explode or implode"),
          TranslatableString("notation", "Cannot explode or implode between different local time signatures") },
        { NoSpaceForTupletCode,
          TranslatableString("notation", "Cannot create tuplet"),
          TranslatableString("notation", "There isn’t enough space for the tuplet before the end of the measure "
                                         "(or of the tuplet it would be nested in).") },
        { TupletNoteValueTooShortCode,
          TranslatableString("notation", "Cannot create tuplet"),
          TranslatableString("notation", "Note value is too short") },
        { TupletRatioNotPossibleCode,
          TranslatableString("notation", "Cannot create tuplet"),
          TranslatableString("notation", "This ratio cannot be used for a tuplet of this duration.") },
    };

    const auto it = std::find_if(ERROR_TEXTS.begin(), ERROR_TEXTS.end(), [&code](const ErrorTexts& texts) {
        return texts.code == code;
    });
    return it != ERROR_TEXTS.end() ? &*it : nullptr;
}

/// The key under which "don't show again" is stored: "NO_NOTE_SELECTED" for "engraving/no-note-selected".
/// Changing it would discard the choices that users have already made.
static std::string settingsKey(const RetCode& code)
{
    std::string key(code.key());
    for (char& c : key) {
        c = c == '-' ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return key;
}

EditErrorsController::EditErrorsController(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

void EditErrorsController::announce(const String& announcement)
{
#ifndef ENGRAVING_NO_ACCESSIBILITY
    accessibilityController()->announce(announcement);
#else
    (void)announcement;
#endif
}

void EditErrorsController::showError(const Ret& ret)
{
    TRACEFUNC;

    const std::optional<RetCode> code = ret ? warningFromRet(ret) : ret.code();
    if (!code || code == m_currentDialogError) {
        return;
    }

    const ErrorTexts* texts = findErrorTexts(*code);
    if (!texts) {
        if (code->module() == "engraving") {
            LOGW() << "No message for error: " << std::string(code->value());
        }
        return;
    }

    if (!configuration()->needToShowMScoreError(settingsKey(*code))) {
        // screen reader users still need to know why nothing was entered
        if (code == NoSpaceForTupletCode) {
            announce(muse::mtrc("notation", "Cannot create tuplet: not enough space"));
        } else if (code == TupletNoteValueTooShortCode) {
            announce(muse::mtrc("notation", "Cannot create tuplet: note value is too short"));
        } else if (code == TupletRatioNotPossibleCode) {
            announce(muse::mtrc("notation", "This ratio cannot be used for a tuplet of this duration."));
        }
        return;
    }

    m_currentDialogError = code;

    interactive()->info(texts->title.translated().toStdString(), texts->message.translated().toStdString(), {}, 0,
                        IInteractive::Option::WithIcon | IInteractive::Option::WithDontShowAgainCheckBox)
    .onResolve(this, [this, code = *code](const IInteractive::Result& res) {
        if (!res.showAgain()) {
            configuration()->setNeedToShowMScoreError(settingsKey(code), false);
        }
        m_currentDialogError.reset();
    });
}
