/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include <gmock/gmock.h>

#include "notation/inotationinteraction.h"

namespace mu::notation {
class NotationInteractionMock : public INotationInteraction
{
public:
    MOCK_METHOD(INotationNoteInputPtr, noteInput, (), (const, override));

    MOCK_METHOD(mu::engraving::ShadowNote*, shadowNote, (), (const, override));
    MOCK_METHOD(void, showShadowNoteForPosition, (const muse::PointF&), (override));
    MOCK_METHOD(void, showShadowNoteForMidiPitch, (const uint8_t), (override));
    MOCK_METHOD(void, hideShadowNote, (), (override));
    MOCK_METHOD(muse::RectF, shadowNoteRect, (), (const, override));
    MOCK_METHOD(muse::RectF, previewMeasureRect, (), (const, override));
    MOCK_METHOD(muse::async::Channel<bool>, shadowNoteChanged, (), (const, override));

    MOCK_METHOD(void, toggleVisible, (), (override));
    MOCK_METHOD(void, setSelectionVisible, (bool), (override));

    MOCK_METHOD(engraving::EngravingItem*, hitElement, (const muse::PointF&, float), (const, override));
    MOCK_METHOD(std::vector<engraving::EngravingItem*>, hitElements, (const muse::PointF&, float), (const, override));
    MOCK_METHOD(engraving::Staff*, hitStaff, (const muse::PointF&), (const, override));

    MOCK_METHOD(const HitElementContext&, hitElementContext, (), (const, override));
    MOCK_METHOD(void, setHitElementContext, (const HitElementContext&), (override));

    MOCK_METHOD(muse::Ret, select, (const std::vector<EngravingItem*>&, SelectType, engraving::staff_idx_t, KeyboardModifiers),
                (override));
    MOCK_METHOD(muse::Ret, select, (SelectionTarget), (override));
    MOCK_METHOD(muse::Ret, addToSelection, (SelectionTarget), (override));
    MOCK_METHOD(void, selectAndStartEditIfNeeded, (EngravingItem*), (override));
    MOCK_METHOD(INotationSelectionPtr, selection, (), (const, override));
    MOCK_METHOD(void, clearSelection, (), (override));
    MOCK_METHOD(muse::async::Notification, selectionChanged, (), (const, override));
    MOCK_METHOD(void, findAndSelectChordRest, (const Fraction&), (override));

    MOCK_METHOD(INotationSelectionFilterPtr, selectionFilter, (), (const, override));

    MOCK_METHOD(bool, isDragStarted, (), (const, override));
    MOCK_METHOD(void, startDrag, (const std::vector<EngravingItem*>&, const muse::PointF&, const IsDraggable&,
                                  KeyboardModifiers), (override));
    MOCK_METHOD(void, drag, (const muse::PointF&, const muse::PointF&, DragMode, KeyboardModifiers), (override));
    MOCK_METHOD(void, endDrag, (), (override));
    MOCK_METHOD(muse::async::Notification, dragChanged, (), (const, override));

    MOCK_METHOD(bool, isOutgoingDragElementAllowed, (const EngravingItem*), (const, override));
    MOCK_METHOD(std::optional<OutgoingDrag>, outgoingDragElement, (const EngravingItem*), (const, override));
    MOCK_METHOD(std::optional<OutgoingDrag>, outgoingDragRange, (), (const, override));

    MOCK_METHOD(bool, startDropSingle, (const muse::ByteArray&), (override));
    MOCK_METHOD(bool, startDropRange, (const muse::ByteArray&), (override));
    MOCK_METHOD(bool, startDropRange, (const Fraction&, const Fraction&, engraving::staff_idx_t, size_t, bool), (override));
    MOCK_METHOD(bool, startDropImage, (const muse::io::path_t&), (override));
    MOCK_METHOD(bool, updateDropSingle, (const muse::PointF&, KeyboardModifiers), (override));
    MOCK_METHOD(bool, updateDropRange, (const muse::PointF&, std::optional<bool>), (override));
    MOCK_METHOD(muse::Ret, canDropSingle, (const muse::PointF&), (override));
    MOCK_METHOD(bool, isDroppingInstrumentChange, (), (const, override));
    MOCK_METHOD(bool, dropSingle, (const muse::PointF&, KeyboardModifiers, const std::optional<InstrumentTemplate>&),
                (override));
    MOCK_METHOD(bool, dropRange, (const muse::ByteArray&, const muse::PointF&, bool), (override));
    MOCK_METHOD(void, setDropTarget, (EngravingItem*, bool), (override));
    MOCK_METHOD(void, setDropRects, (const std::vector<muse::RectF>&), (override));
    MOCK_METHOD(void, endDrop, (), (override));
    MOCK_METHOD(muse::async::Notification, dropChanged, (), (const, override));

    MOCK_METHOD(muse::Ret, canApplyPaletteElement, (mu::engraving::EngravingItem*), (const, override));
    MOCK_METHOD(bool, applyPaletteElement, (mu::engraving::EngravingItem*, KeyboardModifiers), (override));

    MOCK_METHOD(void, undo, (), (override));
    MOCK_METHOD(void, redo, (), (override));
    MOCK_METHOD(void, undoRedoToIndex, (size_t idx), (override));

    MOCK_METHOD(bool, moveSelectionAvailable, (MoveSelectionType), (const, override));
    MOCK_METHOD(void, moveSelectionDeprecated, (MoveDirection, MoveSelectionType), (override));

    MOCK_METHOD(EngravingItem*, contextItem, (), (const, override));

    MOCK_METHOD(bool, moveSelectedItems, (MoveDirection, bool), (override));
    MOCK_METHOD(void, movePitch, (MoveDirection, PitchMode), (override));
    MOCK_METHOD(void, moveChordRestToStaff, (MoveDirection), (override));
    MOCK_METHOD(void, swapChordRest, (MoveDirection), (override));
    MOCK_METHOD(bool, changeLeadingSpace, (MoveDirection, bool), (override));
    MOCK_METHOD(void, toggleSnapTo, (SnapDirection), (override));

    MOCK_METHOD(bool, isTextSelected, (), (const, override));
    MOCK_METHOD(bool, isTextEditingStarted, (), (const, override));
    MOCK_METHOD(bool, textEditingAllowed, (const EngravingItem*), (const, override));
    MOCK_METHOD(void, startEditText, (EngravingItem*, const muse::PointF&), (override));
    MOCK_METHOD(bool, editText, (const EditTextInput&), (override));
    MOCK_METHOD(void, endEditText, (), (override));
    MOCK_METHOD(void, changeTextCursorPosition, (const muse::PointF&), (override));
    MOCK_METHOD(void, selectText, (mu::engraving::SelectTextType), (override));
    MOCK_METHOD(const TextBase*, editedText, (), (const, override));
    MOCK_METHOD(muse::async::Notification, textEditingStarted, (), (const, override));
    MOCK_METHOD(muse::async::Notification, textEditingChanged, (), (const, override));
    MOCK_METHOD(bool, isTextCursorBlinking, (), (const, override));
    MOCK_METHOD(void, blinkTextCursor, (), (override));
    MOCK_METHOD(muse::async::Notification, textCursorBlinkingChanged, (), (const, override));
    MOCK_METHOD(muse::async::Channel<TextBase*>, textEditingEnded, (), (const, override));

    MOCK_METHOD(muse::async::Channel<ScoreConfigType>, scoreConfigChanged, (), (const, override));
    MOCK_METHOD(bool, isGripEditStarted, (), (const, override));
    MOCK_METHOD(bool, isStartEndGripSelected, (), (const, override));
    MOCK_METHOD(bool, isHitGrip, (const muse::PointF&), (const, override));
    MOCK_METHOD(void, startEditGrip, (const muse::PointF&), (override));
    MOCK_METHOD(void, startEditGrip, (EngravingItem*, mu::engraving::Grip), (override));
    MOCK_METHOD(void, endEditGrip, (), (override));

    MOCK_METHOD(bool, isEditingElement, (), (const, override));
    MOCK_METHOD(muse::async::Notification, isEditingElementChanged, (), (const, override));
    MOCK_METHOD(void, startEditElement, (EngravingItem*), (override));
    MOCK_METHOD(void, changeEditElement, (EngravingItem*), (override));
    MOCK_METHOD(bool, isEditAllowed, (const EditKeyInput&), (override));
    MOCK_METHOD(bool, editElement, (const EditKeyInput&), (override));
    MOCK_METHOD(void, endEditElement, (), (override));

    MOCK_METHOD(void, updateTimeTickAnchors, (const EditKeyInput&), (override));
    MOCK_METHOD(void, moveElementAnchors, (const EditKeyInput&), (override));

    MOCK_METHOD(void, splitSelectedMeasure, (), (override));
    MOCK_METHOD(void, joinSelectedMeasures, (), (override));

    MOCK_METHOD(void, addBoxes, (BoxType, int, AddBoxesTarget), (override));
    MOCK_METHOD(void, addBoxes, (BoxType, int, int, bool), (override));

    MOCK_METHOD(void, copySelection, (), (override));
    MOCK_METHOD(void, repeatSelection, (), (override));
    MOCK_METHOD(void, copyLyrics, (), (override));
    MOCK_METHOD(void, pasteSelection, (const Fraction&), (override));
    MOCK_METHOD(void, swapSelection, (), (override));
    MOCK_METHOD(void, deleteSelection, (), (override));
    MOCK_METHOD(void, flipSelection, (), (override));
    MOCK_METHOD(void, flipSelectionHorizontally, (), (override));
    MOCK_METHOD(void, mirrorNotes, (), (override));
    MOCK_METHOD(void, toggleTieForSelection, (), (override));
    MOCK_METHOD(void, addLaissezVibToSelection, (), (override));
    MOCK_METHOD(void, addSlurToSelection, (), (override));
    MOCK_METHOD(void, addHammerOnPullOffToSelection, (), (override));
    MOCK_METHOD(void, addOttavaToSelection, (OttavaType), (override));
    MOCK_METHOD(void, addHairpinOnGripDrag, (engraving::EditData&, bool), (override));
    MOCK_METHOD(void, addHairpinsToSelection, (HairpinType), (override));
    MOCK_METHOD(void, addBoxLineToSelection, (), (override));
    MOCK_METHOD(void, putRestToSelection, (), (override));
    MOCK_METHOD(void, putRest, (Duration), (override));
    MOCK_METHOD(void, addBracketsToSelection, (BracketsType), (override));
    MOCK_METHOD(void, toggleAccidentalForSelection, (AccidentalType), (override));
    MOCK_METHOD(void, toggleArticulationForSelection, (SymbolId), (override));
    MOCK_METHOD(void, toggleDotsForSelection, (int), (override));
    MOCK_METHOD(void, addGraceNotesToSelectedNotes, (GraceNoteType), (override));
    MOCK_METHOD(bool, canAddTupletToSelectedChordRests, (), (const, override));
    MOCK_METHOD(void, addTupletToSelectedChordRests, (const TupletOptions&), (override));
    MOCK_METHOD(void, addBeamToSelectedChordRests, (BeamMode), (override));
    MOCK_METHOD(void, beamSelectedRange, (), (override));

    MOCK_METHOD(void, increaseDecreaseDuration, (int, bool), (override));
    MOCK_METHOD(void, increaseDecreaseSelectedDynamicsValues, (int), (override));

    MOCK_METHOD(void, autoFlipHairpinsType, (engraving::Dynamic * selDyn), (override));

    MOCK_METHOD(void, toggleDynamicPopup, (), (override));
    MOCK_METHOD(bool, toggleLayoutBreakAvailable, (), (const, override));
    MOCK_METHOD(void, toggleLayoutBreak, (LayoutBreakType), (override));
    MOCK_METHOD(void, moveMeasureToPrevSystem, (), (override));
    MOCK_METHOD(void, moveMeasureToNextSystem, (), (override));
    MOCK_METHOD(void, toggleSystemLock, (), (override));
    MOCK_METHOD(void, toggleScoreLock, (), (override));
    MOCK_METHOD(void, makeIntoSystem, (), (override));
    MOCK_METHOD(void, applySystemLock, (), (override));
    MOCK_METHOD(void, moveSystemToPrevPage, (), (override));
    MOCK_METHOD(void, moveSystemToNextPage, (), (override));
    MOCK_METHOD(void, togglePageLock, (), (override));
    MOCK_METHOD(void, makeIntoPage, (), (override));
    MOCK_METHOD(void, applyPageLock, (), (override));
    MOCK_METHOD(void, toggleScorePageLock, (), (override));
    MOCK_METHOD(void, lockAllSystemsAndPages, (), (override));
    MOCK_METHOD(void, removeLayoutBreaksAndLocks, (), (override));

    MOCK_METHOD(void, addRemoveSystemLocks, (AddRemoveSystemLockType, int), (override));
    MOCK_METHOD(muse::Ret, transpose, (const TransposeOptions&), (override));
    MOCK_METHOD(void, swapVoices, (voice_idx_t, voice_idx_t), (override));
    MOCK_METHOD(void, addIntervalToSelectedNotes, (int), (override));
    MOCK_METHOD(muse::Ret, canAddFret, (), (const, override));
    MOCK_METHOD(void, addFret, (int), (override));
    MOCK_METHOD(void, changeSelectedElementsVoice, (voice_idx_t), (override));
    MOCK_METHOD(void, changeSelectedElementsVoiceAssignment, (VoiceAssignment), (override));
    MOCK_METHOD(void, addAnchoredLineToSelectedNotes, (), (override));

    MOCK_METHOD(void, addText, (TextStyleType), (override));

    MOCK_METHOD(muse::Ret, canAddImageToItem, (const EngravingItem*), (const, override));
    MOCK_METHOD(void, addImageToItem, (const muse::io::path_t&, EngravingItem*), (override));

    MOCK_METHOD(void, addFiguredBass, (), (override));

    MOCK_METHOD(void, addStretch, (double), (override));

    MOCK_METHOD(Measure*, selectedMeasure, (), (const, override));
    MOCK_METHOD(void, addTimeSignature, (Measure*, engraving::staff_idx_t, TimeSignature*), (override));

    MOCK_METHOD(void, explodeSelectedStaff, (), (override));
    MOCK_METHOD(void, implodeSelectedStaff, (), (override));

    MOCK_METHOD(void, realizeSelectedChordSymbols, (bool, engraving::Voicing, engraving::HDuration), (override));
    MOCK_METHOD(void, extendToNextNote, (), (override));
    MOCK_METHOD(void, removeSelectedMeasures, (), (override));
    MOCK_METHOD(void, removeSelectedRange, (), (override));
    MOCK_METHOD(void, removeEmptyTrailingMeasures, (), (override));

    MOCK_METHOD(void, fillSelectionWithSlashes, (), (override));
    MOCK_METHOD(void, replaceSelectedNotesWithSlashes, (), (override));

    MOCK_METHOD(void, changeEnharmonicSpelling, (bool), (override));
    MOCK_METHOD(void, spellPitches, (), (override));
    MOCK_METHOD(void, spellPitchesWithSharps, (), (override));
    MOCK_METHOD(void, spellPitchesWithFlats, (), (override));
    MOCK_METHOD(void, regroupNotesAndRests, (), (override));
    MOCK_METHOD(void, resequenceRehearsalMarks, (), (override));

    MOCK_METHOD(void, resetStretch, (), (override));
    MOCK_METHOD(void, resetTextStyleOverrides, (), (override));
    MOCK_METHOD(void, resetBeamMode, (), (override));
    MOCK_METHOD(void, resetShapesAndPosition, (), (override));
    MOCK_METHOD(void, resetToDefaultLayout, (), (override));
    MOCK_METHOD(void, freezeSelectionPosition, (), (override));

    MOCK_METHOD(ScoreConfig, scoreConfig, (), (const, override));
    MOCK_METHOD(void, setScoreConfig, (const ScoreConfig&), (override));

    // Image capture
    MOCK_METHOD(bool, isImageCaptureMode, (), (const, override));
    MOCK_METHOD(void, setImageCaptureMode, (bool), (override));
    MOCK_METHOD(muse::RectF, captureBounds, (), (const, override));
    MOCK_METHOD(void, clearImageCapture, (), (override));
    MOCK_METHOD(muse::async::Channel<bool>, imageCaptureModeChanged, (), (const, override));

    MOCK_METHOD(void, addMelisma, (), (override));
    MOCK_METHOD(void, addLyricsVerse, (), (override));

    MOCK_METHOD(void, addGuitarBend, (GuitarBendType), (override));
    MOCK_METHOD(void, addFretboardDiagram, (), (override));

    MOCK_METHOD(void, navigateToLyrics, (MoveDirection, bool), (override));
    MOCK_METHOD(void, navigateToLyricsVerse, (MoveDirection), (override));

    MOCK_METHOD(void, navigateToNextSyllable, (), (override));

    MOCK_METHOD(void, navigateToNearHarmony, (MoveDirection, bool), (override));
    MOCK_METHOD(void, navigateToHarmonyInNearMeasure, (MoveDirection), (override));
    MOCK_METHOD(void, navigateToHarmony, (const Fraction&), (override));

    MOCK_METHOD(void, navigateToNearFiguredBass, (MoveDirection), (override));
    MOCK_METHOD(void, navigateToFiguredBassInNearMeasure, (MoveDirection), (override));
    MOCK_METHOD(void, navigateToFiguredBass, (const Fraction&), (override));

    MOCK_METHOD(void, navigateToNearText, (MoveDirection), (override));

    MOCK_METHOD(void, toggleTextFontStyle, (FontStyle), (override));
    MOCK_METHOD(void, toggleTextVAlign, (VerticalAlignment), (override));

    MOCK_METHOD(bool, canInsertClef, (mu::engraving::ClefType), (const, override));
    MOCK_METHOD(void, insertClef, (mu::engraving::ClefType), (override));

    MOCK_METHOD(void, toggleArticulation, (mu::engraving::SymId), (override));
    MOCK_METHOD(void, toggleOrnament, (OrnamentType), (override));
    MOCK_METHOD(void, changeAccidental, (mu::engraving::AccidentalType), (override));
    MOCK_METHOD(void, transposeSemitone, (int), (override));
    MOCK_METHOD(void, transposeDiatonicAlterations, (mu::engraving::TransposeDirection), (override));
    MOCK_METHOD(void, toggleAutoplace, (bool), (override));
    MOCK_METHOD(void, showLocation, (), (override));
    MOCK_METHOD(void, execute, (void (mu::engraving::Score::*)(), const muse::TranslatableString&), (override));

    MOCK_METHOD(void, showItem, (const mu::engraving::EngravingItem*, int), (override));
    MOCK_METHOD(muse::async::Channel<ShowItemRequest>, showItemRequested, (), (const, override));

    MOCK_METHOD(void, setGetViewRectFunc, (const std::function<muse::RectF()>&), (override));
    MOCK_METHOD(void, showError, (mu::engraving::EditError), (override));
    MOCK_METHOD(void, showError, (const muse::Ret&), (override));
    MOCK_METHOD(void, toggleDebugShowGapRests, (), (override));
};
}
