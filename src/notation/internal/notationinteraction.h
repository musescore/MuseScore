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
#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "modularity/ioc.h"
#include "../iclipboard.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"
#include "engraving/rendering/isinglerenderer.h"
#include "engraving/rendering/ieditmoderenderer.h"

#include "../inotationinteraction.h"
#include "../view/viewtypes.h"
#include "../inotationconfiguration.h"
#include "../view/inotationviewconfiguration.h"
#include "../inotationcontextconfiguration.h"
#include "notation/iselectinstrumentscenario.h"
#include "inotationundostack.h"

#include "editerrorscontroller.h"

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/elementgroup.h"
#include "engraving/dom/score.h"
#include "engraving/rendering/paintoptions.h"
#include "engraving/types/symid.h"
#include "previewmeasure.h"
#include "scorecallbacks.h"
#include "notationselection.h"

namespace mu::engraving {
class Lasso;
class Transaction;

enum class HarmonyType : unsigned char;
}

namespace mu::notation {
class Notation;
class NotationSelectionFilter;
class NotationInteraction : public INotationInteraction, public IInteractionForSelection, public muse::Contextable,
    public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::GlobalInject<INotationViewConfiguration> notationViewConfiguration;
    muse::GlobalInject<IClipboard> clipboard;
    muse::GlobalInject<engraving::rendering::ISingleRenderer> engravingRenderer;
    muse::GlobalInject<engraving::rendering::IEditModeRenderer> editModeRenderer;
    muse::ContextInject<INotationContextConfiguration> contextConfiguration = { this };
    muse::ContextInject<ISelectInstrumentsScenario> selectInstrumentScenario = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };

public:
    NotationInteraction(Notation* notation, INotationUndoStackPtr undoStack);

    void paint(muse::draw::Painter* painter, const engraving::rendering::PaintOptions& opt);

    // Put notes
    INotationNoteInputPtr noteInput() const override;

    // Shadow note
    mu::engraving::ShadowNote* shadowNote() const override;
    void showShadowNoteForPosition(const muse::PointF& pos) override;
    void showShadowNoteForMidiPitch(const uint8_t pitch) override;
    void hideShadowNote() override;
    muse::RectF shadowNoteRect() const override;
    muse::RectF previewMeasureRect() const override;
    muse::async::Channel</*visible*/ bool> shadowNoteChanged() const override;

    // Visibility
    void toggleVisible() override;
    void setSelectionVisible(bool visible) override;

    // Hit
    EngravingItem* hitElement(const muse::PointF& pos, float width) const override;
    std::vector<EngravingItem*> hitElements(const muse::PointF& pos, float width) const override;
    engraving::Staff* hitStaff(const muse::PointF& pos) const override;
    const HitElementContext& hitElementContext() const override;
    void setHitElementContext(const HitElementContext& context) override;

    // Select
    INotationSelectionPtr selection() const override;
    muse::async::Notification selectionChanged() const override;
    muse::Ret select(const std::vector<EngravingItem*>& items, SelectType type = SelectType::REPLACE, staff_idx_t staffIdx = 0,
                     KeyboardModifiers modifiers = {}) override;
    muse::Ret select(SelectionTarget target) override;
    muse::Ret addToSelection(SelectionTarget target) override;

    void selectAndStartEditIfNeeded(EngravingItem* element) override;

    void clearSelection() override;

    void findAndSelectChordRest(const Fraction& tick) override;

    // Change selection
    bool moveSelectionAvailable(MoveSelectionType type) const override;
    void moveSelectionDeprecated(MoveDirection d, MoveSelectionType type) override;

    EngravingItem* contextItem() const override;

    // SelectionFilter
    INotationSelectionFilterPtr selectionFilter() const override;

    INotationElementsPtr elements() const override;

    // Drag
    bool isDragStarted() const override;
    void startDrag(const std::vector<EngravingItem*>& elems, const muse::PointF& eoffset, const IsDraggable& isDraggable,
                   KeyboardModifiers modifiers = {}) override;
    void drag(const muse::PointF& fromPos, const muse::PointF& toPos, DragMode mode, KeyboardModifiers modifiers = {}) override;
    void endDrag() override;
    muse::async::Notification dragChanged() const override;

    bool isOutgoingDragElementAllowed(const EngravingItem* element) const override;
    std::optional<OutgoingDrag> outgoingDragElement(const EngravingItem* element) const override;
    std::optional<OutgoingDrag> outgoingDragRange() const override;

    // Drop
    bool startDropSingle(const muse::ByteArray& edata) override;
    bool startDropRange(const muse::ByteArray& data) override;
    bool startDropRange(const Fraction& sourceTick, const Fraction& tickLength, engraving::staff_idx_t sourceStaffIdx, size_t numStaves,
                        bool preserveMeasureAlignment) override;
    bool startDropImage(const muse::io::path_t& path) override;
    bool updateDropSingle(const muse::PointF& pos, KeyboardModifiers modifiers) override;
    bool updateDropRange(const muse::PointF& pos, std::optional<bool> preserveMeasureAlignment = std::nullopt) override;

    muse::Ret canDropSingle(const muse::PointF& pos) override;
    bool isDroppingInstrumentChange() const override;
    bool dropSingle(const muse::PointF& pos, KeyboardModifiers modifiers,
                    const std::optional<InstrumentTemplate>& instrument = std::nullopt) override;

    bool dropRange(const muse::ByteArray& data, const muse::PointF& pos, bool deleteSourceMaterial) override;
    void setDropTarget(EngravingItem* item, bool notify = true) override;
    void setDropRects(const std::vector<muse::RectF>& rects) override;
    void endDrop() override;
    muse::async::Notification dropChanged() const override;

    muse::Ret canApplyPaletteElement(mu::engraving::EngravingItem* element) const override;
    bool applyPaletteElement(mu::engraving::EngravingItem* element, KeyboardModifiers modifiers = {}) override;

    void undo() override;
    void redo() override;
    void undoRedoToIndex(size_t idx) override;

    // Move
    bool moveSelectedItems(MoveDirection d, bool quickly) override;
    void movePitch(MoveDirection d, PitchMode mode) override;
    void moveChordRestToStaff(MoveDirection d) override;
    void swapChordRest(MoveDirection d) override;
    bool changeLeadingSpace(MoveDirection d, bool quickly) override;
    void toggleSnapTo(SnapDirection direction) override;

    // Text edit
    bool isTextSelected() const override;
    bool isTextEditingStarted() const override;
    bool textEditingAllowed(const EngravingItem* element) const override;
    void startEditText(EngravingItem* element, const muse::PointF& cursorPos = muse::PointF()) override;
    bool editText(const EditTextInput& input) override;
    void endEditText() override;
    void changeTextCursorPosition(const muse::PointF& newCursorPos) override;
    void selectText(mu::engraving::SelectTextType type) override;
    void selectAllText() override;
    const TextBase* editedText() const override;
    muse::async::Notification textEditingStarted() const override;
    muse::async::Notification textEditingChanged() const override;
    muse::async::Channel<TextBase*> textEditingEnded() const override;

    bool isTextCursorBlinking() const override;
    void blinkTextCursor() override;
    muse::async::Notification textCursorBlinkingChanged() const override;

    // Grip edit
    bool isGripEditStarted() const override;
    bool isStartEndGripSelected() const override;
    bool isHitGrip(const muse::PointF& pos) const override;
    void startEditGrip(const muse::PointF& pos) override;
    void startEditGrip(EngravingItem* element, mu::engraving::Grip grip) override;
    void endEditGrip() override;

    bool isEditingElement() const override;
    muse::async::Notification isEditingElementChanged() const override;
    void startEditElement(EngravingItem* element) override;
    void changeEditElement(EngravingItem* newElement) override;
    bool isEditAllowed(const EditKeyInput& input) override;
    bool editElement(const EditKeyInput& input) override;
    void endEditElement() override;

    // Anchors edit
    void updateTimeTickAnchors(const EditKeyInput& input) override;
    void moveElementAnchors(const EditKeyInput& input) override;

    // Measure
    void splitSelectedMeasure() override;
    void joinSelectedMeasures() override;

    void addBoxes(BoxType boxType, int count, AddBoxesTarget target) override;
    void addBoxes(BoxType boxType, int count, int beforeBoxIndex, bool moveSignaturesClef = true) override;

    void copySelection() override;
    void copyLyrics() override;
    void repeatSelection() override;
    void pasteSelection(const Fraction& scale = Fraction(1, 1)) override;
    void swapSelection() override;
    void deleteSelection() override;
    void flipSelection() override;
    void flipSelectionHorizontally() override;
    void mirrorNotes() override;
    void toggleTieForSelection() override;
    void addLaissezVibToSelection() override;
    void addSlurToSelection() override;
    void addHammerOnPullOffToSelection() override;
    void addOttavaToSelection(OttavaType type) override;
    void addHairpinOnGripDrag(engraving::EditData& ed, bool isLeftGrip) override;
    void addHairpinsToSelection(HairpinType type) override;
    void addBoxLineToSelection() override;
    void putRestToSelection() override;
    void putRest(Duration duration) override;
    void addBracketsToSelection(BracketsType type) override;
    void toggleAccidentalForSelection(AccidentalType type) override;
    void toggleArticulationForSelection(SymbolId articulationSymbolId) override;
    void toggleDotsForSelection(int dots) override;
    void addGraceNotesToSelectedNotes(GraceNoteType type) override;
    bool canAddTupletToSelectedChordRests() const override;
    void addTupletToSelectedChordRests(const TupletOptions& options) override;
    void addBeamToSelectedChordRests(BeamMode mode) override;
    void beamSelectedRange() override;

    void increaseDecreaseDuration(int steps, bool stepByDots) override;
    void increaseDecreaseSelectedDynamicsValues(int delta) override;

    void autoFlipHairpinsType(engraving::Dynamic* dynamic) override;

    void toggleDynamicPopup() override;
    bool toggleLayoutBreakAvailable() const override;
    void toggleLayoutBreak(LayoutBreakType breakType) override;
    void moveMeasureToPrevSystem() override;
    void moveMeasureToNextSystem() override;
    void toggleSystemLock() override;
    void toggleScoreLock() override;
    void makeIntoSystem() override;
    void applySystemLock() override;
    void moveSystemToPrevPage() override;
    void moveSystemToNextPage() override;
    void togglePageLock() override;
    void makeIntoPage() override;
    void applyPageLock() override;
    void toggleScorePageLock() override;
    void lockAllSystemsAndPages() override;
    void removeLayoutBreaksAndLocks() override;

    void addRemoveSystemLocks(AddRemoveSystemLockType intervalType, int interval = 0) override;
    muse::Ret transpose(const TransposeOptions& options) override;
    void swapVoices(voice_idx_t voiceIndex1, voice_idx_t voiceIndex2) override;
    void addIntervalToSelectedNotes(int interval) override;

    muse::Ret canAddFret() const override;
    void addFret(int fretIndex) override;

    void changeSelectedElementsVoice(voice_idx_t voiceIndex) override;
    void changeSelectedElementsVoiceAssignment(VoiceAssignment voiceAssignment) override;
    void addAnchoredLineToSelectedNotes() override;

    void addText(TextStyleType type) override;

    muse::Ret canAddImageToItem(const EngravingItem* item) const override;
    void addImageToItem(const muse::io::path_t& imagePath, EngravingItem* item) override;

    void addFiguredBass() override;

    void addStretch(double value) override;

    Measure* selectedMeasure() const override;
    void addTimeSignature(Measure* measure, engraving::staff_idx_t staffIndex, TimeSignature* timeSignature) override;

    void explodeSelectedStaff() override;
    void implodeSelectedStaff() override;

    void realizeSelectedChordSymbols(bool literal, engraving::Voicing voicing, engraving::HDuration durationType) override;
    void extendToNextNote() override;
    void removeSelectedMeasures() override;
    void removeSelectedRange() override;
    void removeEmptyTrailingMeasures() override;

    void fillSelectionWithSlashes() override;
    void replaceSelectedNotesWithSlashes() override;
    void changeEnharmonicSpelling(bool) override;
    void spellPitches() override;
    void spellPitchesWithSharps() override;
    void spellPitchesWithFlats() override;
    void regroupNotesAndRests() override;
    void resequenceRehearsalMarks() override;

    void resetStretch() override;
    void resetTextStyleOverrides() override;
    void resetBeamMode() override;
    void resetShapesAndPosition() override;
    void resetToDefaultLayout() override;
    void freezeSelectionPosition() override;

    ScoreConfig scoreConfig() const override;
    void setScoreConfig(const ScoreConfig& config) override;
    muse::async::Channel<ScoreConfigType> scoreConfigChanged() const override;

    // Image capture
    bool isImageCaptureMode() const override;
    void setImageCaptureMode(bool enabled) override;
    muse::RectF captureBounds() const override;
    void clearImageCapture() override;
    muse::async::Channel<bool> imageCaptureModeChanged() const override;

    void navigateToLyrics(MoveDirection direction, bool moveOnly = true) override;
    void navigateToLyricsVerse(MoveDirection direction) override;

    void navigateToNextSyllable() override;

    void navigateToNearHarmony(MoveDirection direction, bool nearNoteOrRest) override;
    void navigateToHarmonyInNearMeasure(MoveDirection direction) override;
    void navigateToHarmony(const Fraction& ticks) override;

    void navigateToNearFiguredBass(MoveDirection direction) override;
    void navigateToFiguredBassInNearMeasure(MoveDirection direction) override;
    void navigateToFiguredBass(const Fraction& ticks) override;

    void navigateToNearText(MoveDirection direction) override;

    void addMelisma() override;
    void addLyricsVerse() override;

    void addGuitarBend(GuitarBendType bendType) override;
    void addFretboardDiagram() override;

    void toggleTextFontStyle(FontStyle style) override;

    void toggleTextVAlign(VerticalAlignment align) override;

    void toggleArticulation(mu::engraving::SymId) override;
    void toggleOrnament(OrnamentType type) override;
    void toggleAutoplace(bool) override;

    bool canInsertClef(mu::engraving::ClefType) const override;
    void insertClef(mu::engraving::ClefType) override;

    void changeAccidental(mu::engraving::AccidentalType) override;
    void transposeSemitone(int) override;
    void transposeDiatonicAlterations(mu::engraving::TransposeDirection) override;
    void showLocation() override;
    void execute(void (mu::engraving::Score::*)(), const muse::TranslatableString& actionName) override;

    void showItem(const mu::engraving::EngravingItem* item, int staffIndex = -1) override;
    muse::async::Channel<ShowItemRequest> showItemRequested() const override;

    void setGetViewRectFunc(const std::function<muse::RectF()>& func) override;

    void showError(mu::engraving::EditError error) override;
    void showError(const muse::Ret& ret) override;

    void toggleDebugShowGapRests() override;

private:
    mu::engraving::Score* score() const;
    void onScoreInited();
    void onViewModeChanged();

    muse::Ret transaction(const muse::TranslatableString& actionName, std::function<void(mu::engraving::Transaction&)> func);
    void startEdit(const muse::TranslatableString& actionName);
    void apply();
    void rollback();

    struct ShadowNoteParams {
        mu::engraving::TDuration duration;
        mu::engraving::AccidentalType accidentalType = mu::engraving::AccidentalType::NONE;
        std::set<mu::engraving::SymId> articulationIds;
        mu::engraving::Position position;
    };

    bool doShowShadowNote(mu::engraving::ShadowNote& note, ShadowNoteParams& params);

    bool needStartEditGrip(const EditKeyInput& input) const;
    bool handleKeyPress(const EditKeyInput& input);
    bool doTextEdit(const EditKeyInput& input, TextBase* tb);

    void doEndEditElement();
    void doEndDrag();

    //! NOTE: Helper methods for applyPaletteElement
    void applyPaletteElementToList(EngravingItem* element, mu::engraving::Score* score, const mu::engraving::Selection& sel,
                                   KeyboardModifiers modifiers = {});
    void applyPaletteElementToRange(EngravingItem* element, mu::engraving::Score* score, const mu::engraving::Selection& sel,
                                    KeyboardModifiers modifiers = {});

    bool doDropSingle(const muse::PointF& pos, KeyboardModifiers modifiers);
    bool doDropStandard(mu::engraving::Transaction& tx);
    bool doDropTextBaseAndSymbols(mu::engraving::Transaction& tx, const muse::PointF& pos, bool applyUserOffset);

    void onElementDestroyed(EngravingItem* element);

    void notifyAboutDragChanged();
    void notifyAboutDropChanged();

    void notifyAboutNotationChanged(const muse::RectF& updateRect = muse::RectF());
    void notifyAboutTextEditingStarted();
    void notifyAboutTextEditingChanged();
    void notifyAboutTextEditingEnded(TextBase* text);
    void notifyAboutNoteInputStateChanged();
    void doDragLasso(const muse::PointF& p);
    void endLasso();

    void navigateToLyrics(bool, bool, bool);

    mu::engraving::Harmony* editedHarmony() const;
    mu::engraving::Segment* harmonySegment(const mu::engraving::Harmony* harmony) const;
    mu::engraving::Harmony* findHarmonyInSegment(const mu::engraving::Segment* segment, engraving::track_idx_t track,
                                                 mu::engraving::TextStyleType textStyleType) const;
    mu::engraving::Harmony* createHarmony(mu::engraving::Segment* segment, engraving::track_idx_t track,
                                          mu::engraving::HarmonyType type) const;

    bool canAddTextToItem(TextStyleType type, const EngravingItem* item) const;

    void addTextToTopFrame(TextStyleType type);
    void addTextToItem(TextStyleType type, EngravingItem* item, std::optional<PlacementV> placement = std::nullopt);
    void doAddText(TextStyleType type, EngravingItem* item = nullptr, const InstrumentTemplate* instrument = nullptr,
                   std::optional<PlacementV> placement = std::nullopt);
    void addInstrumentChangeToItem(EngravingItem* item);

    void startEditText(mu::engraving::TextBase* text);
    bool needEndTextEdit() const;
    void onTextEditingChanged();
    void updateTextCursorVisibility();
    void pasteIntoTextEdit();

    mu::engraving::Page* point2page(const muse::PointF& p, bool useNearestPage = false) const;
    std::vector<EngravingItem*> elementsAt(const muse::PointF& p) const;
    EngravingItem* elementAt(const muse::PointF& p) const;

    // Sorting using this function will place the elements that are the most
    // interesting to be selected at the end of the list
    static bool elementIsLess(const mu::engraving::EngravingItem* e1, const mu::engraving::EngravingItem* e2);

    void updateGripAnchorLines();
    void updateDragAnchorLines();
    void setAnchorLines(const std::vector<muse::LineF>& anchorList);
    void resetAnchorLines();

    double gridRaster(const EngravingItem* item, muse::Orientation orientation) const;

    double currentScaling(muse::draw::Painter* painter) const;

    std::vector<ShadowNoteParams> previewNotes() const;

    bool shouldDrawInputPreview() const;
    void drawInputPreview(muse::draw::Painter* painter, const engraving::rendering::PaintOptions& opt);

    void drawAnchorLines(muse::draw::Painter* painter);
    void drawTextEditMode(muse::draw::Painter* painter, const engraving::rendering::PaintOptions& opt);
    void drawSelectionRange(muse::draw::Painter* painter);
    void drawGripPoints(muse::draw::Painter* painter, const engraving::rendering::PaintOptions& opt);
    void drawLasso(muse::draw::Painter* painter, const engraving::rendering::PaintOptions& opt);
    void drawDrop(muse::draw::Painter* painter);

    EngravingItem* dropTarget(mu::engraving::EditData& ed) const;
    bool prepareDropStandardElement(const muse::PointF& pos, KeyboardModifiers modifiers);
    bool prepareDropMeasureBaseAnchorElement(const muse::PointF& pos);
    bool prepareDropTimeAnchorElement(const muse::PointF& pos);
    std::vector<muse::RectF> dropHighlightRects(const mu::engraving::EngravingItem* dropElem,
                                                const mu::engraving::EngravingItem* targetElem, KeyboardModifiers modifiers) const;
    bool dropCanvas(mu::engraving::Transaction& tx, EngravingItem* e);
    void resetDropData();

    void doFinishAddFretboardDiagram();

    void setupInstrumentChange(mu::engraving::InstrumentChange* instrumentChange, const InstrumentTemplate& instrument);
    void applyInstrumentChangePaletteElement(mu::engraving::EngravingItem* element, KeyboardModifiers modifiers);
    bool doApplyPaletteElement(mu::engraving::EngravingItem* element, KeyboardModifiers modifiers);
    void cleanupDrumsetChanges(mu::engraving::InstrumentChange* instrumentChange) const;

    void applyDropPaletteElement(mu::engraving::Score* score, mu::engraving::EngravingItem* target, mu::engraving::EngravingItem* e,
                                 KeyboardModifiers modifiers, mu::engraving::track_idx_t track = muse::nidx);

    void applyLineNoteToNote(engraving::Score* score, Note* note1, Note* note2, EngravingItem* line);

    void doAddSlur(mu::engraving::Transaction& tx, const mu::engraving::Slur* slurTemplate = nullptr);
    void doAddSlur(mu::engraving::Transaction& tx, EngravingItem* firstItem, EngravingItem* secondItem,
                   const mu::engraving::Slur* slurTemplate);
    void endEditSlurToReplace(const mu::engraving::Slur* slurTemplate);
    void selectAddedSlur(mu::engraving::Slur* slur, bool replacedSlur, bool toNextChord);

    bool scoreHasMeasure() const;
    bool notesHaveActiculation(const std::vector<Note*>& notes, SymbolId articulationSymbolId) const;

    bool needEndTextEditing(const std::vector<EngravingItem*>& newSelectedElements) const;
    bool needEndElementEditing(const std::vector<EngravingItem*>& newSelectedElements) const;

    void resetGripEdit();
    void resetHitElementContext() override;

    void nudge(MoveDirection d, bool quickly, const std::vector<EngravingItem*>& elements);
    void nudgeAnchors(MoveDirection d);
    void shiftLyricsVerses(engraving::Transaction& tx, MoveDirection d, const std::vector<EngravingItem*>& elements);

    template<typename P>
    void execute(void (mu::engraving::Score::* function)(P), P param, const muse::TranslatableString& actionName);

    struct HitMeasureData
    {
        engraving::Measure* measure = nullptr;
        engraving::Staff* staff = nullptr;
    };

    HitMeasureData hitMeasure(const muse::PointF& pos) const;

    struct DragData
    {
        muse::PointF beginMove;
        muse::PointF elementOffset;
        mu::engraving::EditData ed;
        std::vector<EngravingItem*> elements;
        std::vector<std::unique_ptr<mu::engraving::ElementGroup> > dragGroups;
        void reset();
    };

    struct ElementDropData
    {
        mu::engraving::EditData ed;
        EngravingItem* dropTarget = nullptr;
        std::vector<muse::RectF> dropRects;
    };

    struct RangeDropData
    {
        engraving::Fraction sourceTick;
        engraving::staff_idx_t sourceStaffIdx = muse::nidx;

        engraving::Fraction tickLength;
        engraving::Fraction timeStretch;
        size_t numStaves = 0;

        bool preserveMeasureAlignment = false;

        engraving::Segment* targetSegment = nullptr;
        engraving::staff_idx_t targetStaffIdx = 0;

        std::vector<muse::RectF> dropRects;
    };

    struct DropData
    {
        std::optional<ElementDropData> elementDropData;
        std::optional<RangeDropData> rangeDropData;
    };

    ScoreCallbacks m_scoreCallbacks;
    Notation* m_notation = nullptr;
    INotationUndoStackPtr m_undoStack;

    INotationNoteInputPtr m_noteInput = nullptr;

    PreviewMeasure m_previewMeasure;
    muse::async::Channel</*visible*/ bool> m_shadowNoteChanged;

    std::shared_ptr<NotationSelection> m_selection = nullptr;

    std::shared_ptr<NotationSelectionFilter> m_selectionFilter = nullptr;

    std::shared_ptr<EditErrorsController> m_errorsController = nullptr;

    DragData m_dragData;
    muse::async::Notification m_dragChanged;
    std::vector<muse::LineF> m_anchorLines;

    mu::engraving::EditData m_editData;

    muse::async::Notification m_isEditingElementChanged;

    muse::async::Notification m_textEditingStarted;
    muse::async::Notification m_textEditingChanged;
    muse::async::Notification m_textCursorBlinkingChanged;
    muse::async::Channel<TextBase*> m_textEditingEnded;
    muse::async::Channel<TextBase*> m_textAdded;

    DropData m_dropData;
    muse::async::Notification m_dropChanged;

    muse::async::Channel<ScoreConfigType> m_scoreConfigChanged;

    bool m_imageCaptureMode = false;
    muse::async::Channel<bool> m_imageCaptureModeChanged;

    engraving::BspTree m_droppableTree;
    Page* m_currentDropPage = nullptr;

    mu::engraving::Lasso* m_lasso = nullptr;

    //! The image capture region, separate from the lasso of a drag in progress
    mu::engraving::Lasso* m_captureLasso = nullptr;
    //! Where the pages and measures under the region were when it was taken. The region is erased once they move
    using CaptureLayout = std::vector<std::pair<const mu::engraving::EngravingItem*, muse::RectF> >;
    CaptureLayout captureLayout(const muse::RectF& region) const;
    bool isOnAnyPage(const muse::RectF& region) const;
    void dropStaleImageCapture();
    CaptureLayout m_captureLayout;

    bool m_notifyAboutDropChanged = false;

    //! NOTE The instrument of the instrument change being applied or dropped, chosen before the edit
    std::optional<InstrumentTemplate> m_chosenInstrument;
    HitElementContext m_hitElementContext;

    muse::async::Channel<ShowItemRequest> m_showItemRequested;
};
}
