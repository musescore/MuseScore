/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include "notationcommandcontroller.h"

#include "global/containers.h"
#include "global/io/file.h"
#include "global/translation.h"
#include "global/types/ret.h"

#include "engraving/dom/accidental.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/text.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/sig.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tuplet.h"
#include "engraving/editing/noteinput.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationautomation.h" // IWYU pragma: keep
#include "notation/inotationelements.h"
#include "notation/inotationmidiinput.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationplayback.h" // IWYU pragma: keep
#include "notation/inotationselection.h"
#include "notation/inotationstyle.h"
#include "notation/inotationundostack.h"
#include "notation/inotationinteraction.h"

#include "../notationcommands.h"
#include "playback/playbackcommands.h"

#include "log.h"

using namespace mu;
using namespace muse;
using namespace muse::io;
using namespace muse::rcommand;
using namespace mu::notation;
using namespace mu::engraving;

static constexpr bool DONT_PLAY_CHORD = false;

static const muse::Uri NOTATION_REVIEW_PAGE_URI("musescore://notation/review");

using EngravingDebuggingOptions = engraving::IEngravingConfiguration::DebuggingOptions;
static const std::map<muse::rcommand::Command, bool EngravingDebuggingOptions::*> s_debuggingCommands = {
    { SHOW_ELEMENT_BOUNDING_RECTS_COMMAND, &EngravingDebuggingOptions::showElementBoundingRects },
    { COLOR_ELEMENT_SHAPES_COMMAND, &EngravingDebuggingOptions::colorElementShapes },
    { SHOW_SEGMENT_SHAPES_COMMAND, &EngravingDebuggingOptions::showSegmentShapes },
    { COLOR_SEGMENT_SHAPES_COMMAND, &EngravingDebuggingOptions::colorSegmentShapes },
    { SHOW_SKYLINES_COMMAND, &EngravingDebuggingOptions::showSkylines },
    { SHOW_SYSTEM_BOUNDING_RECTS_COMMAND, &EngravingDebuggingOptions::showSystemBoundingRects },
    { SHOW_ELEMENT_MASKS_COMMAND, &EngravingDebuggingOptions::showElementMasks },
    { SHOW_LINE_ATTACH_POINTS_COMMAND, &EngravingDebuggingOptions::showLineAttachPoints },
    { MARK_EMPTY_STAFF_COMMAND, &EngravingDebuggingOptions::markEmptyStaffVisibilityOverrides },
    { MARK_CORRUPTED_MEASURES_COMMAND, &EngravingDebuggingOptions::markCorruptedMeasures },
    { SHOW_GAP_RESTS_COMMAND, &EngravingDebuggingOptions::showGapRests },
    { SHOW_ORIGIN_AND_COMBINED_COMMAND, &EngravingDebuggingOptions::showOriginAndCombinedStaves },
};

//! NOTE Just for more readable
using Controller = NotationCommandController;
using Interaction = INotationInteraction;

void NotationCommandController::init()
{
    TRACEFUNC;

    // global commands
    registerCommand<CancelCommand>(&Controller::resetState);
    registerCommand<UndoCommand>(&Controller::undo);
    registerCommand<RedoCommand>(&Controller::redo);

    // editing commands
    registerCommand<CopyCommand>(&Controller::copySelection);
    registerCommand<CopyPasteSwapCommand>(&Controller::copyPasteSwap);
    registerCommand<CopyLyricsCommand>(&Controller::copyLyrics);
    registerCommand<CutCommand>(&Controller::cutSelection);
    registerCommand<PasteCommand>(&Controller::pasteSelection);
    registerCommand<DeleteCommand>(&Controller::deleteSelection);

    // remove commands
    registerCommand<RemoveSelectedRangeCommand>(&Controller::removeSelectedRange);
    registerCommand<RemoveEmptyTrailingMeasuresCommand>(&Controller::removeEmptyTrailingMeasures);

    // navigation and selection commands

    registerCommand<SelectCommand>(&Controller::select);
    registerCommand<AddToSelectionCommand>(&Controller::addToSelection);
    registerCommand<OpenSelectionOptionsCommand>(&Controller::openSelectionMoreOptions);
    registerCommand<ShowLocationCommand>(&Controller::showLocation);

    // note input commands
    registerCommand<ToggleNoteInputCommand>(&Controller::toggleNoteInput);
    registerCommand<ToggleInsertModeCommand>(&Controller::toggleNoteInputInsert);
    registerCommand<RealtimeAdvanceCommand>(&Controller::realtimeAdvance);

    registerCommand<SetDurationCommand>(&Controller::setDuration);
    registerCommand<ChangeDurationCommand>(&Controller::changeDuration);

    registerCommand<ToggleDotsCommand>(&Controller::toggleDots);
    registerCommand<ToggleRestCommand>([this]() { return toggleRest(); });

    registerRequestCommand<RequestNoteInputStateCommand>(&Controller::requestNoteInputState);

    registerCommand<AddNoteCommand>(&Controller::addNote);

    registerCommand<ToggleAccidentalCommand>(&Controller::toggleAccidental);

    registerCommand<UseVoiceCommand>(&Controller::changeVoice);
    registerCommand<SwapVoicesCommand>(&Controller::swapVoices);

    registerCommand<AddTupletCommand>(&Controller::putTuplet);
    registerCommand<OpenTupletConfigureCommand>([this]() { return openTupletOtherDialog(); });

    registerCommand<AddBoxesCommand>(&Controller::addBoxes);
    registerCommand<AddGraceNoteCommand>(&Controller::addGraceNotes);
    registerCommand<AddIntervalCommand>(&Controller::addInterval);
    registerCommand<AddTextCommand>(&Controller::addText);
    registerCommand<SetBeamCommand>(&Controller::setBeamMode);
    registerCommand<SetBeamSelectedRangeCommand>(&Controller::setBeamSelectedRange);
    registerCommand<AddOrnamentCommand>(&Controller::addOrnament);
    registerCommand<AddFretCommand>(&Controller::addFret);
    registerCommand<ToggleTieCommand>(&Controller::addTie);
    registerCommand<AddSlurCommand>(&Controller::addSlur);
    registerCommand<ToggleLaissezVibrerCommand>(&Controller::addLaissezVib);

    registerCommand<EditTextAdvanceCommand>(&Controller::editTextAdvance);
    registerCommand<EditTextFontStyleCommand>(&Controller::toggleFontStyle);
    registerCommand<EditTextValignCommand>(&Controller::toggleValign);
    registerCommand<TextNavigateCommand>(&Controller::navigateToText);
    registerCommand<LyricsNavigateCommand>(&Controller::navigateToLyrics);

    // lyrics editing commands
    registerCommand<EditLyricsAddMelismaCommand>(&Controller::addMelisma);
    registerCommand<EditLyricsAddVerseCommand>(&Controller::addLyricsVerse);

    registerCommand<ExtendToNextNoteCommand>(&Controller::extendToNextNote);

    registerCommand<ToggleArticulationCommand>(&Controller::toggleArticulation);

    registerCommand<FlipCommand>(&Controller::flipSelection);
    registerCommand<FlipHorizontallyCommand>(&Controller::flipSelectionHorizontally);

    registerCommand<AddDrumNoteCommand>(&Controller::addDrumNote);

    registerCommand<EnterRestCommand>(&Controller::putRestToSelection);

    registerCommand<AddFretboardDiagramCommand>(&Controller::addFretboardDiagram);

    registerCommand<AddOttavaCommand>(&Controller::addOttava);
    registerCommand<AddHairpinCommand>(&Controller::addHairpin);
    registerCommand<ChangeDynamicCommand>(&Controller::changeDynamic);

    registerCommand<AddDynamicCommand>(&Controller::addDynamic);
    registerCommand<AddNoteLineCommand>(&Controller::addNoteLine);

    registerCommand<AddBoxLineCommand>(&Controller::addBoxLine);

    registerCommand<AddImageCommand>(&Controller::addImage);

    registerCommand<ToggleBowCommand>(&Controller::toggleBow);

    registerCommand<AddFiguredBassCommand>(&Controller::addFiguredBass);

    // add brackets commands
    registerCommand<AddAccidentalBracketsCommand>(&Controller::addAccidentalBrackets);
    registerCommand<ToggleParenthesesCommand>(&Controller::toggleParentheses);

    // clef commands
    registerCommand<AddClefCommand>(&Controller::insertClef);

    registerCommand<AddFullMeasureRestCommand>(&Controller::addFullMeasureRest);

    registerCommand<SwapChordRestCommand>(&Controller::swapChordRest);
    registerCommand<ChangeLeadingSpaceCommand>(&Controller::changeLeadingSpace);

    // move commands
    registerCommand<MoveHorizontalCommand>(&Controller::moveHorizontal);
    registerCommand<CrossStaffMoveCommand>(&Controller::crossStaffMove);
    registerCommand<ChangePitchCommand>(&Controller::changePitch);
    registerCommand<MoveMeasureToSystemCommand>(&Controller::moveMeasureToSystem);
    registerCommand<MoveSystemToPageCommand>(&Controller::moveSystemToPage);

    // properties commands
    registerCommand<ToggleVisibleCommand>(&Controller::toggleVisible);

    // snap commands
    registerCommand<ToggleSnapToCommand>(&Controller::toggleSnapTo);

    // layout commands
    registerCommand<ToggleLayoutBreakCommand>(&Controller::toggleLayoutBreak);

    registerCommand<ApplySystemLockCommand>(&Controller::applySystemLock);
    registerCommand<ToggleSystemLockCommand>(&Controller::toggleSystemLock);
    registerCommand<ApplyPageLockCommand>(&Controller::applyPageLock);
    registerCommand<TogglePageLockCommand>(&Controller::togglePageLock);
    registerCommand<ToggleScoreLockCommand>(&Controller::toggleScoreLock);
    registerCommand<ToggleScorePageLockCommand>(&Controller::toggleScorePageLock);
    registerCommand<LockAllSystemsAndPagesCommand>(&Controller::lockAllSystemsAndPages);
    registerCommand<RemoveLayoutBreaksAndLocksCommand>(&Controller::removeLayoutBreaksAndLocks);

    registerCommand<MakeIntoSystemCommand>(&Controller::makeIntoSystem);
    registerCommand<MakeIntoPageCommand>(&Controller::makeIntoPage);

    registerCommand<SplitMeasureCommand>(&Controller::splitMeasure);
    registerCommand<JoinMeasuresCommand>(&Controller::joinMeasures);
    registerCommand<ChangeStretchCommand>(&Controller::changeStretch);
    registerCommand<ResetStretchCommand>(&Controller::resetStretch);

    // open properties
    registerCommand<OpenPageSettingsCommand>(&Controller::openPageSettingsDialog);
    registerCommand<OpenStaffPropertiesCommand>(&Controller::openStaffProperties);
    registerCommand<OpenEditStringsCommand>(&Controller::openEditStringsDialog);
    registerCommand<OpenBreaksCommand>(&Controller::openBreaksDialog);
    registerCommand<OpenStaffTextPropertiesCommand>(&Controller::openStaffTextPropertiesDialog);
    //! NOTE Staff and system text share one dialog: it picks the title from the
    //! edited element type.
    registerCommand<OpenSystemTextPropertiesCommand>(&Controller::openStaffTextPropertiesDialog);
    registerCommand<OpenMeasurePropertiesCommand>(&Controller::openMeasurePropertiesDialog);
    registerCommand<OpenTransposeCommand>(&Controller::openTransposeDialog);
    registerCommand<OpenPartsCommand>(&Controller::openPartsDialog);
    registerCommand<OpenEditGridSizeCommand>(&Controller::openEditGridSizeDialog);
    registerCommand<OpenRealizeChordSymbolsCommand>(&Controller::openRealizeChordSymbolsDialog);

    // style commands
    registerCommand<LoadStyleCommand>(&Controller::loadStyle);
    registerCommand<SaveStyleCommand>(&Controller::saveStyle);
    registerCommand<OpenEditStyleCommand>(&Controller::openEditStyleDialog);
    registerCommand<ToggleConcertPitchCommand>(&Controller::toggleConcertPitch);

    // reset commands
    registerCommand<ResetTextStyleOverridesCommand>(&Controller::resetTextStyleOverrides);
    registerCommand<ResetBeamsCommand>(&Controller::resetBeams);
    registerCommand<ResetShapesAndPositionsCommand>(&Controller::resetShapesAndPositions);
    registerCommand<ResetToDefaultLayoutCommand>(&Controller::resetToDefaultLayout);

    // appearance commands
    registerCommand<FreezeCurrentPlacementCommand>(&Controller::freezeCurrentPlacement);

    // show commands
    registerCommand<ToggleScoreConfigCommand>(&Controller::toggleScoreConfig);

    // staff commands
    registerCommand<StaffImplodeExplodeCommand>(&Controller::implodeExplodeStaff);

    // slash commands
    registerCommand<SlashFillCommand>(&Controller::slashFill);
    registerCommand<SlashRhythmCommand>(&Controller::slashRhythm);

    // spelling commands
    registerCommand<OptimizeEnharmonicSpellingCommand>(&Controller::optimizeEnharmonicSpelling);
    registerCommand<RespellPitchesCommand>(&Controller::respellPitches);
    registerCommand<ChangeEnharmonicSpellingCommand>(&Controller::changeEnharmonicSpelling);

    // screen commands
    registerCommand<ScreenPutNoteCommand>(&Controller::putNote);
    registerCommand<ScreenRemoveNoteCommand>(&Controller::removeNote);
    registerCommand<ScreenEditTextCommand>(&Controller::startEditSelectedText);
    registerCommand<ScreenEditElementCommand>(&Controller::startEditSelectedElement);

    // others commands
    registerCommand<RegroupRhythmsCommand>(&Controller::regroupRhythms);
    registerCommand<ResequenceRehearsalMarksCommand>(&Controller::resequenceRehearsalMarks);
    registerCommand<UnrollRepeatsCommand>(&Controller::unrollRepeats);
    registerCommand<RepeatSelectionCommand>(&Controller::repeatSelection);
    registerCommand<TransposeSemitoneCommand>(&Controller::transposeSemitone);
    registerCommand<ToggleMmrestCommand>(&Controller::toggleMmrest);
    registerCommand<ToggleHideEmptyStavesCommand>(&Controller::toggleHideEmptyStaves);
    registerCommand<MirrorNoteheadCommand>(&Controller::mirrorNotehead);
    registerCommand<SetVisibleCommand>(&Controller::setVisible);
    registerCommand<ToggleAutoplaceCommand>(&Controller::toggleAutoplace);

    registerCommand<ChangeVoiceAssignmentCommand>(&Controller::changeVoiceAssignment);

    registerCommand<ToggleAutomationCommand>(&Controller::toggleAutomation);
    registerCommand<SelectAutomationTypeCommand>(&Controller::selectAutomationType);
    registerCommand<AutomationNavigateCommand>(&Controller::automationNavigate);
    registerCommand<AutomationNudgeCommand>(&Controller::automationNudge);
    registerCommand<AutomationDeleteCommand>(&Controller::automationDelete);

    registerCommand<EnterRestTabCommand>(&Controller::putRestToSelection);

    registerCommand<AddGuitarBendCommand>(&Controller::addGuitarBend);

    registerCommand<AddHammerOnPullOffCommand>(&Controller::addHammerOnPullOff);

    // diagnostic commands
    registerCommand<CheckForScoreCorruptionsCommand>(&Controller::checkForScoreCorruptions);

    // debugging commands
    for (auto& [command, member] : s_debuggingCommands) {
        registerCommand(command, [this, member = member]() {
            EngravingDebuggingOptions options = engravingConfiguration()->debuggingOptions();
            options.*member = !(options.*member);
            engravingConfiguration()->setDebuggingOptions(options);
        });
    }

    // listen on state changes
    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        auto notation = projectSession()->currentNotation();
        if (notation) {
            auto interaction = notation->interaction();

            interaction->selectionChanged().onNotify(this, [this]() {
                m_selectionChanged.notify();
            }, Asyncable::Mode::SetReplace);

            interaction->noteInput()->stateChanged().onNotify(this, [this]() {
                m_noteInputStateChanged.notify();
            }, Asyncable::Mode::SetReplace);

            interaction->textEditingStarted().onNotify(this, [this]() {
                m_textEditingChanged.send(true);
            }, Asyncable::Mode::SetReplace);
            interaction->textEditingEnded().onReceive(this, [this](TextBase*) {
                m_textEditingChanged.send(false);
            }, Asyncable::Mode::SetReplace);

            interaction->scoreConfigChanged().onReceive(this, [this](ScoreConfigType configType) {
                m_scoreConfigChanged.send(configType);
            }, Asyncable::Mode::SetReplace);

            auto undoStack = notation->undoStack();
            undoStack->stackChanged().onNotify(this, [this]() {
                m_stackChanged.notify();
            }, Asyncable::Mode::SetReplace);

            notation->style()->styleChanged().onNotify(this, [this]() {
                m_currentNotationStyleChanged.notify();
            }, Asyncable::Mode::SetReplace);

            if (const IMasterNotationPtr masterNotation = notation->masterNotation()) {
                masterNotation->automation()->automationModeEnabledChanged().onNotify(this, [this]() {
                    m_automationModeEnabledChanged.notify();
                }, Asyncable::Mode::SetReplace);
            }

            notation->viewModeChanged().onNotify(this, [this]() {
                m_viewModeChanged.notify();
            }, Asyncable::Mode::SetReplace);
        }

        m_textEditingChanged.send(isTextEditing());
        m_noteInputStateChanged.notify();
        m_currentNotationStyleChanged.notify();
        m_viewModeChanged.notify();
        m_hasNotationChanged.send(hasNotation());
    });

    playbackController()->isPlayingChanged().onReceive(this, [this](bool) {
        m_isNoteInputAllowedChanged.send(isNoteInputAllowed());
    }, Asyncable::Mode::SetReplace);
}

bool NotationCommandController::hasNotation() const
{
    return currentNotation() != nullptr;
}

muse::async::Channel<bool> NotationCommandController::hasNotationChanged() const
{
    return m_hasNotationChanged;
}

INotationPtr NotationCommandController::currentNotation() const
{
    return projectSession()->currentNotation();
}

IMasterNotationPtr NotationCommandController::currentMasterNotation() const
{
    return projectSession()->masterNotation();
}

INotationInteractionPtr NotationCommandController::currentNotationInteraction() const
{
    return currentNotation() ? currentNotation()->interaction() : nullptr;
}

INotationSelectionPtr NotationCommandController::currentNotationSelection() const
{
    return currentNotationInteraction() ? currentNotationInteraction()->selection() : nullptr;
}

INotationElementsPtr NotationCommandController::currentNotationElements() const
{
    return currentNotation() ? currentNotation()->elements() : nullptr;
}

muse::async::Notification NotationCommandController::currentNotationChanged() const
{
    return projectSession()->currentNotationChanged();
}

muse::async::Notification NotationCommandController::currentMasterNotationChanged() const
{
    return projectSession()->masterNotationChanged();
}

INotationNoteInputPtr NotationCommandController::currentNotationNoteInput() const
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return nullptr;
    }

    return interaction->noteInput();
}

INotationUndoStackPtr NotationCommandController::currentNotationUndoStack() const
{
    auto notation = currentNotation();
    if (!notation) {
        return nullptr;
    }

    return notation->undoStack();
}

INotationMidiInputPtr NotationCommandController::currentNotationMidiInput() const
{
    auto notation = currentNotation();
    if (!notation) {
        return nullptr;
    }

    return notation->midiInput();
}

mu::engraving::Score* NotationCommandController::currentNotationScore() const
{
    return currentNotationElements() ? currentNotationElements()->msScore() : nullptr;
}

INotationStylePtr NotationCommandController::notationStyle() const
{
    auto notation = currentNotation();
    if (!notation) {
        return nullptr;
    }

    return notation->style();
}

muse::async::Notification NotationCommandController::notationStyleChanged() const
{
    return m_currentNotationStyleChanged;
}

muse::Ret NotationCommandController::resetState()
{
    TRACEFUNC;

    if (playbackController()->isPlaying()) {
        commandDispatcher()->dispatch(playback::StopCommand {});
    }

    auto noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (noteInput->isNoteInputMode()) {
        noteInput->forgetPendingTuplets();

        // Escape cancels one level of a pending tuplet, else ends note input
        if (noteInput->tupletPending()) {
            noteInput->cancelPendingTuplet();
            return muse::make_ok();
        }

        noteInput->endNoteInput();
        return muse::make_ok();
    }

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->isGripEditStarted()) {
        // Exit grip edit but leave element selected
        interaction->endEditElement();
        return muse::make_ok();
    }

    if (interaction->isTextEditingStarted()) {
        interaction->endEditElement();
        return muse::make_ok();
    } else if (interaction->isEditingElement()) {
        interaction->endEditElement();
    }

    if (!interaction->selection()->isNone()) {
        interaction->clearSelection();
    }

    if (automation()) {
        automation()->resetEditStateRequested().notify();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::undo()
{
    // the first undo cancels a pending tuplet, as Escape does
    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (noteInput && noteInput->tupletPending()) {
        noteInput->cancelPendingTuplet();
        return muse::make_ok();
    }

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->undo();

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::redo()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->redo();

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::copySelection()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->copySelection();
    return muse::make_ok();
}

muse::Ret NotationCommandController::select(const SelectCommand& command)
{
    return select(command.target, command.playMode);
}

muse::Ret NotationCommandController::select(SelectionTarget target, PlayMode playMode)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    Ret ret = interaction->select(target);
    if (!ret) {
        return ret;
    }

    seekSelectedElement();
    if (playMode != PlayMode::NoPlay) {
        playSelectedElement(playMode == PlayMode::PlayChord);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addToSelection(const AddToSelectionCommand& command)
{
    return addToSelection(command.target);
}

muse::Ret NotationCommandController::addToSelection(SelectionTarget target)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    return interaction->addToSelection(target);
}

bool NotationCommandController::isNoteInputAllowed() const
{
    return !playbackController()->isPlaying();
}

muse::async::Channel<bool> NotationCommandController::isNoteInputAllowedChanged() const
{
    return m_isNoteInputAllowedChanged;
}

muse::async::Notification NotationCommandController::noteInputStateChanged() const
{
    return m_noteInputStateChanged;
}

bool NotationCommandController::isNoteInputMode() const
{
    auto noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return false;
    }

    return noteInput->isNoteInputMode();
}

NoteInputMethod NotationCommandController::noteInputMethod() const
{
    auto noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return NoteInputMethod::UNKNOWN;
    }

    return noteInput->state().noteEntryMethod();
}

muse::Ret NotationCommandController::toggleNoteInput(const ToggleNoteInputCommand& command)
{
    return toggleNoteInput(command.method);
}

muse::Ret NotationCommandController::toggleNoteInput(NoteInputMethod method)
{
    TRACEFUNC;

    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (method == NoteInputMethod::DEFAULT) {
        method = configuration()->defaultNoteInputMethod();
    }

    if (!noteInput->isNoteInputMode()) {
        noteInput->startNoteInput(method);
    } else if (noteInput->usingNoteInputMethod(method)) {
        noteInput->endNoteInput();
    } else {
        noteInput->setNoteInputMethod(method);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleNoteInputInsert()
{
    if (!currentNotationNoteInput()->usingNoteInputMethod(NoteInputMethod::TIMEWISE)) {
        toggleNoteInput(NoteInputMethod::TIMEWISE);
    } else {
        toggleNoteInput(NoteInputMethod::BY_NOTE_NAME);
    }
    return muse::make_ok();
}

muse::RetVal<RequestNoteInputStateCommand::Output> NotationCommandController::requestNoteInputState() const
{
    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return muse::RetVal<RequestNoteInputStateCommand::Output>::make_ret(Ret::Code::InternalError);
    }

    RequestNoteInputStateCommand::Output output;
    output.enabled = noteInput->isNoteInputMode();
    if (output.enabled) {
        const NoteInputState& state = noteInput->state();
        output.method = state.noteEntryMethod();
    }

    return muse::RetVal<RequestNoteInputStateCommand::Output>::make_ok(output);
}

muse::Ret NotationCommandController::flipSelection()
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->flipSelection();
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleVisible()
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleVisible();
    return muse::make_ok();
}

muse::Ret NotationCommandController::flipSelectionHorizontally()
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->flipSelectionHorizontally();
    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::extendToNextNote()
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->extendToNextNote();
    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::addNote(const AddNoteCommand& command)
{
    return addNote(command.note, command.mode);
}

muse::Ret NotationCommandController::addNote(NoteName note, NoteAddingMode mode)
{
    NoteInputParams params;
    const bool addFlag = mode == NoteAddingMode::CurrentChord;
    bool ok = mu::engraving::NoteInput::resolveNoteInputParams(currentNotationScore(), static_cast<int>(note), addFlag, params);
    if (!ok) {
        LOGE() << "Could not resolve note input params, note: " << (int)note << ", addFlag: " << addFlag;
        return muse::make_ret(Ret::Code::InternalError);
    }

    doAddNote(params, mode);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addDrumNote(const AddDrumNoteCommand& command)
{
    TRACEFUNC;

    NoteInputParams noteInputParams;
    noteInputParams.drumPitch = command.pitch;

    doAddNote(noteInputParams, command.mode);

    return muse::make_ok();
}

void NotationCommandController::doAddNote(const NoteInputParams& params, const NoteAddingMode& addingMode)
{
    TRACEFUNC;

    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return;
    }

    startNoteInput();
    if (!noteInput->isNoteInputMode()) {
        return;
    }

    if (addingMode == NoteAddingMode::NextChord) {
        if (noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)) {
            noteInput->setRestMode(false);
            noteInput->setInputNote(params);

            if (configuration()->isPlayPreviewNotesInInputByDuration()) {
                const NoteInputState& state = noteInput->state();
                playbackController()->playNotes(state.notes(), state.staffIdx(), state.segment());
            }
            return;
        }
    }

    auto addNote = [this, noteInput, params, addingMode]() {
        noteInput->addNote(params, addingMode);
        seekAndPlaySelectedElement();
    };

    Ret ret = noteInput->canAddNote(addingMode);
    if (!ret) {
        interactive()->askToContinue(ret).onResolve(this, [addNote](bool proceed) {
            if (proceed) {
                addNote();
            }
        });
        return;
    }

    addNote();
}

muse::Ret NotationCommandController::setDuration(const SetDurationCommand& command)
{
    return setDuration(command.duration);
}

muse::Ret NotationCommandController::setDuration(DurationType duration)
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (interaction->selection()->isNone()) {
        if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        startNoteInput();
    }
    if (noteInput->isNoteInputMode() && !noteInput->state().isValid()) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    noteInput->setDuration(duration);

    if (noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
        || noteInput->usingNoteInputMethod(NoteInputMethod::RHYTHM)) {
        seekAndPlaySelectedElement();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleRest()
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (interaction->selection()->isNone()) {
        if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        startNoteInput();
    }

    noteInput->toggleRest();

    if (noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
        || noteInput->usingNoteInputMethod(NoteInputMethod::RHYTHM)) {
        seekSelectedElement();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::putRestToSelection()
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->putRestToSelection();
    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleDots(const ToggleDotsCommand& command)
{
    return toggleDots(command.dots);
}

muse::Ret NotationCommandController::toggleDots(uint dots)
{
    TRACEFUNC;

    if (dots > engraving::MAX_DOTS) {
        return muse::make_ret(Ret::Code::BadArgs);
    }

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (interaction->selection()->isNone()) {
        if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        startNoteInput();
    }

    if (!noteInput->isNoteInputMode() || !configuration()->addAccidentalDotsArticulationsToNextNoteEntered()) {
        interaction->toggleDotsForSelection(dots);
        return muse::make_ok();
    }

    noteInput->toggleDots(dots);

    if (noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
        || noteInput->usingNoteInputMethod(NoteInputMethod::RHYTHM)) {
        seekAndPlaySelectedElement();
    }

    return muse::make_ok();
}

DurationType NotationCommandController::currentDurationType() const
{
    constexpr DurationType INVALID_DURATION_TYPE = DurationType::V_INVALID;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return INVALID_DURATION_TYPE;
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return INVALID_DURATION_TYPE;
    }

    INotationSelectionPtr selection = interaction->selection();
    if (!selection) {
        return INVALID_DURATION_TYPE;
    }

    if (noteInput->isNoteInputMode()) {
        return noteInput->state().duration().type();
    }

    if (selection->isNone() || selection->isRange()) {
        return INVALID_DURATION_TYPE;
    }

    const std::vector<EngravingItem*>& selectedElements = selection->elements();
    if (selectedElements.empty()) {
        return INVALID_DURATION_TYPE;
    }

    auto elementToChordRest = [](const EngravingItem* element) -> const ChordRest* {
        if (!element) {
            return nullptr;
        }
        if (element->isChordRest()) {
            return toChordRest(element);
        }
        if (element->isNote()) {
            return toNote(element)->chord();
        }
        if (element->isStem()) {
            return toStem(element)->chord();
        }
        if (element->isHook()) {
            return toHook(element)->chord();
        }
        return nullptr;
    };

    DurationType result = INVALID_DURATION_TYPE;
    bool isFirstElement = true;
    for (const EngravingItem* element: selectedElements) {
        const ChordRest* chordRest = elementToChordRest(element);
        if (!chordRest) {
            continue;
        }

        if (isFirstElement) {
            result = chordRest->durationType().type();
            isFirstElement = false;
        } else if (result != chordRest->durationType().type()) {
            return INVALID_DURATION_TYPE;
        }
    }

    return result;
}

int NotationCommandController::currentDotCount() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return 0;
    }

    return interaction->noteInput()->state().duration().dots();
}

bool NotationCommandController::tupletPending() const
{
    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    return noteInput && noteInput->tupletPending();
}

bool NotationCommandController::currentIsRest() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return false;
    }

    if (noteInput->isNoteInputMode()) {
        return noteInput->state().rest();
    }

    INotationSelectionPtr selection = interaction->selection();
    if (!selection) {
        return false;
    }

    if (selection->isNone() || selection->isRange()) {
        return false;
    }

    for (const EngravingItem* element: selection->elements()) {
        if (!element->isRest()) {
            return false;
        }
    }

    return true;
}

AccidentalType NotationCommandController::currentAccidentalType() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return AccidentalType::NONE;
    }

    return interaction->noteInput()->state().accidentalType();
}

std::set<SymbolId> NotationCommandController::currentArticulations() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return {};
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return {};
    }

    if (noteInput->isNoteInputMode()) {
        return mu::engraving::splitArticulations(noteInput->state().articulationIds());
    }

    INotationSelectionPtr selection = interaction->selection();
    if (!selection) {
        return {};
    }

    if (selection->isNone()) {
        return {};
    }

    auto chordArticulations = [](const Chord* chord) {
        std::set<SymbolId> result;
        for (Articulation* articulation: chord->articulations()) {
            result.insert(articulation->symId());
        }

        result = mu::engraving::flipArticulations(result, mu::engraving::PlacementV::ABOVE);
        return mu::engraving::splitArticulations(result);
    };

    std::set<SymbolId> result;
    bool isFirstNote = true;
    for (const EngravingItem* element: selection->elements()) {
        if (!element->isNote()) {
            continue;
        }

        const Note* note = toNote(element);
        if (isFirstNote) {
            result = chordArticulations(note->chord());
            isFirstNote = false;
        } else {
            std::set<SymbolId> currentNoteArticulations = chordArticulations(note->chord());
            for (auto it = result.begin(); it != result.end();) {
                if (std::find(currentNoteArticulations.begin(), currentNoteArticulations.end(),
                              *it) == currentNoteArticulations.end()) {
                    it = result.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }

    return result;
}

voice_idx_t NotationCommandController::currentVoice() const
{
    constexpr voice_idx_t INVALID_VOICE = muse::nidx;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return INVALID_VOICE;
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return INVALID_VOICE;
    }

    if (noteInput->isNoteInputMode()) {
        return noteInput->state().voice();
    }

    INotationSelectionPtr selection = interaction->selection();
    if (!selection) {
        return INVALID_VOICE;
    }

    if (selection->isNone()) {
        return INVALID_VOICE;
    }

    const std::vector<EngravingItem*>& selectedElements = selection->elements();
    if (selectedElements.empty()) {
        return INVALID_VOICE;
    }

    voice_idx_t voice = INVALID_VOICE;
    for (const EngravingItem* element : selectedElements) {
        if (element->hasVoiceAssignmentProperties()) {
            VoiceAssignment voiceAssignment = element->getProperty(Pid::VOICE_ASSIGNMENT).value<VoiceAssignment>();
            if (voiceAssignment == VoiceAssignment::ALL_VOICE_IN_INSTRUMENT || voiceAssignment == VoiceAssignment::ALL_VOICE_IN_STAFF) {
                return INVALID_VOICE;
            }
        }
        voice_idx_t elementVoice = element->voice();
        if (elementVoice != voice && voice != INVALID_VOICE) {
            return INVALID_VOICE;
        }

        voice = elementVoice;
    }

    return voice;
}

muse::async::Notification NotationCommandController::selectionChanged() const
{
    return m_selectionChanged;
}

bool NotationCommandController::selectionHasTie() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    std::vector<Note*> tiedNotes = interaction->selection()->notes(NoteFilter::WithTie);
    if (tiedNotes.empty()) {
        return false;
    }

    bool hasTie = true;
    for (const Note* note: tiedNotes) {
        if (!note->tieFor()) {
            hasTie = false;
            break;
        }
        if (note->laissezVib()) {
            hasTie = false;
            break;
        }
    }

    return hasTie;
}

bool NotationCommandController::selectionHasLaissezVib() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    std::vector<Note*> tiedNotes = interaction->selection()->notes(NoteFilter::WithTie);
    if (tiedNotes.empty()) {
        return false;
    }

    bool hasLaissezVib = true;
    for (const Note* note: tiedNotes) {
        if (!note->laissezVib()) {
            hasLaissezVib = false;
            break;
        }
    }
    return hasLaissezVib;
}

bool NotationCommandController::selectionHasSlur() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    bool hasSlur = interaction->noteInput()->state().slur() != nullptr;
    return hasSlur;
}

bool NotationCommandController::selectionIsOnSharedStave() const
{
    return currentNotationSelection() ? currentNotationSelection()->isOnSharedStave() : false;
}

muse::Ret NotationCommandController::putNote(const ScreenPutNoteCommand& command)
{
    TRACEFUNC;

    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    const bool replace = command.replace;
    const bool insert = command.insert;
    PointF pos = PointF(command.posX, command.posY);

    auto putNote = [this, noteInput, pos, replace, insert]() {
        if (noteInput->putNote(pos, replace, insert)) {
            seekAndPlaySelectedElement();
        }
    };

    Ret ret = noteInput->canPutNote(pos);
    if (!ret) {
        interactive()->askToContinue(ret).onResolve(this, [putNote](bool proceed) {
            if (proceed) {
                putNote();
            }
        });
        return muse::make_ok();
    }

    putNote();

    return muse::make_ok();
}

muse::Ret NotationCommandController::removeNote(const ScreenRemoveNoteCommand& command)
{
    TRACEFUNC;

    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (!noteInput) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    PointF pos = PointF(command.posX, command.posY);

    auto removeNote = [this, noteInput, pos]() {
        noteInput->removeNote(pos);
        seekSelectedElement();
    };

    Ret ret = noteInput->canPutNote(pos);
    if (!ret) {
        interactive()->askToContinue(ret).onResolve(this, [removeNote](bool proceed) {
            if (proceed) {
                removeNote();
            }
        });
        return muse::make_ok();
    }

    removeNote();

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleAccidental(const ToggleAccidentalCommand& command)
{
    //! TODO The methods `toggleAccidental` and `changeAccidental` have been combined as-is. Refactoring is required.

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    const AccidentalType type = command.type;

    if (command.affectNoteInput) {
        INotationNoteInputPtr noteInput = interaction->noteInput();
        if (!noteInput) {
            return muse::make_ret(muse::Ret::Code::InternalError);
        }

        if (interaction->selection()->isNone()) {
            if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
                return muse::make_ret(muse::Ret::Code::NotSupported);
            }

            startNoteInput();
        }

        if (noteInput->isNoteInputMode() && configuration()->addAccidentalDotsArticulationsToNextNoteEntered()) {
            noteInput->setAccidental(type);
        } else {
            interaction->toggleAccidentalForSelection(type);
            seekAndPlaySelectedElement();
        }
    } else {
        interaction->changeAccidental(type);

        seekSelectedElement();
        if (command.playMode != PlayMode::NoPlay) {
            playSelectedElement(command.playMode == PlayMode::PlayChord);
        }
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleArticulation(const ToggleArticulationCommand& command)
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    const SymbolId articulationSymbolId = static_cast<SymbolId>(command.type);

    if (interaction->selection()->isNone()) {
        if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
            return muse::make_ret(muse::Ret::Code::NotAllowed);
        }

        startNoteInput();
    }

    if (noteInput->isNoteInputMode() && configuration()->addAccidentalDotsArticulationsToNextNoteEntered()) {
        noteInput->setArticulation(articulationSymbolId);
    } else {
        interaction->toggleArticulationForSelection(articulationSymbolId);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleBow(const ToggleBowCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleArticulation(static_cast<mu::engraving::SymId>(command.type));
    return muse::make_ok();
}

muse::Ret NotationCommandController::putTuplet(const AddTupletCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    auto noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    TupletOptions options;
    options.ratio = Fraction::fromString(command.ratio);
    options.numberType = command.numberType;
    options.bracketType = command.bracketType;
    options.autoBaseLen = command.autoBaseLen;
    options.selectedDurationAs = command.selectedDurationAs;

    // resolve defaults
    INotationStylePtr style = notationStyle();
    if (!style) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (options.bracketType == TupletBracketType::DEFAULT) {
        int bracketType = style->styleValue(StyleId::tupletBracketType).toInt();
        options.bracketType = static_cast<TupletBracketType>(bracketType);
    }
    if (options.numberType == TupletNumberType::DEFAULT) {
        int numberType = style->styleValue(StyleId::tupletNumberType).toInt();
        options.numberType = static_cast<TupletNumberType>(numberType);
    }

    if (options.autoBaseLen && options.selectedDurationAs == TupletSelectedDuration::DEFAULT) {
        options.selectedDurationAs = configuration()->tupletCommandsSelectedDurationAs();
    }

    // the tuplet commands, e.g. a triplet of the selected duration; a custom ratio stays as it is
    if (options.autoBaseLen && options.selectedDurationAs == TupletSelectedDuration::SUBDIVISION) {
        const int numerator = options.ratio.numerator();
        options.ratio.setDenominator(Tuplet::conventionalTupletDenominator(numerator));
    }

    // the tuplet waits for the next note (By note name) or duration (By duration and Rhythm)
    if (noteInput->isNoteInputMode()
        && (noteInput->usingNoteInputMethod(NoteInputMethod::BY_NOTE_NAME)
            || noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)
            || noteInput->usingNoteInputMethod(NoteInputMethod::RHYTHM))) {
        noteInput->setPendingTuplet(options);
        return muse::make_ok();
    }

    if (noteInput->isNoteInputMode()) {
        Ret ret = noteInput->canAddTuplet();
        if (!ret) {
            interactive()->askToContinue(ret).onResolve(this, [noteInput, options](bool proceed) {
                if (proceed) {
                    noteInput->addTuplet(options);
                }
            });
            return muse::make_ok();
        }
        noteInput->addTuplet(options);
    } else {
        interaction->addTupletToSelectedChordRests(options);
    }
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeDuration(const ChangeDurationCommand& command)
{
    return changeDuration(command.mode);
}

muse::Ret NotationCommandController::changeDuration(ChangeDurationMode mode)
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();

    if (noteInput->isNoteInputMode()) {
        switch (mode) {
        case ChangeDurationMode::Double:
        case ChangeDurationMode::DoubleDotted:
            noteInput->doubleNoteInputDuration();
            break;
        case ChangeDurationMode::Halve:
        case ChangeDurationMode::HalveDotted:
            noteInput->halveNoteInputDuration();
            break;
        }
    } else {
        switch (mode) {
        case ChangeDurationMode::Double:
            interaction->increaseDecreaseDuration(-1, false);
            break;
        case ChangeDurationMode::Halve:
            interaction->increaseDecreaseDuration(1, false);
            break;
        case ChangeDurationMode::DoubleDotted:
            interaction->increaseDecreaseDuration(-1, true);
            break;
        case ChangeDurationMode::HalveDotted:
            interaction->increaseDecreaseDuration(1, true);
            break;
        }
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::realtimeAdvance()
{
    TRACEFUNC;

    INotationMidiInputPtr midiInput = currentNotationMidiInput();
    if (!midiInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    midiInput->onRealtimeAdvance();

    return muse::make_ok();
}

bool NotationCommandController::isMoveSelectionAvailable(MoveSelectionType type) const
{
    auto interaction = currentNotationInteraction();
    return interaction && interaction->moveSelectionAvailable(type);
}

bool NotationCommandController::isToggleLayoutBreakAvailable() const
{
    auto interaction = currentNotationInteraction();
    return interaction && interaction->toggleLayoutBreakAvailable();
}

ViewMode NotationCommandController::viewMode() const
{
    INotationPtr notation = currentNotation();
    return notation ? notation->viewMode() : ViewMode::PAGE;
}

muse::async::Notification NotationCommandController::viewModeChanged() const
{
    return m_viewModeChanged;
}

ScoreConfig NotationCommandController::scoreConfig() const
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return ScoreConfig();
    }
    return interaction->scoreConfig();
}

muse::async::Channel<ScoreConfigType> NotationCommandController::scoreConfigChanged() const
{
    return m_scoreConfigChanged;
}

muse::Ret NotationCommandController::automationNavigate(const AutomationNavigateCommand& command)
{
    INotationAutomationPtr notationAutomation = automation();
    if (!notationAutomation) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    return notationAutomation->navigate(command.direction, command.toTopBottom);
}

muse::Ret NotationCommandController::automationNudge(const AutomationNudgeCommand& command)
{
    INotationAutomationPtr notationAutomation = automation();
    if (!notationAutomation) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    return notationAutomation->nudge(command.direction, command.more);
}

muse::Ret NotationCommandController::automationDelete(const AutomationDeleteCommand& command)
{
    INotationAutomationPtr notationAutomation = automation();
    if (!notationAutomation) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const MoveDirection selectDirection = command.selectDirection == HorizontalDirection::Left ? MoveDirection::Left
                                          : MoveDirection::Right;

    return notationAutomation->deleteSelected(selectDirection);
}

muse::Ret NotationCommandController::swapChordRest(const SwapChordRestCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->swapChordRest(static_cast<MoveDirection>(command.direction));
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeLeadingSpace(const ChangeLeadingSpaceCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const bool quickly = command.step == HorizontalMoveStep::Quick;
    if (!interaction->changeLeadingSpace(static_cast<MoveDirection>(command.direction), quickly)) {
        return muse::make_ret(Ret::Code::NotAllowed);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::moveHorizontal(const MoveHorizontalCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const MoveDirection direction = static_cast<MoveDirection>(command.direction);
    const bool quickly = command.step == HorizontalMoveStep::Quick;

    INotationNoteInputPtr noteInput = interaction->noteInput();
    const NoteInputState& state = noteInput->state();
    const bool previousSelectionExists = currentNotationScore() && currentNotationScore()->selection().currentCR();
    if (interaction->selection()->isNone() && previousSelectionExists && !state.beyondScore()) {
        interaction->moveSelectionDeprecated(direction, MoveSelectionType::EngravingItem);
        seekAndPlaySelectedElement(true);
        return muse::make_ok();
    }

    if (playbackController()->isPlaying()) {
        engraving::MeasureBeat beat = playbackController()->currentBeat();
        int targetBeatIdx = static_cast<int>(beat.beat);
        int targetMeasureIdx = beat.measureIndex;
        const int increment = direction == MoveDirection::Right ? 1 : -1;

        if (quickly) {
            targetBeatIdx = 0;
            targetMeasureIdx += increment;
            if (targetMeasureIdx > beat.maxMeasureIndex) {
                targetMeasureIdx = beat.maxMeasureIndex;
            } else if (targetMeasureIdx < 0) {
                targetMeasureIdx = 0;
            }
        } else {
            targetBeatIdx += increment;
            if (targetBeatIdx > beat.maxBeatIndex) {
                targetBeatIdx = 0;
                targetMeasureIdx += 1;
            } else if (targetBeatIdx < 0) {
                targetMeasureIdx -= 1;

                engraving::TimeSigMap* timeSigMap = currentMasterNotation()->masterScore()->sigmap();
                const int targetBarStartTick = timeSigMap->bar2tick(targetMeasureIdx, 0);
                targetBeatIdx = timeSigMap->timesig(Fraction::fromTicks(targetBarStartTick)).timesig().numerator() - 1;
            }
        }

        playbackController()->seekBeat(targetMeasureIdx, targetBeatIdx);
        return muse::make_ok();
    }

    if (interaction->isTextEditingStarted() && textNavigationAvailable()) {
        navigateToTextElementInNearMeasure(direction);
        return muse::make_ok();
    }

    bool playChord = false;
    if (!interaction->moveSelectedItems(direction, quickly)) {
        if (interaction->selection()->isNone() && !state.beyondScore()) {
            interaction->select(SelectionTarget::FirstItem);
        }
        interaction->moveSelectionDeprecated(direction, quickly ? MoveSelectionType::Measure : MoveSelectionType::Chord);
        playChord = true;
    }

    seekAndPlaySelectedElement(playChord);
    return muse::make_ok();
}

muse::Ret NotationCommandController::changePitch(const ChangePitchCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const MoveDirection direction = static_cast<MoveDirection>(command.direction);

    if (command.step == PitchStep::Diatonic) {
        if (command.alterations == DiatonicAlterationMode::KeepAlterations) {
            const auto transposeDirection = command.direction == VerticalDirection::Up
                                            ? mu::engraving::TransposeDirection::UP
                                            : mu::engraving::TransposeDirection::DOWN;
            interaction->transposeDiatonicAlterations(transposeDirection);
            seekSelectedElement();
            playSelectedElement(false);
        } else {
            movePitchDiatonic(direction, false);
        }
        return muse::make_ok();
    }

    const bool octave = command.step == PitchStep::Octave;

    INotationNoteInputPtr noteInput = interaction->noteInput();
    const NoteInputState& state = noteInput->state();
    const bool previousSelectionExists = currentNotationScore() && currentNotationScore()->selection().currentCR();
    if (interaction->selection()->isNone() && previousSelectionExists && !state.beyondScore()) {
        interaction->moveSelectionDeprecated(direction, MoveSelectionType::EngravingItem);
        seekAndPlaySelectedElement(true);
        return muse::make_ok();
    }

    if (state.isValid() && noteInput->isNoteInputMode() && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)) {
        moveInputNotes(direction == MoveDirection::Up, octave ? PitchMode::OCTAVE : PitchMode::DIATONIC);
        return muse::make_ok();
    }

    if (noteInput->isNoteInputMode() && state.staffGroup() == mu::engraving::StaffGroup::TAB) {
        if (octave) {
            interaction->movePitch(direction, PitchMode::OCTAVE);
        }
        interaction->moveSelectionDeprecated(direction, MoveSelectionType::String);
        return muse::make_ok();
    }

    if (interaction->selection()->isNone() && !state.beyondScore()) {
        interaction->select(SelectionTarget::FirstItem);
    } else {
        interaction->moveSelectedItems(direction, octave);
    }

    seekAndPlaySelectedElement(false);
    return muse::make_ok();
}

muse::Ret NotationCommandController::crossStaffMove(const CrossStaffMoveCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->moveChordRestToStaff(static_cast<MoveDirection>(command.direction));
    return muse::make_ok();
}

muse::Ret NotationCommandController::moveMeasureToSystem(const MoveMeasureToSystemCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (command.direction == AdjacentDirection::Previous) {
        interaction->moveMeasureToPrevSystem();
    } else {
        interaction->moveMeasureToNextSystem();
    }
    return muse::make_ok();
}

muse::Ret NotationCommandController::moveSystemToPage(const MoveSystemToPageCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (command.direction == AdjacentDirection::Previous) {
        interaction->moveSystemToPrevPage();
    } else {
        interaction->moveSystemToNextPage();
    }
    return muse::make_ok();
}

void NotationCommandController::moveInputNotes(bool up, PitchMode mode)
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return;
    }

    interaction->noteInput()->setRestMode(false);
    interaction->noteInput()->moveInputNotes(up, mode);

    if (configuration()->isPlayPreviewNotesInInputByDuration()) {
        const NoteInputState& state = interaction->noteInput()->state();
        playbackController()->playNotes(state.notes(), state.staffIdx(), state.segment());
    }
}

void NotationCommandController::movePitchDiatonic(MoveDirection direction, bool)
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return;
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (noteInput->state().isValid() && noteInput->isNoteInputMode() && noteInput->usingNoteInputMethod(NoteInputMethod::BY_DURATION)) {
        moveInputNotes(direction == MoveDirection::Up, PitchMode::DIATONIC);
        return;
    }

    interaction->movePitch(direction, PitchMode::DIATONIC);
    seekAndPlaySelectedElement(true);
}

muse::Ret NotationCommandController::changeVoice(const UseVoiceCommand& command)
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    INotationNoteInputPtr noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->selection()->isNone()) {
        if (!noteInput->isNoteInputMode() && !toggleNoteInputAllowed()) {
            return muse::make_ret(muse::Ret::Code::NotAllowed);
        }

        startNoteInput();
    }

    const voice_idx_t voiceIndex = command.voice - 1; // number to index conversion
    IF_ASSERT_FAILED(voiceIndex < MAX_VOICES) {
        return muse::make_ret(muse::Ret::Code::BadArgs);
    }

    noteInput->setCurrentVoice(voiceIndex);

    if (!noteInput->isNoteInputMode()) {
        interaction->changeSelectedElementsVoice(voiceIndex);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::swapVoices(const SwapVoicesCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    const voice_idx_t voiceAIndex = command.voiceA - 1; // number to index conversion
    const voice_idx_t voiceBIndex = command.voiceB - 1; // number to index conversion

    IF_ASSERT_FAILED(voiceAIndex < MAX_VOICES) {
        return muse::make_ret(muse::Ret::Code::BadArgs);
    }

    IF_ASSERT_FAILED(voiceBIndex < MAX_VOICES) {
        return muse::make_ret(muse::Ret::Code::BadArgs);
    }

    interaction->swapVoices(voiceAIndex, voiceBIndex);
    return muse::make_ok();
}

muse::Ret NotationCommandController::cutSelection()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }
    interaction->copySelection();
    interaction->deleteSelection();

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::repeatSelection()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->repeatSelection();
    seekAndPlaySelectedElement(true);
    return muse::make_ok();
}

muse::Ret NotationCommandController::pasteSelection(const PasteCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    Fraction scale = resolvePastingScale(interaction, command.type);
    interaction->pasteSelection(scale);

    seekAndPlaySelectedElement(DONT_PLAY_CHORD);

    return muse::make_ok();
}

muse::Ret NotationCommandController::copyPasteSwap()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->swapSelection();

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::copyLyrics()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->copyLyrics();

    return muse::make_ok();
}

muse::Ret NotationCommandController::deleteSelection()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->deleteSelection();

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::removeSelectedRange()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->removeSelectedRange();
    return muse::make_ok();
}

muse::Ret NotationCommandController::removeEmptyTrailingMeasures()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->removeEmptyTrailingMeasures();
    return muse::make_ok();
}

Fraction NotationCommandController::resolvePastingScale(const INotationInteractionPtr& interaction, PastingType type) const
{
    TRACEFUNC;
    const Fraction DEFAULT_SCALE(1, 1);

    switch (type) {
    case PastingType::Default: return DEFAULT_SCALE;
    case PastingType::Half: return Fraction(1, 2);
    case PastingType::Double: return Fraction(2, 1);
    case PastingType::Special:
        Fraction scale = DEFAULT_SCALE;
        Fraction duration = interaction->noteInput()->state().duration().fraction();

        if (duration.isValid() && !duration.isZero()) {
            scale = duration * 4;
            scale.reduce();
        }

        return scale;
    }

    return DEFAULT_SCALE;
}

muse::Ret NotationCommandController::addTie()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    auto noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (noteInput->isNoteInputMode()) {
        noteInput->addTie();
        seekAndPlaySelectedElement(true);
    } else {
        interaction->toggleTieForSelection();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addLaissezVib()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    auto noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (noteInput->isNoteInputMode()) {
        noteInput->addLaissezVib();
        seekAndPlaySelectedElement(true);
    } else {
        interaction->addLaissezVibToSelection();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addSlur()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    auto noteInput = interaction->noteInput();
    if (!noteInput) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (noteInput->isNoteInputMode() && noteInput->state().slur()) {
        noteInput->resetSlur();
    } else {
        interaction->addSlurToSelection();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addHammerOnPullOff()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addHammerOnPullOffToSelection();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addFret(const AddFretCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    auto addFret = [this, interaction, command]() {
        interaction->addFret(command.num);
        seekAndPlaySelectedElement(currentNotationScore()->playChord());
    };

    Ret ret = interaction->canAddFret();
    if (!ret) {
        interactive()->askToContinue(ret).onResolve(this, [addFret](bool proceed) {
            if (proceed) {
                addFret();
            }
        });
        return muse::make_ok();
    }

    addFret();

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleSnapTo(const ToggleSnapToCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->selection()->isNone()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->toggleSnapTo(command.direction);

    return muse::make_ok();
}

muse::Ret NotationCommandController::insertClef(const AddClefCommand& command)
{
    TRACEFUNC;

    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (!interaction->canInsertClef(command.type)) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->insertClef(command.type);

    return muse::make_ok();
}

muse::Ret NotationCommandController::addImage()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    EngravingItem* item = interaction->contextItem();
    if (!interaction->canAddImageToItem(item)) {
        return muse::make_ret(Ret::Code::NotAllowed);
    }

    std::vector<std::string> filter
        = { muse::trc("notation", "All Supported Files") + " (*.svg *.svgz *.jpg *.jpeg *.png *.bmp *.tif *.tiff)",
            muse::trc("notation", "Scalable Vector Graphics") + " (*.svg *.svgz)",
            muse::trc("notation", "JPEG") + " (*.jpg *.jpeg)",
            muse::trc("notation", "PNG Bitmap Graphic") + " (*.png)",
            muse::trc("notation", "Bitmap") + " (*.bmp)",
            muse::trc("notation", "TIFF") + " (*.tif *.tiff)",
            muse::trc("notation", "All") + " (*)" };

    interactive()->selectOpeningFile(muse::trc("notation", "Insert Image"), "", filter)
    .onResolve(this, [interaction, item](const muse::io::path_t& path) {
        interaction->addImageToItem(path, item);
    });

    return muse::make_ok();
}

muse::Ret NotationCommandController::addDynamic()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleDynamicPopup();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addNoteLine()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addAnchoredLineToSelectedNotes();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addBoxLine()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addBoxLineToSelection();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addFiguredBass()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addFiguredBass();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addAccidentalBrackets(const AddAccidentalBracketsCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const BracketsType type = command.mode == AccidentalBracketsMode::Brackets
                              ? BracketsType::Brackets
                              : BracketsType::Braces;
    interaction->addBracketsToSelection(type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleParentheses()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

#ifndef ENGRAVING_NO_ACCESSIBILITY
    auto itemHasParentheses = [](const engraving::EngravingItem* item) -> bool {
        if (item->isNote()) {
            return engraving::toNote(item)->hasParentheses();
        }
        if (item->isAccidental()) {
            return engraving::toAccidental(item)->bracket() == engraving::AccidentalBracket::PARENTHESIS;
        }
        if (item->isTimeSig() && engraving::toTimeSig(item)->largeParentheses()) {
            return true;
        }
        return !item->parenthesesInfo().empty();
    };

    auto collectTargets = [](const engraving::Score* s) -> std::vector<const engraving::EngravingItem*> {
        std::vector<const engraving::EngravingItem*> targets;
        if (!s || s->selection().isNone()) {
            return targets;
        }
        const std::vector<engraving::Note*> notes = s->selection().uniqueNotes(muse::nidx, false);
        targets.insert(targets.end(), notes.begin(), notes.end());
        for (const engraving::EngravingItem* item : s->selection().elements()) {
            if (!item->isNote()) {
                targets.push_back(item);
            }
        }
        return targets;
    };

    const engraving::Score* score = currentNotationScore();
    const std::vector<const engraving::EngravingItem*> beforeTargets = collectTargets(score);
    std::vector<bool> hadParentheses;
    hadParentheses.reserve(beforeTargets.size());
    for (const engraving::EngravingItem* item : beforeTargets) {
        hadParentheses.push_back(itemHasParentheses(item));
    }
#endif

    interaction->addBracketsToSelection(BracketsType::Parentheses);

#ifndef ENGRAVING_NO_ACCESSIBILITY
    if (!hadParentheses.empty() && accessibilityController()) {
        bool added = false;
        bool removed = false;
        const std::vector<const engraving::EngravingItem*> afterTargets = collectTargets(score);
        const size_t count = std::min(hadParentheses.size(), afterTargets.size());
        for (size_t i = 0; i < count; ++i) {
            const bool hasNow = itemHasParentheses(afterTargets[i]);
            if (!hadParentheses[i] && hasNow) {
                added = true;
            } else if (hadParentheses[i] && !hasNow) {
                removed = true;
            }
        }

        if (added && !removed) {
            accessibilityController()->announce(muse::mtrc("notation", "Parentheses added"));
        } else if (removed && !added) {
            accessibilityController()->announce(muse::mtrc("notation", "Parentheses removed"));
        } else if (added && removed) {
            accessibilityController()->announce(muse::mtrc("notation", "Parentheses toggled"));
        }
    }
#endif

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleLayoutBreak(const ToggleLayoutBreakCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    LayoutBreakType type = LayoutBreakType::LINE;
    switch (command.type) {
    case LayoutBreakMode::System:
        type = LayoutBreakType::LINE;
        break;
    case LayoutBreakMode::Page:
        type = LayoutBreakType::PAGE;
        break;
    case LayoutBreakMode::Section:
        type = LayoutBreakType::SECTION;
        break;
    }

    interaction->toggleLayoutBreak(type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::applySystemLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->applySystemLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleSystemLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleSystemLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::applyPageLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->applyPageLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::togglePageLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->togglePageLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleScoreLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleScoreLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleScorePageLock()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->toggleScorePageLock();
    return muse::make_ok();
}

muse::Ret NotationCommandController::lockAllSystemsAndPages()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->lockAllSystemsAndPages();
    return muse::make_ok();
}

muse::Ret NotationCommandController::removeLayoutBreaksAndLocks()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->removeLayoutBreaksAndLocks();
    return muse::make_ok();
}

muse::Ret NotationCommandController::makeIntoSystem()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->makeIntoSystem();
    return muse::make_ok();
}

muse::Ret NotationCommandController::makeIntoPage()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->makeIntoPage();
    return muse::make_ok();
}

muse::Ret NotationCommandController::addGuitarBend(const AddGuitarBendCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addGuitarBend(command.type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addFretboardDiagram()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->addFretboardDiagram();
    return muse::make_ok();
}

muse::Ret NotationCommandController::openSelectionMoreOptions()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    auto item = interaction->contextItem();
    if (!item) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    bool noteSelected = item->isNote();

    if (noteSelected) {
        interactive()->open("musescore://notation/selectnote");
    } else {
        interactive()->open("musescore://notation/selectelement");
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::showLocation()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->showLocation();
    seekSelectedElement();
    return muse::make_ok();
}

muse::Ret NotationCommandController::startEditSelectedElement(const ScreenEditElementCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    auto selection = interaction->selection();
    if (!selection) {
        return muse::make_ret(Ret::Code::BadArgs);
    }

    mu::engraving::EngravingItem* element = selection->element();
    if (!element) {
        return muse::make_ret(Ret::Code::BadArgs);
    }

    if (element->isInstrumentName()) {
        openStaffProperties();
        return muse::make_ok();
    }

    if (sceneCommandController()->elementHasEditPopup(element) && !interaction->textEditingAllowed(element)) {
        sceneCommandController()->togglePopupForItemIfSupports(element);
        return muse::make_ok();
    }

    if (element->isText()) {
        TextStyleType styleType = mu::engraving::toText(element)->textStyleType();

        if (styleType == mu::engraving::TextStyleType::HEADER || styleType == mu::engraving::TextStyleType::FOOTER) {
            openEditStyleDialog(OpenEditStyleCommand { "header-and-footer" });
            return muse::make_ok();
        }
    }

    if (interaction->textEditingAllowed(element)) {
        PointF cursorPos = PointF(command.posX, command.posY);
        interaction->startEditText(element, cursorPos);
    } else {
        interaction->startEditElement(element);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::startEditSelectedText(const ScreenEditTextCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::NotSupported);
    }

    auto selection = interaction->selection();
    if (!selection) {
        return muse::make_ret(Ret::Code::BadArgs);
    }

    mu::engraving::EngravingItem* element = selection->element();

    if (interaction->textEditingAllowed(element)) {
        PointF cursorPos = PointF(command.posX, command.posY);
        interaction->startEditText(element, cursorPos);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addBoxes(const AddBoxesCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (command.needInputCount) {
        interactive()->open("musescore://notation/selectmeasurescount")
        .onResolve(this, [interaction, command](const Val& v) {
            int count = v.toInt();
            interaction->addBoxes(command.boxType, count, command.target);
        });
    } else {
        interaction->addBoxes(command.boxType, command.count, command.target);
    }
    return muse::make_ok();
}

muse::Ret NotationCommandController::addGraceNotes(const AddGraceNoteCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->addGraceNotesToSelectedNotes(command.type);

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::addInterval(const AddIntervalCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (!isNotesIntervalValid(command.interval)) {
        return muse::make_ret(muse::Ret::Code::BadArgs);
    }

    interaction->addIntervalToSelectedNotes(command.interval);

    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::addText(const AddTextCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    static const std::set<TextStyleType> NON_STAFF_TEXT_TYPES {
        TextStyleType::SYSTEM,
        TextStyleType::REHEARSAL_MARK,
        TextStyleType::TEMPO,
        TextStyleType::FRAME,
    };
    const bool isStaffText = !muse::contains(NON_STAFF_TEXT_TYPES, command.type) && !isVerticalBoxTextStyle(command.type);
    if (isStaffText && selectionIsOnSharedStave()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->addText(command.type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::setBeamMode(const SetBeamCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->addBeamToSelectedChordRests(command.mode);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addOrnament(const AddOrnamentCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->toggleOrnament(command.type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addOttava(const AddOttavaCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->selection()->isNone()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->addOttavaToSelection(command.type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addHairpin(const AddHairpinCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->selection()->isNone()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->addHairpinsToSelection(command.type);
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeDynamic(const ChangeDynamicCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (interaction->selection()->isNone()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->increaseDecreaseSelectedDynamicsValues(command.delta);
    return muse::make_ok();
}

muse::Ret NotationCommandController::unrollRepeats()
{
    NOT_IMPLEMENTED;
    // TODO: https://github.com/musescore/MuseScore/issues/9670
    return muse::make_ret(Ret::Code::NotImplemented);
}

muse::Ret NotationCommandController::toggleMmrest()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->execute(&mu::engraving::Score::cmdToggleMmrest, TranslatableString("undoableAction", "Toggle multimeasure rests"));
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleHideEmptyStaves()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->execute(&mu::engraving::Score::cmdToggleHideEmpty, TranslatableString("undoableAction", "Toggle empty staves"));
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleAutoplace(const ToggleAutoplaceCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const bool all = command.scope == AutoplaceScope::All;
    interaction->toggleAutoplace(all);
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeVoiceAssignment(const ChangeVoiceAssignmentCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->changeSelectedElementsVoiceAssignment(command.assignment);
    return muse::make_ok();
}

muse::Ret NotationCommandController::addFullMeasureRest()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->execute(&mu::engraving::Score::cmdFullMeasureRest, TranslatableString("undoableAction", "Enter full measure rest"));
    return muse::make_ok();
}

muse::Ret NotationCommandController::splitMeasure()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->splitSelectedMeasure();
    return muse::make_ok();
}

muse::Ret NotationCommandController::joinMeasures()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->joinSelectedMeasures();
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeStretch(const ChangeStretchCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    auto selection = currentNotationSelection();
    if (!selection || !selection->isRange()) {
        return muse::make_ret(Ret::Code::NotAllowed);
    }

    interaction->addStretch(command.value);
    return muse::make_ok();
}

muse::Ret NotationCommandController::resetStretch()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    auto selection = currentNotationSelection();
    if (!selection || !selection->isRange()) {
        return muse::make_ret(Ret::Code::NotAllowed);
    }

    interaction->resetStretch();
    return muse::make_ok();
}

muse::Ret NotationCommandController::resetTextStyleOverrides()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->resetTextStyleOverrides();
    return muse::make_ok();
}

muse::Ret NotationCommandController::resetBeams()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    auto selection = currentNotationSelection();
    if (!selection) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (selection->isNone() || selection->isRange()) {
        interaction->resetBeamMode();
        return muse::make_ok();
    }

    return muse::make_ret(Ret::Code::NotAllowed);
}

muse::Ret NotationCommandController::resetShapesAndPositions()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->resetShapesAndPosition();
    return muse::make_ok();
}

muse::Ret NotationCommandController::resetToDefaultLayout()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->resetToDefaultLayout();
    return muse::make_ok();
}

muse::Ret NotationCommandController::freezeCurrentPlacement()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->freezeSelectionPosition();
    return muse::make_ok();
}

muse::Ret NotationCommandController::regroupRhythms()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->regroupNotesAndRests();
    return muse::make_ok();
}

muse::Ret NotationCommandController::resequenceRehearsalMarks()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->resequenceRehearsalMarks();
    return muse::make_ok();
}

muse::Ret NotationCommandController::mirrorNotehead()
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->mirrorNotes();
    return muse::make_ok();
}

muse::Ret NotationCommandController::setVisible(const SetVisibleCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->setSelectionVisible(command.visible);
    return muse::make_ok();
}

muse::Ret NotationCommandController::transposeSemitone(const TransposeSemitoneCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const int step = command.direction == TransposeDirection::UP ? 1 : -1;
    interaction->transposeSemitone(step);
    seekAndPlaySelectedElement(/*playChord*/ false);
    return muse::make_ok();
}

muse::Ret NotationCommandController::implodeExplodeStaff(const StaffImplodeExplodeCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (command.mode == StaffImplodeExplodeMode::Explode) {
        interaction->explodeSelectedStaff();
    } else {
        interaction->implodeSelectedStaff();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::slashFill()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->fillSelectionWithSlashes();
    return muse::make_ok();
}

muse::Ret NotationCommandController::slashRhythm()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->replaceSelectedNotesWithSlashes();
    return muse::make_ok();
}

muse::Ret NotationCommandController::changeEnharmonicSpelling(const ChangeEnharmonicSpellingCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const bool both = command.mode == EnharmonicSpellingMode::Both;
    interaction->changeEnharmonicSpelling(both);
    return muse::make_ok();
}

muse::Ret NotationCommandController::optimizeEnharmonicSpelling()
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    interaction->spellPitches();
    return muse::make_ok();
}

muse::Ret NotationCommandController::respellPitches(const RespellPitchesCommand& command)
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    if (command.mode == RespellPitchesMode::Sharps) {
        interaction->spellPitchesWithSharps();
    } else {
        interaction->spellPitchesWithFlats();
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::openEditStyleDialog(const OpenEditStyleCommand& command)
{
    UriQuery uri("musescore://notation/style");

    if (!command.pageCode.empty()) {
        uri.addParam("currentPageCode", Val(command.pageCode));

        if (!command.subPageCode.empty()) {
            uri.addParam("currentSubPageCode", Val(command.subPageCode));
        }
    }

    interactive()->open(uri);
    return muse::make_ok();
}

muse::Ret NotationCommandController::openPageSettingsDialog()
{
    interactive()->open("musescore://notation/pagesettings");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openStaffProperties()
{
    interactive()->open("musescore://notation/staffproperties");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openEditStringsDialog()
{
    interactive()->open("musescore://notation/editstrings");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openBreaksDialog()
{
    interactive()->open("musescore://notation/breaks");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openTransposeDialog()
{
    interactive()->open("musescore://notation/transpose");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openPartsDialog()
{
    interactive()->open("musescore://notation/parts");
    return muse::make_ok();
}

muse::async::Promise<muse::io::path_t> NotationCommandController::selectStyleFile(bool forLoad)
{
    muse::io::path_t dir = configuration()->userStylesPath();
    std::string filterName = forLoad
                             ? muse::trc("notation", "MuseScore style files")
                             : muse::trc("notation", "MuseScore style file");
    std::vector<std::string> filter = { filterName + " (*.mss)" };
    return forLoad
           ? interactive()->selectOpeningFile(muse::trc("notation", "Load style"), dir, filter)
           : interactive()->selectSavingFile(muse::trc("notation", "Save style"), dir, filter);
}

muse::Ret NotationCommandController::loadStyle()
{
    TRACEFUNC;
    selectStyleFile(true).onResolve(this, [this](const muse::io::path_t& path) {
        if (path.empty()) {
            return;
        }

        File f(path);
        if (!f.open(IODevice::ReadOnly) || !mu::engraving::MStyle::isValid(&f)) {
            interactive()->error(muse::trc("notation", "The style file could not be loaded."),
                                 f.errorString());
            return;
        }
        if (!notationStyle()->loadStyle(path, false)) {
            auto promise = interactive()->warning(
                muse::trc("notation",
                          "Since this style file is from a different version of MuseScore Studio, your score is not guaranteed to display correctly."),
                muse::trc("notation", "Click OK to load anyway."), { IInteractive::Button::Ok, IInteractive::Button::Cancel },
                IInteractive::Button::Ok);

            promise.onResolve(this, [this, path](const IInteractive::Result& res) {
                if (res.isButton(IInteractive::Button::Ok)) {
                    notationStyle()->loadStyle(path, true);
                }
            });
        }
    });
    return muse::make_ok();
}

muse::Ret NotationCommandController::saveStyle()
{
    TRACEFUNC;
    selectStyleFile(false).onResolve(this, [this](const muse::io::path_t& path) {
        if (path.empty()) {
            return;
        }

        if (!notationStyle()->saveStyle(path)) {
            interactive()->error(muse::trc("notation", "The style file could not be saved."),
                                 muse::trc("notation", "An error occurred."));
        }
    });
    return muse::make_ok();
}

bool NotationCommandController::isTextEditing() const
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    return interaction->isTextEditingStarted();
}

bool NotationCommandController::isLyricsEditing() const
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    return interaction->isTextEditingStarted()
           && interaction->selection()->element()
           && interaction->selection()->element()->isLyrics();
}

muse::async::Channel<bool> NotationCommandController::textEditingChanged() const
{
    return m_textEditingChanged;
}

bool NotationCommandController::textNavigationAvailable() const
{
    return resolveTextNavigationAvailable(TextNavigationType::NearNoteOrRest);
}

bool NotationCommandController::textNavigationByBeatsAvailable() const
{
    return resolveTextNavigationAvailable(TextNavigationType::NearBeat);
}

bool NotationCommandController::textNavigationByFractionAvailable() const
{
    return resolveTextNavigationAvailable(TextNavigationType::Fraction);
}

bool NotationCommandController::resolveTextNavigationAvailable(TextNavigationType type) const
{
    if (!isEditingText()) {
        return false;
    }

    static const std::vector<mu::engraving::ElementType> allowedElementsForTextNavigation {
        mu::engraving::ElementType::LYRICS,
        mu::engraving::ElementType::HARMONY,
        mu::engraving::ElementType::FIGURED_BASS,
        mu::engraving::ElementType::STICKING,
        mu::engraving::ElementType::FINGERING
    };

    static const std::vector<mu::engraving::ElementType> allowedElementsForBeatsNavigation {
        mu::engraving::ElementType::HARMONY
    };

    static const std::vector<mu::engraving::ElementType> allowedElementsForFractionNavigation {
        mu::engraving::ElementType::HARMONY,
        mu::engraving::ElementType::FIGURED_BASS
    };

    const mu::engraving::EngravingItem* element = selectedElement();
    mu::engraving::ElementType elementType = element ? element->type() : mu::engraving::ElementType::INVALID;

    switch (type) {
    case TextNavigationType::NearNoteOrRest:
        return muse::contains(allowedElementsForTextNavigation, elementType);
    case TextNavigationType::NearBeat:
        return muse::contains(allowedElementsForBeatsNavigation, elementType);
    case TextNavigationType::Fraction:
        return muse::contains(allowedElementsForFractionNavigation, elementType);
    }

    return false;
}

muse::Ret NotationCommandController::navigateToText(const TextNavigateCommand& command)
{
    TRACEFUNC;

    const TextNavigationType navType = [command]() {
        switch (command.mode) {
        case TextNavigationMode::Word:
        case TextNavigationMode::Element:
            return TextNavigationType::NearNoteOrRest;
        case TextNavigationMode::Beat:
            return TextNavigationType::NearBeat;
        }
        return TextNavigationType::NearNoteOrRest;
    }();

    if (!resolveTextNavigationAvailable(navType)) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    //! NOTE `moveOnly` is false only for the "word" mode: it lets the lyrics
    //! navigation continue a multi-syllable word instead of just moving on.
    const bool moveOnly = command.mode != TextNavigationMode::Word;
    const bool nearNoteOrRest = command.mode != TextNavigationMode::Beat;

    //! NOTE `TextMoveDirection` mirrors the horizontal values of `MoveDirection`
    //! on purpose, so the conversion is a plain cast.
    const MoveDirection direction = static_cast<MoveDirection>(command.direction);

    navigateToTextElement(direction, nearNoteOrRest, moveOnly);

    return muse::make_ok();
}

muse::Ret NotationCommandController::navigateToLyrics(const LyricsNavigateCommand& command)
{
    TRACEFUNC;

    if (!isLyricsEditing()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    switch (command.action) {
    case LyricsNavigateAction::NextVerse:
        interaction->navigateToLyricsVerse(MoveDirection::Down);
        break;
    case LyricsNavigateAction::PrevVerse:
        interaction->navigateToLyricsVerse(MoveDirection::Up);
        break;
    case LyricsNavigateAction::NextSyllable:
        interaction->navigateToNextSyllable();
        break;
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::addMelisma()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->addMelisma();
    seekSelectedElement();

    return muse::make_ok();
}

muse::Ret NotationCommandController::addLyricsVerse()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->addLyricsVerse();
    seekSelectedElement();

    return muse::make_ok();
}

void NotationCommandController::navigateToTextElement(MoveDirection direction, bool nearNoteOrRest, bool moveOnly)
{
    const mu::engraving::EngravingItem* element = selectedElement();
    if (!element) {
        return;
    }

    if (element->isLyrics()) {
        currentNotationInteraction()->navigateToLyrics(direction, moveOnly);
    } else if (element->isHarmony()) {
        const engraving::Harmony* chordSymbol = editedChordSymbol();

        // otherwise, chord symbol will be deleted when navigating away from it
        const bool canPlay = chordSymbol && !chordSymbol->harmonyName().empty();

        currentNotationInteraction()->navigateToNearHarmony(direction, nearNoteOrRest);

        if (canPlay) {
            playbackController()->playElements({ chordSymbol });
        }
    } else if (element->isFiguredBass()) {
        currentNotationInteraction()->navigateToNearFiguredBass(direction);
    } else {
        currentNotationInteraction()->navigateToNearText(direction);
    }
}

muse::Ret NotationCommandController::toggleFontStyle(const EditTextFontStyleCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (!interaction->isTextEditingStarted()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->toggleTextFontStyle(command.style);

    return muse::make_ok();
}

muse::Ret NotationCommandController::setBeamSelectedRange()
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    if (!interaction->selection()->isRange()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interaction->beamSelectedRange();

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleValign(const EditTextValignCommand& command)
{
    TRACEFUNC;

    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    interaction->toggleTextVAlign(command.align);

    return muse::make_ok();
}

muse::Ret NotationCommandController::editTextAdvance(const EditTextAdvanceCommand& command)
{
    TRACEFUNC;

    if (!textNavigationByFractionAvailable()) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    const Fraction fraction = TDuration(command.duration).fraction();
    navigateToTextItemByFraction(fraction);

    return muse::make_ok();
}

void NotationCommandController::navigateToTextItemByFraction(const Fraction& fraction)
{
    const mu::engraving::EngravingItem* element = selectedElement();
    if (!element) {
        return;
    }

    if (element->isHarmony()) {
        const engraving::Harmony* chordSymbol = editedChordSymbol();

        // otherwise, chord symbol will be deleted when navigating away from it
        const bool canPlay = chordSymbol && !chordSymbol->harmonyName().empty();

        currentNotationInteraction()->navigateToHarmony(fraction);

        if (canPlay) {
            playbackController()->playElements({ chordSymbol });
        }
    } else if (element->isFiguredBass()) {
        currentNotationInteraction()->navigateToFiguredBass(fraction);
    }
}

void NotationCommandController::navigateToTextElementInNearMeasure(MoveDirection direction)
{
    const mu::engraving::EngravingItem* element = selectedElement();
    if (!element) {
        return;
    }

    if (element->isHarmony()) {
        const engraving::Harmony* chordSymbol = editedChordSymbol();

        // otherwise, chord symbol will be deleted when navigating away from it
        const bool canPlay = chordSymbol && !chordSymbol->harmonyName().empty();

        currentNotationInteraction()->navigateToHarmonyInNearMeasure(direction);

        if (canPlay) {
            playbackController()->playElements({ chordSymbol });
        }
    } else if (element->isFiguredBass()) {
        currentNotationInteraction()->navigateToFiguredBassInNearMeasure(direction);
    }
}

bool NotationCommandController::isEditingText() const
{
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return false;
    }

    return interaction->isTextEditingStarted();
}

muse::Ret NotationCommandController::openTupletOtherDialog()
{
    interactive()->open("musescore://notation/othertupletdialog");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openStaffTextPropertiesDialog()
{
    interactive()->open("musescore://notation/stafftextproperties");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openMeasurePropertiesDialog()
{
    if (currentNotationInteraction()->selectedMeasure() == nullptr) {
        return muse::make_ret(muse::Ret::Code::NotAllowed);
    }

    interactive()->open("musescore://notation/measureproperties");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openEditGridSizeDialog()
{
    interactive()->open("musescore://notation/editgridsize");
    return muse::make_ok();
}

muse::Ret NotationCommandController::openRealizeChordSymbolsDialog()
{
    interactive()->open("musescore://notation/realizechordsymbols");
    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleScoreConfig(const ToggleScoreConfigCommand& command)
{
    TRACEFUNC;
    auto interaction = currentNotationInteraction();
    if (!interaction) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    ScoreConfig config = interaction->scoreConfig();
    config.setShown(command.type, !config.isShown(command.type));
    interaction->setScoreConfig(config);

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleConcertPitch()
{
    TRACEFUNC;
    INotationStylePtr style = notationStyle();
    if (!style) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    bool toggle = !style->styleValue(StyleId::concertPitch).toBool();

    const TranslatableString actionName = toggle
                                          ? TranslatableString("undoableAction", "Display concert pitch")
                                          : TranslatableString("undoableAction", "Display transposed");

    currentNotationUndoStack()->prepareChanges(actionName);
    style->setStyleValue(StyleId::concertPitch, toggle);
    currentNotationUndoStack()->commitChanges();

    return muse::make_ok();
}

void NotationCommandController::seekAndPlaySelectedElement(bool playChord)
{
    seekSelectedElement();
    playSelectedElement(playChord);
}

void NotationCommandController::seekSelectedElement()
{
    const IMasterNotationPtr master = currentMasterNotation();
    if (!master || master->playback()->isLoopEnabled()) {
        return;
    }

    const EngravingItem* element = selectedElement();
    if (!element) {
        return;
    }

    playbackController()->seekElement(element);
}

void NotationCommandController::playSelectedElement(bool playChord)
{
    TRACEFUNC;

    const EngravingItem* element = selectedElement();
    if (!element) {
        return;
    }

    if (playChord) {
        element = element->elementBase();
    }

    playbackController()->playElements({ element });

    currentNotationScore()->setPlayChord(false);
    currentNotationScore()->setPlayNote(false);
}

bool NotationCommandController::toggleNoteInputAllowed() const
{
    if (!isNoteInputAllowed()) {
        return false;
    }

    //! NOTE: We're more strict about starting note input mode than exiting it.
    if (!isNoteInputMode() && isEditingElement()) {
        return false;
    }

    return true;
}

void NotationCommandController::startNoteInput()
{
    INotationNoteInputPtr noteInput = currentNotationNoteInput();
    if (noteInput) {
        noteInput->startNoteInput(configuration()->defaultNoteInputMethod());
    }
}

bool NotationCommandController::hasSelection() const
{
    return currentNotationSelection() ? !currentNotationSelection()->isNone() : false;
}

bool NotationCommandController::isSingleSelection() const
{
    return currentNotationSelection() ? currentNotationSelection()->isSingle() : false;
}

bool NotationCommandController::isRangeSelection() const
{
    return currentNotationSelection() ? currentNotationSelection()->isRange() : false;
}

mu::engraving::EngravingItem* NotationCommandController::selectedElement() const
{
    auto selection = currentNotationSelection();
    return selection ? selection->element() : nullptr;
}

bool NotationCommandController::isNoteOrRestSelected() const
{
    if (isNoteInputMode()) {
        return true;
    }

    const INotationSelectionPtr selection = currentNotationSelection();
    return selection && selection->elementsSelected(NOTE_REST_TYPES);
}

bool NotationCommandController::isHairpinSelected() const
{
    const INotationSelectionPtr selection = currentNotationSelection();
    return selection && selection->element() && selection->element()->isHairpinSegment();
}

bool NotationCommandController::isSystemSelected() const
{
    const INotationSelectionPtr selection = currentNotationSelection();
    return selection && !selection->selectedSystems().empty();
}

bool NotationCommandController::isMeasureSelected() const
{
    if (const INotationSelectionPtr selection = currentNotationSelection()) {
        for (const MeasureBase* mb : selection->measureBasesInSelection()) {
            if (mb->isMeasure()) {
                return true;
            }
        }
    }
    return false;
}

bool NotationCommandController::hasMeasureBasesInSelection() const
{
    const INotationSelectionPtr selection = currentNotationSelection();
    return selection && !selection->measureBasesInSelection().empty();
}

bool NotationCommandController::isVBoxBaseSelected() const
{
    if (const INotationSelectionPtr selection = currentNotationSelection()) {
        for (const MeasureBase* mb : selection->measureBasesInSelection()) {
            if (mb->isVBoxBase()) {
                return true;
            }
        }
    }
    return false;
}

bool NotationCommandController::isMakeIntoSystemAvailable() const
{
    if (!isMeasureSelected() || isVBoxBaseSelected()) {
        return false;
    }

    const INotationSelectionPtr selection = currentNotationSelection();
    const MeasureBase* startMB = selection->startMeasureBase();
    const MeasureBase* endMB = selection->endMeasureBase();
    const bool systemAlreadyExists = startMB->isStartOfSystemLock() && endMB->isEndOfSystemLock()
                                     && startMB->systemLock() == endMB->systemLock();
    return !systemAlreadyExists;
}

const mu::engraving::Harmony* NotationCommandController::editedChordSymbol() const
{
    INotationInteractionPtr interaction = currentNotationInteraction();
    if (!interaction) {
        return nullptr;
    }

    const TextBase* text = interaction->editedText();
    if (!text || !text->isHarmony()) {
        return nullptr;
    }

    return toHarmony(text);
}

bool NotationCommandController::canUndo() const
{
    return tupletPending() || (currentNotationUndoStack() ? currentNotationUndoStack()->canUndo() : false);
}

bool NotationCommandController::canRedo() const
{
    return currentNotationUndoStack() ? currentNotationUndoStack()->canRedo() : false;
}

muse::async::Notification NotationCommandController::stackChanged() const
{
    return m_stackChanged;
}

bool NotationCommandController::isTablatureStaff() const
{
    return isNotEditingElement() && currentNotationScore()->inputState().staffGroup() == mu::engraving::StaffGroup::TAB;
}

INotationAutomationPtr NotationCommandController::automation() const
{
    return currentMasterNotation() ? currentMasterNotation()->automation() : nullptr;
}

bool NotationCommandController::isAutomationModeEnabled() const
{
    return automation() ? automation()->isAutomationModeEnabled() : false;
}

muse::async::Notification NotationCommandController::automationModeEnabledChanged() const
{
    return m_automationModeEnabledChanged;
}

bool NotationCommandController::isDebuggingCommandEnabled(const muse::rcommand::Command& command) const
{
    auto it = s_debuggingCommands.find(command);
    if (it != s_debuggingCommands.cend()) {
        return engravingConfiguration()->debuggingOptions().*(it->second);
    }

    return false;
}

muse::async::Notification NotationCommandController::debuggingOptionsChanged() const
{
    return engravingConfiguration()->debuggingOptionsChanged();
}

bool NotationCommandController::isEditingElement() const
{
    auto interaction = currentNotationInteraction();
    if (interaction) {
        return interaction->isEditingElement() || interaction->isDragStarted();
    }
    return false;
}

bool NotationCommandController::isNotEditingElement() const
{
    return !isEditingElement();
}

muse::Ret NotationCommandController::checkForScoreCorruptions()
{
    IMasterNotationPtr masterNotation = currentMasterNotation();
    if (!masterNotation) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    mu::engraving::MasterScore* masterScore = masterNotation->masterScore();
    String fileName = masterScore->fileInfo()->fileName().toString();

    Ret ret = masterScore->sanityCheck();
    if (ret) {
        std::string title = muse::mtrc("project", "File “%1” seems not corrupted").arg(fileName).toStdString();
        std::string body = muse::trc("project", "This file does not seem to contain errors.");
        interactive()->info(title, body);
    } else {
        std::string title = muse::mtrc("project", "File “%1” is corrupted").arg(fileName).toStdString();
        IInteractive::Text text;
        text.text = muse::trc("project", "This file contains errors that could cause MuseScore Studio to malfunction. "
                                         "Please fix those at the earliest, to prevent crashes and further corruptions.");
        text.detailedText = ret.text();

        interactive()->warning(title, text);
    }

    return muse::make_ok();
}

muse::Ret NotationCommandController::toggleAutomation()
{
    TRACEFUNC;

    IMasterNotationPtr masterNotation = currentMasterNotation();
    if (!masterNotation) {
        return muse::make_ret(Ret::Code::InternalError);
    }

    const bool isEnabled = masterNotation->automation()->isAutomationModeEnabled();
    masterNotation->automation()->setAutomationModeEnabled(!isEnabled);
    return muse::make_ok();
}

muse::Ret NotationCommandController::selectAutomationType(const SelectAutomationTypeCommand& command)
{
    configuration()->setCurrentAutomationLane(command.type);
    return muse::make_ok();
}

bool NotationCommandController::isNoteInputActionAllowed() const
{
    if (!isNoteInputMode() && !toggleNoteInputAllowed()) {
        return false;
    }

    return !isTablatureStaff();
}

// COMMANDS
template<muse::rcommand::TypedCommand C>
void NotationCommandController::registerCommand(std::function<muse::Ret()> handler)
{
    commandDispatcher()->onRequest<C>(this, [this, handler]() {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }
        return handler();
    });
}

template<muse::rcommand::TypedCommand C>
void NotationCommandController::registerCommand(muse::Ret (NotationCommandController::* handler)())
{
    commandDispatcher()->onRequest<C>(this, [this, handler]() {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }
        return (this->*handler)();
    });
}

template<muse::rcommand::TypedCommand C>
void NotationCommandController::registerCommand(muse::Ret (NotationCommandController::* handler)(const C&))
{
    commandDispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        if (!commandsState()->commandState(C::id).enabled) {
            LOGD() << "command: " << C::id.toString() << " is disabled";
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        muse::Ret ret = (this->*handler)(command);
        return ret;
    });
}

template<muse::rcommand::HasOutput C>
void NotationCommandController::registerRequestCommand(muse::RetVal<typename C::Output>(NotationCommandController::* handler)() const)
{
    commandDispatcher()->onRequest<C>(this, [this, handler]() {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::RetVal<typename C::Output>::make_ret(Ret::Code::NotAllowed);
        }

        muse::RetVal<typename C::Output> ret = (this->*handler)();
        return ret;
    });
}

template<muse::rcommand::HasOutput C>
void NotationCommandController::registerRequestCommand(muse::RetVal<typename C::Output>(NotationCommandController::* handler)(
                                                           const C&) const)
{
    commandDispatcher()->onRequest<C>(this, [this, handler](const C& command) {
        if (!commandsState()->commandState(C::id).enabled) {
            return muse::RetVal<typename C::Output>::make_ret(Ret::Code::NotAllowed);
        }

        muse::RetVal<typename C::Output> ret = (this->*handler)(command);
        return ret;
    });
}

void NotationCommandController::registerCommand(const muse::rcommand::Command& command, std::function<void()> handler)
{
    registerCommand(command, handler, nullptr);
}

void NotationCommandController::registerCommand(const muse::rcommand::Command& command,
                                                std::function<void()> handler,
                                                bool (NotationCommandController::* enabler)() const)
{
    commandDispatcher()->onRequest(this, command, [this, command, handler, enabler]() {
        if (!commandsState()->commandState(command).enabled) {
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        if (enabler && !(this->*enabler)()) {
            return muse::make_ret(Ret::Code::NotAllowed);
        }

        handler();
        return muse::make_ok();
    });
}

void NotationCommandController::registerCommand(const muse::rcommand::Command& command, void (NotationCommandController::* handler)())
{
    registerCommand(command, handler, nullptr);
}

void NotationCommandController::registerCommand(const muse::rcommand::Command& command,
                                                void (NotationCommandController::* handler)(),
                                                bool (NotationCommandController::* enabler)() const)
{
    commandDispatcher()->onRequest(this, command, [this, command, handler, enabler]() {
        if (!commandsState()->commandState(command).enabled) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        if (enabler && !(this->*enabler)()) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        (this->*handler)();
        return muse::make_ok();
    });
}

void NotationCommandController::registerCommand(const muse::rcommand::Command& command,
                                                void (INotationInteraction::* handler)(),
                                                PlayMode playMode,
                                                bool (NotationCommandController::* enabler)() const)
{
    registerCommand(command, [this, handler, playMode, enabler]()
    {
        if (enabler && !(this->*enabler)()) {
            return muse::make_ret(Ret::Code::NotSupported);
        }

        INotationPtr notation = currentNotation();
        if (notation) {
            (notation->interaction().get()->*handler)();

            seekSelectedElement();

            if (playMode != PlayMode::NoPlay) {
                playSelectedElement(playMode == PlayMode::PlayChord);
            }
        }

        return muse::make_ok();
    });
}

template<class P1>
void NotationCommandController::registerCommand(const muse::rcommand::Command& command,
                                                void (INotationInteraction::* handler)(P1), P1 param1,
                                                PlayMode playMode,
                                                bool (NotationCommandController::* enabler)() const)
{
    registerCommand(command, [this, handler, param1, playMode]()
    {
        INotationPtr notation = currentNotation();
        if (notation) {
            (notation->interaction().get()->*handler)(param1);

            seekSelectedElement();

            if (playMode != PlayMode::NoPlay) {
                playSelectedElement(playMode == PlayMode::PlayChord);
            }
        }
    }, enabler);
}

void NotationCommandController::registerGetCommand(const muse::rcommand::Command& command,
                                                   std::function<muse::RetVal<muse::rcommand::Params>()> handler)
{
    commandDispatcher()->onRequest(this, command, [this, command, handler](const rcommand::Request& request) {
        if (!commandsState()->commandState(command).enabled) {
            return rcommand::make_response(request, muse::make_ret(Ret::Code::NotSupported));
        }

        muse::RetVal<muse::rcommand::Params> rv = handler();
        return rcommand::make_response(request, rv.ret, rv.val);
    });
}

void NotationCommandController::registerGetCommand(const muse::rcommand::Command& command,
                                                   muse::RetVal<muse::rcommand::Params>(NotationCommandController::* handler)() const)
{
    commandDispatcher()->onRequest(this, command, [this, command, handler](const rcommand::Request& request) {
        if (!commandsState()->commandState(command).enabled) {
            return rcommand::make_response(request, muse::make_ret(Ret::Code::NotSupported));
        }

        muse::RetVal<muse::rcommand::Params> rv = (this->*handler)();
        return rcommand::make_response(request, rv.ret, rv.val);
    });
}
