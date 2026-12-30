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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
 #include "notationcommandsstate.h"

 #include "global/containers.h"

 #include "../notationcommands.h"
#include "rcommand/commandtypes.h"
#include "types/ret.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::notation;
using namespace mu::engraving;

static const muse::Uri PROJECT_PAGE_URI("musescore://notation");

template<typename Map>
static inline auto commands(const Map& m) -> std::vector<typename Map::key_type>
{
    std::vector<typename Map::key_type> result;
    result.reserve(m.size());
    for (const auto& p : m) {
        result.push_back(p.first);
    }
    return result;
}

static const std::vector<Command> HAS_SELECTION_REQUIRED_COMMANDS = {
    CutCommand::id,
    CopyCommand::id,
    CopyPasteSwapCommand::id,
    DeleteCommand::id,
    FlipCommand::id,
    FlipHorizontallyCommand::id,
    SelectNextSegmentCommand::id,
    SelectPrevSegmentCommand::id,
    SelectUpNoteInChordCommand::id,
    SelectDownNoteInChordCommand::id,
    SelectTopNoteInChordCommand::id,
    SelectBottomNoteInChordCommand::id,
    SelectSimilarCommand::id,
    SelectSimilarInStaffCommand::id,
    SelectSimilarInRangeCommand::id,
    SelectNotesInChordCommand::id,
    OpenSelectionOptionsCommand::id,
    ChangeDurationCommand::id,
    ChangeDurationDoubleCommand::id,
    ChangeDurationHalveCommand::id,
    ChangeDurationDoubleDottedCommand::id,
    ChangeDurationHalveDottedCommand::id,
    ToggleSnapToPrevCommand::id,
    ToggleSnapToNextCommand::id,
    MirrorNoteheadCommand::id,
    CrossStaffMoveCommand::id,
    CrossStaffMoveUpCommand::id,
    CrossStaffMoveDownCommand::id,
    ChangeDynamicCommand::id,
    IncreaseDynamicCommand::id,
    DecreaseDynamicCommand::id,
};

static const std::vector<Command> UNDO_REDO_COMMANDS = {
    UndoCommand::id,
    RedoCommand::id
};

static const std::vector<Command> TEXT_EDITING_COMMANDS = {
    EditTextFontStyleCommand::id,
    EditTextBoldCommand::id,
    EditTextItalicCommand::id,
    EditTextUnderlineCommand::id,
    EditTextStrikeCommand::id,
    EditTextValignCommand::id,
    EditTextSubScriptCommand::id,
    EditTextSuperScriptCommand::id,
    TextNavigateNextElementCommand::id,
    TextNavigatePrevElementCommand::id,
    TextNavigateNextWordCommand::id,
    TextNavigateNextBeatCommand::id,
    TextNavigatePrevBeatCommand::id,
    EditTextAdvanceLongaCommand::id,
    EditTextAdvanceBreveCommand::id,
    EditTextAdvance1Command::id,
    EditTextAdvance2Command::id,
    EditTextAdvance4Command::id,
    EditTextAdvance8Command::id,
    EditTextAdvance16Command::id,
    EditTextAdvance32Command::id,
    EditTextAdvance64Command::id,
};

static const std::vector<Command> LYRICS_EDITING_COMMANDS = {
    LyricsNavigateNextVerseCommand::id,
    LyricsNavigatePrevVerseCommand::id,
    LyricsNavigateNextSyllableCommand::id,
    EditLyricsAddMelismaCommand::id,
    EditLyricsAddVerseCommand::id
};

static const std::vector<Command> NOT_TEXT_EDITING_COMMANDS = {
    ToggleMmrestCommand::id,
};

static const std::vector<Command> NOTE_INPUT_COMMANDS = {
    ToggleNoteInputCommand::id,
    ToggleNoteInputDefaultCommand::id,
    ToggleNoteInputByNameCommand::id,
    ToggleNoteInputByDurationCommand::id,
    ToggleNoteInputRhythmCommand::id,
    ToggleNoteInputRepitchCommand::id,
    ToggleNoteInputRealtimeAutoCommand::id,
    ToggleNoteInputRealtimeManualCommand::id,
    ToggleNoteInputTimewiseCommand::id,
    ToggleInsertModeCommand::id
};

static const std::map<Command, NoteInputMethod> NOTE_INPUT_METHODS = {
    { ToggleNoteInputDefaultCommand::id, NoteInputMethod::DEFAULT },
    { ToggleNoteInputByNameCommand::id, NoteInputMethod::BY_NOTE_NAME },
    { ToggleNoteInputByDurationCommand::id, NoteInputMethod::BY_DURATION },
    { ToggleNoteInputRhythmCommand::id, NoteInputMethod::RHYTHM },
    { ToggleNoteInputRepitchCommand::id, NoteInputMethod::REPITCH },
    { ToggleNoteInputRealtimeAutoCommand::id, NoteInputMethod::REALTIME_AUTO },
    { ToggleNoteInputRealtimeManualCommand::id, NoteInputMethod::REALTIME_MANUAL },
    { ToggleNoteInputTimewiseCommand::id, NoteInputMethod::TIMEWISE }
};

static const std::map<Command, DurationType> DURATION_COMMANDS = {
    { SetDurationLongaCommand::id, DurationType::V_LONG },
    { SetDurationBreveCommand::id, DurationType::V_BREVE },
    { SetDurationWholeCommand::id, DurationType::V_WHOLE },
    { SetDurationHalfCommand::id, DurationType::V_HALF },
    { SetDurationQuarterCommand::id, DurationType::V_QUARTER },
    { SetDurationEighthCommand::id, DurationType::V_EIGHTH },
    { SetDuration16thCommand::id, DurationType::V_16TH },
    { SetDuration32ndCommand::id, DurationType::V_32ND },
    { SetDuration64thCommand::id, DurationType::V_64TH },
    { SetDuration128thCommand::id, DurationType::V_128TH },
    { SetDuration256thCommand::id, DurationType::V_256TH },
    { SetDuration512thCommand::id, DurationType::V_512TH },
    { SetDuration1024thCommand::id, DurationType::V_1024TH }
};

static const std::map<Command, int> DOT_COUNT_COMMANDS = {
    { ToggleDotCommand::id, 1 },
    { ToggleDot2Command::id, 2 },
    { ToggleDot3Command::id, 3 },
    { ToggleDot4Command::id, 4 }
};

static const std::map<Command, AccidentalType> ACCIDENTAL_COMMANDS = {
    { ToggleFlat2Command::id, AccidentalType::FLAT2 },
    { ToggleFlatCommand::id, AccidentalType::FLAT },
    { ToggleNaturalCommand::id, AccidentalType::NATURAL },
    { ToggleSharpCommand::id, AccidentalType::SHARP },
    { ToggleSharp2Command::id, AccidentalType::SHARP2 }
};

static const std::vector<Command> ADD_COMMANDS = {
    ToggleTieCommand::id,
    AddSlurCommand::id,
    ToggleLaissezVibrerCommand::id
};

static const std::map<Command, SymId> ADD_ARTICULATION_COMMANDS = {
    { ToggleMarcatoCommand::id, SymId::articMarcatoAbove },
    { ToggleSforzatoCommand::id, SymId::articAccentAbove },
    { ToggleTenutoCommand::id, SymId::articTenutoAbove },
    { ToggleStaccatoCommand::id, SymId::articStaccatoAbove }
};

static const std::map<Command, voice_idx_t> VOICE_COMMANDS = {
    { UseVoice1Command::id, 0 },
    { UseVoice2Command::id, 1 },
    { UseVoice3Command::id, 2 },
    { UseVoice4Command::id, 3 }
};

static const std::vector<Command> NOTE_COMMANDS = {
    AddNoteCommand::id,
    AddNoteC_ToNextChordCommand::id,
    AddNoteD_ToNextChordCommand::id,
    AddNoteE_ToNextChordCommand::id,
    AddNoteF_ToNextChordCommand::id,
    AddNoteG_ToNextChordCommand::id,
    AddNoteA_ToNextChordCommand::id,
    AddNoteB_ToNextChordCommand::id,
    EnterRestCommand::id,
    AddNoteC_ToCurrentChordCommand::id,
    AddNoteD_ToCurrentChordCommand::id,
    AddNoteE_ToCurrentChordCommand::id,
    AddNoteF_ToCurrentChordCommand::id,
    AddNoteG_ToCurrentChordCommand::id,
    AddNoteA_ToCurrentChordCommand::id,
    AddNoteB_ToCurrentChordCommand::id,
    AddNoteC_ToInsertChordCommand::id,
    AddNoteD_ToInsertChordCommand::id,
    AddNoteE_ToInsertChordCommand::id,
    AddNoteF_ToInsertChordCommand::id,
    AddNoteG_ToInsertChordCommand::id,
    AddNoteA_ToInsertChordCommand::id,
    AddNoteB_ToInsertChordCommand::id
};

static const std::vector<Command> TUPLET_COMMANDS = {
    OpenTupletConfigureCommand::id,
    AddTupletCommand::id,
    AddDupletCommand::id,
    AddTripletCommand::id,
    AddQuadrupletCommand::id,
    AddQuintupletCommand::id,
    AddSextupletCommand::id,
    AddSeptupletCommand::id,
    AddOctupletCommand::id,
    AddNonupletCommand::id,
};

static const std::vector<Command> NOTE_OR_REST_SELECTED_COMMANDS = {
    AddDynamicCommand::id,
    AddHairpinCrescendoCommand::id,
    AddHairpinDiminuendoCommand::id,
};

static const std::vector<Command> SYSTEM_SELECTED_COMMANDS = {
    ApplySystemLockCommand::id,
    ToggleSystemLockCommand::id
};

// Commands that are disabled when a VBoxBase is present in the selection...
static const std::vector<Command> NO_VBOXBASE_COMMANDS = {
    MoveMeasureToSystemCommand::id,
    MoveMeasureToPrevSystemCommand::id,
    MoveMeasureToNextSystemCommand::id
};

static const std::vector<Command> MOVE_SYSTEM_PAGE_COMMANDS = {
    MoveSystemToPageCommand::id,
    MoveSystemToPrevPageCommand::id,
    MoveSystemToNextPageCommand::id,
};

static const std::map<Command, MoveSelectionType> MOVE_SELECTION_COMMANDS = {
    { SelectFirstItemCommand::id, MoveSelectionType::EngravingItem },
    { SelectLastItemCommand::id, MoveSelectionType::EngravingItem },
    { SelectNextItemCommand::id, MoveSelectionType::EngravingItem },
    { SelectPrevItemCommand::id, MoveSelectionType::EngravingItem },
    { SelectNextTrackCommand::id, MoveSelectionType::Track },
    { SelectPrevTrackCommand::id, MoveSelectionType::Track },
    { SelectNextFrameCommand::id, MoveSelectionType::Frame },
    { SelectPrevFrameCommand::id, MoveSelectionType::Frame },
    { SelectNextSystemCommand::id, MoveSelectionType::System },
    { SelectPrevSystemCommand::id, MoveSelectionType::System }
};

static const std::vector<Command> LAYOUT_BREAK_COMMANDS = {
    ToggleLayoutBreakCommand::id,
    ToggleSystemBreakCommand::id,
    TogglePageBreakCommand::id,
    ToggleSectionBreakCommand::id
};

/* SYSTEM_LAYOUT_COMMANDS, PAGE_LAYOUT_COMMANDS
 * Commands that only have an effect in some view modes. These overlap with the
 * selection-based lists: view mode is checked first (see isAvailableInViewMode),
 * and then those lists decide as usual.
 */
static const std::vector<Command> SYSTEM_LAYOUT_COMMANDS = {
    ApplySystemLockCommand::id,
    ToggleSystemLockCommand::id,
    ToggleScoreLockCommand::id,
    MoveMeasureToPrevSystemCommand::id,
    MoveMeasureToNextSystemCommand::id
};

static const std::vector<Command> PAGE_LAYOUT_COMMANDS = {
    ApplyPageLockCommand::id,
    TogglePageLockCommand::id,
    ToggleScorePageLockCommand::id,
    LockAllSystemsAndPagesCommand::id,
    MoveSystemToPrevPageCommand::id,
    MoveSystemToNextPageCommand::id
};

static const std::map<Command, ScoreConfigType> SCORE_CONFIG_COMMANDS = {
    { ShowInvisibleCommand::id, ScoreConfigType::ShowInvisibleElements },
    { ShowUnprintableCommand::id, ScoreConfigType::ShowUnprintableElements },
    { ShowFramesCommand::id, ScoreConfigType::ShowFrames },
    { ShowPageBordersCommand::id, ScoreConfigType::ShowPageMargins },
    { ShowSoundFlagsCommand::id, ScoreConfigType::ShowSoundFlags },
    { ShowIrregularCommand::id, ScoreConfigType::MarkIrregularMeasures }
};

static const std::vector<Command> STYLE_COMMANDS = {
    ToggleConcertPitchCommand::id
};

static const std::vector<Command> TAB_COMMANDS = {
    EnterRestTabCommand::id,
    AddFret0Command::id,
    AddFret1Command::id,
    AddFret2Command::id,
    AddFret3Command::id,
    AddFret4Command::id,
    AddFret5Command::id,
    AddFret6Command::id,
    AddFret7Command::id,
    AddFret8Command::id,
    AddFret9Command::id,
    AddFret10Command::id,
    AddFret11Command::id,
    AddFret12Command::id,
    AddFret13Command::id,
    AddFret14Command::id,

    GotoStringAboveCommand::id,
    GotoStringBelowCommand::id
};

static const std::vector<Command> INTERVAL_COMMANDS = {
    AddIntervalCommand::id,
    AddInterval1Command::id,
    AddInterval2Command::id,
    AddInterval3Command::id,
    AddInterval4Command::id,
    AddInterval5Command::id,
    AddInterval6Command::id,
    AddInterval7Command::id,
    AddInterval8Command::id,
    AddInterval9Command::id,
    AddInterval10Command::id,
    AddIntervalMinus2Command::id,
    AddIntervalMinus3Command::id,
    AddIntervalMinus4Command::id,
    AddIntervalMinus5Command::id,
    AddIntervalMinus6Command::id,
    AddIntervalMinus7Command::id,
    AddIntervalMinus8Command::id,
    AddIntervalMinus9Command::id,
    AddIntervalMinus10Command::id,
};

static const std::vector<Command> ADD_STAFF_TEXT_COMMANDS = {
    AddStaffTextCommand::id,
    AddDynamicCommand::id,
    AddExpressionTextCommand::id,
    AddInstrumentChangeTextCommand::id,
    AddFingeringTextCommand::id,
    AddStickingTextCommand::id,
    AddChordTextCommand::id,
    AddRomanNumeralTextCommand::id,
    AddNashvilleNumberTextCommand::id,
    AddLyricsCommand::id,
    AddFiguredBassCommand::id,
};

static const std::vector<Command> ADD_LINE_COMMANDS = {
    AddHairpinCommand::id,
    AddHairpinCrescendoCommand::id,
    AddHairpinDiminuendoCommand::id,
    AddOttavaCommand::id,
    AddOttava8vaCommand::id,
    AddOttava8vbCommand::id,
    AddNoteLineCommand::id,
    AddBoxLineCommand::id,
};

// Commands that edit or add to the selection. A shared stave's content is generated
// from its origin staves, so these are disabled while the selection is on a shared stave

template<typename ... Lists>
static std::vector<Command> joined(const Lists&... lists)
{
    std::vector<Command> result;
    (muse::join(result, lists), ...);
    return result;
}

static const std::vector<Command> SHARED_STAVE_BLOCKED_COMMANDS = joined(
    std::vector<Command> {
    SetDurationCommand::id,
    ToggleDotsCommand::id,
    ToggleAccidentalCommand::id,
    ToggleArticulationCommand::id,
    UseVoiceCommand::id,
    ToggleRestCommand::id,
    FlipCommand::id,
    CrossStaffMoveCommand::id,
    CrossStaffMoveUpCommand::id,
    CrossStaffMoveDownCommand::id,
    AddFretboardDiagramCommand::id,
    RepeatSelectionCommand::id,
},
    NOTE_COMMANDS, TUPLET_COMMANDS, ADD_COMMANDS, NOTE_INPUT_COMMANDS,
    INTERVAL_COMMANDS, ADD_STAFF_TEXT_COMMANDS, ADD_LINE_COMMANDS,
    commands(DURATION_COMMANDS), commands(DOT_COUNT_COMMANDS), commands(ACCIDENTAL_COMMANDS),
    commands(ADD_ARTICULATION_COMMANDS), commands(VOICE_COMMANDS));

static const std::vector<Command> VIEW_ZOOM_COMMANDS = {
    ZoomInCommand::id,
    ZoomOutCommand::id,
    ZoomTo100Command::id,
    ZoomToPageWidthCommand::id,
    ZoomToWholePageCommand::id,
    ZoomToTwoPagesCommand::id,
    ZoomToPercentCommand::id,
    SetViewModeCommand::id,
    ViewModePageCommand::id,
    ViewModeFloatCommand::id,
    ViewModeContinuousCommand::id,
    ViewModeSingleCommand::id,
};

static const std::vector<Command> AUTOMATION_COMMANDS = {
    AutomationNavigateCommand::id,
    AutomationNudgeCommand::id,
    AutomationDeleteCommand::id,
    AutomationNextNodeCommand::id,
    AutomationPrevNodeCommand::id,
    AutomationClosestNodeAboveCommand::id,
    AutomationClosestNodeBelowCommand::id,
    AutomationClosestNodeTopCommand::id,
    AutomationClosestNodeBottomCommand::id,
    AutomationNudgeUpCommand::id,
    AutomationNudgeDownCommand::id,
    AutomationNudgeUpMoreCommand::id,
    AutomationNudgeDownMoreCommand::id,
    AutomationNudgeLeftCommand::id,
    AutomationNudgeRightCommand::id,
    AutomationNudgeLeftMoreCommand::id,
    AutomationNudgeRightMoreCommand::id,
    AutomationDeletePrevNodeCommand::id,
    AutomationDeleteNextNodeCommand::id,
};

static const std::vector<Command> ALLOWED_IN_AUTOMATION_MODE_COMMANDS = joined(
    AUTOMATION_COMMANDS,
    std::vector<Command> {
    CancelCommand::id,
    ToggleAutomationCommand::id,
    SelectAutomationTypeCommand::id,
    ChangeDynamicCommand::id,
    IncreaseDynamicCommand::id,
    DecreaseDynamicCommand::id,
},
    UNDO_REDO_COMMANDS,
    VIEW_ZOOM_COMMANDS);

static const std::vector<Command> DEBUG_COMMANDS = {
    SHOW_ELEMENT_BOUNDING_RECTS_COMMAND,
    COLOR_ELEMENT_SHAPES_COMMAND,
    SHOW_SEGMENT_SHAPES_COMMAND,
    COLOR_SEGMENT_SHAPES_COMMAND,
    SHOW_SKYLINES_COMMAND,
    SHOW_SYSTEM_BOUNDING_RECTS_COMMAND,
    SHOW_ELEMENT_MASKS_COMMAND,
    SHOW_LINE_ATTACH_POINTS_COMMAND,
    MARK_EMPTY_STAFF_COMMAND,
    MARK_CORRUPTED_MEASURES_COMMAND,
    SHOW_GAP_RESTS_COMMAND,
    SHOW_ORIGIN_AND_COMBINED_COMMAND,
};

std::string NotationCommandsState::moduleName() const
{
    return "notation";
}

void NotationCommandsState::init()
{
    m_moduleRegister = commandsRegister()->moduleRegister(moduleName());
    IF_ASSERT_FAILED(m_moduleRegister) {
        return;
    }

    controller()->hasNotationChanged().onReceive(this, [this](bool) {
        updateCommandStates();
    });

    controller()->selectionChanged().onNotify(this, [this]() {
        updateCommandStates(HAS_SELECTION_REQUIRED_COMMANDS);
        updateCommandStates(ADD_COMMANDS);
        updateCommandStates({ ToggleRestCommand::id });
        updateCommandStates(commands(VOICE_COMMANDS));
        updateCommandStates(NOTE_OR_REST_SELECTED_COMMANDS);
        updateCommandStates(TUPLET_COMMANDS);
        updateCommandStates(commands(MOVE_SELECTION_COMMANDS));
        updateCommandStates(LAYOUT_BREAK_COMMANDS);
        updateCommandStates(SYSTEM_SELECTED_COMMANDS);
        updateCommandStates(NO_VBOXBASE_COMMANDS);
        updateCommandStates(MOVE_SYSTEM_PAGE_COMMANDS);
        updateCommandStates({ MakeIntoSystemCommand::id });
        updateCommandStates({ MakeIntoPageCommand::id });
        updateCommandStates(TAB_COMMANDS);
        updateCommandStates(SHARED_STAVE_BLOCKED_COMMANDS);
    });

    controller()->stackChanged().onNotify(this, [this]() {
        updateCommandStates(UNDO_REDO_COMMANDS);
        // turning stave sharing on or off changes which staves are shared
        updateCommandStates(SHARED_STAVE_BLOCKED_COMMANDS);
    });

    controller()->textEditingChanged().onReceive(this, [this](bool) {
        updateCommandStates(TEXT_EDITING_COMMANDS);
        updateCommandStates(LYRICS_EDITING_COMMANDS);
        updateCommandStates(LAYOUT_BREAK_COMMANDS);
        updateCommandStates(NOT_TEXT_EDITING_COMMANDS);
    });

    controller()->isNoteInputAllowedChanged().onReceive(this, [this](bool) {
        updateCommandStates(NOTE_INPUT_COMMANDS);
    });

    controller()->noteInputStateChanged().onNotify(this, [this]() {
        updateCommandStates(NOTE_INPUT_COMMANDS);
        // undo cancels a pending tuplet
        updateCommandStates(UNDO_REDO_COMMANDS);
        updateCommandStates(commands(DURATION_COMMANDS));
        updateCommandStates(commands(DOT_COUNT_COMMANDS));
        updateCommandStates({ ToggleRestCommand::id });
        updateCommandStates(commands(ACCIDENTAL_COMMANDS));
        updateCommandStates({ RealtimeAdvanceCommand::id });
        updateCommandStates(ADD_COMMANDS);
        updateCommandStates(commands(ADD_ARTICULATION_COMMANDS));
        updateCommandStates(commands(VOICE_COMMANDS));
        updateCommandStates(NOTE_COMMANDS);
        updateCommandStates(NOTE_OR_REST_SELECTED_COMMANDS);
        updateCommandStates(TUPLET_COMMANDS);
        updateCommandStates(TAB_COMMANDS);
        // also notified when switching to another notation, which has its own selection
        updateCommandStates(SHARED_STAVE_BLOCKED_COMMANDS);
    });

    controller()->scoreConfigChanged().onReceive(this, [this](ScoreConfigType configType) {
        updateCommandStates({ muse::key(SCORE_CONFIG_COMMANDS, configType) });
    });

    controller()->notationStyleChanged().onNotify(this, [this]() {
        updateCommandStates(STYLE_COMMANDS);
    });

    controller()->automationModeEnabledChanged().onNotify(this, [this]() {
        updateCommandStates();
    });

    controller()->debuggingOptionsChanged().onNotify(this, [this]() {
        updateCommandStates(DEBUG_COMMANDS);
    });

    controller()->viewModeChanged().onNotify(this, [this]() {
        updateCommandStates(SYSTEM_LAYOUT_COMMANDS);
        updateCommandStates(PAGE_LAYOUT_COMMANDS);
    });

    updateCommandStates();
}

void NotationCommandsState::deinit()
{
    controller()->hasNotationChanged().disconnect(this);
    controller()->selectionChanged().disconnect(this);
    controller()->stackChanged().disconnect(this);
    controller()->textEditingChanged().disconnect(this);
    controller()->isNoteInputAllowedChanged().disconnect(this);
    controller()->noteInputStateChanged().disconnect(this);
    controller()->scoreConfigChanged().disconnect(this);
    controller()->notationStyleChanged().disconnect(this);
    controller()->automationModeEnabledChanged().disconnect(this);
    controller()->debuggingOptionsChanged().disconnect(this);
    controller()->viewModeChanged().disconnect(this);
}

void NotationCommandsState::updateCommandStates(const std::vector<Command>& commands)
{
    IF_ASSERT_FAILED(m_moduleRegister) {
        return;
    }

    const auto& commandList = commands.empty() ? m_moduleRegister->commandList() : commands;

    for (const auto& command : commandList) {
        CommandState newState = commandState(command);
        if (m_commandStates[command] != newState) {
            m_commandStates[command] = newState;
            m_commandStateChanged.send(command, newState);
        }
    }
}

CommandState NotationCommandsState::doCommandState(const Command& command) const
{
    if (!isProjectOpened() || !isAvailableInViewMode(command)) {
        return CommandState(false, false);
    }

    if (controller()->isAutomationModeEnabled() && !muse::contains(ALLOWED_IN_AUTOMATION_MODE_COMMANDS, command)) {
        return CommandState(false, false);
    }

    if (muse::contains(HAS_SELECTION_REQUIRED_COMMANDS, command)) {
        return CommandState(controller()->hasSelection(), false);
    }

    if (muse::contains(MOVE_SELECTION_COMMANDS, command)) {
        return CommandState(controller()->isMoveSelectionAvailable(MOVE_SELECTION_COMMANDS.at(command)), false);
    }

    if (command == UndoCommand::id) {
        return CommandState(controller()->canUndo(), false);
    }
    if (command == RedoCommand::id) {
        return CommandState(controller()->canRedo(), false);
    }

    if (muse::contains(NOTE_COMMANDS, command)) {
        return CommandState(controller()->isNoteInputActionAllowed(), false);
    }

    if (muse::contains(TEXT_EDITING_COMMANDS, command)) {
        return CommandState(controller()->isTextEditing(), false);
    }

    if (muse::contains(LYRICS_EDITING_COMMANDS, command)) {
        return CommandState(controller()->isLyricsEditing(), false);
    }

    if (muse::contains(NOT_TEXT_EDITING_COMMANDS, command)) {
        return CommandState(!controller()->isTextEditing(), false);
    }

    if (muse::contains(NOTE_INPUT_COMMANDS, command)) {
        if (muse::contains(NOTE_INPUT_METHODS, command)) {
            return CommandState(controller()->isNoteInputAllowed(),
                                controller()->isNoteInputMode()
                                && controller()->noteInputMethod() == NOTE_INPUT_METHODS.at(command));
        } else {
            return CommandState(controller()->isNoteInputAllowed(), false);
        }
    }

    if (muse::contains(DURATION_COMMANDS, command)) {
        return CommandState(true, controller()->currentDurationType() == DURATION_COMMANDS.at(command));
    }

    if (muse::contains(DOT_COUNT_COMMANDS, command)) {
        return CommandState(true, controller()->currentDotCount() == DOT_COUNT_COMMANDS.at(command));
    }

    if (command == ToggleRestCommand::id) {
        return CommandState(true, controller()->currentIsRest());
    }

    if (muse::contains(ACCIDENTAL_COMMANDS, command)) {
        return CommandState(true, controller()->currentAccidentalType() == ACCIDENTAL_COMMANDS.at(command));
    }

    if (command == ToggleTieCommand::id) {
        return CommandState(true, controller()->selectionHasTie());
    }
    if (command == AddSlurCommand::id) {
        return CommandState(true, controller()->selectionHasSlur());
    }
    if (command == ToggleLaissezVibrerCommand::id) {
        return CommandState(true, controller()->selectionHasLaissezVib());
    }

    if (muse::contains(ADD_ARTICULATION_COMMANDS, command)) {
        return CommandState(true, controller()->currentArticulations().contains(ADD_ARTICULATION_COMMANDS.at(command)));
    }

    if (muse::contains(VOICE_COMMANDS, command)) {
        return CommandState(true, controller()->currentVoice() == VOICE_COMMANDS.at(command));
    }

    if (command == AddDynamicCommand::id) {
        return CommandState(controller()->isNoteOrRestSelected() || controller()->isHairpinSelected(), false);
    }

    if (muse::contains(NOTE_OR_REST_SELECTED_COMMANDS, command)) {
        return CommandState(controller()->isNoteOrRestSelected(), false);
    }

    if (muse::contains(TUPLET_COMMANDS, command)) {
        // Re-pitch must not change durations
        const bool isRepitch = controller()->isNoteInputMode() && controller()->noteInputMethod() == NoteInputMethod::REPITCH;
        return CommandState(controller()->isNoteOrRestSelected() && !isRepitch, false);
    }

    if (muse::contains(SYSTEM_SELECTED_COMMANDS, command)) {
        return CommandState(controller()->isSystemSelected(), false);
    }

    if (muse::contains(NO_VBOXBASE_COMMANDS, command)) {
        const bool enabled = controller()->hasMeasureBasesInSelection() && !controller()->isVBoxBaseSelected();
        return CommandState(enabled, false);
    }

    if (muse::contains(MOVE_SYSTEM_PAGE_COMMANDS, command)) {
        return CommandState(controller()->hasMeasureBasesInSelection(), false);
    }

    if (command == MakeIntoSystemCommand::id) {
        return CommandState(controller()->isMakeIntoSystemAvailable(), false);
    }

    if (command == MakeIntoPageCommand::id) {
        return CommandState(controller()->isMeasureSelected(), false);
    }

    if (muse::contains(LAYOUT_BREAK_COMMANDS, command)) {
        return CommandState(controller()->isToggleLayoutBreakAvailable(), false);
    }

    if (muse::contains(SCORE_CONFIG_COMMANDS, command)) {
        return CommandState(true, controller()->scoreConfig().isShown(SCORE_CONFIG_COMMANDS.at(command)));
    }

    if (muse::contains(STYLE_COMMANDS, command)) {
        auto style = controller()->notationStyle();
        return CommandState(true, style ? style->styleValue(StyleId::concertPitch).toBool() : false);
    }

    if (muse::contains(TAB_COMMANDS, command)) {
        return CommandState(controller()->isTablatureStaff(), false);
    }

    if (command == ToggleAutomationCommand::id) {
        return CommandState(true, controller()->isAutomationModeEnabled());
    }

    if (muse::contains(AUTOMATION_COMMANDS, command)) {
        return CommandState(controller()->isAutomationModeEnabled(), false);
    }

    if (muse::contains(DEBUG_COMMANDS, command)) {
        return CommandState(true, controller()->isDebuggingCommandEnabled(command));
    }

    return CommandState(true, false);
}

CommandState NotationCommandsState::commandState(const Command& command) const
{
    CommandState state = doCommandState(command);

    //! NOTE Check SHARED_STAVE here to preserve the checked state.
    // The stave sharing commands cut across lots of different categories of commands
    // which calculate their checked state in different ways
    // eg. selecting a staccato note on a shared stave
    // currently sets the staccato button to disabled and checked to reflect what’s in the score.
    if (state.enabled() && muse::contains(SHARED_STAVE_BLOCKED_COMMANDS, command) && controller()->selectionIsOnSharedStave()) {
        state.ret = muse::make_ret(Ret::Code::NotAllowed); // TODO
    }
    // LOGDA() << "command: " << command
    //         << ", enabled: " << state.enabled
    //         << ", checked: " << state.checked;
    return state;
}

async::Channel<Command, CommandState> NotationCommandsState::commandStateChanged() const
{
    return m_commandStateChanged;
}

bool NotationCommandsState::isProjectOpened() const
{
    //! NOTE Essentially answers the question whether the project is open
    return controller()->hasNotation();
}

bool NotationCommandsState::isAvailableInViewMode(const Command& command) const
{
    if (muse::contains(SYSTEM_LAYOUT_COMMANDS, command)) {
        return isSystemLayoutAvailable(controller()->viewMode());
    }
    if (muse::contains(PAGE_LAYOUT_COMMANDS, command)) {
        return isPageLayoutAvailable(controller()->viewMode());
    }
    return true;
}
