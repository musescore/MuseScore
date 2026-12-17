/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "../inotationcommandscontroller.h"

#include "types/ret.h"
#include "async/asyncable.h"
#include "rcommand/commandable.h"

#include "modularity/ioc.h"
#include "interactive/iinteractive.h"
#include "rcommand/commandtypes.h"
#include "rcommand/icommandsstate.h"
#include "rcommand/icommanddispatcher.h"
#include "project/iprojectsession.h"
#include "playback/iplaybackcontroller.h"
#include "engraving/iengravingconfiguration.h"
#include "notation/inotationconfiguration.h"

#include "notation/inotation_fwd.h"
#include "notation/notationtypes.h"

#include "../view/inotationviewcontroller.h"
#include "../view/inotationscenecontroller.h"
#include "../notationcommands.h"

namespace mu::notation {
class NotationActionController : public INotationCommandsController, public muse::rcommand::Commandable, public muse::async::Asyncable,
    public muse::Contextable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::GlobalInject<engraving::IEngravingConfiguration> engravingConfiguration;
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::rcommand::ICommandsState> commandsState = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };

public:

    NotationActionController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void init();

    void setSceneController(std::shared_ptr<INotationSceneController> controller) override;
    std::shared_ptr<INotationSceneController> sceneController() const override;

    bool hasNotation() const override;
    muse::async::Channel<bool> hasNotationChanged() const override;

    bool hasSelection() const override;
    bool isSingleSelection() const override;
    bool isRangeSelection() const override;
    muse::async::Notification selectionChanged() const override;
    bool selectionHasTie() const override;
    bool selectionHasLaissezVib() const override;
    bool selectionHasSlur() const override;
    bool selectionIsOnSharedStave() const override;

    bool canUndo() const override;
    bool canRedo() const override;
    muse::async::Notification stackChanged() const override;

    bool isTextEditing() const override;
    bool isLyricsEditing() const override;
    muse::async::Channel<bool> textEditingChanged() const override;

    bool isNoteInputAllowed() const override;
    muse::async::Channel<bool> isNoteInputAllowedChanged() const override;

    muse::async::Notification noteInputStateChanged() const override;
    bool isNoteInputMode() const override;
    NoteInputMethod noteInputMethod() const override;
    engraving::DurationType currentDurationType() const override;
    int currentDotCount() const override;
    bool tupletPending() const override;
    bool currentIsRest() const override;
    engraving::AccidentalType currentAccidentalType() const override;
    std::set<engraving::SymId> currentArticulations() const override;
    engraving::voice_idx_t currentVoice() const override;

    bool isNoteInputActionAllowed() const override;
    bool isNoteOrRestSelected() const override;
    bool isHairpinSelected() const override;
    bool isMoveSelectionAvailable(MoveSelectionType type) const override;
    bool isSystemSelected() const override;
    bool isMeasureSelected() const override;
    bool hasMeasureBasesInSelection() const override;
    bool isVBoxBaseSelected() const override;
    bool isMakeIntoSystemAvailable() const override;

    bool isToggleLayoutBreakAvailable() const override;

    ViewMode viewMode() const override;
    muse::async::Notification viewModeChanged() const override;

    ScoreConfig scoreConfig() const override;
    muse::async::Channel<ScoreConfigType> scoreConfigChanged() const override;

    INotationStylePtr notationStyle() const override;
    muse::async::Notification notationStyleChanged() const override;

    bool isTablatureStaff() const override;

    INotationAutomationPtr automation() const;

    bool isAutomationModeEnabled() const override;
    muse::async::Notification automationModeEnabledChanged() const override;

    bool isDebuggingCommandEnabled(const muse::rcommand::Command& command) const override;
    muse::async::Notification debuggingOptionsChanged() const override;

    muse::async::Notification currentNotationChanged() const;

    INotationNoteInputPtr currentNotationNoteInput() const;
    INotationInteractionPtr currentNotationInteraction() const;
    INotationUndoStackPtr currentNotationUndoStack() const;

    IMasterNotationPtr currentMasterNotation() const;
    muse::async::Notification currentMasterNotationChanged() const;

private:
    friend class NotationScene_NotationActionControllerTests;

    INotationPtr currentNotation() const;
    INotationElementsPtr currentNotationElements() const;
    INotationSelectionPtr currentNotationSelection() const;
    INotationMidiInputPtr currentNotationMidiInput() const;

    mu::engraving::Score* currentNotationScore() const;

    muse::Ret resetState();
    muse::Ret undo();
    muse::Ret redo();
    muse::Ret copySelection();
    muse::Ret cutSelection();
    muse::Ret copyPasteSwap();
    muse::Ret copyLyrics();
    muse::Ret deleteSelection();
    muse::Ret removeSelectedRange();
    muse::Ret removeEmptyTrailingMeasures();

    muse::Ret select(const SelectCommand& command);
    muse::Ret select(SelectionTarget target, PlayMode playMode = PlayMode::NoPlay);
    muse::Ret addToSelection(const AddToSelectionCommand& command);
    muse::Ret addToSelection(SelectionTarget target);
    muse::Ret openSelectionMoreOptions();
    muse::Ret showLocation();

    muse::Ret toggleNoteInput(const ToggleNoteInputCommand& command);
    muse::Ret toggleNoteInput(NoteInputMethod method);
    muse::Ret toggleNoteInputInsert();

    muse::Ret setDuration(const SetDurationCommand& command);
    muse::Ret setDuration(engraving::DurationType duration);
    muse::Ret changeDuration(const ChangeDurationCommand& command);
    muse::Ret changeDuration(ChangeDurationMode mode);
    muse::Ret toggleDots(const ToggleDotsCommand& command);
    muse::Ret toggleDots(uint dots);

    muse::Ret toggleRest();
    muse::Ret putRestToSelection();

    muse::RetVal<RequestNoteInputStateCommand::Output> requestNoteInputState() const;

    muse::Ret addNote(const AddNoteCommand& command);
    muse::Ret addNote(NoteName noteName, NoteAddingMode addingMode);
    muse::Ret addDrumNote(const AddDrumNoteCommand& command);
    void doAddNote(const NoteInputParams& params, const NoteAddingMode& addingMode);

    muse::Ret toggleAccidental(const ToggleAccidentalCommand& command);
    muse::Ret changeVoice(const UseVoiceCommand& command);
    muse::Ret swapVoices(const SwapVoicesCommand& command);

    muse::Ret putTuplet(const AddTupletCommand& command);
    muse::Ret openTupletOtherDialog();

    muse::Ret addBoxes(const AddBoxesCommand& command);
    muse::Ret addGraceNotes(const AddGraceNoteCommand& command);
    muse::Ret addInterval(const AddIntervalCommand& command);
    muse::Ret addText(const AddTextCommand& command);
    muse::Ret setBeamMode(const SetBeamCommand& command);
    muse::Ret addOrnament(const AddOrnamentCommand& command);
    muse::Ret addOttava(const AddOttavaCommand& command);
    muse::Ret addHairpin(const AddHairpinCommand& command);
    muse::Ret changeDynamic(const ChangeDynamicCommand& command);
    muse::Ret flipSelection();
    muse::Ret flipSelectionHorizontally();
    muse::Ret extendToNextNote();
    muse::Ret toggleVisible();

    // Tab
    muse::Ret addFret(const AddFretCommand& command);

    muse::Ret putNote(const ScreenPutNoteCommand& command);
    muse::Ret removeNote(const ScreenRemoveNoteCommand& command);

    muse::Ret realtimeAdvance();

    muse::Ret toggleArticulation(const ToggleArticulationCommand& command);
    muse::Ret toggleBow(const ToggleBowCommand& command);

    muse::Ret automationNavigate(const AutomationNavigateCommand& command);
    muse::Ret automationNudge(const AutomationNudgeCommand& command);
    muse::Ret automationDelete(const AutomationDeleteCommand& command);

    muse::Ret swapChordRest(const SwapChordRestCommand& command);
    muse::Ret changeLeadingSpace(const ChangeLeadingSpaceCommand& command);
    muse::Ret moveHorizontal(const MoveHorizontalCommand& command);
    muse::Ret changePitch(const ChangePitchCommand& command);
    muse::Ret crossStaffMove(const CrossStaffMoveCommand& command);
    muse::Ret moveMeasureToSystem(const MoveMeasureToSystemCommand& command);
    muse::Ret moveSystemToPage(const MoveSystemToPageCommand& command);
    void moveInputNotes(bool up, PitchMode mode);
    void movePitchDiatonic(MoveDirection direction, bool);

    muse::Ret repeatSelection();
    muse::Ret addTie();
    muse::Ret addLaissezVib();
    muse::Ret addSlur();
    muse::Ret addHammerOnPullOff();

    muse::Ret insertClef(const AddClefCommand& command);
    muse::Ret toggleSnapTo(const ToggleSnapToCommand& command);

    muse::Ret addDynamic();
    muse::Ret addNoteLine();
    muse::Ret addBoxLine();
    muse::Ret addImage();
    muse::Ret addFiguredBass();
    muse::Ret addGuitarBend(const AddGuitarBendCommand& command);
    muse::Ret addFretboardDiagram();

    muse::Ret startEditSelectedElement(const ScreenEditElementCommand& command);
    muse::Ret startEditSelectedText(const ScreenEditTextCommand& command);

    muse::Ret changeStretch(const ChangeStretchCommand& command);

    muse::Ret unrollRepeats();

    muse::Ret toggleMmrest();
    muse::Ret toggleHideEmptyStaves();
    muse::Ret toggleAutoplace(const ToggleAutoplaceCommand& command);
    muse::Ret changeVoiceAssignment(const ChangeVoiceAssignmentCommand& command);
    muse::Ret addFullMeasureRest();
    muse::Ret splitMeasure();
    muse::Ret joinMeasures();

    muse::Ret resetStretch();
    muse::Ret resetTextStyleOverrides();
    muse::Ret resetBeams();
    muse::Ret resetShapesAndPositions();
    muse::Ret resetToDefaultLayout();
    muse::Ret freezeCurrentPlacement();
    muse::Ret regroupRhythms();
    muse::Ret resequenceRehearsalMarks();
    muse::Ret mirrorNotehead();
    muse::Ret setVisible(const SetVisibleCommand& command);
    muse::Ret transposeSemitone(const TransposeSemitoneCommand& command);
    muse::Ret implodeExplodeStaff(const StaffImplodeExplodeCommand& command);
    muse::Ret slashFill();
    muse::Ret slashRhythm();
    muse::Ret changeEnharmonicSpelling(const ChangeEnharmonicSpellingCommand& command);
    muse::Ret optimizeEnharmonicSpelling();
    muse::Ret respellPitches(const RespellPitchesCommand& command);
    muse::Ret addAccidentalBrackets(const AddAccidentalBracketsCommand& command);
    muse::Ret toggleParentheses();
    muse::Ret toggleLayoutBreak(const ToggleLayoutBreakCommand& command);
    muse::Ret applySystemLock();
    muse::Ret toggleSystemLock();
    muse::Ret applyPageLock();
    muse::Ret togglePageLock();
    muse::Ret toggleScoreLock();
    muse::Ret toggleScorePageLock();
    muse::Ret lockAllSystemsAndPages();
    muse::Ret removeLayoutBreaksAndLocks();
    muse::Ret makeIntoSystem();
    muse::Ret makeIntoPage();

    muse::Ret openEditStyleDialog(const OpenEditStyleCommand& command);
    muse::Ret openPageSettingsDialog();
    muse::Ret openStaffProperties();
    muse::Ret openEditStringsDialog();
    muse::Ret openBreaksDialog();
    muse::Ret openTransposeDialog();
    muse::Ret openPartsDialog();
    muse::Ret openStaffTextPropertiesDialog();
    muse::Ret openMeasurePropertiesDialog();
    muse::Ret openEditGridSizeDialog();
    muse::Ret openRealizeChordSymbolsDialog();
    muse::Ret loadStyle();
    muse::Ret saveStyle();

    muse::async::Promise<muse::io::path_t> selectStyleFile(bool forLoad);

    muse::Ret toggleScoreConfig(const ToggleScoreConfigCommand& command);
    muse::Ret toggleConcertPitch();

    void seekAndPlaySelectedElement(bool playChord = true);
    void seekSelectedElement();
    void playSelectedElement(bool playChord = true);

    bool isEditingText() const;
    bool isEditingElement() const;
    bool isNotEditingElement() const;

    muse::Ret pasteSelection(const PasteCommand& command);
    Fraction resolvePastingScale(const INotationInteractionPtr& interaction, PastingType type) const;

    enum class TextNavigationType {
        NearNoteOrRest,
        NearBeat,
        Fraction
    };

    bool textNavigationAvailable() const;
    bool textNavigationByBeatsAvailable() const;
    bool textNavigationByFractionAvailable() const;
    bool resolveTextNavigationAvailable(TextNavigationType type = TextNavigationType::NearNoteOrRest) const;

    muse::Ret navigateToText(const TextNavigateCommand& command);
    muse::Ret navigateToLyrics(const LyricsNavigateCommand& command);
    muse::Ret addMelisma();
    muse::Ret addLyricsVerse();
    void navigateToTextElement(MoveDirection direction, bool nearNoteOrRest = false, bool moveOnly = true);
    muse::Ret toggleFontStyle(const EditTextFontStyleCommand& command);
    muse::Ret toggleValign(const EditTextValignCommand& command);
    muse::Ret setBeamSelectedRange();
    muse::Ret editTextAdvance(const EditTextAdvanceCommand& command);
    void navigateToTextItemByFraction(const Fraction& fraction);
    void navigateToTextElementInNearMeasure(MoveDirection direction);

    bool toggleNoteInputAllowed() const;
    void startNoteInput();

    mu::engraving::EngravingItem* selectedElement() const;

    const mu::engraving::Harmony* editedChordSymbol() const;

    bool elementHasPopup(const EngravingItem* e) const;

    muse::Ret checkForScoreCorruptions();

    muse::Ret toggleAutomation();
    muse::Ret selectAutomationType(const SelectAutomationTypeCommand& command);

    // commands
    template<muse::rcommand::TypedCommand C>
    void registerCommand(std::function<muse::Ret()>);
    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (NotationActionController::*)());
    template<muse::rcommand::TypedCommand C>
    void registerCommand(muse::Ret (NotationActionController::*)(const C&));
    template<muse::rcommand::HasOutput C>
    void registerRequestCommand(muse::RetVal<typename C::Output>(NotationActionController::*)() const);
    template<muse::rcommand::HasOutput C>
    void registerRequestCommand(muse::RetVal<typename C::Output>(NotationActionController::*)(const C&) const);

    void registerCommand(const muse::rcommand::Command&, std::function<void()>);
    void registerCommand(const muse::rcommand::Command&, std::function<void()>, bool (NotationActionController::*)() const);
    void registerCommandWithParams(const muse::rcommand::Command&, std::function<muse::Ret(const muse::rcommand::Params&)>);
    void registerCommand(const muse::rcommand::Command&, void (NotationActionController::*)());
    void registerCommand(const muse::rcommand::Command&, void (NotationActionController::*)(), bool (NotationActionController::*)() const);
    void registerCommandWithParams(const muse::rcommand::Command&, muse::Ret (NotationActionController::*)(const muse::rcommand::Params&));

    void registerCommand(const muse::rcommand::Command&, void (INotationInteraction::*)(), PlayMode = PlayMode::NoPlay,
                         bool (NotationActionController::*)() const = nullptr);
    template<typename P1>
    void registerCommand(const muse::rcommand::Command&, void (INotationInteraction::*)(P1), P1, PlayMode = PlayMode::NoPlay,
                         bool (NotationActionController::*)() const = nullptr);

    void registerGetCommand(const muse::rcommand::Command&, std::function<muse::RetVal<muse::rcommand::Params>()>);
    void registerGetCommand(const muse::rcommand::Command&, muse::RetVal<muse::rcommand::Params>(NotationActionController::*)() const);

    void registerViewCommand(const muse::rcommand::Command&, void (INotationViewController::*)());
    template<typename P1>
    void registerViewCommand(const muse::rcommand::Command&, void (INotationViewController::*)(P1), P1);

    void registerSceneCommand(const muse::rcommand::Command&, void (INotationSceneController::*)());
    template<typename P1>
    void registerSceneCommand(const muse::rcommand::Command&, void (INotationSceneController::*)(P1), P1);

    muse::Ret zoomToPercent(const muse::rcommand::Params& params);

    std::shared_ptr<INotationSceneController> m_sceneController = nullptr;

    muse::async::Channel<bool> m_hasNotationChanged;

    muse::async::Channel<bool> m_hasSelectionChanged;
    muse::async::Channel<bool> m_textEditingChanged;
    muse::async::Notification m_stackChanged;
    muse::async::Notification m_selectionChanged;

    muse::async::Channel<bool> m_isNoteInputAllowedChanged;
    muse::async::Notification m_noteInputStateChanged;

    muse::async::Channel<ScoreConfigType> m_scoreConfigChanged;
    muse::async::Notification m_currentNotationStyleChanged;
    muse::async::Notification m_automationModeEnabledChanged;
    muse::async::Notification m_viewModeChanged;
};
}
