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

/*!
 * \file editstyle.cpp
 * \brief Implementation of the score style dialog, including the dynamic note-color UI on the Notes page
 *        (presets, schemes, apply-to flags, and reset).
 *
 * The Notes tab is mostly Qt widgets; after building the Color group, @c PageNotes is reparented into
 * a @c QScrollArea so the tab scrolls when the stacked page height is limited (same pattern as other
 * widget-heavy Style pages in @c editstyle.ui, e.g. Rests). QML-only pages such as Slurs & ties use
 * @c StyledFlickable inside @c createQmlWidget() instead.
 */

#include "editstyle.h"

#include <QAnyStringView>
#include <QButtonGroup>
#include <QFrame>
#include <QGroupBox>
#include <QListView>
#include <QScrollArea>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalMapper>
#include <QStringBuilder>
#include <QStringLiteral>

#include "translation.h"
#include "types/translatablestring.h"

#include "alignSelect.h"
#include "colorlabel.h"
#include "fontStyleSelect.h"
#include "offsetSelect.h"

#include "engraving/dom/figuredbass.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/notedot.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/types/notecoloringscheme.h"
#include "engraving/style/textstyle.h"
#include "engraving/types/symnames.h"
#include "engraving/types/types.h"
#include "engraving/types/typesconv.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationstyle.h" // IWYU pragma: keep
#include "notation/inotationundostack.h" // IWYU pragma: keep
#include "notation/view/inotationviewstate.h" // IWYU pragma: keep
#include "notation/utilities/offsetutilities.h"

#include "ui/view/widgetstatestore.h"
#include "ui/view/widgetutils.h"

#include "defer.h"
#include "log.h"

using namespace mu::notation;
using namespace mu::engraving;
using namespace muse::ui;

namespace {
//! Seven diatonic steps (C…B, Do…Ti) to the parallel chromatic swatch row (pitch class, epitch%12 order).
const int DIATONIC_7_TO_CHROMA_12[7] = { 0, 2, 4, 5, 7, 9, 11 };

bool isSevenSwatchScheme(NoteColoringScheme s)
{
    return s == NoteColoringScheme::AbsolutePitchSimple || s == NoteColoringScheme::MoveableDoSimple;
}

bool isTwelveSwatchScheme(NoteColoringScheme s)
{
    return s == NoteColoringScheme::AbsolutePitchChromatic || s == NoteColoringScheme::MoveableDoChromatic;
}
} // namespace

static const QStringList ALL_PAGE_CODES {
    "score",
    "spacing",
    "sizes",
    "header-and-footer",
    "measure-number",
    "system",
    "instrument-names",
    "stave-sharing",
    "clefs-key-and-time-signatures",
    "accidentals",
    "barlines",
    "notes",
    "rests",
    "repeats",
    "beams",
    "tuplets",
    "arpeggios",
    "chord-brackets",
    "slurs-and-ties",
    "dynamics-hairpins",
    "volta",
    "ottava",
    "pedal",
    "trill",
    "vibrato",
    "glissando-note-line",
    "bend",
    "text-line",
    "system-text-line",
    "articulations-and-ornaments",
    "hammer-ons-pull-offs-and-tapping",
    "fermatas",
    "staff-text",
    "tempo-text",
    "lyrics",
    "expression",
    "rehearsal-marks",
    "figured-bass",
    "chord-symbols",
    "fretboard-diagrams",
    "tablature-styles",
    "jianpu",
    "text-styles"
};

static const QStringList ALL_TEXT_STYLE_SUBPAGE_CODES {
    "title",
    "subtitle",
    "composer",
    "poet",
    "translator",
    "frame",
    "instrument-name-part",
    "instrument-name-long",
    "instrument-name-short",
    "instrument-change",
    "group-bracket",
    "header",
    "footer",
    "copyright",
    "page-number",
    "measure-number",
    "measure-number-alternate",
    "multimeasure-rest-range",
    "tempo",
    "tempo-change",
    "metronome",
    "repeat-play-count",
    "repeat-text-left",
    "repeat-text-right",
    "rehearsal-mark",
    "system",
    "staff",
    "stave-sharing",
    "expression",
    "hairpin",
    "lyrics-odd-lines",
    "lyrics-even-lines",
    "chord-symbols",
    "chord-symbols-alternate",
    "roman-numeral-analysis",
    "nashville-number",
    "tuplet",
    "articulation",
    "sticking",
    "fingering",
    "tab-fret-number",
    "lh-guitar-fingering",
    "rh-guitar-fingering",
    "hammer-ons-pull-offs-and-tapping",
    "string-number",
    "string-tunings",
    "fretboard-diagram-fingering",
    "fretboard-diagram-fret-number",
    "harp-pedal-diagram",
    "harp-pedal-text-diagram",
    "jianpu-number",
    "text-line",
    "system-text-line",
    "note-line",
    "volta",
    "ottava",
    "glissando",
    "pedal",
    "bend",
    "let-ring",
    "whammy-bar",
    "palm-mute",
    "user1",
    "user2",
    "user3",
    "user4",
    "user5",
    "user6",
    "user7",
    "user8",
    "user9",
    "user10",
    "user11",
    "user12"
};

class EditStyle::LineStyleSelect : public QObject
{
public:
    LineStyleSelect(QObject* parent, QComboBox* lineStyleComboBox, const QList<QWidget*>& dashSpecificWidgets)
        : QObject(parent), lineStyleComboBox(lineStyleComboBox), dashSpecificWidgets(dashSpecificWidgets)
    {
        connect(lineStyleComboBox, &QComboBox::currentIndexChanged, this, &LineStyleSelect::update);
    }

    void update() const
    {
        bool isDash = lineStyleComboBox->currentIndex() == int(LineType::DASHED);

        for (QWidget* w : dashSpecificWidgets) {
            w->setVisible(isDash);
        }
    }

    QComboBox* lineStyleComboBox = nullptr;
    QList<QWidget*> dashSpecificWidgets;
};

static const muse::TranslatableString lineStyles[] = {
    //: line style
    muse::TranslatableString("notation/editstyle", "Continuous"),
    //: line style
    muse::TranslatableString("notation/editstyle", "Dashed"),
    //: line style
    muse::TranslatableString("notation/editstyle", "Dotted"),
};

static void fillDirectionComboBox(QComboBox* comboBox)
{
    comboBox->clear();
    comboBox->addItem(TConv::translatedUserName(DirectionV::AUTO), static_cast<int>(DirectionV::AUTO));
    comboBox->addItem(TConv::translatedUserName(DirectionV::UP),   static_cast<int>(DirectionV::UP));
    comboBox->addItem(TConv::translatedUserName(DirectionV::DOWN), static_cast<int>(DirectionV::DOWN));
}

static void fillDynamicHairpinComboBox(QComboBox* comboBox)
{
    comboBox->clear();
    comboBox->addItem(muse::qtrc("notation/editstyle", "Based on voice"), int(DirectionV::AUTO));
    comboBox->addItem(muse::qtrc("notation/editstyle", "Above"), int(DirectionV::UP));
    comboBox->addItem(muse::qtrc("notation/editstyle", "Below"), int(DirectionV::DOWN));
}

//---------------------------------------------------------
//   EditStyle
//---------------------------------------------------------

EditStyle::EditStyle(QWidget* parent)
    : muse::ui::WidgetDialog(parent)
{
}

void EditStyle::classBegin()
{
    //! NOTE: suppress all accessibility events causing a long delay when opening the dialog (massive spam from setupUi)
    accessibilityController()->setIgnoreQtAccessibilityEvents(true);
    DEFER {
        accessibilityController()->setIgnoreQtAccessibilityEvents(false);
    };

    setObjectName("EditStyle");
    setupUi(this);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setModal(true);

    buttonApplyToAllParts = buttonBox->addButton(muse::qtrc("notation/editstyle", "Apply to all parts"), QDialogButtonBox::ApplyRole);
    WidgetUtils::setWidgetIcon(buttonTogglePagelist, IconCode::Code::ARROW_RIGHT);

    // ====================================================
    // Button Groups
    // ====================================================

    // create button groups for every set of radio button widgets
    // use this group widgets in list styleWidgets
    // This works for groups which represent an int enumeration.

    QButtonGroup* ksbl = new QButtonGroup(this);
    ksbl->addButton(radioKeySigCourtesyBarlineAlwaysSingle, int(CourtesyBarlineMode::ALWAYS_SINGLE));
    ksbl->addButton(radioKeySigCourtesyBarlineAlwaysDouble, int(CourtesyBarlineMode::ALWAYS_DOUBLE));
    ksbl->addButton(radioKeySigCourtesyBarlineDoubleBeforeNewSystem, int(CourtesyBarlineMode::DOUBLE_BEFORE_COURTESY));

    QButtonGroup* tsbl = new QButtonGroup(this);
    tsbl->addButton(radioTimeSigCourtesyBarlineAlwaysSingle, int(CourtesyBarlineMode::ALWAYS_SINGLE));
    tsbl->addButton(radioTimeSigCourtesyBarlineAlwaysDouble, int(CourtesyBarlineMode::ALWAYS_DOUBLE));
    tsbl->addButton(radioTimeSigCourtesyBarlineDoubleBeforeNewSystem, int(CourtesyBarlineMode::DOUBLE_BEFORE_COURTESY));

    QButtonGroup* fbAlign = new QButtonGroup(this);
    fbAlign->addButton(radioFBTop, 0);
    fbAlign->addButton(radioFBBottom, 1);

    QButtonGroup* fbStyle = new QButtonGroup(this);
    fbStyle->addButton(radioFBModern, 0);
    fbStyle->addButton(radioFBHistoric, 1);

    QButtonGroup* articulationStemSide = new QButtonGroup(this);
    articulationStemSide->addButton(radioArticAlignStem, int(ArticulationStemSideAlign::STEM));
    articulationStemSide->addButton(radioArticAlignNoteHead, int(ArticulationStemSideAlign::NOTEHEAD));
    articulationStemSide->addButton(radioArticAlignCenter, int(ArticulationStemSideAlign::AVERAGE));

    QButtonGroup* articulationKeepTogether = new QButtonGroup(this);
    articulationKeepTogether->addButton(radioArticKeepTogether, 1);
    articulationKeepTogether->addButton(radioArticAllowSeparate, 0);

    QButtonGroup* trillAlwaysShowCueNote = new QButtonGroup(this);
    trillAlwaysShowCueNote->addButton(ornamentShowCueNoteAlways, 1);
    trillAlwaysShowCueNote->addButton(ornamentShowCueNoteOnlyNonSeconds, 0);

    QButtonGroup* tabShowTiedFrets = new QButtonGroup(this);
    tabShowTiedFrets->addButton(tabShowTiesAndFret, int(ShowTiedFret::TIE_AND_FRET));
    tabShowTiedFrets->addButton(tabShowTies, int(ShowTiedFret::TIE));
    tabShowTiedFrets->addButton(tabShowNone, int(ShowTiedFret::NONE));

    QButtonGroup* tabParenthFrets = new QButtonGroup(this);
    tabParenthFrets->addButton(tabParenthSystem, int(ParenthesizeTiedFret::START_OF_SYSTEM));
    tabParenthFrets->addButton(tabParenthMeasure, int(ParenthesizeTiedFret::START_OF_MEASURE));
    tabParenthFrets->addButton(tabParenthNone, int(ParenthesizeTiedFret::NEVER));

    void (QButtonGroup::* tabShowTiedFretsButtonClicked)(QAbstractButton*) = &QButtonGroup::buttonClicked;
    connect(tabShowTiedFrets, tabShowTiedFretsButtonClicked, this, [this](QAbstractButton*){
        updateParenthesisIndicatingTiesGroupState();
    });

    QButtonGroup* firstSysLabels = new QButtonGroup(this);
    firstSysLabels->addButton(firstLongBtn, int(InstrumentLabelVisibility::LONG));
    firstSysLabels->addButton(firstShortBtn, int(InstrumentLabelVisibility::SHORT));
    firstSysLabels->addButton(firstHideBtn, int(InstrumentLabelVisibility::HIDE));

    QButtonGroup* subsSysLabels = new QButtonGroup(this);
    subsSysLabels->addButton(subsLongBtn, int(InstrumentLabelVisibility::LONG));
    subsSysLabels->addButton(subsShortBtn, int(InstrumentLabelVisibility::SHORT));
    subsSysLabels->addButton(subsHideBtn, int(InstrumentLabelVisibility::HIDE));

    QButtonGroup* singleMeasureMMRest = new QButtonGroup(this);
    singleMeasureMMRest->addButton(mmRestSingleUseHBar, 0);
    singleMeasureMMRest->addButton(mmRestSingleUseNormalRest, 1);

    QButtonGroup* mmRestConstantWidth = new QButtonGroup(this);
    mmRestConstantWidth->addButton(mmRestWidthProportional, 0);
    mmRestConstantWidth->addButton(mmRestWidthConstant, 1);

    QButtonGroup* dividerLeftAlignToSystemBarline = new QButtonGroup(this);
    dividerLeftAlignToSystemBarline->addButton(leftDividerAlignToSystemBarline, 1);
    dividerLeftAlignToSystemBarline->addButton(leftDividerAlignToMargin, 0);

    QButtonGroup* dividerRightAlignToSystemBarline = new QButtonGroup(this);
    dividerRightAlignToSystemBarline->addButton(rightDividerAlignToSystemBarline, 1);
    dividerRightAlignToSystemBarline->addButton(rightDividerAlignToPageMargin, 0);

    QButtonGroup* groupBracketTextAlign = new QButtonGroup(this);
    groupBracketTextAlign->addButton(groupBracketTextLeft, 1);
    groupBracketTextAlign->addButton(groupBracketTextCenter, 0);
    groupBracketTextAlign->addButton(groupBracketTextRight, 2);

    QButtonGroup* groupBracketOrientation = new QButtonGroup(this);
    groupBracketOrientation->addButton(groupBracketTextVertical, 0);
    groupBracketOrientation->addButton(groupBracketTextHorizontal, 1);

    auto updateHangIntoMarginEnabled = [&]() {
        bool rightAlign = groupBracketTextRight->isChecked();
        bool vertical = groupBracketTextVertical->isChecked();
        groupBracketHangIntoMargin->setEnabled(vertical && !rightAlign);
    };

    connect(groupBracketTextAlign, &QButtonGroup::buttonClicked, this, updateHangIntoMarginEnabled);
    connect(groupBracketOrientation, &QButtonGroup::buttonClicked, this, updateHangIntoMarginEnabled);

    // ====================================================
    // Style widgets
    // ====================================================

    styleWidgets = {
        //   idx                --- showPercent      --- widget          --- resetButton
        { StyleId::figuredBassAlignment,    false, fbAlign,                 0 },
        { StyleId::figuredBassStyle,        false, fbStyle,                 0 },
        { StyleId::figuredBassFontSize,     false, doubleSpinFBSize,        0 },
        { StyleId::figuredBassYOffset,      false, doubleSpinFBVertPos,     0 },
        { StyleId::figuredBassLineHeight,   true,  spinFBLineHeight,        0 },
        { StyleId::ottavaLineStyle,         false, ottavaLineStyle,         resetOttavaLineStyle },
        { StyleId::ottavaDashLineLen,       false, ottavaLineStyleDashSize, resetOttavaLineStyleDashSize },
        { StyleId::ottavaDashGapLen,        false, ottavaLineStyleGapSize,  resetOttavaLineStyleGapSize },
        { StyleId::pedalLineStyle,          false, pedalLineStyle,          resetPedalLineStyle },
        { StyleId::pedalDashLineLen,        false, pedalLineStyleDashSize,  resetPedalLineStyleDashSize },
        { StyleId::pedalDashGapLen,         false, pedalLineStyleGapSize,   resetPedalLineStyleGapSize },
        { StyleId::textLineLineStyle,         false, textLineLineStyle,               resetTextLineLineStyle },
        { StyleId::textLineDashLineLen,       false, textLineLineStyleDashSize,       resetTextLineLineStyleDashSize },
        { StyleId::textLineDashGapLen,        false, textLineLineStyleGapSize,        resetTextLineLineStyleGapSize },
        { StyleId::systemTextLineLineStyle,   false, systemTextLineLineStyle,         resetSystemTextLineLineStyle },
        { StyleId::systemTextLineDashLineLen, false, systemTextLineLineStyleDashSize, resetSystemTextLineLineStyleDashSize },
        { StyleId::systemTextLineDashGapLen,  false, systemTextLineLineStyleGapSize,  resetSystemTextLineLineStyleGapSize },

        { StyleId::staffUpperBorder,        false, staffUpperBorder,        resetStaffUpperBorder },
        { StyleId::staffLowerBorder,        false, staffLowerBorder,        resetStaffLowerBorder },
        { StyleId::staffDistance,           false, staffDistance,           resetStaffDistance },
        { StyleId::akkoladeDistance,        false, akkoladeDistance,        resetAkkoladeDistance },
        { StyleId::enableVerticalSpread,    false, enableVerticalSpread,    0 },
        { StyleId::minSystemDistance,       false, minSystemDistance,       resetMinSystemDistance },
        { StyleId::maxSystemDistance,       false, maxSystemDistance,       resetMaxSystemDistance },
        { StyleId::spreadSystem,            false, spreadSystem,            resetSpreadSystem },
        { StyleId::spreadSquareBracket,     false, spreadSquareBracket,     resetSpreadSquareBracket },
        { StyleId::spreadCurlyBracket,      false, spreadCurlyBracket,      resetSpreadCurlyBracket },
        { StyleId::minSystemSpread,         false, minSystemSpread,         resetMinSystemSpread },
        { StyleId::maxSystemSpread,         false, maxSystemSpread,         resetMaxSystemSpread },
        { StyleId::minStaffSpread,          false, minStaffSpread,          resetMinStaffSpread },
        { StyleId::maxStaffSpread,          false, maxStaffSpread,          resetMaxStaffSpread },
        { StyleId::maxAkkoladeDistance,     false, maxAkkoladeDistance,     resetMaxAkkoladeDistance },
        { StyleId::maxPageFillSpread,       false, maxPageFillSpread,       resetMaxPageFillSpread },

        { StyleId::lyricsPlacement,         false, lyricsPlacement,         resetLyricsPlacement },
        { StyleId::lyricsPosAbove,          false, yLyricsPosAbove,         resetLyricsPosAbove },
        { StyleId::lyricsPosBelow,          false, yLyricsPosBelow,         resetLyricsPosBelow },
        { StyleId::lyricsMinTopDistance,    false, lyricsMinTopDistance,    resetLyricsMinTopDistance },
        { StyleId::lyricsMinBottomDistance, false, lyricsMinBottomDistance, resetLyricsMinBottomDistance },
        { StyleId::lyricsMinDistance,       false, lyricsMinDistance,       resetLyricsMinDistance },
        { StyleId::lyricsLineHeight,        true,  lyricsLineHeight,        resetLyricsLineHeight },
        { StyleId::lyricsDashMinLength,     false, lyricsDashMinLength,     resetLyricsDashMinLength },
        { StyleId::lyricsDashMaxLength,     false, lyricsDashMaxLength,     resetLyricsDashMaxLength },
        { StyleId::lyricsDashMaxDistance,   false, lyricsDashMaxDistance,   resetLyricsDashMaxDistance },
        { StyleId::lyricsDashForce,         false, lyricsDashForce,         resetLyricsDashForce },
        { StyleId::lyricsAlignVerseNumber,  false, lyricsAlignVerseNumber,  resetLyricsAlignVerseNumber },
        { StyleId::lyricsLineThickness,     false, lyricsLineThickness,     resetLyricsLineThickness },
        { StyleId::lyricsMelismaPad,        false, lyricsMelismaPad,        resetLyricsMelismaPad },
        { StyleId::lyricsDashPad,           false, lyricsDashPad,           resetLyricsDashPad },
        { StyleId::lyricsDashLineThickness, false, lyricsDashLineThickness, resetLyricsDashLineThickness },
        { StyleId::lyricsDashYposRatio,     false, lyricsDashYposRatio,     resetLyricsDashYposRatio },
        { StyleId::lyricsShowDashIfSyllableOnFirstNote, false, lyricsShowDashIfSyllableOnFirstNote,
          resetLyricsShowDashIfSyllableOnFirstNote },
        { StyleId::lyricsMelismaMinLength,  false, minMelismaLength,     resetMinMelismaLength },
        { StyleId::lyricsMelismaForce,      false, lyricsMelismaForce,   resetLyricsMelismaForce },
        { StyleId::lyricsDashPosAtStartOfSystem, false, lyricsDashStartSystemPlacement, resetLyricsDashStartSystemPlacement },
        { StyleId::lyricsAvoidBarlines, false, lyricsAvoidBarlines, resetLyricsAvoidBarlines },
        { StyleId::lyricsAutoCenterOnGrandStaff, false, lyricsAutoCenterOnGrandStaff, resetLyricsAutoCenterOnGrandStaff },
        { StyleId::lyricsAutoCenterOnVocalStaves, false, lyricsAutoCenterOnVocalStaves, resetLyricsAutoCenterOnVocalStaves },
        { StyleId::lyricsStackingOrder,    false, lyricsUseLegacyStackingOrder, resetLyricsStackingOrder },
        { StyleId::lyricsLimitDashCount, false, limitDashCount, 0 },
        { StyleId::lyricsMaxDashCount, false, lyricsMaxDashCount, resetLyricsMaxDashCount },
        { StyleId::lyricsCenterDashedSyllables, false, lyricsCenterDashedSyllables, lyricsResetCenterDashedSyllables },
        { StyleId::lyricsMoveVersesTogether, false, lyricsMoveVersesTogether, resetLyricsMoveVersesTogether },

        { StyleId::systemFrameDistance,     false, systemFrameDistance,     resetSystemFrameDistance },
        { StyleId::frameSystemDistance,     false, frameSystemDistance,     resetFrameSystemDistance },
        { StyleId::spacingDensity,          true,  spacingDensity,          resetSpacingDensity },
        { StyleId::minMeasureWidth,         false, minMeasureWidth_2,       resetMinMeasureWidth },
        { StyleId::measureSpacing,          false, measureSpacing,          resetMeasureSpacing },

        { StyleId::barWidth,                false, barWidth,                resetBarWidth },
        { StyleId::endBarWidth,             false, endBarWidth,             resetEndBarWidth },
        { StyleId::dashBarWidth,            false, dashBarWidth,            resetDashBarWidth },
        { StyleId::dashBarDash,             false, dashBarDash,             resetDashBarDash },
        { StyleId::dashBarGap,              false, dashBarGap,              resetDashBarGap },
        { StyleId::endBarDistance,          false, endBarDistance,          resetEndBarDistance },
        { StyleId::doubleBarWidth,          false, doubleBarWidth,          resetDoubleBarWidth },
        { StyleId::doubleBarDistance,       false, doubleBarDistance,       resetDoubleBarDistance },
        { StyleId::repeatBarlineDotSeparation, false, repeatBarlineDotSeparation, resetRepeatBarlineDotSeparation },

        { StyleId::barGraceDistance,        false, barGraceDistance,        resetBarGraceDistance },
        { StyleId::concertPitch,            false, concertPitch,            0 },
        { StyleId::createMultiMeasureRests, false, multiMeasureRests,       0 },
        { StyleId::minEmptyMeasures,        false, minEmptyMeasures,        0 },
        { StyleId::singleMeasureMMRestUseNormalRest, false, singleMeasureMMRest, 0 },
        { StyleId::singleMeasureMMRestShowNumber,    false, singleMMRestShowNumber, 0 },
        { StyleId::mmRestConstantWidth,     false, mmRestConstantWidth, 0 },
        { StyleId::mmRestReferenceWidth,    false, mmRestRefDuration, resetMMRestRefDuration },
        { StyleId::mmRestMaxWidthIncrease,  false, mmRestMaxMeasures, mmRestMaxMeasuresReset },
        { StyleId::minMMRestWidth,          false, minMeasureWidth,         resetMinMMRestWidth },
        { StyleId::mmRestNumberPos,         false, mmRestNumberPos,         resetMMRestNumberPos },
        { StyleId::mmRestBetweenStaves,     false, placeBetweenStaves,      resetPlaceBetweenStaves },
        { StyleId::mmRestNumberMaskHBar,    false, mmRestNumberMaskHBar,    resetMMRestNumberMaskHBar },
        { StyleId::mmRestHBarThickness,     false, mmRestHBarThickness,     resetMMRestHBarThickness },
        { StyleId::multiMeasureRestMargin,  false, multiMeasureRestMargin,  resetMultiMeasureRestMargin },
        { StyleId::mmRestHBarVStrokeThickness, false, mmRestHBarVStrokeThickness, resetMMRestHBarVStrokeThickness },
        { StyleId::mmRestHBarVStrokeHeight, false, mmRestHBarVStrokeHeight, resetMMRestHBarVStrokeHeight },
        { StyleId::oldStyleMultiMeasureRests, false, oldStyleMultiMeasureRests, 0 },
        { StyleId::mmRestOldStyleMaxMeasures, false, mmRestOldStyleMaxMeasures, resetMMRestOldStyleMaxMeasures },
        { StyleId::mmRestOldStyleSpacing,   false, mmRestOldStyleSpacing,   resetMMRestOldStyleSpacing },
        { StyleId::hideEmptyStaves,         false, hideEmptyStaves,         0 },
        { StyleId::dontHideStavesInFirstSystem, false, dontHideStavesInFirstSystem, 0 },
        { StyleId::enableIndentationOnFirstSystem, false, enableIndentationOnFirstSystem, 0 },
        { StyleId::firstSystemIndentationValue, false, indentationValue, resetFirstSystemIndentation },
        { StyleId::alwaysShowBracketsWhenEmptyStavesAreHidden, false, alwaysShowBrackets, 0 },
        { StyleId::hideInstrumentNameIfOneInstrument, false, hideInstrumentNameIfOneInstrument, 0 },
        { StyleId::firstSystemInstNameVisibility, false, firstSysLabels, resetFirstSystemLabel },
        { StyleId::subsSystemInstNameVisibility, false, subsSysLabels, resetSubsSystemLabel },
        { StyleId::accidentalNoteDistance,  false, accidentalNoteDistance,  0 },
        { StyleId::accidentalDistance,      false, accidentalDistance,      0 },
        { StyleId::minNoteDistance,         false, minNoteDistance,         resetMinNoteDistance },
        { StyleId::barNoteDistance,         false, barNoteDistance,         resetBarNoteDistance },
        { StyleId::barAccidentalDistance,   false, barAccidentalDistance,   resetBarAccidentalDistance },
        { StyleId::noteBarDistance,         false, noteBarDistance,         resetNoteBarDistance },
        { StyleId::clefLeftMargin,          false, clefLeftMargin,          resetClefLeftMargin },
        { StyleId::keysigLeftMargin,        false, keysigLeftMargin,        resetKeysigLeftMargin },
        { StyleId::timesigLeftMargin,       false, timesigLeftMargin,       resetTimesigLeftMargin },
        { StyleId::clefKeyRightMargin,      false, clefKeyRightMargin,      resetClefKeyRightMargin },
        { StyleId::clefKeyDistance,         false, clefKeyDistance,         resetClefKeyDistance },
        { StyleId::clefTimesigDistance,     false, clefTimesigDistance,     resetClefTimesigDistance },
        { StyleId::keyTimesigDistance,      false, keyTimesigDistance,      resetKeyTimesigDistance },
        { StyleId::keyBarlineDistance,      false, keyBarlineDistance,      resetKeyBarlineDistance },
        { StyleId::systemHeaderDistance,    false, systemHeaderDistance,    resetSystemHeaderDistance },
        { StyleId::systemHeaderTimeSigDistance, false, systemHeaderTimeSigDistance, resetSystemHeaderTimeSigDistance },
        { StyleId::systemHeaderMinStartOfSystemDistance, false, systemHeaderMinStartOfSystemDistance,
          resetSystemHeaderMinStartOfSystemDistance },

        { StyleId::clefBarlineDistance,     false, clefBarlineDistance,     resetClefBarlineDistance },
        { StyleId::timesigBarlineDistance,  false, timesigBarlineDistance,  resetTimesigBarlineDistance },
        { StyleId::staffLineWidth,          false, staffLineWidth,          resetStaffLineWidth },

        { StyleId::hairpinPosAbove,         false, hairpinPosAbove,         resetHairpinPosAbove },
        { StyleId::hairpinPosBelow,         false, hairpinPosBelow,         resetHairpinPosBelow },
        { StyleId::hairpinLineWidth,        false, hairpinLineWidth,        resetHairpinLineWidth },
        { StyleId::hairpinHeight,           false, hairpinHeight,           resetHairpinHeight },
        { StyleId::hairpinContHeight,       false, hairpinContinueHeight,   resetHairpinContinueHeight },

        { StyleId::dotNoteDistance,         false, noteDotDistance,         0 },
        { StyleId::dotDotDistance,          false, dotDotDistance,          0 },
        { StyleId::stemWidth,               false, stemWidth,               0 },
        { StyleId::ledgerLineWidth,         false, ledgerLineWidth,         0 },
        { StyleId::ledgerLineLength,        false, ledgerLineLength,        0 },
        { StyleId::shortestStem,            false, shortestStem,            0 },
        { StyleId::combineVoice,            false, combineVoices,           resetCombineVoices },

        { StyleId::arpeggioNoteDistance,    false, arpeggioNoteDistance,    arpeggioNoteDistanceReset },
        { StyleId::arpeggioLineWidth,       false, arpeggioLineWidth,       arpeggioLineWidthReset },
        { StyleId::arpeggioHiddenInStdIfTab, false, arpeggioHiddenInStdIfTab, 0 },

        { StyleId::chordBracketNoteDistance, false, chordBracketNoteDistance, chordBracketNoteDistanceReset },
        { StyleId::chordBracketLineWidth,    false, chordBracketLineWidth,    chordBracketLineWidthReset },
        { StyleId::chordBracketHookLen,      false, chordBracketHookLen,      chordBracketHookLenReset },

        { StyleId::bracketWidth,            false, bracketWidth,            resetBracketThickness },
        { StyleId::bracketDistance,         false, bracketDistance,         resetBracketDistance },
        { StyleId::akkoladeWidth,           false, akkoladeWidth,           resetBraceThickness },
        { StyleId::akkoladeBarDistance,     false, akkoladeBarDistance,     resetBraceDistance },
        { StyleId::groupBracketLineWidth,   false, groupBracketLineThick,   groupBracketLineThickReset },
        { StyleId::groupBracketHookLen,     false, groupBracketHookLen,     groupBracketHookLenReset },
        { StyleId::groupBracketTextAlign,   false, groupBracketTextAlign,   0 },
        { StyleId::groupBracketHangTextIntoMargin, false, groupBracketHangIntoMargin, 0 },
        { StyleId::groupBracketDistanceToNames, false, groupBracketDistanceToNames, groupBracketDistanceToNamesReset },
        { StyleId::groupBracketDistanceToGroupBracket, false, groupBracketDistanceToBrackets, groupBracketDistanceToBracketsReset },
        { StyleId::groupBracketTextOrientation, false, groupBracketOrientation },

        { StyleId::dividerLeft,             false, dividerLeft,             0 },
        { StyleId::dividerLeftX,            false, dividerLeftX,            dividerLeftXReset },
        { StyleId::dividerLeftY,            false, dividerLeftY,            dividerLeftYReset },
        { StyleId::dividerRight,            false, dividerRight,            0 },
        { StyleId::dividerRightX,           false, dividerRightX,           dividerRightXReset },
        { StyleId::dividerRightY,           false, dividerRightY,           dividerRightYReset },
        { StyleId::dividerLeftSize,         true,  dividerLeftSize,         dividerLeftSizeReset },
        { StyleId::dividerRightSize,        true,  dividerRightSize,        dividerRightSizeReset },
        { StyleId::dividerLeftAlignToSystemBarline, true, dividerLeftAlignToSystemBarline, 0 },
        { StyleId::dividerRightAlignToSystemBarline, false, dividerRightAlignToSystemBarline, 0 },
        { StyleId::articulationMinDistance, false, articMinVerticalDist,    resetArticMinVerticalDist },
        { StyleId::propertyDistanceHead,    false, articNoteHeadDist,       resetArticNoteHeadDist },
        { StyleId::propertyDistanceStem,    false, articStemDist,           resetArticStemDist },
        { StyleId::propertyDistance,        false, articStaffDist,          resetArticStaffDist },
        { StyleId::articulationStemHAlign,  false, articulationStemSide,    0 },
        { StyleId::articulationKeepTogether, false, articulationKeepTogether, 0 },
        { StyleId::trillAlwaysShowCueNote, false, trillAlwaysShowCueNote, 0 },

        { StyleId::ottavaPosAbove,          false, ottavaPosAbove,          resetOttavaPosAbove },
        { StyleId::ottavaPosBelow,          false, ottavaPosBelow,          resetOttavaPosBelow },
        { StyleId::ottavaHookAbove,         false, ottavaHookAbove,         resetOttavaHookAbove },
        { StyleId::ottavaHookBelow,         false, ottavaHookBelow,         resetOttavaHookBelow },
        { StyleId::ottavaLineWidth,         false, ottavaLineWidth,         resetOttavaLineWidth },

        { StyleId::pedalPlacement,          false, pedalLinePlacement,      resetPedalLinePlacement },
        { StyleId::pedalPosAbove,           false, pedalLinePosAbove,       resetPedalLinePosAbove },
        { StyleId::pedalPosBelow,           false, pedalLinePosBelow,       resetPedalLinePosBelow },
        { StyleId::pedalLineWidth,          false, pedalLineWidth,          resetPedalLineWidth },

        { StyleId::trillPlacement,          false, trillLinePlacement,      resetTrillLinePlacement },
        { StyleId::trillPosAbove,           false, trillLinePosAbove,       resetTrillLinePosAbove },
        { StyleId::trillPosBelow,           false, trillLinePosBelow,       resetTrillLinePosBelow },

        { StyleId::vibratoPlacement,        false, vibratoLinePlacement,    resetVibratoLinePlacement },
        { StyleId::vibratoPosAbove,         false, vibratoLinePosAbove,     resetVibratoLinePosAbove },
        { StyleId::vibratoPosBelow,         false, vibratoLinePosBelow,     resetVibratoLinePosBelow },

        // { StyleId::harmonyFretDist,         false, harmonyFretDist,         0 },
        // { StyleId::minHarmonyDistance,      false, minHarmonyDistance,      0 },
        // { StyleId::maxHarmonyBarDistance,   false, maxHarmonyBarDistance,   0 },
        // { StyleId::maxChordShiftAbove,      false, maxChordShiftAbove,      resetMaxChordShiftAbove },
        // { StyleId::maxChordShiftBelow,      false, maxChordShiftBelow,      resetMaxChordShiftBelow },
        // { StyleId::harmonyVoiceLiteral,     false, voicingSelectWidget->interpretBox, 0 },
        // { StyleId::harmonyVoicing,          false, voicingSelectWidget->voicingBox, 0 },
        // { StyleId::harmonyDuration,         false, voicingSelectWidget->durationBox, 0 },

        { StyleId::tupletVHeadDistance,     false, tupletVHeadDistance,     resetTupletVHeadDistance },
        { StyleId::tupletVStemDistance,     false, tupletVStemDistance,     resetTupletVStemDistance },
        { StyleId::tupletStemLeftDistance,  false, tupletStemLeftDistance,  resetTupletStemLeftDistance },
        { StyleId::tupletStemRightDistance, false, tupletStemRightDistance, resetTupletStemRightDistance },
        { StyleId::tupletNoteLeftDistance,  false, tupletNoteLeftDistance,  resetTupletNoteLeftDistance },
        { StyleId::tupletNoteRightDistance, false, tupletNoteRightDistance, resetTupletNoteRightDistance },
        { StyleId::tupletBracketWidth,      false, tupletBracketWidth,      resetTupletBracketWidth },
        { StyleId::tupletBracketHookHeight, false, tupletBracketHookHeight, resetTupletBracketHookHeight },
        { StyleId::tupletDirection,         false, tupletDirection,         resetTupletDirection },
        { StyleId::tupletNumberType,        false, tupletNumberType,        resetTupletNumberType },
        { StyleId::tupletBracketType,       false, tupletBracketType,       resetTupletBracketType },
        { StyleId::tupletNestedOppositeSide, false, tupletNestedOppositeSide, 0 },
        { StyleId::tupletMaxSlope,          true,  tupletMaxSlope,          resetTupletMaxSlope },
        { StyleId::tupletOutOfStaff,        false, tupletOutOfStaff,        0 },
        { StyleId::tupletUseSymbols,        false, tupletUseSymbols,        resetTupletUseSymbols },
        { StyleId::tupletExtendToEndOfDuration, false, tupletExtendToEndOfDuration, 0 },

        { StyleId::repeatBarTips,            false, showRepeatBarTips,            resetShowRepeatBarTips },
        { StyleId::startBarlineSingle,       false, showStartBarlineSingle,       resetShowStartBarlineSingle },
        { StyleId::startBarlineMultiple,     false, showStartBarlineMultiple,     resetShowStartBarlineMultiple },
        { StyleId::maskBarlinesForText,      false, maskBarlines,                 resetMaskBarlines },
        { StyleId::dividerLeftSym,           false, dividerLeftSym,               dividerLeftSymReset },
        { StyleId::dividerRightSym,          false, dividerRightSym,              dividerRightSymReset },

        { StyleId::graceNoteMag,             true,  graceNoteSize,                resetGraceNoteSize },
        { StyleId::smallStaffMag,            true,  smallStaffSize,               resetSmallStaffSize },
        { StyleId::smallNoteMag,             true,  smallNoteSize,                resetSmallNoteSize },
        { StyleId::scaleRythmicSpacingForSmallNotes, true, reduceRythmicSpacing, 0 },
        { StyleId::smallClefMag,             true,  smallClefSize,                resetSmallClefSize },
        { StyleId::lastSystemFillLimit,      true,  lastSystemFillThreshold,      resetLastSystemFillThreshold },
        { StyleId::keySigCourtesyBarlineMode, false, ksbl,                        0 },
        { StyleId::timeSigCourtesyBarlineMode, false, tsbl,                       0 },
        { StyleId::swingRatio,               false, swingBox,                     0 },
        // { StyleId::chordsXmlFile,            false, chordsXmlFile,                0 },
        { StyleId::dotMag,                   true,  dotMag,                       0 },
        { StyleId::articulationMag,          true,  articulationMag,              resetArticulationMag },
        { StyleId::oversizedNoteheads,       false, oversizedNoteheads,           0 },
        { StyleId::shortenStem,              false, shortenStem,                  0 },
        { StyleId::showHeader,               false, showHeader,                   0 },
        { StyleId::headerFirstPage,          false, showHeaderFirstPage,          0 },
        { StyleId::headerOddEven,            false, headerOddEven,                0 },
        { StyleId::evenHeaderL,              false, evenHeaderL,                  0 },
        { StyleId::evenHeaderC,              false, evenHeaderC,                  0 },
        { StyleId::evenHeaderR,              false, evenHeaderR,                  0 },
        { StyleId::oddHeaderL,               false, oddHeaderL,                   0 },
        { StyleId::oddHeaderC,               false, oddHeaderC,                   0 },
        { StyleId::oddHeaderR,               false, oddHeaderR,                   0 },
        { StyleId::showFooter,               false, showFooter,                   0 },
        { StyleId::footerFirstPage,          false, showFooterFirstPage,          0 },
        { StyleId::footerOddEven,            false, footerOddEven,                0 },
        { StyleId::evenFooterL,              false, evenFooterL,                  0 },
        { StyleId::evenFooterC,              false, evenFooterC,                  0 },
        { StyleId::evenFooterR,              false, evenFooterR,                  0 },
        { StyleId::oddFooterL,               false, oddFooterL,                   0 },
        { StyleId::oddFooterC,               false, oddFooterC,                   0 },
        { StyleId::oddFooterR,               false, oddFooterR,                   0 },

        { StyleId::ottavaNumbersOnly,        false, ottavaNumbersOnly,            resetOttavaNumbersOnly },
        // { StyleId::capoPosition,             false, capoPosition,                 0 },
        { StyleId::scaleBarlines,            false, scaleBarlines,                resetScaleBarlines },
        { StyleId::crossMeasureValues,       false, crossMeasureValues,           0 },

        { StyleId::musicalSymbolFont,        false, musicalSymbolFont,            0 },
        { StyleId::musicalTextFont,          false, musicalTextFont,              0 },
        { StyleId::autoplaceHairpinDynamicsDistance, false, autoplaceHairpinDynamicsDistance,
          resetAutoplaceHairpinDynamicsDistance },

        { StyleId::dynamicsPosAbove,        false, dynamicsPosAbove,           resetDynamicsPosAbove },
        { StyleId::dynamicsPosBelow,        false, dynamicsPosBelow,           resetDynamicsPosBelow },
        { StyleId::dynamicsMinDistance,     false, dynamicsMinDistance,        resetDynamicsMinDistance },
        { StyleId::avoidBarLines,           false, avoidBarLines,              resetAvoidBarLines },
        { StyleId::snapToDynamics,          false, snapExpression,             resetSnapExpression },
        { StyleId::dynamicsSize,            true,  dynamicsSize,               resetDynamicsSize },
        { StyleId::dynamicsOverrideFont,    false, dynamicsOverrideFont,       0 },
        { StyleId::dynamicsFont,            false, dynamicsFont,               0 },

        { StyleId::dynamicsHairpinVoiceBasedPlacement, false, dynamicsAndHairpinPos, resetDynamicsAndHairpinPos },
        { StyleId::dynamicsHairpinsAutoCenterOnGrandStaff, false, dynamicsAndHairpinsCenterOnGrandStaff, 0 },
        { StyleId::dynamicsHairpinsAutoCenterOnVocalStaves, false, dynamicsAndHairpinsCenterOnVocalStaves, 0 },
        { StyleId::dynamicsHairpinsAboveForVocalStaves, false, dynamicsAndHairpinsAboveOnVocalStaves, 0 },

        { StyleId::tempoPlacement,          false, tempoTextPlacement,          resetTempoTextPlacement },
        { StyleId::tempoPosAbove,           false, tempoTextPosAbove,           resetTempoTextPosAbove },
        { StyleId::tempoPosBelow,           false, tempoTextPosBelow,           resetTempoTextPosBelow },
        { StyleId::tempoMinDistance,        false, tempoTextMinDistance,        resetTempoTextMinDistance },

        { StyleId::rehearsalMarkPlacement,   false, rehearsalMarkPlacement,     resetRehearsalMarkPlacement },
        { StyleId::rehearsalMarkPosAbove,    false, rehearsalMarkPosAbove,      resetRehearsalMarkPosAbove },
        { StyleId::rehearsalMarkPosBelow,    false, rehearsalMarkPosBelow,      resetRehearsalMarkPosBelow },
        { StyleId::rehearsalMarkMinDistance, false, rehearsalMarkMinDistance,   resetRehearsalMarkMinDistance },

        { StyleId::minVerticalDistance,         false, minVerticalDistance,         resetMinVerticalDistance },

        { StyleId::textLinePlacement,           false, textLinePlacement,           resetTextLinePlacement },
        { StyleId::textLinePosAbove,            false, textLinePosAbove,            resetTextLinePosAbove },
        { StyleId::textLinePosBelow,            false, textLinePosBelow,            resetTextLinePosBelow },
        { StyleId::textLineLineWidth,           false, textLineLineWidth,           resetTextLineLineWidth },

        { StyleId::systemTextLinePlacement,     false, systemTextLinePlacement,     resetSystemTextLinePlacement },
        { StyleId::systemTextLinePosAbove,      false, systemTextLinePosAbove,      resetSystemTextLinePosAbove },
        { StyleId::systemTextLinePosBelow,      false, systemTextLinePosBelow,      resetSystemTextLinePosBelow },
        { StyleId::systemTextLineLineWidth,     false, systemTextLineLineWidth,     resetSystemTextLineLineWidth },

        { StyleId::fermataPosAbove,         false, fermataPosAbove,       resetFermataPosAbove },
        { StyleId::fermataPosBelow,         false, fermataPosBelow,       resetFermataPosBelow },
        { StyleId::fermataMinDistance,      false, fermataMinDistance,    resetFermataMinDistance },

        { StyleId::staffTextPlacement,      false, staffTextPlacement,    resetStaffTextPlacement },
        { StyleId::staffTextPosAbove,       false, staffTextPosAbove,     resetStaffTextPosAbove },
        { StyleId::staffTextPosBelow,       false, staffTextPosBelow,     resetStaffTextPosBelow },
        { StyleId::staffTextMinDistance,    false, staffTextMinDistance,  resetStaffTextMinDistance },

        /// Tablature styles

        { StyleId::slurShowTabSimple, false, slurShowTabSimple, 0 },
        { StyleId::slurShowTabCommon, false, slurShowTabCommon, 0 },
        { StyleId::fermataShowTabSimple, false, fermataShowTabSimple, 0 },
        { StyleId::fermataShowTabCommon, false, fermataShowTabCommon, 0 },
        { StyleId::dynamicsShowTabSimple, false, dynamicsShowTabSimple, 0 },
        { StyleId::dynamicsShowTabCommon, false, dynamicsShowTabCommon, 0 },
        { StyleId::hairpinShowTabSimple, false, hairpinShowTabSimple, 0 },
        { StyleId::hairpinShowTabCommon, false, hairpinShowTabCommon, 0 },
        { StyleId::accentShowTabSimple, false, accentShowTabSimple, 0 },
        { StyleId::accentShowTabCommon, false, accentShowTabCommon, 0 },
        { StyleId::staccatoShowTabSimple, false, staccatoShowTabSimple, 0 },
        { StyleId::staccatoShowTabCommon, false, staccatoShowTabCommon, 0 },
        { StyleId::harmonicMarkShowTabSimple, false, harmonicMarkShowTabSimple, 0 },
        { StyleId::harmonicMarkShowTabCommon, false, harmonicMarkShowTabCommon, 0 },
        { StyleId::letRingShowTabSimple, false, letRingShowTabSimple, 0 },
        { StyleId::letRingShowTabCommon, false, letRingShowTabCommon, 0 },
        { StyleId::palmMuteShowTabSimple, false, palmMuteShowTabSimple, 0 },
        { StyleId::palmMuteShowTabCommon, false, palmMuteShowTabCommon, 0 },
        { StyleId::rasgueadoShowTabSimple, false, rasgueadoShowTabSimple, 0 },
        { StyleId::rasgueadoShowTabCommon, false, rasgueadoShowTabCommon, 0 },
        { StyleId::mordentShowTabSimple, false, mordentShowTabSimple, 0 },
        { StyleId::mordentShowTabCommon, false, mordentShowTabCommon, 0 },
        { StyleId::turnShowTabSimple, false, turnShowTabSimple, 0 },
        { StyleId::turnShowTabCommon, false, turnShowTabCommon, 0 },
        { StyleId::wahShowTabSimple, false, wahShowTabSimple, 0 },
        { StyleId::wahShowTabCommon, false, wahShowTabCommon, 0 },
        { StyleId::golpeShowTabSimple, false, golpeShowTabSimple, 0 },
        { StyleId::golpeShowTabCommon, false, golpeShowTabCommon, 0 },

        { StyleId::tabShowTiedFret, false, tabShowTiedFrets, 0 },
        { StyleId::tabParenthesizeTiedFret, false, tabParenthFrets, 0 },
        { StyleId::parenthesizeTiedFretIfArticulation, false, tabParenthArticulation, 0 },

        { StyleId::jianpuNumberVerticalDistance, false, jianpuNumberVerticalDistance, jianpuNumberVerticalDistanceReset },
        { StyleId::jianpuVoiceVerticalDistance, false, jianpuVoiceVerticalDistance, jianpuVoiceVerticalDistanceReset },
        { StyleId::jianpuOctaveDotRadius, false, jianpuOctaveDotRadius, jianpuOctaveDotRadiusReset },
        { StyleId::jianpuOctaveDotDistance, false, jianpuOctaveDotDistance, jianpuOctaveDotDistanceReset },
        { StyleId::jianpuDiminutionBeamThickness, false, jianpuDiminutionBeamThickness, jianpuDiminutionBeamThicknessReset },
        { StyleId::jianpuDiminutionBeamDistance, false, jianpuDiminutionBeamDistance, jianpuDiminutionBeamDistanceReset },
        { StyleId::jianpuDiminutionBeamPlacement, false, jianpuDiminutionBeamPlacement, jianpuDiminutionBeamPlacementReset },
        { StyleId::jianpuDurationLineThickness, false, jianpuDurationLineThickness, jianpuDurationLineThicknessReset },
    };

    // ====================================================
    // Combo Boxes
    // ====================================================

    m_lineStyleSelects = {
        new LineStyleSelect(this, ottavaLineStyle, {
            label_ottava_lineStyle_dashSize,
            ottavaLineStyleDashSize,
            resetOttavaLineStyleDashSize,
            label_ottava_lineStyle_gapSize,
            ottavaLineStyleGapSize,
            resetOttavaLineStyleGapSize
        }),

        new LineStyleSelect(this, pedalLineStyle, {
            label_pedalLine_lineStyle_dashSize,
            pedalLineStyleDashSize,
            resetPedalLineStyleDashSize,
            label_pedalLine_lineStyle_gapSize,
            pedalLineStyleGapSize,
            resetPedalLineStyleGapSize
        }),

        new LineStyleSelect(this, textLineLineStyle, {
            label_textLineLine_lineStyle_dashSize,
            textLineLineStyleDashSize,
            resetTextLineLineStyleDashSize,
            label_textLineLine_lineStyle_gapSize,
            textLineLineStyleGapSize,
            resetTextLineLineStyleGapSize
        }),

        new LineStyleSelect(this, systemTextLineLineStyle, {
            label_systemTextLineLine_lineStyle_dashSize,
            systemTextLineLineStyleDashSize,
            resetSystemTextLineLineStyleDashSize,
            label_systemTextLineLine_lineStyle_gapSize,
            systemTextLineLineStyleGapSize,
            resetSystemTextLineLineStyleGapSize
        })
    };

    for (const LineStyleSelect* lineStyleSelect : m_lineStyleSelects) {
        lineStyleSelect->lineStyleComboBox->clear();

        int idx = 0;
        for (const muse::TranslatableString& lineStyle : lineStyles) {
            lineStyleSelect->lineStyleComboBox->addItem(lineStyle.qTranslated(), idx);
            ++idx;
        }
    }

    verticalPlacementComboBoxes = {
        lyricsPlacement,
        textLinePlacement,
        systemTextLinePlacement,
        pedalLinePlacement,
        trillLinePlacement,
        vibratoLinePlacement,
        tempoTextPlacement,
        staffTextPlacement,
        rehearsalMarkPlacement,
        jianpuDiminutionBeamPlacement,
    };

    for (QComboBox* cb : verticalPlacementComboBoxes) {
        cb->clear();
        cb->addItem(muse::qtrc("notation/editstyle", "Above"), int(PlacementV::ABOVE));
        cb->addItem(muse::qtrc("notation/editstyle", "Below"), int(PlacementV::BELOW));
    }

    tupletNumberType->clear();
    tupletNumberType->addItem(muse::qtrc("notation/editstyle", "Number"), int(TupletNumberType::SHOW_NUMBER));
    tupletNumberType->addItem(muse::qtrc("notation/editstyle", "Ratio"), int(TupletNumberType::SHOW_RELATION));
    tupletNumberType->addItem(muse::qtrc("notation/editstyle", "None", "no tuplet number type"), int(TupletNumberType::NO_TEXT));

    tupletBracketType->clear();
    tupletBracketType->addItem(muse::qtrc("notation/editstyle", "Automatic"), int(TupletBracketType::AUTO_BRACKET));
    tupletBracketType->addItem(muse::qtrc("notation/editstyle", "Bracket"), int(TupletBracketType::SHOW_BRACKET));
    tupletBracketType->addItem(muse::qtrc("notation/editstyle", "None", "no tuplet bracket type"), int(TupletBracketType::SHOW_NO_BRACKET));

    lyricsDashStartSystemPlacement->clear();
    lyricsDashStartSystemPlacement->addItem(muse::qtrc("notation/editstyle", "Standard"), int(LyricsDashSystemStart::STANDARD));
    lyricsDashStartSystemPlacement->addItem(muse::qtrc("notation/editstyle", "Inside the header"),
                                            int(LyricsDashSystemStart::UNDER_HEADER));
    lyricsDashStartSystemPlacement->addItem(muse::qtrc("notation/editstyle", "Under the first note"),
                                            int(LyricsDashSystemStart::UNDER_FIRST_NOTE));

    musicalSymbolFont->clear();
    dynamicsFont->clear();
    musicalTextFont->clear();
    for (const auto& i : engravingFonts()->fonts()) {
        QString fontDisplayName = QString::fromStdString(i->name());
        QString fontFamilyName = QString::fromStdString(i->family());
        musicalSymbolFont->addItem(fontDisplayName, fontDisplayName);
        dynamicsFont->addItem(fontDisplayName, fontDisplayName);
        // musicalTextFont must be a font family name!
        musicalTextFont->addItem(fontDisplayName + " Text", fontFamilyName + " Text");
    }

    static const SymId ids[] = {
        SymId::systemDivider, SymId::systemDividerLong, SymId::systemDividerExtraLong
    };
    static const TranslatableString names [] {
        TranslatableString("engraving", "Normal"),
        TranslatableString("engraving", "Long"),
        TranslatableString("engraving", "Extra long"),
    };
    for (size_t i = 0; i < 3; ++i) {
        AsciiStringView n = SymNames::nameForSymId(ids[i]);
        dividerLeftSym->addItem(names[i].qTranslated(),  QVariant(QString(n.toQLatin1String())));
        dividerRightSym->addItem(names[i].qTranslated(), QVariant(QString(n.toQLatin1String())));
    }

    // ====================================================
    // Notes (QML + widgets; see QScrollArea wrap below)
    // ====================================================
    /*!
     * \brief Notes page: flag-style control is QML inside @c groupBox_noteFlags; note metrics and
     *        alignment come from @c editstyle.ui. The Color block is built in C++ in the next section.
     *        All of these are later placed in one @c QScrollArea on @c PageNotes (widget-based scroll).
     */

    auto noteFlagsTypeSelector = createQmlWidget(
        groupBox_noteFlags,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/NoteFlagsTypeSelector.qml")));
    noteFlagsTypeSelector.widget->setMinimumSize(224, 70);
    groupBox_noteFlags->layout()->addWidget(noteFlagsTypeSelector.widget);

    // ====================================================
    // Note Colors (Dynamic C++)
    // ====================================================
    /*!
     * \internal Builds the Notes-page Color @c QGroupBox: preset and scheme combos, twelve swatches, apply-to
     * checkboxes, concert-pitch radios, and reset. Content is capped at 616px (three 200px columns,
     * 8px gutters). Lambdas keep preset
     * labels in sync with palette state. After this block, @c PageNotes is rebuilt: layout items from the UI
     * are cleared (widgets are not destroyed), and flag, color, notes, and alignment groups are stacked inside
     * a single @c QScrollArea child so the tab scrolls when @c pageStack minimum height is tight.
     */
    {
        /*!
         * Preset row in @c m_noteColorPresetCombo: packaged palettes vs user-edited @c Custom.
         */
        enum class NoteColorPreset : int {
            Default = 0,        //!< All-black swatches, @c OneColor scheme, written pitch.
            Boomwhackers = 1,   //!< Built-in Boomwhackers chromatic colors + concert pitch.
            FigureNotes = 2,    //!< Built-in Figurenotes (stage 3) colors + written pitch.
            Custom = 3          //!< Non-packaged colors; list row may be hidden until inferred.
        };

        //! Number of visible swatches for @p scheme (7 diatonic modes, otherwise 12 chromatic).
        auto swatchCountForScheme = [](NoteColoringScheme scheme) {
            return (scheme == NoteColoringScheme::AbsolutePitchSimple || scheme == NoteColoringScheme::MoveableDoSimple) ? 7 : 12;
        };

        m_noteColorGroup = new QGroupBox(muse::qtrc("notation/editstyle", "Color"));
        m_noteColorGroup->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        QVBoxLayout* outerVbl = new QVBoxLayout(m_noteColorGroup);
        QWidget* noteColorContent = new QWidget(m_noteColorGroup);
        // Preset / Coloring scheme / Color: 200px + 8px + 200px + 8px + 200px = 616px interior
        static constexpr int noteColorColumnW = 200;
        static constexpr int noteColorGutterW = 8;
        static constexpr int noteColorContentMaxW = 3 * noteColorColumnW + 2 * noteColorGutterW;
        noteColorContent->setFixedWidth(noteColorContentMaxW);
        noteColorContent->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QVBoxLayout* vbl = new QVBoxLayout(noteColorContent);
        vbl->setContentsMargins(0, 0, 0, 0);

        m_noteColorPresetCombo = new QComboBox();
        m_noteColorPresetCombo->addItem(muse::qtrc("notation/editstyle", "Default"), static_cast<int>(NoteColorPreset::Default));
        m_noteColorPresetCombo->addItem(muse::qtrc("notation/editstyle", "Boomwhackers"), static_cast<int>(NoteColorPreset::Boomwhackers));
        m_noteColorPresetCombo->addItem(muse::qtrc("notation/editstyle", "Figurenotes (stage 3)"),
                                        static_cast<int>(NoteColorPreset::FigureNotes));
        m_noteColorPresetCombo->addItem(muse::qtrc("notation/editstyle", "Custom"), static_cast<int>(NoteColorPreset::Custom));

        m_noteColorSchemeCombo = new QComboBox();
        m_noteColorSchemeCombo->addItem(muse::qtrc("notation/editstyle", "One color"), static_cast<int>(NoteColoringScheme::OneColor));
        m_noteColorSchemeCombo->addItem(muse::qtrc("notation/editstyle", "Absolute pitch (simple)"),
                                        static_cast<int>(NoteColoringScheme::AbsolutePitchSimple));
        m_noteColorSchemeCombo->addItem(muse::qtrc("notation/editstyle", "Absolute pitch (chromatic)"),
                                        static_cast<int>(NoteColoringScheme::AbsolutePitchChromatic));
        m_noteColorSchemeCombo->addItem(muse::qtrc("notation/editstyle", "Moveable do (simple)"),
                                        static_cast<int>(NoteColoringScheme::MoveableDoSimple));
        m_noteColorSchemeCombo->addItem(muse::qtrc("notation/editstyle", "Moveable do (chromatic)"),
                                        static_cast<int>(NoteColoringScheme::MoveableDoChromatic));

        m_noteColorPresetCombo->setFixedWidth(noteColorColumnW);
        m_noteColorPresetCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_noteColorSchemeCombo->setFixedWidth(noteColorColumnW);
        m_noteColorSchemeCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        styleWidgets.append({ StyleId::noteColorTheme, false, m_noteColorSchemeCombo, nullptr });

        QWidget* presetTopCol = new QWidget(noteColorContent);
        presetTopCol->setFixedWidth(noteColorColumnW);
        presetTopCol->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QVBoxLayout* vlPresetTop = new QVBoxLayout(presetTopCol);
        vlPresetTop->setContentsMargins(0, 0, 0, 0);
        vlPresetTop->setSpacing(4);
        m_noteColorPresetLabel = new QLabel(muse::qtrc("notation/editstyle", "Preset:"));
        m_noteColorPresetLabel->setWordWrap(true);
        vlPresetTop->addWidget(m_noteColorPresetLabel);
        vlPresetTop->addWidget(m_noteColorPresetCombo);

        QWidget* schemeTopCol = new QWidget(noteColorContent);
        schemeTopCol->setFixedWidth(noteColorColumnW);
        schemeTopCol->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QVBoxLayout* vlSchemeTop = new QVBoxLayout(schemeTopCol);
        vlSchemeTop->setContentsMargins(0, 0, 0, 0);
        vlSchemeTop->setSpacing(4);
        m_noteColorSchemeLabel = new QLabel(muse::qtrc("notation/editstyle", "Coloring scheme:"));
        m_noteColorSchemeLabel->setWordWrap(true);
        vlSchemeTop->addWidget(m_noteColorSchemeLabel);
        vlSchemeTop->addWidget(m_noteColorSchemeCombo);

        // Third column always occupies 200px; for non-One color schemes the label and swatch are hidden (Preset/Scheme stay fixed width).
        QWidget* noteColorColorColumn = new QWidget(noteColorContent);
        noteColorColorColumn->setFixedWidth(noteColorColumnW);
        noteColorColorColumn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QVBoxLayout* vlColorTop = new QVBoxLayout(noteColorColorColumn);
        vlColorTop->setContentsMargins(0, 0, 0, 0);
        vlColorTop->setSpacing(4);
        m_noteColorSwatchColorLabel = new QLabel(muse::qtrc("notation/editstyle", "Color:"));
        vlColorTop->addWidget(m_noteColorSwatchColorLabel);
        Awl::ColorLabel* defaultColorLabel = new Awl::ColorLabel(noteColorColorColumn);
        defaultColorLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        defaultColorLabel->setFixedSize(noteColorColumnW, 30);
        styleWidgets.append({ StyleId::defaultNoteColor, false, defaultColorLabel, nullptr });
        vlColorTop->addWidget(defaultColorLabel);

        QWidget* noteColorTopRow = new QWidget(noteColorContent);
        QHBoxLayout* hlTop = new QHBoxLayout(noteColorTopRow);
        hlTop->setContentsMargins(0, 0, 0, 0);
        hlTop->setSpacing(0);
        hlTop->addWidget(presetTopCol);
        hlTop->addSpacing(noteColorGutterW);
        hlTop->addWidget(schemeTopCol);
        hlTop->addSpacing(noteColorGutterW);
        hlTop->addWidget(noteColorColorColumn);

        vbl->addWidget(noteColorTopRow, 0, Qt::AlignLeft);

        m_noteColorSchemeDescription = new QLabel(noteColorContent);
        m_noteColorSchemeDescription->setWordWrap(true);
        m_noteColorSchemeDescription->setFixedWidth(noteColorContentMaxW);
        vbl->addWidget(m_noteColorSchemeDescription);

        m_noteColorSwatchesContainer = new QWidget(noteColorContent);
        m_noteColorSwatchesContainer->setFixedWidth(noteColorContentMaxW);
        m_noteColorSwatchesContainer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QHBoxLayout* hlSwatches = new QHBoxLayout(m_noteColorSwatchesContainer);
        hlSwatches->setContentsMargins(0, 0, 0, 0);

        QWidget* gridWidget = new QWidget(m_noteColorSwatchesContainer);
        QGridLayout* glColors = new QGridLayout(gridWidget);
        glColors->setContentsMargins(0, 0, 0, 0);
        glColors->setSpacing(8);
        hlSwatches->addWidget(gridWidget);
        vbl->addWidget(m_noteColorSwatchesContainer);

        m_noteColorApplyToGroupBox = new QGroupBox(muse::qtrc("notation/editstyle", "Apply color to:"), noteColorContent);
        m_noteColorApplyToGroupBox->setFixedWidth(noteColorContentMaxW);
        m_noteColorApplyToGroupBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        QGridLayout* glApplyTo = new QGridLayout(m_noteColorApplyToGroupBox);
        glApplyTo->setHorizontalSpacing(noteColorGutterW);
        glApplyTo->setColumnMinimumWidth(0, noteColorColumnW);
        glApplyTo->setColumnMinimumWidth(1, noteColorColumnW);
        glApplyTo->setColumnMinimumWidth(2, noteColorColumnW);
        m_noteColorCbAccidental = new QCheckBox(muse::qtrc("notation/editstyle", "Accidentals"));
        m_noteColorCbStem = new QCheckBox(muse::qtrc("notation/editstyle", "Stems"));
        m_noteColorCbArticulation = new QCheckBox(muse::qtrc("notation/editstyle", "Articulations"));
        m_noteColorCbDot = new QCheckBox(muse::qtrc("notation/editstyle", "Augmentation dots"));
        m_noteColorCbBeam = new QCheckBox(muse::qtrc("notation/editstyle", "Beams"));
        m_noteColorCbFlag = new QCheckBox(muse::qtrc("notation/editstyle", "Flags"));

        styleWidgets.append({ StyleId::colorApplyToAccidental, false, m_noteColorCbAccidental, nullptr });
        styleWidgets.append({ StyleId::colorApplyToStem, false, m_noteColorCbStem, nullptr });
        styleWidgets.append({ StyleId::colorApplyToArticulation, false, m_noteColorCbArticulation, nullptr });
        styleWidgets.append({ StyleId::colorApplyToDot, false, m_noteColorCbDot, nullptr });
        styleWidgets.append({ StyleId::colorApplyToBeam, false, m_noteColorCbBeam, nullptr });
        styleWidgets.append({ StyleId::colorApplyToFlag, false, m_noteColorCbFlag, nullptr });

        glApplyTo->addWidget(m_noteColorCbAccidental, 0, 0);
        glApplyTo->addWidget(m_noteColorCbArticulation, 0, 1);
        glApplyTo->addWidget(m_noteColorCbFlag, 0, 2);
        glApplyTo->addWidget(m_noteColorCbDot, 1, 0);
        glApplyTo->addWidget(m_noteColorCbBeam, 1, 1);
        glApplyTo->addWidget(m_noteColorCbStem, 1, 2);
        glApplyTo->setColumnStretch(0, 0);
        glApplyTo->setColumnStretch(1, 0);
        glApplyTo->setColumnStretch(2, 0);
        vbl->addWidget(m_noteColorApplyToGroupBox);

        m_noteColorPitchGroupBox = new QGroupBox(
            muse::qtrc("notation/editstyle", "Color notes on transposing instruments based on:"), noteColorContent);
        m_noteColorPitchGroupBox->setFixedWidth(noteColorContentMaxW);
        m_noteColorPitchGroupBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Minimum);
        m_noteColorRbWritten = new QRadioButton(muse::qtrc("notation/editstyle", "Written pitch"));
        m_noteColorRbConcert = new QRadioButton(muse::qtrc("notation/editstyle", "Concert pitch"));
        QButtonGroup* bgPitch = new QButtonGroup(noteColorContent);
        bgPitch->addButton(m_noteColorRbWritten, 0);
        bgPitch->addButton(m_noteColorRbConcert, 1);

        styleWidgets.append({ StyleId::colorNotesByConcertPitch, false, bgPitch, nullptr });

        QVBoxLayout* vlPitch = new QVBoxLayout(m_noteColorPitchGroupBox);
        vlPitch->addWidget(m_noteColorRbWritten);
        vlPitch->addWidget(m_noteColorRbConcert);
        vbl->addWidget(m_noteColorPitchGroupBox);

        m_noteColorResetBtn = new QPushButton(muse::qtrc("notation/editstyle", "Reset all color settings"), noteColorContent);
        QHBoxLayout* hlReset = new QHBoxLayout();
        hlReset->addStretch();
        hlReset->addWidget(m_noteColorResetBtn);
        vbl->addLayout(hlReset);

        outerVbl->addWidget(noteColorContent, 0, Qt::AlignLeft);

        const StyleId colorSids[] = {
            StyleId::noteColor0, StyleId::noteColor1,  StyleId::noteColor2,
            StyleId::noteColor3, StyleId::noteColor4,  StyleId::noteColor5,
            StyleId::noteColor6, StyleId::noteColor7,  StyleId::noteColor8,
            StyleId::noteColor9, StyleId::noteColor10, StyleId::noteColor11 };

        // Boomwhackers: chromatic palette (12 entries, C..B), used with AbsolutePitchChromatic + written pitch.
        // Hex codes match the Figma design (Community-projects, node 4607-4084).
        static const QColor boomwhackerColors[] = {
            QColor(0xE2, 0x1C, 0x48), QColor(0xF2, 0x66, 0x22), QColor(0xF9, 0x9D, 0x1C),
            QColor(0xFF, 0xCC, 0x33), QColor(0xFF, 0xF3, 0x2B), QColor(0xBC, 0xD8, 0x5F),
            QColor(0x62, 0xBC, 0x47), QColor(0x00, 0x9C, 0x95), QColor(0x00, 0x71, 0xBB),
            QColor(0x5E, 0x50, 0xA1), QColor(0x8D, 0x5B, 0xA6), QColor(0xCF, 0x3E, 0x96) };
        // Figurenotes (stage 3): simple palette (7 entries, C..B), used with AbsolutePitchSimple + written pitch.
        // C = red, D = brown, E = gray, F = blue, G = black, A = yellow, B = green; hex codes from Figma.
        static const QColor figurenotesColors[] = {
            QColor(0xFF, 0x00, 0x00), QColor(0x94, 0x61, 0x33), QColor(0xC6, 0xC4, 0xC1),
            QColor(0x00, 0x90, 0xD8), QColor(0x1A, 0x19, 0x19), QColor(0xF7, 0xE2, 0x00),
            QColor(0x35, 0xA2, 0x21) };

        Awl::ColorLabel* colorLabels[12];
        QLabel* colorTextLabels[12];
        for (int i = 0; i < 12; ++i) {
            colorLabels[i] = new Awl::ColorLabel(gridWidget);
            colorLabels[i]->setFixedSize(44, 30);
            colorLabels[i]->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            colorTextLabels[i] = new QLabel("", gridWidget);
            colorTextLabels[i]->setAlignment(Qt::AlignCenter);

            QVBoxLayout* vSwatch = new QVBoxLayout();
            vSwatch->addWidget(colorLabels[i], 0, Qt::AlignHCenter);
            vSwatch->addWidget(colorTextLabels[i]);
            vSwatch->setContentsMargins(0, 0, 0, 0);

            glColors->addLayout(vSwatch, 0, i);
            glColors->setColumnMinimumWidth(i, 44);
            styleWidgets.append({ colorSids[i], false, colorLabels[i], nullptr });
        }
        // Left-pack the fixed-width swatches so their size doesn't change between 7- and 12-swatch schemes.
        glColors->setColumnStretch(12, 1);

        //! Sets the preset combo to Default / Boomwhackers / Figurenotes / Custom from current colors.
        auto updatePresetFromState = [=, this]() {
            // Match EditStyle::getValue(StyleId::noteColorTheme): INT comboboxes use item user data, not row index.
            NoteColoringScheme coloringScheme = static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->currentData().toInt());
            int inferredPreset = static_cast<int>(NoteColorPreset::Custom);

            if (coloringScheme == NoteColoringScheme::OneColor) {
                // OneColor exposes only @c defaultColorLabel; the 12 hidden swatches are irrelevant here.
                // A non-black default is never a packaged preset, so classify as Custom without comparing swatches.
                if (defaultColorLabel->color() == QColor(Qt::black)) {
                    inferredPreset = static_cast<int>(NoteColorPreset::Default);
                }
            } else {
                bool allBlack = true;
                int numSwatches = swatchCountForScheme(coloringScheme);
                for (int i = 0; i < numSwatches; ++i) {
                    if (colorLabels[i]->color() != QColor(Qt::black)) {
                        allBlack = false;
                        break;
                    }
                }

                if (allBlack) {
                    inferredPreset = static_cast<int>(NoteColorPreset::Default);
                } else {
                    // Boomwhackers is only valid when the scheme is AbsolutePitchChromatic (12-color match against the chromatic palette).
                    // Figurenotes (stage 3) is only valid when the scheme is AbsolutePitchSimple (7-color match against the diatonic palette).
                    if (coloringScheme == NoteColoringScheme::AbsolutePitchChromatic) {
                        bool isBoom = true;
                        for (int i = 0; i < 12; ++i) {
                            if (colorLabels[i]->color() != boomwhackerColors[i]) {
                                isBoom = false;
                                break;
                            }
                        }
                        if (isBoom) {
                            inferredPreset = static_cast<int>(NoteColorPreset::Boomwhackers);
                        }
                    } else if (coloringScheme == NoteColoringScheme::AbsolutePitchSimple) {
                        bool isFig = true;
                        for (int i = 0; i < 7; ++i) {
                            if (colorLabels[i]->color() != figurenotesColors[i]) {
                                isFig = false;
                                break;
                            }
                        }
                        if (isFig) {
                            inferredPreset = static_cast<int>(NoteColorPreset::FigureNotes);
                        }
                    }
                }
            }

            if (m_noteColorPresetCombo->currentIndex() != inferredPreset) {
                m_noteColorPresetCombo->blockSignals(true);
                m_noteColorPresetCombo->setCurrentIndex(inferredPreset);
                m_noteColorPresetCombo->blockSignals(false);
            }

            int customIdx = m_noteColorPresetCombo->findData(static_cast<int>(NoteColorPreset::Custom));
            if (customIdx >= 0) {
                QListView* view = qobject_cast<QListView*>(m_noteColorPresetCombo->view());
                if (view) {
                    view->setRowHidden(customIdx, inferredPreset != static_cast<int>(NoteColorPreset::Custom));
                }
            }
        };

        connect(defaultColorLabel, &Awl::ColorLabel::colorChanged, this, [=, this]() {
            updatePresetFromState();
            valueChanged(static_cast<int>(StyleId::defaultNoteColor));
        });

        for (int i = 0; i < 12; ++i) {
            connect(colorLabels[i], &Awl::ColorLabel::colorChanged, this, [=, this]() {
                updatePresetFromState();
                valueChanged(static_cast<int>(colorSids[i]));
            });
        }

        //! Shows or hides swatches, sets captions for @p schemeMode, and updates the explanatory label text.
        auto updateSwatchesUI = [=, this](NoteColoringScheme schemeMode) {
            const QString absoluteSimpleNames[] = {
                muse::qtrc("notation/editstyle", "C", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "D", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "E", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "F", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "G", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "A", "note color swatch, pitch name"),
                muse::qtrc("notation/editstyle", "B", "note color swatch, pitch name"),
            };
            const QString absoluteChromaticNames[] = {
                muse::qtrc("notation/editstyle", "C", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "C#/Db", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "D", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "D#/Eb", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "E", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "F", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "F#/Gb", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "G", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "G#/Ab", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "A", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "A#/Bb", "note color swatch, chromatic"),
                muse::qtrc("notation/editstyle", "B", "note color swatch, chromatic"),
            };
            const QString moveableSimpleNames[] = {
                muse::qtrc("notation/editstyle", "Do", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "Re", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "Mi", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "Fa", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "Sol", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "La", "note color swatch, movable do"),
                muse::qtrc("notation/editstyle", "Ti", "note color swatch, movable do"),
            };
            const QString moveableChromaticNames[] = {
                muse::qtrc("notation/editstyle", "Do", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Di/Ra", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Re", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Ri/Me", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Mi", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Fa", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Fi/Se", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Sol", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Si/Le", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "La", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Li/Te", "note color swatch, movable do chromatic"),
                muse::qtrc("notation/editstyle", "Ti", "note color swatch, movable do chromatic"),
            };

            // Pitch (written vs concert) only affects schemes that read pitch directly. Moveable do uses
            // scale-degree relative to local key, so transposition makes no difference there. Hide for both.
            const bool pitchGroupApplies = schemeMode == NoteColoringScheme::AbsolutePitchSimple
                                           || schemeMode == NoteColoringScheme::AbsolutePitchChromatic;

            if (schemeMode == NoteColoringScheme::OneColor) {
                m_noteColorSwatchesContainer->setVisible(false);
                m_noteColorSwatchColorLabel->setVisible(true);
                defaultColorLabel->setVisible(true);
                m_noteColorResetBtn->setVisible(true);
                m_noteColorSchemeDescription->setVisible(false);
                m_noteColorPitchGroupBox->setVisible(false);
            } else {
                m_noteColorSwatchesContainer->setVisible(true);
                m_noteColorSwatchColorLabel->setVisible(false);
                defaultColorLabel->setVisible(false);
                m_noteColorResetBtn->setVisible(true);
                m_noteColorSchemeDescription->setVisible(true);
                m_noteColorPitchGroupBox->setVisible(pitchGroupApplies);

                int numSwatches = swatchCountForScheme(schemeMode);
                const QString* names = (schemeMode == NoteColoringScheme::AbsolutePitchSimple) ? absoluteSimpleNames
                                       : (schemeMode == NoteColoringScheme::AbsolutePitchChromatic) ? absoluteChromaticNames
                                       : (schemeMode == NoteColoringScheme::MoveableDoSimple) ? moveableSimpleNames
                                       : moveableChromaticNames;

                for (int i = 0; i < 12; ++i) {
                    if (i < numSwatches) {
                        colorLabels[i]->setVisible(true);
                        colorTextLabels[i]->setVisible(true);
                        colorTextLabels[i]->setText(names[i]);
                    } else {
                        colorLabels[i]->setVisible(false);
                        colorTextLabels[i]->setVisible(false);
                    }
                }

                if (schemeMode == NoteColoringScheme::AbsolutePitchSimple) {
                    m_noteColorSchemeDescription->setText(muse::qtrc("notation/editstyle",
                                                                     "Color notes by their letter name. Accidentals do not affect the color."));
                } else if (schemeMode == NoteColoringScheme::AbsolutePitchChromatic) {
                    m_noteColorSchemeDescription->setText(muse::qtrc("notation/editstyle",
                                                                     "Color notes by their chromatic pitch. Enharmonic equivalents get the same color."));
                } else if (schemeMode == NoteColoringScheme::MoveableDoSimple) {
                    m_noteColorSchemeDescription->setText(muse::qtrc("notation/editstyle",
                                                                     "Color notes by scale degree with respect to key signatures. Accidentals do not affect the color."));
                } else if (schemeMode == NoteColoringScheme::MoveableDoChromatic) {
                    m_noteColorSchemeDescription->setText(muse::qtrc("notation/editstyle",
                                                                     "Color notes by scale degree with respect to key signatures. Enharmonic equivalents get the same color."));
                }
            }
        };

        /*!
         * Coloring scheme combo: updates swatch labels and preset inference only.
         * @c StyleId::noteColorTheme is written by the generic @c styleWidgets signal mapper
         * (see @c styleWidgets.append for @c m_noteColorSchemeCombo); do not call
         * @c valueChanged(noteColorTheme) here or the style would be updated twice per change.
         */
        connect(m_noteColorSchemeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=, this](int idx) {
            const NoteColoringScheme newScheme = static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->itemData(idx).toInt());
            const NoteColoringScheme oldScheme = m_lastNoteColoringScheme;
            // Chromatic-only positions (C#/Db, D#/Eb, F#/Gb, G#/Ab, A#/Bb): all 12 minus the 7 diatonic ones.
            static constexpr int CHROMATIC_ONLY_INDICES[5] = { 1, 3, 6, 8, 10 };
            if (oldScheme != newScheme) {
                if (isSevenSwatchScheme(oldScheme) && isTwelveSwatchScheme(newScheme)) {
                    // Simple → chromatic: keep the 7 diatonic colors at their pitch slots; restore the
                    // five chromatic-only slots from the previous chromatic state if available, otherwise black.
                    QColor d7[7];
                    for (int i = 0; i < 7; ++i) {
                        d7[i] = colorLabels[i]->color();
                    }
                    for (int j = 0; j < 12; ++j) {
                        colorLabels[j]->blockSignals(true);
                        colorLabels[j]->setColor(QColor(Qt::black));
                        colorLabels[j]->blockSignals(false);
                    }
                    for (int i = 0; i < 7; ++i) {
                        const int t = DIATONIC_7_TO_CHROMA_12[i];
                        colorLabels[t]->blockSignals(true);
                        colorLabels[t]->setColor(d7[i]);
                        colorLabels[t]->blockSignals(false);
                    }
                    if (m_hasSavedChromaticOnlyColors) {
                        for (int k = 0; k < 5; ++k) {
                            const int t = CHROMATIC_ONLY_INDICES[k];
                            colorLabels[t]->blockSignals(true);
                            colorLabels[t]->setColor(m_savedChromaticOnlyColors[k]);
                            colorLabels[t]->blockSignals(false);
                        }
                    }
                    for (int j = 0; j < 12; ++j) {
                        valueChanged(static_cast<int>(colorSids[j]));
                    }
                } else if (isTwelveSwatchScheme(oldScheme) && isSevenSwatchScheme(newScheme)) {
                    // Chromatic → simple: cache the chromatic-only colors so a later simple→chromatic restores them.
                    QColor c12[12];
                    for (int j = 0; j < 12; ++j) {
                        c12[j] = colorLabels[j]->color();
                    }
                    for (int k = 0; k < 5; ++k) {
                        m_savedChromaticOnlyColors[k] = c12[CHROMATIC_ONLY_INDICES[k]];
                    }
                    m_hasSavedChromaticOnlyColors = true;
                    for (int i = 0; i < 7; ++i) {
                        const QColor c = c12[DIATONIC_7_TO_CHROMA_12[i]];
                        colorLabels[i]->blockSignals(true);
                        colorLabels[i]->setColor(c);
                        colorLabels[i]->blockSignals(false);
                        valueChanged(static_cast<int>(colorSids[i]));
                    }
                }
            }
            updateSwatchesUI(newScheme);
            updatePresetFromState();
            m_lastNoteColoringScheme = newScheme;
        });

        /*!
         * Preset combo: applies packaged swatches and aligns the scheme combo with the preset
         * (Default @c -> OneColor, Boomwhackers/FigureNotes @c -> MoveableDoChromatic)
         * so automatic coloring matches the loaded colors.
         * Always calls @c valueChanged(noteColorTheme) at the end (scheme combo updates use
         * @c blockSignals so the styleWidgets mapper does not double-write).
         */
        connect(m_noteColorPresetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [=, this](int idx) {
            NoteColorPreset preset = static_cast<NoteColorPreset>(idx);
            if (preset == NoteColorPreset::Default) {
                for (int i = 0; i < 12; ++i) {
                    colorLabels[i]->blockSignals(true);
                    colorLabels[i]->setColor(QColor(Qt::black));
                    colorLabels[i]->blockSignals(false);
                    valueChanged(static_cast<int>(colorSids[i]));
                }
                defaultColorLabel->blockSignals(true);
                defaultColorLabel->setColor(QColor(Qt::black));
                defaultColorLabel->blockSignals(false);
                valueChanged(static_cast<int>(StyleId::defaultNoteColor));

                int oneIdx = m_noteColorSchemeCombo->findData(static_cast<int>(NoteColoringScheme::OneColor));
                if (oneIdx >= 0 && m_noteColorSchemeCombo->currentIndex() != oneIdx) {
                    m_noteColorSchemeCombo->blockSignals(true);
                    m_noteColorSchemeCombo->setCurrentIndex(oneIdx);
                    m_noteColorSchemeCombo->blockSignals(false);
                    updateSwatchesUI(NoteColoringScheme::OneColor);
                }

                m_noteColorRbWritten->setChecked(true);
                valueChanged(static_cast<int>(StyleId::colorNotesByConcertPitch));
                updatePresetFromState();
                m_lastNoteColoringScheme = static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->currentData().toInt());
                m_hasSavedChromaticOnlyColors = false;
            } else if (preset == NoteColorPreset::Boomwhackers || preset == NoteColorPreset::FigureNotes) {
                // Boomwhackers → AbsolutePitchChromatic (12 swatches); Figurenotes → AbsolutePitchSimple (7 swatches).
                // Both presets follow the convention that printed note name = color, so use written pitch.
                const NoteColoringScheme presetScheme = (preset == NoteColorPreset::Boomwhackers)
                                                        ? NoteColoringScheme::AbsolutePitchChromatic
                                                        : NoteColoringScheme::AbsolutePitchSimple;
                const int presetSwatchCount = (preset == NoteColorPreset::Boomwhackers) ? 12 : 7;

                // Reset the full 12-slot palette first so unused slots in the simple preset don't keep stale colors.
                for (int i = 0; i < 12; ++i) {
                    colorLabels[i]->blockSignals(true);
                    colorLabels[i]->setColor(QColor(Qt::black));
                    colorLabels[i]->blockSignals(false);
                }
                for (int i = 0; i < presetSwatchCount; ++i) {
                    colorLabels[i]->blockSignals(true);
                    colorLabels[i]->setColor(preset == NoteColorPreset::Boomwhackers ? boomwhackerColors[i] : figurenotesColors[i]);
                    colorLabels[i]->blockSignals(false);
                }
                for (int i = 0; i < 12; ++i) {
                    valueChanged(static_cast<int>(colorSids[i]));
                }

                int presetSchemeIdx = m_noteColorSchemeCombo->findData(static_cast<int>(presetScheme));
                if (presetSchemeIdx >= 0 && m_noteColorSchemeCombo->currentIndex() != presetSchemeIdx) {
                    m_noteColorSchemeCombo->blockSignals(true);
                    m_noteColorSchemeCombo->setCurrentIndex(presetSchemeIdx);
                    m_noteColorSchemeCombo->blockSignals(false);
                    updateSwatchesUI(presetScheme);
                }
                m_noteColorRbWritten->setChecked(true);
                valueChanged(static_cast<int>(StyleId::colorNotesByConcertPitch));
                updatePresetFromState();
                m_lastNoteColoringScheme = static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->currentData().toInt());
            }
            valueChanged(static_cast<int>(StyleId::noteColorTheme));
        });

        /*!
         * "Reset all color settings": black swatches, @c OneColor theme, factory-default apply-to flags,
         * written pitch, and @c Default preset; mirrors @c NoteColorPreset::Default handling.
         */
        connect(m_noteColorResetBtn, &QPushButton::clicked, this, [=, this]() {
            for (int i = 0; i < 12; ++i) {
                colorLabels[i]->blockSignals(true);
                colorLabels[i]->setColor(QColor(Qt::black));
                colorLabels[i]->blockSignals(false);
                valueChanged(static_cast<int>(colorSids[i]));
            }
            defaultColorLabel->blockSignals(true);
            defaultColorLabel->setColor(QColor(Qt::black));
            defaultColorLabel->blockSignals(false);
            valueChanged(static_cast<int>(StyleId::defaultNoteColor));

            int oneIdx = m_noteColorSchemeCombo->findData(static_cast<int>(NoteColoringScheme::OneColor));
            if (oneIdx >= 0) {
                m_noteColorSchemeCombo->blockSignals(true);
                m_noteColorSchemeCombo->setCurrentIndex(oneIdx);
                m_noteColorSchemeCombo->blockSignals(false);
            }
            valueChanged(static_cast<int>(StyleId::noteColorTheme));
            updateSwatchesUI(NoteColoringScheme::OneColor);
            m_lastNoteColoringScheme = NoteColoringScheme::OneColor;
            m_hasSavedChromaticOnlyColors = false;

            const std::pair<QCheckBox*, StyleId> applyToCheckboxes[] = {
                { m_noteColorCbAccidental,   StyleId::colorApplyToAccidental },
                { m_noteColorCbStem,         StyleId::colorApplyToStem },
                { m_noteColorCbArticulation, StyleId::colorApplyToArticulation },
                { m_noteColorCbDot,          StyleId::colorApplyToDot },
                { m_noteColorCbBeam,         StyleId::colorApplyToBeam },
                { m_noteColorCbFlag,         StyleId::colorApplyToFlag },
            };
            for (const auto& [cb, sid] : applyToCheckboxes) {
                cb->blockSignals(true);
                cb->setChecked(defaultStyleValue(sid).toBool());
                cb->blockSignals(false);
                valueChanged(static_cast<int>(sid));
            }

            m_noteColorRbWritten->blockSignals(true);
            m_noteColorRbWritten->setChecked(true);
            m_noteColorRbWritten->blockSignals(false);
            valueChanged(static_cast<int>(StyleId::colorNotesByConcertPitch));

            m_noteColorPresetCombo->blockSignals(true);
            m_noteColorPresetCombo->setCurrentIndex(static_cast<int>(NoteColorPreset::Default));
            m_noteColorPresetCombo->blockSignals(false);

            updatePresetFromState();
        });

        /*!
         * Re-runs @c updatePresetFromState and @c updateSwatchesUI after @c setValues() or
         * @c retranslateNoteColorSection() so labels and preset row match the loaded style.
         */
        m_syncNoteColorUi = [=, this]() {
            updatePresetFromState();
            updateSwatchesUI(static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->currentData().toInt()));
            m_lastNoteColoringScheme = static_cast<NoteColoringScheme>(m_noteColorSchemeCombo->currentData().toInt());
        };

        /*! Defer first sync until the event loop so note-color widgets are fully constructed. */
        QMetaObject::invokeMethod(this, [this]() {
            if (m_syncNoteColorUi) {
                m_syncNoteColorUi();
            }
        }, Qt::QueuedConnection);

        /*!
         * Reparent all Notes-page sections under one scroll area. @c PageNotes starts with a vertical layout
         * from @c editstyle.ui (flag box, notes box, alignment box, stretch spacer). We remove every layout
         * item so the spacer is gone, then add @c groupBox_noteFlags, @c m_noteColorGroup, @c groupBox_notes,
         * and @c groupBox_alignment to @c notesPageScrollContents in that order. If @c PageNotes is not a
         * @c QVBoxLayout, fall back to inserting only @c m_noteColorGroup at index 1 (legacy layout).
         */
        QVBoxLayout* pageNotesLayout = qobject_cast<QVBoxLayout*>(PageNotes->layout());
        IF_ASSERT_FAILED(pageNotesLayout) {
            if (QBoxLayout* l = qobject_cast<QBoxLayout*>(PageNotes->layout())) {
                l->insertWidget(1, m_noteColorGroup);
            }
        } else {
            while (QLayoutItem* item = pageNotesLayout->takeAt(0)) {
                delete item;
            }

            QScrollArea* notesPageScroll = new QScrollArea(PageNotes);
            notesPageScroll->setWidgetResizable(true);
            notesPageScroll->setFrameShape(QFrame::NoFrame);
            notesPageScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            notesPageScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            notesPageScroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

            QWidget* notesPageScrollContents = new QWidget;
            notesPageScrollContents->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
            QVBoxLayout* notesPageScrollLayout = new QVBoxLayout(notesPageScrollContents);
            notesPageScrollLayout->setContentsMargins(0, 0, 0, 0);

            notesPageScrollLayout->addWidget(groupBox_noteFlags);
            notesPageScrollLayout->addWidget(m_noteColorGroup);
            notesPageScrollLayout->addWidget(groupBox_notes);
            notesPageScrollLayout->addWidget(groupBox_alignment);
            // Absorb spare vertical space so the group boxes don't stretch when the dialog is tall.
            notesPageScrollLayout->addStretch(1);

            notesPageScroll->setWidget(notesPageScrollContents);
            pageNotesLayout->addWidget(notesPageScroll);
        }
    }

    // ====================================================
    // Rests (QML)
    // ====================================================

    auto restOffsetSelector = createQmlWidget(
        groupBox_rests,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/RestOffsetSelector.qml")));
    restOffsetSelector.widget->setMinimumSize(224, 70);
    groupBox_rests->layout()->addWidget(restOffsetSelector.widget);

    // ====================================================
    // Measure repeats / (Multimeasure) rests
    // ====================================================

    // Define string here instead of in the .ui file to avoid MSVC compiler warning C4125, which would
    // be triggered by the decimal digit immediately following a non-ASCII character (curly quote).
    singleMMRestShowNumber->setText(muse::qtrc("EditStyleBase", "Show number ‘1’"));

    // ====================================================
    // BEAMS (QML)
    // ====================================================

    auto beamsPage = createQmlWidget(
        groupBox_beams,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/BeamsPage.qml")));
    beamsPage.widget->setMinimumSize(224, 418);
    groupBox_beams->layout()->addWidget(beamsPage.widget);

    // ====================================================
    // BENDS (QML)
    // ====================================================

    auto bendsPage = createQmlWidget(
        PageBend,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/BendsPage.qml")));
    bendsPage.widget->setMinimumSize(224, 60);
    connect(bendsPage.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    PageBend->layout()->addWidget(bendsPage.widget);

    // ====================================================
    //  SLURS AND TIES (QML)
    // ====================================================

    auto slursAndTiesPage = createQmlWidget(
        PageSlursTies,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/SlursAndTiesPage.qml")));
    PageSlursTies->layout()->addWidget(slursAndTiesPage.widget);

    // ====================================================
    // ACCIDENTALS (QML)
    // ====================================================

    auto accidentalsPage = createQmlWidget(
        PageAccidentals,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/AccidentalsPage.qml")));
    PageAccidentals->layout()->addWidget(accidentalsPage.widget);

    // ====================================================
    // FRETBOARDS STYLE PAGE (QML)
    // ====================================================

    auto fretboardsPage = createQmlWidget(
        PageFretboardDiagrams,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/FretboardsPage.qml")));
    connect(fretboardsPage.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    PageFretboardDiagrams->layout()->addWidget(fretboardsPage.widget);

    // ====================================================
    // Hammer-on/pull-off and tapping STYLE PAGE (QML)
    // ====================================================

    auto hoposTappingPage = createQmlWidget(
        hoposPageWidget,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/HammerOnPullOffTappingPage.qml")));
    hoposTappingPage.widget->setMinimumSize(224, 400);
    connect(hoposTappingPage.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    hoposPageWidget->layout()->addWidget(hoposTappingPage.widget);

    // ====================================================
    // GLISSANDO STYLE SECTION (QML)
    // ====================================================

    auto glissandoSection = createQmlWidget(
        groupBox_glissando,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/GlissandoSection.qml")));
    glissandoSection.widget->setMinimumSize(224, 284);
    connect(glissandoSection.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    groupBox_glissando->layout()->addWidget(glissandoSection.widget);

    // ====================================================
    // NOTE LINE STYLE SECTION (QML)
    // ====================================================

    auto noteLineSection = createQmlWidget(
        groupBox_noteline,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/NoteLineSection.qml")));
    noteLineSection.widget->setMinimumSize(224, 200);
    connect(noteLineSection.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    groupBox_noteline->layout()->addWidget(noteLineSection.widget);

    // ====================================================
    // CLEF, KEY & TIME SIG PAGE (QML)
    // ====================================================

    auto clefKeyTimeSigPage = createQmlWidget(
        clefTimeKeySigPage,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/ClefKeyTimeSigPage.qml")));
    clefKeyTimeSigPage.widget->setMinimumSize(224, 400);
    clefTimeKeySigPage->layout()->addWidget(clefKeyTimeSigPage.widget);

    // ====================================================
    // REPEAT BARLINES STYLE SECTION (QML)
    // ====================================================

    auto repeatBarlinesSection = createQmlWidget(
        repeatBarlinesGroupBox,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/RepeatBarlinesSection.qml")));
    repeatBarlinesSection.widget->setMinimumSize(224, 90);
    repeatBarlinesGroupBox->layout()->addWidget(repeatBarlinesSection.widget);

    // ====================================================
    // CHORD SYMBOLS PAGE (QML)
    // ====================================================

    auto chordSymbolsPageWidget = createQmlWidget(
        chordSymbolsPage,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/ChordSymbolsPage.qml")));
    chordSymbolsPageWidget.widget->setMinimumSize(224, 400);
    connect(chordSymbolsPageWidget.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    chordSymbolsPage->layout()->addWidget(chordSymbolsPageWidget.widget);

    // ====================================================
    // Voltas STYLE PAGE (QML)
    // ====================================================

    auto voltasPage = createQmlWidget(
        voltasPageWidget,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/VoltasPage.qml")));
    voltasPage.widget->setMinimumSize(504, 400);
    voltasPageWidget->layout()->addWidget(voltasPage.widget);

    // ====================================================
    // Bar Numbers STYLE PAGE (QML)
    // ====================================================

    auto barNumbersPage = createQmlWidget(
        pageMeasureNumbers,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/MeasureNumbersPage.qml")));
    barNumbersPage.widget->setMinimumSize(224, 400);
    pageMeasureNumbers->layout()->addWidget(barNumbersPage.widget);
    connect(barNumbersPage.view->rootObject(), SIGNAL(goToTextStylePage(int)), this, SLOT(goToTextStylePage(int)));

    // ====================================================
    // Tuplet centering selector (QML)
    // ====================================================

    auto tupletCenteringSelector = createQmlWidget(
        groupBox_tuplets_properties,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/TupletCenteringSelector.qml")));
    tupletCenteringSelector.widget->setMinimumSize(288, 88);
    groupBox_tuplets_properties->layout()->addWidget(tupletCenteringSelector.widget);

    // ====================================================
    // REPEAT PLAY COUNT SECTION (QML)
    // ====================================================

    auto repeatPlayCountSection = createQmlWidget(
        PageRepeats,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/RepeatPage.qml")));
    repeatPlayCountSection.widget->setMinimumSize(224, 500);
    connect(repeatPlayCountSection.view->rootObject(), SIGNAL(goToTextStylePage(QString)), this, SLOT(goToTextStylePage(QString)));
    PageRepeats->layout()->addWidget(repeatPlayCountSection.widget);

    // ====================================================
    // Instrument names page (QML)
    // ====================================================

    auto instrNamesPage = createQmlWidget(
        pageInstrumentNames,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/InstrumentNamesPage.qml")));
    instrNamesPage.widget->setMinimumSize(224, 400);
    pageInstrumentNames->layout()->addWidget(instrNamesPage.widget);

    // ====================================================
    // Stave sharing page (QML)
    // ====================================================

    auto staveSharingPage = createQmlWidget(
        PageStaveSharing,
        QUrl(QString::fromUtf8("qrc:/qt/qml/MuseScore/NotationScene/styledialog/StaveSharingPage.qml")));
    staveSharingPage.widget->setMinimumSize(224, 400);
    PageStaveSharing->layout()->addWidget(staveSharingPage.widget);

    // ====================================================
    // Figured Bass
    // ====================================================

    const std::vector<String> fbFontNames = FiguredBass::fontNames();
    for (const String& family : fbFontNames) {
        comboFBFont->addItem(family);
    }
    comboFBFont->setCurrentIndex(0);
    connect(comboFBFont, &QComboBox::currentIndexChanged, this, &EditStyle::on_comboFBFont_currentIndexChanged);

    // ====================================================
    // Miscellaneous
    // ====================================================

    setHeaderFooterMacroInfoText();

    connect(buttonBox,             &QDialogButtonBox::clicked,  this, &EditStyle::buttonClicked);
    connect(enableVerticalSpread,  &QGroupBox::clicked,         this, &EditStyle::enableVerticalSpreadClicked);
    connect(disableVerticalSpread, &QGroupBox::clicked,         this, &EditStyle::disableVerticalSpreadClicked);
    connect(headerOddEven,         &QCheckBox::toggled,         this, &EditStyle::toggleHeaderOddEven);
    connect(footerOddEven,         &QCheckBox::toggled,         this, &EditStyle::toggleFooterOddEven);

    connect(swingOff,       &QRadioButton::toggled, this, &EditStyle::setSwingParams);
    connect(swingEighth,    &QRadioButton::toggled, this, &EditStyle::setSwingParams);
    connect(swingSixteenth, &QRadioButton::toggled, this, &EditStyle::setSwingParams);

    connect(concertPitch,        &QCheckBox::toggled, this, &EditStyle::concertPitchToggled);
    connect(lyricsDashMinLength, &QDoubleSpinBox::valueChanged, this, &EditStyle::lyricsDashMinLengthValueChanged);
    connect(lyricsDashMaxLength, &QDoubleSpinBox::valueChanged, this, &EditStyle::lyricsDashMaxLengthValueChanged);
    connect(minSystemDistance,   &QDoubleSpinBox::valueChanged, this, &EditStyle::systemMinDistanceValueChanged);
    connect(maxSystemDistance,   &QDoubleSpinBox::valueChanged, this, &EditStyle::systemMaxDistanceValueChanged);

    // ====================================================
    // Signal Mappers
    // ====================================================

    QSignalMapper* setSignalMapper = new QSignalMapper(this);     // value change signals
    QSignalMapper* resetSignalMapper = new QSignalMapper(this);     // reset style signals

    const auto mapFunction = QOverload<>::of(&QSignalMapper::map);

    for (const StyleWidget& sw : styleWidgets) {
        P_TYPE type = MStyle::valueType(sw.idx);

        if (P_TYPE::DIRECTION_V == type) {
            QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
            if (sw.idx == StyleId::dynamicsHairpinVoiceBasedPlacement) {
                fillDynamicHairpinComboBox(cb);
            } else {
                fillDirectionComboBox(cb);
            }
        }

        if (sw.reset) {
            WidgetUtils::setWidgetIcon(sw.reset, IconCode::Code::UNDO);
            connect(sw.reset, &QToolButton::clicked, resetSignalMapper, mapFunction);
            resetSignalMapper->setMapping(sw.reset, static_cast<int>(sw.idx));
        }

        if (auto spinBox = qobject_cast<QSpinBox*>(sw.widget)) {
            connect(spinBox, &QSpinBox::valueChanged, setSignalMapper, mapFunction);
        } else if (auto doubleSpinBox = qobject_cast<QDoubleSpinBox*>(sw.widget)) {
            connect(doubleSpinBox, &QDoubleSpinBox::valueChanged, setSignalMapper, mapFunction);
        } else if (auto fontComboBox = qobject_cast<QFontComboBox*>(sw.widget)) {
            connect(fontComboBox, &QFontComboBox::currentFontChanged, setSignalMapper, mapFunction);
        } else if (auto comboBox = qobject_cast<QComboBox*>(sw.widget)) {
            connect(comboBox, &QComboBox::currentIndexChanged, setSignalMapper, mapFunction);
        } else if (auto radioButton = qobject_cast<QRadioButton*>(sw.widget)) {
            connect(radioButton, &QRadioButton::toggled, setSignalMapper, mapFunction);
        } else if (auto checkBox = qobject_cast<QCheckBox*>(sw.widget)) {
            connect(checkBox, &QCheckBox::checkStateChanged, setSignalMapper, mapFunction);
        } else if (auto button = qobject_cast<QAbstractButton*>(sw.widget)) {
            connect(button, &QAbstractButton::toggled, setSignalMapper, mapFunction);
        } else if (auto groupBox = qobject_cast<QGroupBox*>(sw.widget)) {
            connect(groupBox, &QGroupBox::toggled, setSignalMapper, mapFunction);
        } else if (auto textEdit = qobject_cast<QTextEdit*>(sw.widget)) {
            connect(textEdit, &QTextEdit::textChanged, setSignalMapper, mapFunction);
        } else if (auto buttonGroup = qobject_cast<QButtonGroup*>(sw.widget)) {
            connect(buttonGroup, &QButtonGroup::buttonClicked, setSignalMapper, mapFunction);
        } else if (auto alignSelect = qobject_cast<AlignSelect*>(sw.widget)) {
            connect(alignSelect, &AlignSelect::alignChanged, setSignalMapper, mapFunction);
            connect(alignSelect, &AlignSelect::positionChanged, setSignalMapper, mapFunction);
        } else if (auto offsetSelect = qobject_cast<OffsetSelect*>(sw.widget)) {
            connect(offsetSelect, &OffsetSelect::offsetChanged, setSignalMapper, mapFunction);
        } else if (auto fontStyle = qobject_cast<FontStyleSelect*>(sw.widget)) {
            connect(fontStyle, &FontStyleSelect::fontStyleChanged, setSignalMapper, mapFunction);
        }

        setSignalMapper->setMapping(sw.widget, static_cast<int>(sw.idx));
    }

    connect(setSignalMapper, &QSignalMapper::mappedInt, this, &EditStyle::valueChanged);
    connect(resetSignalMapper, &QSignalMapper::mappedInt, this, &EditStyle::resetStyleValue);

    const INotationPtr notation = projectSession()->currentNotation();
    IF_ASSERT_FAILED(notation) {
        return;
    }
    const Score* score = notation->elements()->msScore();
    IF_ASSERT_FAILED(score) {
        return;
    }

    textStyles->clear();
    for (TextStyleType textStyleType : editableTextStyles()) {
        QListWidgetItem* item = new QListWidgetItem(score->getTextStyleUserName(textStyleType).qTranslated());
        item->setData(Qt::UserRole, int(textStyleType));
        textStyles->addItem(item);
        if (textStyleType == TextStyleType::JIANPU_NUMBER) {
            item->setHidden(!notationConfiguration()->enableJianpu());
        }
    }

    pageList->item(ALL_PAGE_CODES.indexOf("jianpu"))->setHidden(!notationConfiguration()->enableJianpu());

    textStyleFrameType->clear();
    textStyleFrameType->addItem(muse::qtrc("notation/editstyle", "None", "no frame for text"), int(FrameType::NO_FRAME));
    textStyleFrameType->addItem(muse::qtrc("notation/editstyle", "Rectangle"), int(FrameType::RECTANGLE));
    textStyleFrameType->addItem(muse::qtrc("notation/editstyle", "Circle"), int(FrameType::CIRCLE));

    connect(dynamicsAndHairpinPos, &QComboBox::currentIndexChanged, dynamicsAndHairpinPosDescription, [this]() {
        dynamicsAndHairpinPosDescription->setVisible(dynamicsAndHairpinPos->currentIndex() == int(DirectionV::AUTO));
    });
    connect(dynamicsAndHairpinPos, &QComboBox::currentIndexChanged, dynamicsAndHairpinsAboveOnVocalStaves, [this]() {
        dynamicsAndHairpinsAboveOnVocalStaves->setEnabled(dynamicsAndHairpinPos->currentIndex() != int(DirectionV::UP));
    });

    WidgetUtils::setWidgetIcon(resetTextStyleName, IconCode::Code::UNDO);

    connect(resetTextStyleName, &QToolButton::clicked, this, &EditStyle::resetUserStyleName);
    connect(styleName, &QLineEdit::textEdited, this, &EditStyle::editUserStyleName);
    connect(styleName, &QLineEdit::editingFinished, this, &EditStyle::endEditUserStyleName);

    // font face
    WidgetUtils::setWidgetIcon(resetTextStyleFontFace, IconCode::Code::UNDO);
    connect(resetTextStyleFontFace, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FontFace);
    });
    connect(textStyleFontFace, &QFontComboBox::currentFontChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FontFace, textStyleFontFace->currentFont().family());
    });

    // font size
    WidgetUtils::setWidgetIcon(resetTextStyleFontSize, IconCode::Code::UNDO);
    connect(resetTextStyleFontSize, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FontSize);
    });
    connect(textStyleFontSize, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FontSize, textStyleFontSize->value());
    });

    // musical symbols scale
    WidgetUtils::setWidgetIcon(resetTextStyleMusicalSymbolsScale, IconCode::Code::UNDO);
    connect(resetTextStyleMusicalSymbolsScale, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::MusicalSymbolsScale);
    });
    connect(textStyleMusicalSymbolsScale, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::MusicalSymbolsScale, textStyleMusicalSymbolsScale->value());
    });

    // musical symbols size
    WidgetUtils::setWidgetIcon(resetTextStyleMusicalSymbolsSize, IconCode::Code::UNDO);
    connect(resetTextStyleMusicalSymbolsSize, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::MusicalSymbolsSize);
    });
    connect(textStyleMusicalSymbolsSize, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::MusicalSymbolsSize, textStyleMusicalSymbolsSize->value());
    });

    // line spacing
    WidgetUtils::setWidgetIcon(resetTextStyleLineSpacing, IconCode::Code::UNDO);
    connect(resetTextStyleLineSpacing, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::LineSpacing);
    });
    connect(textStyleLineSpacing, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::LineSpacing, textStyleLineSpacing->value());
    });

    // font style
    WidgetUtils::setWidgetIcon(resetTextStyleFontStyle, IconCode::Code::UNDO);
    connect(resetTextStyleFontStyle, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FontStyle);
    });
    connect(textStyleFontStyle, &FontStyleSelect::fontStyleChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FontStyle, int(textStyleFontStyle->fontStyle()));
    });

    // align
    WidgetUtils::setWidgetIcon(resetTextStyleAlign, IconCode::Code::UNDO);
    connect(resetTextStyleAlign, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::TextAlign);
        resetTextStyle(TextStylePropertyType::Position);
    });
    connect(textStyleAlign, &AlignSelect::alignChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::TextAlign, textStyleAlign->align());
    });

    connect(textStyleAlign, &AlignSelect::positionChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::Position, textStyleAlign->position());
    });

    // offset
    WidgetUtils::setWidgetIcon(resetTextStyleOffset, IconCode::Code::UNDO);
    connect(resetTextStyleOffset, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::Offset);
    });
    connect(textStyleOffset, &OffsetSelect::offsetChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::Offset, textStyleOffset->offset());
    });

    // spatium dependent
    WidgetUtils::setWidgetIcon(resetTextStyleSpatiumDependent, IconCode::Code::UNDO);
    connect(resetTextStyleSpatiumDependent, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::SizeSpatiumDependent);
    });
    connect(textStyleSpatiumDependent, &QCheckBox::toggled, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::SizeSpatiumDependent, textStyleSpatiumDependent->isChecked());
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFrameType, IconCode::Code::UNDO);
    connect(resetTextStyleFrameType, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FrameType);
    });
    connect(textStyleFrameType, &QComboBox::currentIndexChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FrameType, textStyleFrameType->currentIndex());
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFramePadding, IconCode::Code::UNDO);
    connect(resetTextStyleFramePadding, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FramePadding);
    });
    connect(textStyleFramePadding, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FramePadding, textStyleFramePadding->value());
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFrameBorder, IconCode::Code::UNDO);
    connect(resetTextStyleFrameBorder, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FrameWidth);
    });
    connect(textStyleFrameBorder, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FrameWidth, textStyleFrameBorder->value());
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFrameBorderRadius, IconCode::Code::UNDO);
    connect(resetTextStyleFrameBorderRadius, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FrameRound);
    });
    connect(textStyleFrameBorderRadius, &QDoubleSpinBox::valueChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FrameRound, textStyleFrameBorderRadius->value());
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFrameForeground, IconCode::Code::UNDO);
    connect(resetTextStyleFrameForeground, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FrameBorderColor);
    });
    connect(textStyleFrameForeground, &Awl::ColorLabel::colorChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FrameBorderColor, Color::fromQColor(textStyleFrameForeground->color()));
    });

    WidgetUtils::setWidgetIcon(resetTextStyleFrameBackground, IconCode::Code::UNDO);
    connect(resetTextStyleFrameBackground, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::FrameFillColor);
    });
    connect(textStyleFrameBackground, &Awl::ColorLabel::colorChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::FrameFillColor, Color::fromQColor(textStyleFrameBackground->color()));
    });

    WidgetUtils::setWidgetIcon(resetTextStyleColor, IconCode::Code::UNDO);
    connect(resetTextStyleColor, &QToolButton::clicked, this, [this]() {
        resetTextStyle(TextStylePropertyType::Color);
    });
    connect(textStyleColor, &Awl::ColorLabel::colorChanged, this, [this]() {
        textStyleValueChanged(TextStylePropertyType::Color, Color::fromQColor(textStyleColor->color()));
    });

    connect(textStyles, &QListWidget::currentRowChanged, this, &EditStyle::textStyleChanged);
    int lastSubPage = notation->viewState()->styleDialogLastSubPageIndex();
    if (QListWidgetItem* item = textStyles->item(lastSubPage); item&& item->isHidden()) {
        lastSubPage = 0;
    }
    textStyles->setCurrentRow(lastSubPage);

    connect(pageList, &QListWidget::currentRowChanged, pageStack, &QStackedWidget::setCurrentIndex);
    connect(pageList, &QListWidget::currentRowChanged, this, &EditStyle::on_pageRowSelectionChanged);
    int lastPage = notation->viewState()->styleDialogLastPageIndex();
    if (QListWidgetItem* item = pageList->item(lastPage); item&& item->isHidden()) {
        lastPage = 0;
    }
    pageList->setCurrentRow(lastPage);

    editLyricsTextStyleButton->setChecked(false);
    connect(editLyricsTextStyleButton, &QPushButton::clicked, pageList, [this](){
        pageList->setCurrentRow(ALL_PAGE_CODES.indexOf("text-styles"));
    });
    connect(editLyricsTextStyleButton, &QPushButton::clicked, textStyles, [this](){
        textStyles->setCurrentRow(ALL_TEXT_STYLE_SUBPAGE_CODES.indexOf("lyrics-odd-lines"));
    });

    connect(resetLyricsMaxDashCount, &QCheckBox::clicked, this, [this] () {
        resetStyleValue(int(StyleId::lyricsLimitDashCount));
        resetStyleValue(int(StyleId::lyricsMaxDashCount));
    });

    editGroupBracketTextStyleLink->setChecked(false);
    connect(editGroupBracketTextStyleLink, &QPushButton::clicked, pageList, [this](){
        pageList->setCurrentRow(ALL_PAGE_CODES.indexOf("text-styles"));
    });
    connect(editGroupBracketTextStyleLink, &QPushButton::clicked, textStyles, [this](){
        textStyles->setCurrentRow(ALL_TEXT_STYLE_SUBPAGE_CODES.indexOf("group-bracket"));
    });

    adjustPagesStackSize(0);

    // Consistency checks
    qDebug() << "codes size:" << ALL_PAGE_CODES.size() << "pageList count:" << pageList->count();
    assert(ALL_PAGE_CODES.size() == pageList->count());
    assert(ALL_TEXT_STYLE_SUBPAGE_CODES.size() == textStyles->count());
}

//---------------------------------------------------------
//   showEvent
//---------------------------------------------------------

void EditStyle::showEvent(QShowEvent* ev)
{
    setValues();
    pageList->setFocus();
    projectSession()->currentNotation()->undoStack()->prepareChanges(muse::TranslatableString("undoableAction", "Edit style"));
    buttonApplyToAllParts->setEnabled(projectSession()->currentNotation()->style()->canApplyToAllParts());

    WidgetStateStore::restoreGeometry(this);
    QWidget::showEvent(ev);
}

//---------------------------------------------------------
//   hideEvent
//---------------------------------------------------------

void EditStyle::hideEvent(QHideEvent* ev)
{
    WidgetStateStore::saveGeometry(this);
    QWidget::hideEvent(ev);
}

//---------------------------------------------------------
//   changeEvent
//---------------------------------------------------------

void EditStyle::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
}

//---------------------------------------------------------
//   retranslate
///   NOTE: keep in sync with constructor.
//---------------------------------------------------------

/*!
 * Updates all translatable labels and combo texts in the Notes page color section.
 * Called from @c retranslate() on UI language change; also reapplies swatch descriptions via @c m_syncNoteColorUi.
 */
void EditStyle::retranslateNoteColorSection()
{
    if (!m_noteColorGroup) {
        return;
    }

    m_noteColorGroup->setTitle(muse::qtrc("notation/editstyle", "Color"));
    m_noteColorPresetLabel->setText(muse::qtrc("notation/editstyle", "Preset:"));
    m_noteColorSchemeLabel->setText(muse::qtrc("notation/editstyle", "Coloring scheme:"));
    m_noteColorSwatchColorLabel->setText(muse::qtrc("notation/editstyle", "Color:"));

    m_noteColorPresetCombo->setItemText(0, muse::qtrc("notation/editstyle", "Default"));
    m_noteColorPresetCombo->setItemText(1, muse::qtrc("notation/editstyle", "Boomwhackers"));
    m_noteColorPresetCombo->setItemText(2, muse::qtrc("notation/editstyle", "Figurenotes (stage 3)"));
    m_noteColorPresetCombo->setItemText(3, muse::qtrc("notation/editstyle", "Custom"));

    m_noteColorSchemeCombo->setItemText(0, muse::qtrc("notation/editstyle", "One color"));
    m_noteColorSchemeCombo->setItemText(1, muse::qtrc("notation/editstyle", "Absolute pitch (simple)"));
    m_noteColorSchemeCombo->setItemText(2, muse::qtrc("notation/editstyle", "Absolute pitch (chromatic)"));
    m_noteColorSchemeCombo->setItemText(3, muse::qtrc("notation/editstyle", "Moveable do (simple)"));
    m_noteColorSchemeCombo->setItemText(4, muse::qtrc("notation/editstyle", "Moveable do (chromatic)"));

    m_noteColorApplyToGroupBox->setTitle(muse::qtrc("notation/editstyle", "Apply color to:"));
    m_noteColorCbAccidental->setText(muse::qtrc("notation/editstyle", "Accidentals"));
    m_noteColorCbStem->setText(muse::qtrc("notation/editstyle", "Stems"));
    m_noteColorCbArticulation->setText(muse::qtrc("notation/editstyle", "Articulations"));
    m_noteColorCbDot->setText(muse::qtrc("notation/editstyle", "Augmentation dots"));
    m_noteColorCbBeam->setText(muse::qtrc("notation/editstyle", "Beams"));
    m_noteColorCbFlag->setText(muse::qtrc("notation/editstyle", "Flags"));

    m_noteColorPitchGroupBox->setTitle(muse::qtrc("notation/editstyle", "Color notes on transposing instruments based on:"));
    m_noteColorRbWritten->setText(muse::qtrc("notation/editstyle", "Written pitch"));
    m_noteColorRbConcert->setText(muse::qtrc("notation/editstyle", "Concert pitch"));
    m_noteColorResetBtn->setText(muse::qtrc("notation/editstyle", "Reset all color settings"));

    if (m_syncNoteColorUi) {
        m_syncNoteColorUi();
    }
}

void EditStyle::retranslate()
{
    retranslateUi(this);

    buttonApplyToAllParts->setText(muse::qtrc("notation/editstyle", "Apply to all parts"));

    retranslateNoteColorSection();

    for (const LineStyleSelect* lineStyleSelect : m_lineStyleSelects) {
        int idx = 0;
        for (const muse::TranslatableString& lineStyle : lineStyles) {
            lineStyleSelect->lineStyleComboBox->setItemText(idx, lineStyle.qTranslated());
            ++idx;
        }
    }

    for (QComboBox* cb : verticalPlacementComboBoxes) {
        cb->setItemText(0, muse::qtrc("notation/editstyle", "Above"));
        cb->setItemText(1, muse::qtrc("notation/editstyle", "Below"));
    }

    tupletNumberType->setItemText(0, muse::qtrc("notation/editstyle", "Number"));
    tupletNumberType->setItemText(1, muse::qtrc("notation/editstyle", "Ratio"));
    tupletNumberType->setItemText(2, muse::qtrc("notation/editstyle", "None", "no tuplet number type"));

    tupletBracketType->setItemText(0, muse::qtrc("notation/editstyle", "Automatic"));
    tupletBracketType->setItemText(1, muse::qtrc("notation/editstyle", "Bracket"));
    tupletBracketType->setItemText(2, muse::qtrc("notation/editstyle", "None", "no tuplet bracket type"));

    // voicingSelectWidget->interpretBox->setItemText(0, muse::qtrc("notation/editstyle", "Jazz"));
    // voicingSelectWidget->interpretBox->setItemText(1, muse::qtrc("notation/editstyle", "Literal"));

    // voicingSelectWidget->voicingBox->setItemText(0, muse::qtrc("notation/editstyle", "Automatic"));
    // voicingSelectWidget->voicingBox->setItemText(1, muse::qtrc("notation/editstyle", "Root only"));
    // voicingSelectWidget->voicingBox->setItemText(2, muse::qtrc("notation/editstyle", "Close"));
    // voicingSelectWidget->voicingBox->setItemText(3, muse::qtrc("notation/editstyle", "Drop two"));
    // voicingSelectWidget->voicingBox->setItemText(4, muse::qtrc("notation/editstyle", "Six note"));
    // voicingSelectWidget->voicingBox->setItemText(5, muse::qtrc("notation/editstyle", "Four note"));
    // voicingSelectWidget->voicingBox->setItemText(6, muse::qtrc("notation/editstyle", "Three note"));

    // voicingSelectWidget->durationBox->setItemText(0, muse::qtrc("notation/editstyle", "Until next chord symbol"));
    // voicingSelectWidget->durationBox->setItemText(1, muse::qtrc("notation/editstyle", "Until end of measure"));
    // voicingSelectWidget->durationBox->setItemText(2, muse::qtrc("notation/editstyle", "Chord/rest duration"));

    setHeaderFooterMacroInfoText();

    Score* score = projectSession()->currentNotation()->elements()->msScore();

    int idx = 0;
    for (TextStyleType textStyleType : allTextStyles()) {
        textStyles->item(idx)->setText(score->getTextStyleUserName(textStyleType).qTranslated());
        ++idx;
    }

    textStyleFrameType->setItemText(0, muse::qtrc("notation/editstyle", "None", "no frame for text"));
    textStyleFrameType->setItemText(1, muse::qtrc("notation/editstyle", "Rectangle"));
    textStyleFrameType->setItemText(2, muse::qtrc("notation/editstyle", "Circle"));
}

//---------------------------------------------------------
//   setHeaderFooterMacroInfoText
//---------------------------------------------------------

void EditStyle::setHeaderFooterMacroInfoText()
{
    using namespace Qt::Literals::StringLiterals;

    // keep in sync with implementation in Page::replaceTextMacros (page.cpp)
    // jumping thru hoops here to make the job of translators easier, yet have a nice display
    QString toolTipHeaderFooter
        = "<html><head></head><body><p><b>"_L1
          % muse::qtrc("notation/editstyle", "Using variables in the header/footer")
          % "</b><br/>"_L1
          % muse::qtrc("notation/editstyle",
                       "Type these special character combinations in the fields above to reference document data in the header/footer.")
          % "<br/></p><table><tr><td>$p</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Page number, except on first page")
          % "</i></td></tr><tr><td>$N</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Page number, if there is more than one page")
          % "</i></td></tr><tr><td>$P</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Page number, on all pages")
          % "</i></td></tr><tr><td>$n</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Number of pages")
          % "</i></td></tr><tr><td>$f</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "File name")
          % "</i></td></tr><tr><td>$F</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "File path+name")
          % "</i></td></tr><tr><td>$i</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Part name, except on first page")
          % "</i></td></tr><tr><td>$I</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Part name, on all pages")
          % "</i></td></tr><tr><td>$d</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Current date")
          % "</i></td></tr><tr><td>$D</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Creation date")
          % "</i></td></tr><tr><td>$m</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Last modification time")
          % "</i></td></tr><tr><td>$M</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Last modification date")
          % "</i></td></tr><tr><td>$C</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Copyright, on first page only")
          % "</i></td></tr><tr><td>$c</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "Copyright, on all pages")
          % "</i></td></tr><tr><td>$v</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "MuseScore Studio version this score was last saved with")
          % "</i></td></tr><tr><td>$r</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "MuseScore Studio revision this score was last saved with")
          % "</i></td></tr><tr><td>$$</td><td width=\"12\"/><td><i>"_L1
          % muse::qtrc("notation/editstyle", "The $ sign itself")
          % "</i></td></tr></table><p>"_L1
          % muse::qtrc("notation/editstyle", "<b>Metadata tags and current values</b> (configured in <b>File > Project properties…</b>)")
          % "<br>"_L1
          % muse::qtrc("notation/editstyle",
                       "Type $:tag: into a field above, replacing the word ‘tag’ with one of the labels below. Its associated metadata will be shown on your score.")
          % "<br/></p><table>"_L1;

    // show all tags for current score/part
    Score* score = projectSession()->currentNotation()->elements()->msScore();
    if (!score->isMaster()) {
        for (const auto& tag : score->masterScore()->metaTags()) {
            toolTipHeaderFooter += "<tr><td>%1</td><td width=\"12\"/><td><i>%2</i></td></tr>"_L1
                                   .arg(tag.first, tag.second.empty() ? u"-"_s : tag.second.toQString());
        }
    }
    for (const auto& tag : score->metaTags()) {
        toolTipHeaderFooter += "<tr><td>%1</td><td width=\"12\"/><td><i>%2</i></td></tr>"_L1
                               .arg(tag.first, tag.second.empty() ? u"-"_s : tag.second.toQString());
    }

    toolTipHeaderFooter += "</table></body></html>"_L1;

    headerFooterMacroInfo->setText(toolTipHeaderFooter);
}

//---------------------------------------------------------
//   adjustPagesStackSize
//---------------------------------------------------------

/*!
 * Sets @c pageStack minimum size to the current page's @c sizeHint() so the dialog does not leave excess
 * blank space when switching tabs. For tall pages (e.g. Notes with the Color section), a short minimum
 * height makes the inner @c QScrollArea on @c PageNotes provide vertical scrolling instead of growing the dialog.
 */
void EditStyle::adjustPagesStackSize(int currentPageIndex)
{
    QSize preferredSize = pageStack->widget(currentPageIndex)->sizeHint();
    pageStack->setMinimumSize(preferredSize);

    connect(pageStack, &QStackedWidget::currentChanged, this, [this](int currentIndex) {
        QWidget* currentPage = pageStack->widget(currentIndex);
        if (!currentPage) {
            return;
        }
        pageStack->setMinimumSize(currentPage->sizeHint());
    });
}

EditStyle::WidgetAndView EditStyle::createQmlWidget(QWidget* parent, const QUrl& source)
{
    QQuickView* view = new QQuickView(uiEngine()->qmlEngine(), nullptr);
    view->setResizeMode(QQuickView::SizeRootObjectToView);

    connect(view, &QQuickView::statusChanged, view, [source, view](QQuickView::Status status) {
        if (status == QQuickView::Error) {
            LOGE() << "Errors while loading QML file from " << source << ":";

            for (const QQmlError& error : view->errors()) {
                LOGE() << error.toString();
            }
        }
    });

    connect(view, &QQuickView::sceneGraphError, view, [source](QQuickWindow::SceneGraphError error, const QString& message) {
        LOGE() << "Scene graph error in QML file from " << source << ": [" << error << "] " << message;
    });

    QString bgColorStr = uiConfiguration()->currentTheme().values.value(muse::ui::BACKGROUND_PRIMARY_COLOR).toString();
    view->setColor(QColor(bgColorStr));

    view->setSource(source);

    QWidget* container = QWidget::createWindowContainer(view, parent);
    container->setMinimumSize(view->rootObject()->implicitWidth(), view->rootObject()->implicitHeight());
    container->setFocusPolicy(Qt::TabFocus);

    return { container, view };
}

QString EditStyle::currentPageCode() const
{
    return m_currentPageCode;
}

QString EditStyle::currentSubPageCode() const
{
    return m_currentSubPageCode;
}

void EditStyle::setCurrentPageCode(const QString& code)
{
    if (m_currentPageCode == code) {
        return;
    }

    int index = ALL_PAGE_CODES.indexOf(code);
    IF_ASSERT_FAILED(index >= 0) {
        return;
    }

    pageList->setCurrentRow(index);

    m_currentPageCode = code;
    emit currentPageChanged();
}

void EditStyle::setCurrentSubPageCode(const QString& code)
{
    if (m_currentSubPageCode == code) {
        return;
    }

    IF_ASSERT_FAILED(m_currentPageCode == "text-styles") {
        return;
    }

    int index = ALL_TEXT_STYLE_SUBPAGE_CODES.indexOf(code);
    IF_ASSERT_FAILED(index >= 0) {
        return;
    }

    textStyles->setCurrentRow(index);

    m_currentSubPageCode = code;
    emit currentSubPageChanged();
}

void EditStyle::goToTextStylePage(const QString& code)
{
    int index = ALL_PAGE_CODES.indexOf("text-styles");

    int subIndex = ALL_TEXT_STYLE_SUBPAGE_CODES.indexOf(code);
    IF_ASSERT_FAILED(index >= 0) {
        return;
    }

    pageList->setCurrentRow(index);
    m_currentPageCode = "text-styles";

    textStyles->setCurrentRow(subIndex);
    m_currentSubPageCode = code;

    emit currentPageChanged();
    emit currentSubPageChanged();
}

void EditStyle::goToTextStylePage(int index)
{
    pageList->setCurrentRow(ALL_PAGE_CODES.indexOf("text-styles"));
    m_currentPageCode = "text-styles";

    textStyles->setCurrentRow(index);
    m_currentSubPageCode = ALL_TEXT_STYLE_SUBPAGE_CODES[index];

    emit currentPageChanged();
    emit currentSubPageChanged();
}

//---------------------------------------------------------
//   keyPressEvent
//---------------------------------------------------------

void EditStyle::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return) {
        return;
    }
    QDialog::keyPressEvent(event);
}

//---------------------------------------------------------
//   buttonClicked
//---------------------------------------------------------

void EditStyle::buttonClicked(QAbstractButton* b)
{
    switch (buttonBox->standardButton(b)) {
    case QDialogButtonBox::Ok:
        accept();
        break;
    case QDialogButtonBox::Cancel:
        reject();
        break;
    default:
        if (b == buttonApplyToAllParts) {
            projectSession()->currentNotation()->style()->applyToAllParts();
        }
        break;
    }
}

//---------------------------------------------------------
//   accept
//---------------------------------------------------------

void EditStyle::accept()
{
    projectSession()->currentNotation()->undoStack()->commitChanges();
    projectSession()->currentNotation()->style()->styleChanged().notify();

    QDialog::accept();
}

//---------------------------------------------------------
//   reject
//---------------------------------------------------------

void EditStyle::reject()
{
    projectSession()->currentNotation()->undoStack()->rollbackChanges();
    projectSession()->currentNotation()->style()->styleChanged().notify();

    QDialog::reject();
}

//---------------------------------------------------------
//   On comboFBFont currentIndex changed
//---------------------------------------------------------

void EditStyle::on_comboFBFont_currentIndexChanged(int index)
{
    qreal size, lineHeight;

    if (FiguredBass::fontData(index, 0, 0, &size, &lineHeight)) {
        doubleSpinFBSize->setValue(size);
        spinFBLineHeight->setValue(static_cast<int>(lineHeight * 100.0));
    }
}

//---------------------------------------------------------
//    On buttonTogglePagelist clicked
//---------------------------------------------------------

void EditStyle::on_buttonTogglePagelist_clicked()
{
    bool isVis = !pageList->isVisible();   // toggle it

    pageList->setVisible(isVis);
    WidgetUtils::setWidgetIcon(buttonTogglePagelist, isVis ? IconCode::Code::ARROW_RIGHT : IconCode::Code::ARROW_LEFT);
}

//---------------------------------------------------------
//    On resetStylesButton clicked
//---------------------------------------------------------

void EditStyle::on_resetStylesButton_clicked()
{
    StyleIdSet dontResetTheseStyles {
        Sid::pageWidth,
        Sid::pageHeight,
        Sid::pagePrintableWidth,
        Sid::pageEvenTopMargin,
        Sid::pageEvenBottomMargin,
        Sid::pageEvenLeftMargin,
        Sid::pageOddTopMargin,
        Sid::pageOddBottomMargin,
        Sid::pageOddLeftMargin,
        Sid::pageTwosided,
        Sid::spatium,
        Sid::concertPitch,
        Sid::createMultiMeasureRests
    };

    projectSession()->currentNotation()->style()->resetAllStyleValues(dontResetTheseStyles);
    setValues();
}

//---------------------------------------------------------
//    On pageRowSelectionChanged
//---------------------------------------------------------

void EditStyle::on_pageRowSelectionChanged()
{
    IF_ASSERT_FAILED(projectSession()->currentNotation()) {
        return;
    }
    projectSession()->currentNotation()->viewState()->setStyleDialogLastPageIndex(pageList->currentRow());
}

//---------------------------------------------------------
//   unhandledType
//---------------------------------------------------------

/*!
 * Fails an assertion in debug builds when @p sw.widget cannot be read for its style type.
 */
void EditStyle::unhandledType(const StyleWidget sw)
{
    P_TYPE type = MStyle::valueType(sw.idx);
    ASSERT_X(QString::asprintf("%d <%s>: widget: %s\n", int(type), MStyle::valueName(sw.idx),
                               sw.widget->metaObject()->className()));
}

/*!
 * @return True if the style's boolean is edited with a two-button @c QButtonGroup
 *         (value read/written via @c QButtonGroup::checkedId), not a single @c QCheckBox.
 */
bool EditStyle::isBoolStyleRepresentedByButtonGroup(StyleId id)
{
    switch (id) {
    case StyleId::articulationKeepTogether:
    case StyleId::trillAlwaysShowCueNote:
    case StyleId::genClef:
    case StyleId::genKeysig:
    case StyleId::singleMeasureMMRestUseNormalRest:
    case StyleId::mmRestConstantWidth:
    case StyleId::angleHangingSlursAwayFromStaff:
    case StyleId::dividerLeftAlignToSystemBarline:
    case StyleId::dividerRightAlignToSystemBarline:
    case StyleId::colorNotesByConcertPitch:
        return true;
    default:
        return false;
    }
}

//---------------------------------------------------------
//   getValue
//    return current gui value
//---------------------------------------------------------

PropertyValue EditStyle::getValue(StyleId idx)
{
    const StyleWidget& sw = styleWidget(idx);
    P_TYPE type = MStyle::valueType(idx);
    switch (type) {
    case P_TYPE::SPATIUM: {
        QDoubleSpinBox* sb = qobject_cast<QDoubleSpinBox*>(sw.widget);
        if (idx == StyleId::mmRestNumberPos) {
            // Displayed: positive = up, negative = down
            // Internal:  negative = up, positive = down
            return Spatium(OffsetUtils::flipSign(sb->value()));
        }
        return Spatium(sb->value() * (sw.showPercent ? 0.01 : 1.0));
    } break;
    case P_TYPE::REAL: {
        QVariant v = sw.widget->property("value");
        if (!v.isValid()) {
            unhandledType(sw);
            return PropertyValue();
        }
        qreal value = v.toReal();
        if (sw.showPercent) {
            value = value * 0.01;
        }
        if (idx == StyleId::figuredBassYOffset) {
            // Displayed: positive = up, negative = down
            // Internal:  negative = up, positive = down
            value = OffsetUtils::flipSign(value);
        }
        return value;
    } break;
    case P_TYPE::BOOL: {
        QVariant v;
        if (sw.idx == StyleId::harmonyVoiceLiteral) { // special case for bool represented by a two-item combobox
            QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
            v = cb->currentIndex();
        } else if (isBoolStyleRepresentedByButtonGroup(idx)) { // special case for bool represented by a two-item buttonGroup
            QButtonGroup* bg = qobject_cast<QButtonGroup*>(sw.widget);
            v = bool(bg->checkedId());
        } else if (sw.idx == StyleId::lyricsDashForce || sw.idx == StyleId::lyricsMelismaForce) { // special case where UI is presented with opposite wording
            v = sw.widget->property("checked");
            return !v.toBool();
        } else {
            v = sw.widget->property("checked");
            if (!v.isValid()) {
                unhandledType(sw);
                return PropertyValue();
            }
        }
        return v.toBool();
    } break;
    case P_TYPE::PLACEMENT_H:
    case P_TYPE::PLACEMENT_V:
    case P_TYPE::DIRECTION_H:
    case P_TYPE::ORIENTATION:
    case P_TYPE::LINE_TYPE:
    case P_TYPE::TIMESIG_PLACEMENT:
    case P_TYPE::TIMESIG_STYLE:
    case P_TYPE::TIMESIG_MARGIN:
    case P_TYPE::INT: {
        if (sw.idx == StyleId::lyricsStackingOrder) { // special case for enum represented by a checkbox
            return int(sw.widget->property("checked").toBool()
                       ? LyricsStackingOrder::LYRICS_AFTER_PEDALS
                       : LyricsStackingOrder::LYRICS_BEFORE_DYNAMICS);
        } else if (qobject_cast<QComboBox*>(sw.widget)) {
            QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
            return cb->currentData().toInt();
        } else if (qobject_cast<QSpinBox*>(sw.widget)) {
            return qobject_cast<QSpinBox*>(sw.widget)->value() / (sw.showPercent ? 100 : 1);
        } else if (qobject_cast<QButtonGroup*>(sw.widget)) {
            QButtonGroup* bg = qobject_cast<QButtonGroup*>(sw.widget);
            return bg->checkedId();
        } else if (FontStyleSelect* fontStyle = qobject_cast<FontStyleSelect*>(sw.widget)) {
            return int(fontStyle->fontStyle());
        } else {
            ASSERT_X("unhandled int");
        }
    } break;
    case P_TYPE::STRING: {
        if (qobject_cast<QFontComboBox*>(sw.widget)) {
            return static_cast<QFontComboBox*>(sw.widget)->currentFont().family();
        }
        if (qobject_cast<QComboBox*>(sw.widget)) {
            QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
            return cb->currentData().toString();
        }
        if (qobject_cast<QTextEdit*>(sw.widget)) {
            QTextEdit* te = qobject_cast<QTextEdit*>(sw.widget);
            return te->toPlainText();
        }
    } break;
    case P_TYPE::POINT: {
        // Displayed: positive = up, negative = down
        // Internal:  negative = up, positive = down
        if (idx == StyleId::lyricsPosAbove || idx == StyleId::lyricsPosBelow) {
            QDoubleSpinBox* dsb = qobject_cast<QDoubleSpinBox*>(sw.widget);
            return PointF(0.0, OffsetUtils::flipSign(dsb->value()));
        }
        if (OffsetSelect* cb = qobject_cast<OffsetSelect*>(sw.widget)) {
            return OffsetUtils::flipYSign(cb->offset());
        } else {
            ASSERT_X("unhandled muse::PointF");
        }
    } break;
    case P_TYPE::DIRECTION_V: {
        QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
        if (cb) {
            return DirectionV(cb->currentIndex());
        } else {
            ASSERT_X("unhandled Direction");
        }
    } break;
    case P_TYPE::ALIGN: {
        AlignSelect* as = qobject_cast<AlignSelect*>(sw.widget);
        return as->align();
    } break;
    case P_TYPE::TIE_PLACEMENT: {
        QButtonGroup* bg = qobject_cast<QButtonGroup*>(sw.widget);
        return TiePlacement(bg->checkedId());
    } break;
    case P_TYPE::COLOR: {
        if (Awl::ColorLabel* cl = qobject_cast<Awl::ColorLabel*>(sw.widget)) {
            return Color::fromQColor(cl->color());
        }
        unhandledType(sw);
        return PropertyValue();
    } break;
    default: {
        ASSERT_X(QString::asprintf("EditStyle::getValue: unhandled type <%d>", static_cast<int>(type)));
    } break;
    }

    return PropertyValue();
}

//---------------------------------------------------------
//   setValues
//---------------------------------------------------------

/*!
 * Fills every @c styleWidgets control from @c styleValue() / defaults, then unblocks signals and refreshes note-color UI.
 */
void EditStyle::setValues()
{
    for (const StyleWidget& sw : styleWidgets) {
        if (sw.widget) {
            sw.widget->blockSignals(true);
        }
        // Displayed: positive = up, negative = down
        // Internal:  negative = up, positive = down
        PropertyValue val = sw.idx == StyleId::lyricsPosAbove || sw.idx == StyleId::lyricsPosBelow
                            ? Spatium(OffsetUtils::flipSign(styleValue(sw.idx).value<PointF>().y()))
                            : sw.idx == StyleId::mmRestNumberPos
                            ? Spatium(OffsetUtils::flipSign(styleValue(sw.idx).value<Spatium>().val()))
                            : styleValue(sw.idx);
        if (sw.reset) {
            sw.reset->setEnabled(!hasDefaultStyleValue(sw.idx));
        }

        switch (val.type()) {
        case P_TYPE::SPATIUM: {
            qreal value = val.value<Spatium>().val();
            if (sw.showPercent) {
                qobject_cast<QSpinBox*>(sw.widget)->setValue(int(value * 100.0));
            } else {
                sw.widget->setProperty("value", value);
            }
        } break;
        case P_TYPE::REAL: {
            qreal value = val.toReal();
            if (sw.showPercent) {
                value = value * 100;
            }
            if (sw.idx == StyleId::figuredBassYOffset) {
                // Displayed: positive = up, negative = down
                // Internal:  negative = up, positive = down
                value = OffsetUtils::flipSign(value);
            }
            if (!sw.widget->setProperty("value", value)) {
                unhandledType(sw);
            }
        } break;
        case P_TYPE::BOOL: {
            bool value = val.toBool();
            if (sw.idx == StyleId::harmonyVoiceLiteral) { // special case for bool represented by a two-item combobox
                // voicingSelectWidget->interpretBox->setCurrentIndex(value);
            } else if (isBoolStyleRepresentedByButtonGroup(sw.idx)) { // special case for bool represented by a two-item buttonGroup
                qobject_cast<QButtonGroup*>(sw.widget)->button(1)->setChecked(value);
                qobject_cast<QButtonGroup*>(sw.widget)->button(0)->setChecked(!value);
            } else if (sw.idx == StyleId::lyricsDashForce || sw.idx == StyleId::lyricsMelismaForce) { // special case where UI is presented with opposite wording
                sw.widget->setProperty("checked", !value);
            } else {
                if (!sw.widget->setProperty("checked", value)) {
                    unhandledType(sw);
                }
            }
        } break;
        case P_TYPE::PLACEMENT_H:
        case P_TYPE::PLACEMENT_V:
        case P_TYPE::DIRECTION_H:
        case P_TYPE::ORIENTATION:
        case P_TYPE::BARLINE_TYPE:
        case P_TYPE::LINE_TYPE:
        case P_TYPE::HOOK_TYPE:
        case P_TYPE::DYNAMIC_TYPE:
        case P_TYPE::ACCIDENTAL_ROLE:
        case P_TYPE::TIE_PLACEMENT:
        case P_TYPE::TIMESIG_PLACEMENT:
        case P_TYPE::TIMESIG_STYLE:
        case P_TYPE::TIMESIG_MARGIN:
        case P_TYPE::INT: {
            int value = val.toInt();
            if (sw.idx == StyleId::lyricsStackingOrder) { // special case for enum represented by a checkbox
                sw.widget->setProperty("checked", value == int(LyricsStackingOrder::LYRICS_AFTER_PEDALS));
            } else if (qobject_cast<QComboBox*>(sw.widget)) {
                QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
                cb->setCurrentIndex(cb->findData(value));
            } else if (qobject_cast<QSpinBox*>(sw.widget)) {
                qobject_cast<QSpinBox*>(sw.widget)->setValue(value * (sw.showPercent ? 100 : 1));
            } else if (qobject_cast<QButtonGroup*>(sw.widget)) {
                QButtonGroup* bg = qobject_cast<QButtonGroup*>(sw.widget);
                for (auto a : bg->buttons()) {
                    if (bg->id(a) == val.toInt()) {
                        a->setChecked(true);
                        break;
                    }
                }
            } else if (FontStyleSelect* fontStyle = qobject_cast<FontStyleSelect*>(sw.widget)) {
                fontStyle->setFontStyle(FontStyle(value));
            } else {
                unhandledType(sw);
            }
        } break;
        case P_TYPE::STRING: {
            QString value = val.value<String>();
            if (qobject_cast<QFontComboBox*>(sw.widget)) {
                static_cast<QFontComboBox*>(sw.widget)->setCurrentFont(QFont(value));
            } else if (qobject_cast<QComboBox*>(sw.widget)) {
                QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
                for (int i = 0; i < cb->count(); ++i) {
                    if (cb->itemData(i) == value) {
                        cb->setCurrentIndex(i);
                        break;
                    }
                }
            } else if (qobject_cast<QTextEdit*>(sw.widget)) {
                static_cast<QTextEdit*>(sw.widget)->setPlainText(value);
            } else {
                unhandledType(sw);
            }
        } break;
        case P_TYPE::DIRECTION_V: {
            QComboBox* cb = qobject_cast<QComboBox*>(sw.widget);
            if (cb) {
                cb->setCurrentIndex(int(val.value<DirectionV>()));
            } else {
                unhandledType(sw);
            }
        } break;
        case P_TYPE::ALIGN: {
            AlignSelect* as = qobject_cast<AlignSelect*>(sw.widget);
            as->setAlign(val.value<Align>());
        } break;
        case P_TYPE::POINT: {
            OffsetSelect* as = qobject_cast<OffsetSelect*>(sw.widget);
            if (as) {
                // Displayed: positive = up, negative = down
                // Internal:  negative = up, positive = down
                as->setOffset(OffsetUtils::flipYSign(val.value<muse::PointF>()));
            }
        } break;
        case P_TYPE::COLOR: {
            if (Awl::ColorLabel* cl = qobject_cast<Awl::ColorLabel*>(sw.widget)) {
                cl->setColor(val.value<Color>().toQColor());
            } else {
                unhandledType(sw);
            }
        } break;
        default: {
            unhandledType(sw);
        } break;
        }

        if (sw.widget) {
            sw.widget->blockSignals(false);
        }
    }

    textStyleChanged(textStyles->currentRow());

    emit dynamicsAndHairpinPos->currentIndexChanged(dynamicsAndHairpinPos->currentIndex());
    resetDynamicsAndHairpinPos->setEnabled(!dynamicsAndHairpinPosPropertiesHaveDefaultStyleValue());

    //TODO: convert the rest:

    muse::ByteArray ba = styleValue(StyleId::swingUnit).value<String>().toAscii();
    DurationType unit = TConv::fromXml(ba.constChar(), DurationType::V_INVALID);

    if (unit == DurationType::V_EIGHTH) {
        swingEighth->setChecked(true);
        swingBox->setEnabled(true);
    } else if (unit == DurationType::V_16TH) {
        swingSixteenth->setChecked(true);
        swingBox->setEnabled(true);
    } else if (unit == DurationType::V_ZERO) {
        swingOff->setChecked(true);
        swingBox->setEnabled(false);
    }

    // figured bass
    for (int i = 0; i < comboFBFont->count(); i++) {
        if (comboFBFont->itemText(i) == styleValue(StyleId::figuredBassFontFamily).value<String>()) {
            comboFBFont->setCurrentIndex(i);
            break;
        }
    }
    doubleSpinFBSize->setValue(styleValue(StyleId::figuredBassFontSize).toDouble());
    // Displayed: positive = up, negative = down
    // Internal:  negative = up, positive = down
    doubleSpinFBVertPos->setValue(OffsetUtils::flipSign(styleValue(StyleId::figuredBassYOffset).toDouble()));
    spinFBLineHeight->setValue(styleValue(StyleId::figuredBassLineHeight).toDouble() * 100.0);

    QString mfont(styleValue(StyleId::musicalSymbolFont).value<String>());
    QString dynFont(styleValue(StyleId::dynamicsFont).value<String>());
    QString tfont(styleValue(StyleId::musicalTextFont).value<String>());
    int idx = 0;
    for (const auto& i : engravingFonts()->fonts()) {
        if (QString::fromStdString(i->name()).toLower() == mfont.toLower()) {
            musicalSymbolFont->setCurrentIndex(idx);
        }
        if (QString::fromStdString(i->name()).toLower() == dynFont.toLower()) {
            dynamicsFont->setCurrentIndex(idx);
        }
        if ((QString::fromStdString(i->family()) + " Text").toLower() == tfont.toLower()) {
            musicalTextFont->setCurrentIndex(idx);
        }
        ++idx;
    }

    toggleHeaderOddEven(styleValue(StyleId::headerOddEven).toBool());
    toggleFooterOddEven(styleValue(StyleId::footerOddEven).toBool());
    disableVerticalSpread->setChecked(!styleValue(StyleId::enableVerticalSpread).toBool());

    for (const LineStyleSelect* lineStyleSelect : m_lineStyleSelects) {
        lineStyleSelect->update();
    }

    singleMeasureMMRestOption->setEnabled(styleValue(StyleId::minEmptyMeasures).toInt() == 1);
    singleMMRestShowNumber->setEnabled(styleValue(StyleId::singleMeasureMMRestUseNormalRest).toBool());
    mmRestSingleUseHBar->setEnabled(!styleValue(StyleId::oldStyleMultiMeasureRests).toBool());
    mmRestRefDuration->setEnabled(styleValue(StyleId::mmRestConstantWidth).toBool());

    lyricsMaxDashCount->setEnabled(styleValue(StyleId::lyricsLimitDashCount).toBool());
    resetLyricsMaxDashCount->setEnabled(styleValue(StyleId::lyricsLimitDashCount) != defaultStyleValue(StyleId::lyricsLimitDashCount)
                                        || styleValue(StyleId::lyricsMaxDashCount) != defaultStyleValue(StyleId::lyricsMaxDashCount));
    lyricsDashMaxDistance->setEnabled(!styleValue(StyleId::lyricsLimitDashCount).toBool()
                                      || styleValue(StyleId::lyricsMaxDashCount).toInt() > 1);
    resetLyricsDashMaxDistance->setEnabled(lyricsDashMaxDistance->isEnabled() && styleValue(StyleId::lyricsDashMaxDistance)
                                           != defaultStyleValue(StyleId::lyricsDashMaxDistance));

    updateParenthesisIndicatingTiesGroupState();
    updateOversizedNoteheadsState();

    bool textBracketRight = styleValue(StyleId::groupBracketTextAlign).value<DirectionH>() == DirectionH::RIGHT;
    bool vertical = styleValue(StyleId::groupBracketTextOrientation).value<mu::engraving::Orientation>()
                    == mu::engraving::Orientation::VERTICAL;
    groupBracketHangIntoMargin->setEnabled(vertical && !textBracketRight);

    if (m_syncNoteColorUi) {
        QMetaObject::invokeMethod(this, [this]() {
            if (m_syncNoteColorUi) {
                m_syncNoteColorUi();
            }
        }, Qt::QueuedConnection);
    }
}

//---------------------------------------------------------
//   setSwingParams
//---------------------------------------------------------

void EditStyle::setSwingParams(bool checked)
{
    if (!checked) {
        return;
    }
    QString val;
    if (swingOff->isChecked()) {
        val = TConv::toXml(DurationType::V_ZERO).ascii();
        swingBox->setEnabled(false);
    } else if (swingEighth->isChecked()) {
        val = TConv::toXml(DurationType::V_EIGHTH).ascii();
        swingBox->setEnabled(true);
    } else if (swingSixteenth->isChecked()) {
        val = TConv::toXml(DurationType::V_16TH).ascii();
        swingBox->setEnabled(true);
    }

    setStyleQVariantValue(StyleId::swingUnit, val);
}

const PropertyValue& EditStyle::styleValue(StyleId id) const
{
    return projectSession()->currentNotation()->style()->styleValue(id);
}

const PropertyValue& EditStyle::defaultStyleValue(StyleId id) const
{
    return projectSession()->currentNotation()->style()->defaultStyleValue(id);
}

bool EditStyle::hasDefaultStyleValue(StyleId id) const
{
    return defaultStyleValue(id) == styleValue(id);
}

bool EditStyle::dynamicsAndHairpinPosPropertiesHaveDefaultStyleValue() const
{
    return hasDefaultStyleValue(StyleId::dynamicsHairpinsAutoCenterOnGrandStaff)
           && hasDefaultStyleValue(StyleId::dynamicsHairpinsAutoCenterOnVocalStaves)
           && hasDefaultStyleValue(StyleId::dynamicsHairpinsAboveForVocalStaves)
           && hasDefaultStyleValue(StyleId::dynamicsHairpinVoiceBasedPlacement);
}

void EditStyle::setStyleQVariantValue(StyleId id, const QVariant& value)
{
    setStyleValue(id, PropertyValue::fromQVariant(value, MStyle::valueType(id)));
}

void EditStyle::setStyleValue(StyleId id, const PropertyValue& value)
{
    projectSession()->currentNotation()->style()->setStyleValue(id, value);
}

//---------------------------------------------------------
//   concertPitchToggled
//---------------------------------------------------------

void EditStyle::concertPitchToggled(bool checked)
{
    setStyleValue(StyleId::concertPitch, checked);
}

//---------------------------------------------------------
//   toggleHeaderOddEven
//---------------------------------------------------------

void EditStyle::toggleHeaderOddEven(bool checked)
{
    if (!showHeader->isChecked()) {
        return;
    }
    labelEvenHeader->setEnabled(checked);
    evenHeaderL->setEnabled(checked);
    evenHeaderC->setEnabled(checked);
    evenHeaderR->setEnabled(checked);
    static QString odd  = labelOddHeader->text();    // save on 1st round
    static QString even = labelEvenHeader->text();   // save on 1st round
    if (checked) {
        labelOddHeader->setText(odd);     // restore
    } else {
        labelOddHeader->setText(odd + "\n" + even);     // replace
    }
    return;
}

//---------------------------------------------------------
//   enableStyleWidget
//---------------------------------------------------------

void EditStyle::enableStyleWidget(const StyleId idx, bool enable)
{
    const StyleWidget& sw { styleWidget(idx) };
    static_cast<QWidget*>(sw.widget)->setEnabled(enable);
    if (sw.reset) {
        sw.reset->setEnabled(enable && !hasDefaultStyleValue(idx));
    }
}

//---------------------------------------------------------
//   enableVerticalSpreadClicked
//---------------------------------------------------------

void EditStyle::enableVerticalSpreadClicked(bool checked)
{
    if (checked) {
        setStyleValue(StyleId::enableVerticalSpread, true);
        disableVerticalSpread->setChecked(false);
    } else {
        if (!disableVerticalSpread->isChecked()) {
            setStyleValue(StyleId::enableVerticalSpread, true);
            enableVerticalSpread->setChecked(true);
        }
    }
}

//---------------------------------------------------------
//   disableVerticalSpreadClicked
//---------------------------------------------------------

void EditStyle::disableVerticalSpreadClicked(bool checked)
{
    if (checked) {
        setStyleValue(StyleId::enableVerticalSpread, false);
        enableVerticalSpread->setChecked(false);
    } else {
        if (!enableVerticalSpread->isChecked()) {
            setStyleValue(StyleId::enableVerticalSpread, false);
            disableVerticalSpread->setChecked(true);
        }
    }
}

//---------------------------------------------------------
//   toggleFooterOddEven
//---------------------------------------------------------

void EditStyle::toggleFooterOddEven(bool checked)
{
    if (!showFooter->isChecked()) {
        return;
    }
    labelEvenFooter->setEnabled(checked);
    evenFooterL->setEnabled(checked);
    evenFooterC->setEnabled(checked);
    evenFooterR->setEnabled(checked);
    static QString odd  = labelOddFooter->text();    // save on 1st round
    static QString even = labelEvenFooter->text();   // save on 1st round
    if (checked) {
        labelOddFooter->setText(odd);     // restore
    } else {
        labelOddFooter->setText(odd + "\n" + even);     // replace
    }
    return;
}

//---------------------------------------------------------
//   lyricsDashMin/MaxLengthValueChanged
///   Ensure lyricsDashMinLength <= lyricsDashMaxLength
//---------------------------------------------------------

void EditStyle::lyricsDashMaxLengthValueChanged(double val)
{
    double otherVal = lyricsDashMinLength->value();
    if (otherVal > val) {
        lyricsDashMaxLength->setValue(otherVal);
    }
}

void EditStyle::lyricsDashMinLengthValueChanged(double val)
{
    double otherVal = lyricsDashMaxLength->value();
    if (otherVal < val) {
        lyricsDashMinLength->setValue(otherVal);
    }
}

//---------------------------------------------------------
//   systemMin/MaxDistanceValueChanged
///   Ensure minSystemDistance <= maxSystemDistance
//---------------------------------------------------------

void EditStyle::systemMaxDistanceValueChanged(double val)
{
    double otherVal = minSystemDistance->value();
    if (otherVal > val) {
        maxSystemDistance->setValue(otherVal);
    }
}

void EditStyle::systemMinDistanceValueChanged(double val)
{
    double otherVal = maxSystemDistance->value();
    if (otherVal < val) {
        minSystemDistance->setValue(otherVal);
    }
}

//---------------------------------------------------------
//   styleWidget
//---------------------------------------------------------

const EditStyle::StyleWidget& EditStyle::styleWidget(StyleId idx) const
{
    for (const StyleWidget& sw : styleWidgets) {
        if (sw.idx == idx) {
            return sw;
        }
    }
    UNREACHABLE;
    static EditStyle::StyleWidget dummy;
    return dummy;
}

//---------------------------------------------------------
//   valueChanged
//---------------------------------------------------------

void EditStyle::valueChanged(int i)
{
    StyleId idx       = (StyleId)i;
    PropertyValue val  = getValue(idx);
    bool setValue = false;
    if (idx == StyleId::musicalSymbolFont) {
        bool overrideDynamicsFont = getValue(StyleId::dynamicsOverrideFont).toBool();
        if (!overrideDynamicsFont) {
            setStyleValue(StyleId::dynamicsFont, val); // Match dynamics font
        }
        IEngravingFontPtr scoreFont = engravingFonts()->fontByName(val.value<String>().toStdString());
        if (optimizeStyleCheckbox->isChecked()) {
            if (scoreFont) {
                for (auto j : scoreFont->engravingDefaults()) {
                    setStyleValue(j.first, j.second);
                }
            }
            setValue = true;
        }
    }

    setStyleValue(idx, val);
    if (idx == StyleId::musicalSymbolFont) {
        updateOversizedNoteheadsState();
    }
    if (setValue) {
        setValues();
    }
    const StyleWidget& sw = styleWidget(idx);
    if (sw.reset) {
        sw.reset->setEnabled(!hasDefaultStyleValue(idx));
    }

    if (idx == StyleId::dynamicsHairpinVoiceBasedPlacement || idx == StyleId::dynamicsHairpinsAutoCenterOnGrandStaff
        || idx == StyleId::dynamicsHairpinsAutoCenterOnVocalStaves || idx == StyleId::dynamicsHairpinsAboveForVocalStaves) {
        resetDynamicsAndHairpinPos->setEnabled(!dynamicsAndHairpinPosPropertiesHaveDefaultStyleValue());
    }

    if (idx == StyleId::minEmptyMeasures) {
        singleMeasureMMRestOption->setEnabled(styleValue(StyleId::minEmptyMeasures).toInt() == 1);
    }
    if (idx == StyleId::singleMeasureMMRestUseNormalRest) {
        singleMMRestShowNumber->setEnabled(styleValue(StyleId::singleMeasureMMRestUseNormalRest).toBool());
    }
    if (idx == StyleId::mmRestConstantWidth) {
        mmRestRefDuration->setEnabled(styleValue(StyleId::mmRestConstantWidth).toBool());
    }
    if (idx == StyleId::oldStyleMultiMeasureRests) {
        bool useOldStyle = styleValue(StyleId::oldStyleMultiMeasureRests).toBool();
        if (useOldStyle && !styleValue(StyleId::singleMeasureMMRestUseNormalRest).toBool()) {
            setStyleValue(StyleId::singleMeasureMMRestUseNormalRest, true);
            setValues();
        }
        mmRestSingleUseHBar->setEnabled(!useOldStyle);
    }

    if (idx == StyleId::lyricsLimitDashCount || idx == StyleId::lyricsMaxDashCount) {
        lyricsMaxDashCount->setEnabled(styleValue(StyleId::lyricsLimitDashCount).toBool());
        resetLyricsMaxDashCount->setEnabled(styleValue(StyleId::lyricsLimitDashCount) != defaultStyleValue(StyleId::lyricsLimitDashCount)
                                            || styleValue(StyleId::lyricsMaxDashCount) != defaultStyleValue(StyleId::lyricsMaxDashCount));
        lyricsDashMaxDistance->setEnabled(!styleValue(StyleId::lyricsLimitDashCount).toBool()
                                          || styleValue(StyleId::lyricsMaxDashCount).toInt() > 1);
        resetLyricsDashMaxDistance->setEnabled(lyricsDashMaxDistance->isEnabled() && styleValue(StyleId::lyricsDashMaxDistance)
                                               != defaultStyleValue(StyleId::lyricsDashMaxDistance));
    }
}

//---------------------------------------------------------
//   resetStyleValue
//---------------------------------------------------------

void EditStyle::resetStyleValue(int i)
{
    StyleId idx = (StyleId)i;

    setStyleValue(idx, defaultStyleValue(idx));
    if (idx == StyleId::dynamicsHairpinVoiceBasedPlacement) {
        for (StyleId id : { StyleId::dynamicsHairpinsAutoCenterOnGrandStaff,
                            StyleId::dynamicsHairpinsAutoCenterOnVocalStaves,
                            StyleId::dynamicsHairpinsAboveForVocalStaves }) {
            setStyleValue(id, defaultStyleValue(id));
        }
    }
    setValues();
}

//---------------------------------------------------------
//   textStyleChanged
//---------------------------------------------------------

void EditStyle::textStyleChanged(int row)
{
    TextStyleType tid = TextStyleType(textStyles->item(row)->data(Qt::UserRole).toInt());
    const TextStyle* ts = textStyle(tid);

    for (const auto& a : *ts) {
        switch (a.type) {
        case TextStylePropertyType::FontFace: {
            PropertyValue val = styleValue(a.sid);
            textStyleFontFace->setCurrentFont(QFont(val.value<String>()));
            resetTextStyleFontFace->setEnabled(val != defaultStyleValue(a.sid));
        }
        break;

        case TextStylePropertyType::FontSize:
            textStyleFontSize->setValue(styleValue(a.sid).toDouble());
            resetTextStyleFontSize->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::LineSpacing:
            textStyleLineSpacing->setValue(styleValue(a.sid).toDouble());
            resetTextStyleLineSpacing->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::MusicalSymbolsScale:
            textStyleMusicalSymbolsScale->setValue(styleValue(a.sid).toDouble() * 100);
            resetTextStyleMusicalSymbolsScale->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::MusicalSymbolsSize:
            textStyleMusicalSymbolsSize->setValue(styleValue(a.sid).toDouble());
            resetTextStyleMusicalSymbolsSize->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::FontStyle:
            textStyleFontStyle->setFontStyle(FontStyle(styleValue(a.sid).toInt()));
            resetTextStyleFontStyle->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::TextAlign:
            textStyleAlign->setAlign(styleValue(a.sid).value<Align>());
            resetTextStyleAlign->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::Position:
            textStyleAlign->setPosition(styleValue(a.sid).value<AlignH>());
            resetTextStyleAlign->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::SizeSpatiumDependent: {
            PropertyValue val = styleValue(a.sid);
            textStyleSpatiumDependent->setChecked(val.toBool());
            resetTextStyleSpatiumDependent->setEnabled(val != defaultStyleValue(a.sid));
            textStyleOffset->setSuffix(val.toBool() ? muse::qtrc("global", "sp") : muse::qtrc("global", "mm"));
        }
        break;

        case TextStylePropertyType::FrameType:
            textStyleFrameType->setCurrentIndex(styleValue(a.sid).toInt());
            resetTextStyleFrameType->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            frameWidget->setEnabled(styleValue(a.sid).toInt() != 0);             // disable if no frame
            break;

        case TextStylePropertyType::FramePadding:
            textStyleFramePadding->setValue(styleValue(a.sid).toDouble());
            resetTextStyleFramePadding->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::FrameWidth:
            textStyleFrameBorder->setValue(styleValue(a.sid).toDouble());
            resetTextStyleFrameBorder->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::FrameRound:
            textStyleFrameBorderRadius->setValue(styleValue(a.sid).toDouble());
            resetTextStyleFrameBorderRadius->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::FrameBorderColor:
            textStyleFrameForeground->setColor(styleValue(a.sid).value<Color>().toQColor());
            resetTextStyleFrameForeground->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::FrameFillColor:
            textStyleFrameBackground->setColor(styleValue(a.sid).value<Color>().toQColor());
            resetTextStyleFrameBackground->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        case TextStylePropertyType::Color:
            textStyleColor->setColor(styleValue(a.sid).value<Color>().toQColor());
            resetTextStyleColor->setEnabled(styleValue(a.sid) != defaultStyleValue(a.sid));
            break;

        default:
            break;
        }
    }

    // Displayed: positive = up, negative = down
    // Internal:  negative = up, positive = down
    textStyleOffset->setOffset(OffsetUtils::flipYSign(styleValue(ts->offsetSids.above).value<PointF>()));
    resetTextStyleOffset->setEnabled(styleValue(ts->offsetSids.above) != defaultStyleValue(ts->offsetSids.above));

    INotationPtr notation = projectSession()->currentNotation();
    IF_ASSERT_FAILED(notation) {
        return;
    }
    const Score* score = notation->elements()->msScore();
    IF_ASSERT_FAILED(score) {
        return;
    }

    styleName->setText(score->getTextStyleUserName(tid).qTranslated());
    styleName->setEnabled(int(tid) >= int(TextStyleType::USER1));
    resetTextStyleName->setEnabled(styleName->text() != TConv::translatedUserName(tid));

    tupletUseSymbols->setVisible(tid == TextStyleType::TUPLET);
    resetTupletUseSymbols->setVisible(tid == TextStyleType::TUPLET);

    notation->viewState()->setStyleDialogLastSubPageIndex(row);
}

//---------------------------------------------------------
//   textStyleValueChanged
//---------------------------------------------------------

void EditStyle::textStyleValueChanged(TextStylePropertyType type, const PropertyValue& value)
{
    TextStyleType tid = TextStyleType(textStyles->currentItem()->data(Qt::UserRole).toInt());
    const TextStyle* ts = textStyle(tid);

    if (type == TextStylePropertyType::Offset) {
        // Displayed: positive = up, negative = down
        // Internal:  negative = up, positive = down
        setStyleValue(ts->offsetSids.above, OffsetUtils::flipYSign(value.value<PointF>()));
    } else {
        for (const auto& a : *ts) {
            if (a.type == type) {
                if (type == TextStylePropertyType::MusicalSymbolsScale) {
                    setStyleValue(a.sid, value.toDouble() / 100);
                } else {
                    setStyleValue(a.sid, value);
                }
                break;
            }
        }
    }
    textStyleChanged(textStyles->currentRow()); // update GUI (reset buttons)
}

//---------------------------------------------------------
//   resetTextStyle
//---------------------------------------------------------

void EditStyle::resetTextStyle(TextStylePropertyType type)
{
    TextStyleType tid = TextStyleType(textStyles->currentItem()->data(Qt::UserRole).toInt());
    const TextStyle* ts = textStyle(tid);

    if (type == TextStylePropertyType::Offset) {
        setStyleValue(ts->offsetSids.above, defaultStyleValue(ts->offsetSids.above));
    } else {
        for (const auto& a : *ts) {
            if (a.type == type) {
                setStyleValue(a.sid, defaultStyleValue(a.sid));
                break;
            }
        }
    }

    textStyleChanged(textStyles->currentRow()); // update GUI
}

//---------------------------------------------------------
//   editUserStyleName
//---------------------------------------------------------

void EditStyle::editUserStyleName()
{
    int row = textStyles->currentRow();
    TextStyleType tid = TextStyleType(textStyles->item(row)->data(Qt::UserRole).toInt());
    textStyles->item(row)->setText(styleName->text());
    resetTextStyleName->setEnabled(styleName->text() != TConv::translatedUserName(tid));
}

//---------------------------------------------------------
//   endEditUserStyleName
//---------------------------------------------------------

void EditStyle::endEditUserStyleName()
{
    int row = textStyles->currentRow();
    TextStyleType tid = TextStyleType(textStyles->item(row)->data(Qt::UserRole).toInt());
    int idx = int(tid) - int(TextStyleType::USER1);
    if (int(tid) < int(TextStyleType::USER1) || int(tid) > int(TextStyleType::USER12)) {
        LOGD("User style index %d outside of range.", idx);
        return;
    }
    StyleId sid[]
        = { StyleId::user1Name, StyleId::user2Name, StyleId::user3Name, StyleId::user4Name, StyleId::user5Name, StyleId::user6Name,
            StyleId::user7Name, StyleId::user8Name, StyleId::user9Name, StyleId::user10Name, StyleId::user11Name, StyleId::user12Name };
    QString name = styleName->text();
    setStyleValue(sid[idx], name);
    if (name == "") {
        name = TConv::translatedUserName(tid);
        styleName->setText(name);
        textStyles->item(row)->setText(name);
        resetTextStyleName->setEnabled(false);
    }
}

//---------------------------------------------------------
//   resetUserStyleName
//---------------------------------------------------------

void EditStyle::resetUserStyleName()
{
    styleName->clear();
    endEditUserStyleName();
}

void EditStyle::updateParenthesisIndicatingTiesGroupState()
{
    tieParen->setEnabled(tabShowTies->isChecked() || tabShowNone->isChecked());
}

// Without oversized noteheads in the font, show the box unticked; the style value stays
void EditStyle::updateOversizedNoteheadsState()
{
    const IEngravingFontPtr font = engravingFonts()->fontByName(styleValue(StyleId::musicalSymbolFont).value<String>().toStdString());
    const bool canChoose = font && font->hasOversizedNoteheadsSupport();

    oversizedNoteheads->blockSignals(true);
    oversizedNoteheads->setEnabled(canChoose);
    oversizedNoteheads->setChecked(canChoose && styleValue(StyleId::oversizedNoteheads).toBool());
    oversizedNoteheads->blockSignals(false);
}
