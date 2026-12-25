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
#include <cfloat>

#include "tlayout.h"

#include "global/realfn.h"
#include "global/types/number.h"
#include "draw/fontmetrics.h"

#include "iengravingconfiguration.h" // IWYU pragma: keep
#include "iengravingfont.h"

#include "infrastructure/rtti.h"
#include "infrastructure/ld_access.h"

#include "types/typesconv.h"
#include "types/symnames.h"
#include "dom/score.h"
#include "dom/utils.h"

#include "dom/accidental.h"
#include "dom/ambitus.h"
#include "dom/arpeggio.h"
#include "dom/articulation.h"

#include "dom/barline.h"
#include "dom/beam.h"
#include "dom/bend.h"
#include "dom/box.h"
#include "dom/boxline.h"
#include "dom/bracket.h"
#include "dom/breath.h"

#include "dom/chord.h"
#include "dom/chordline.h"
#include "dom/clef.h"
#include "dom/capo.h"

#include "dom/deadslapped.h"
#include "dom/dynamic.h"

#include "dom/expression.h"

#include "dom/fermata.h"
#include "dom/figuredbass.h"
#include "dom/fingering.h"
#include "dom/fret.h"

#include "dom/glissando.h"
#include "dom/gradualtempochange.h"
#include "dom/guitarbend.h"

#include "dom/hairpin.h"
#include "dom/hammeronpulloff.h"
#include "dom/harppedaldiagram.h"
#include "dom/harmonicmark.h"
#include "dom/harmony.h"
#include "dom/hook.h"

#include "dom/image.h"
#include "dom/instrchange.h"
#include "dom/instrumentname.h"

#include "dom/jianpudurationline.h"
#include "dom/jianpuoctavedot.h"
#include "dom/jump.h"

#include "dom/keysig.h"

#include "dom/layoutbreak.h"
#include "dom/ledgerline.h"
#include "dom/letring.h"
#include "dom/line.h"
#include "dom/linkedobjects.h"
#include "dom/lyrics.h"

#include "dom/marker.h"
#include "dom/measure.h"
#include "dom/measurebase.h"
#include "dom/measurenumber.h"
#include "dom/measurenumberbase.h"
#include "dom/measurerepeat.h"
#include "dom/mmrest.h"
#include "dom/mmrestrange.h"

#include "dom/note.h"
#include "dom/notedot.h"
#include "dom/noteline.h"

#include "dom/ornament.h"
#include "dom/ottava.h"

#include "dom/page.h"
#include "dom/palmmute.h"
#include "dom/parenthesis.h"
#include "dom/part.h"
#include "dom/pedal.h"
#include "dom/pickscrape.h"
#include "dom/playtechannotation.h"

#include "dom/rasgueado.h"
#include "dom/rehearsalmark.h"
#include "dom/rest.h"

#include "dom/shadownote.h"
#include "dom/slur.h"
#include "dom/spacer.h"
#include "dom/staff.h"
#include "dom/stafflines.h"
#include "dom/staffstate.h"
#include "dom/stafftext.h"
#include "dom/stafftype.h"
#include "dom/stafftypechange.h"
#include "dom/stem.h"
#include "dom/stemslash.h"
#include "dom/sticking.h"
#include "dom/stringtunings.h"
#include "dom/symbol.h"
#include "dom/system.h"
#include "dom/systemdivider.h"
#include "dom/systemlockindicator.h"
#include "dom/systemtext.h"
#include "dom/soundflag.h"

#include "dom/tapping.h"
#include "dom/tempotext.h"
#include "dom/text.h"
#include "dom/textline.h"
#include "dom/tie.h"
#include "dom/timesig.h"
#include "dom/tremolosinglechord.h"
#include "dom/tremolotwochord.h"
#include "dom/tremolobar.h"
#include "dom/trill.h"
#include "dom/tripletfeel.h"
#include "dom/tuplet.h"

#include "dom/vibrato.h"
#include "dom/volta.h"

#include "dom/whammybar.h"

#include "dom/factory.h"

#include "editing/navigation.h"
#include "editing/noteinput.h"

#include "accidentalslayout.h"
#include "arpeggiolayout.h"
#include "autoplace.h"
#include "beamlayout.h"
#include "boxlayout.h"
#include "chordlayout.h"
#include "dynamicslayout.h"
#include "guitarbendlayout.h"
#include "lyricslayout.h"
#include "masklayout.h"
#include "slurtielayout.h"
#include "tremololayout.h"
#include "tupletlayout.h"
#include "horizontalspacing.h"
#include "measurelayout.h"
#include "tappinglayout.h"
#include "harmonylayout.h"
#include "markerlayout.h"
#include "measurenumberlayout.h"
#include "parenthesislayout.h"
#include "restlayout.h"
#include "textlayout.h"

using namespace muse;
using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::engraving::rtti;
using namespace mu::engraving::rendering::score;

#define LAYOUT_CALL_ITEM(item) LAYOUT_CALL() << LAYOUT_ITEM_INFO(item);

void TLayout::layoutItem(EngravingItem* item, LayoutContext& ctx)
{
    //DO_ASSERT(!ctx.conf().isPaletteMode());

    EngravingItem::LayoutData* ldata = item->mutldata();

    switch (item->type()) {
    case ElementType::ACCIDENTAL:
        layoutAccidental(item_cast<const Accidental*>(item), static_cast<Accidental::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::ACTION_ICON:
        layoutActionIcon(item_cast<const ActionIcon*>(item), static_cast<ActionIcon::LayoutData*>(ldata));
        break;
    case ElementType::AMBITUS:
        layoutAmbitus(item_cast<const Ambitus*>(item), static_cast<Ambitus::LayoutData*>(ldata), ctx);
        break;
    case ElementType::ARPEGGIO:
        layoutArpeggio(item_cast<const Arpeggio*>(item), static_cast<Arpeggio::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::CHORD_BRACKET:
        layoutChordBracket(item_cast<const ChordBracket*>(item), static_cast<ChordBracket::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::ARTICULATION:
        layoutArticulation(item_cast<Articulation*>(item), static_cast<Articulation::LayoutData*>(ldata));
        break;
    case ElementType::BAR_LINE:
        layoutBarLine(item_cast<const BarLine*>(item), static_cast<BarLine::LayoutData*>(ldata), ctx);
        break;
    case ElementType::BEAM:             layoutBeam(item_cast<Beam*>(item), ctx);
        break;
    case ElementType::BEND:
        layoutBend(item_cast<const Bend*>(item), static_cast<Bend::LayoutData*>(ldata));
        break;
    case ElementType::HBOX:
        layoutHBox(item_cast<const HBox*>(item), static_cast<HBox::LayoutData*>(ldata), ctx);
        break;
    case ElementType::VBOX:
        layoutVBox(item_cast<const VBox*>(item), static_cast<VBox::LayoutData*>(ldata), ctx);
        break;
    case ElementType::FBOX:
        layoutFBox(item_cast<const FBox*>(item), static_cast<FBox::LayoutData*>(ldata), ctx);
        break;
    case ElementType::TBOX:
        layoutTBox(item_cast<const TBox*>(item), static_cast<TBox::LayoutData*>(ldata), ctx);
        break;
    case ElementType::BOXLINE:
        layoutBoxLine(item_cast<BoxLine*>(item), ctx);
        break;
    case ElementType::BOXLINE_SEGMENT:
        layoutBoxLineSegment(item_cast<BoxLineSegment*>(item), ctx);
        break;
    case ElementType::BRACKET:
        layoutBracket(item_cast<const Bracket*>(item), static_cast<Bracket::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::BREATH:
        layoutBreath(item_cast<const Breath*>(item), static_cast<Breath::LayoutData*>(ldata), ctx);
        break;
    case ElementType::CHORD:            layoutChord(item_cast<Chord*>(item), ctx);
        break;
    case ElementType::CHORDLINE:
        layoutChordLine(item_cast<const ChordLine*>(item), static_cast<ChordLine::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::CLEF:
        layoutClef(item_cast<const Clef*>(item), static_cast<Clef::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::CAPO:
        layoutCapo(item_cast<const Capo*>(item), static_cast<Capo::LayoutData*>(ldata), ctx);
        break;
    case ElementType::DEAD_SLAPPED:
        layoutDeadSlapped(item_cast<const DeadSlapped*>(item), static_cast<DeadSlapped::LayoutData*>(ldata));
        break;
    case ElementType::DYNAMIC:
        layoutDynamic(item_cast<Dynamic*>(item), static_cast<Dynamic::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::EXPRESSION:
        layoutExpression(item_cast<const Expression*>(item), static_cast<Expression::LayoutData*>(ldata));
        break;
    case ElementType::FERMATA:
        layoutFermata(item_cast<const Fermata*>(item), static_cast<Fermata::LayoutData*>(ldata), ctx);
        break;
    case ElementType::FIGURED_BASS:
        layoutFiguredBass(item_cast<const FiguredBass*>(item), static_cast<FiguredBass::LayoutData*>(ldata), ctx);
        break;
    case ElementType::FINGERING:
        layoutFingering(item_cast<const Fingering*>(item), static_cast<Fingering::LayoutData*>(ldata));
        break;
    case ElementType::FRET_DIAGRAM:
        layoutFretDiagram(item_cast<const FretDiagram*>(item), static_cast<FretDiagram::LayoutData*>(ldata), ctx);
        break;
    case ElementType::GLISSANDO:        layoutGlissando(item_cast<Glissando*>(item), ctx);
        break;
    case ElementType::GLISSANDO_SEGMENT: layoutGlissandoSegment(item_cast<GlissandoSegment*>(item), ctx);
        break;
    case ElementType::GRADUAL_TEMPO_CHANGE: layoutGradualTempoChange(item_cast<GradualTempoChange*>(item), ctx);
        break;
    case ElementType::GRADUAL_TEMPO_CHANGE_SEGMENT: layoutGradualTempoChangeSegment(item_cast<GradualTempoChangeSegment*>(item), ctx);
        break;
    case ElementType::GUITAR_BEND: layoutGuitarBend(item_cast<GuitarBend*>(item), ctx);
        break;
    case ElementType::GUITAR_BEND_SEGMENT: layoutGuitarBendSegment(item_cast<GuitarBendSegment*>(item), ctx);
        break;
    case ElementType::GUITAR_BEND_HOLD_SEGMENT: GuitarBendLayout::layoutHoldLine(item_cast<GuitarBendHoldSegment*>(item));
        break;
    case ElementType::HAIRPIN:          layoutHairpin(item_cast<Hairpin*>(item), ctx);
        break;
    case ElementType::HAIRPIN_SEGMENT:  layoutHairpinSegment(item_cast<HairpinSegment*>(item), ctx);
        break;
    case ElementType::HAMMER_ON_PULL_OFF: layoutHammerOnPullOff(item_cast<HammerOnPullOff*>(item), ctx);
        break;
    case ElementType::HAMMER_ON_PULL_OFF_SEGMENT: layoutHammerOnPullOffSegment(item_cast<HammerOnPullOffSegment*>(item), ctx);
        break;
    case ElementType::HAMMER_ON_PULL_OFF_TEXT: layoutHammerOnPullOffText(item_cast<HammerOnPullOffText*>(item), ctx);
        break;
    case ElementType::HARP_DIAGRAM:
        layoutHarpPedalDiagram(item_cast<const HarpPedalDiagram*>(item), static_cast<HarpPedalDiagram::LayoutData*>(ldata));
        break;
    case ElementType::HARMONY:
        layoutHarmony(item_cast<Harmony*>(item), static_cast<Harmony::LayoutData*>(ldata), ctx);
        break;
    case ElementType::HARMONIC_MARK_SEGMENT: layoutHarmonicMarkSegment(item_cast<HarmonicMarkSegment*>(item), ctx);
        break;
    case ElementType::HOOK:
        layoutHook(item_cast<const Hook*>(item), static_cast<Hook::LayoutData*>(ldata));
        break;
    case ElementType::IMAGE:
        layoutImage(item_cast<const Image*>(item), static_cast<Image::LayoutData*>(ldata));
        break;
    case ElementType::INSTRUMENT_CHANGE:
        layoutInstrumentChange(item_cast<const InstrumentChange*>(item), static_cast<InstrumentChange::LayoutData*>(ldata));
        break;
    case ElementType::INSTRUMENT_NAME:
        layoutInstrumentName(item_cast<const InstrumentName*>(item), static_cast<InstrumentName::LayoutData*>(ldata));
        break;
    case ElementType::JIANPU_DURATION_LINE:
        layoutJianpuDurationLine(item_cast<JianpuDurationLine*>(item), ctx);
        break;
    case ElementType::JIANPU_OCTAVE_DOT:
        layoutJianpuOctaveDot(item_cast<JianpuOctaveDot*>(item), ctx);
        break;
    case ElementType::JUMP:
        layoutJump(item_cast<const Jump*>(item), static_cast<Jump::LayoutData*>(ldata));
        break;
    case ElementType::KEYSIG:
        layoutKeySig(item_cast<const KeySig*>(item), static_cast<KeySig::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::LAISSEZ_VIB:
        layoutLaissezVib(item_cast<LaissezVib*>(item));
        break;
    case ElementType::LAYOUT_BREAK:
        layoutLayoutBreak(item_cast<const LayoutBreak*>(item), static_cast<LayoutBreak::LayoutData*>(ldata));
        break;
    // TODO: case ElementType::STAFF_VISIBILTY_INDICATOR:
    case ElementType::SYSTEM_LOCK_INDICATOR:
        layoutSystemIndicatorIcon(item_cast<const SystemIndicatorIcon*>(item), static_cast<IndicatorIcon::LayoutData*>(ldata));
        break;
    case ElementType::STAVE_SHARING_CHANGE:
        layoutStaveSharingChange(item_cast<const StaveSharingChange*>(item), static_cast<IndicatorIcon::LayoutData*>(ldata));
        break;
    case ElementType::LET_RING:         layoutLetRing(item_cast<LetRing*>(item), ctx);
        break;
    case ElementType::LET_RING_SEGMENT: layoutLetRingSegment(item_cast<LetRingSegment*>(item), ctx);
        break;
    case ElementType::LEDGER_LINE:      layoutLedgerLine(item_cast<LedgerLine*>(item), ctx);
        break;
    case ElementType::LYRICS:           layoutLyrics(item_cast<Lyrics*>(item), ctx);
        break;
    case ElementType::LYRICSLINE_SEGMENT: layoutLyricsLineSegment(item_cast<LyricsLineSegment*>(item), ctx);
        break;
    case ElementType::PARTIAL_LYRICSLINE_SEGMENT: layoutLyricsLineSegment(item_cast<LyricsLineSegment*>(item), ctx);
        break;
    case ElementType::MARKER:
        layoutMarker(item_cast<Marker*>(item), static_cast<Marker::LayoutData*>(ldata), ctx);
        break;
    case ElementType::MEASURE_NUMBER:
        layoutMeasureNumber(item_cast<MeasureNumber*>(item), static_cast<MeasureNumber::LayoutData*>(ldata), ctx);
        break;
    case ElementType::MEASURE_REPEAT:
        layoutMeasureRepeat(item_cast<const MeasureRepeat*>(item), static_cast<MeasureRepeat::LayoutData*>(ldata), ctx);
        break;
    case ElementType::MMREST:
        layoutMMRest(item_cast<const MMRest*>(item), static_cast<MMRest::LayoutData*>(ldata), ctx);
        break;
    case ElementType::MMREST_RANGE:
        layoutMMRestRange(item_cast<MMRestRange*>(item), static_cast<MMRestRange::LayoutData*>(ldata), ctx);
        break;
    case ElementType::NOTE:
        layoutNote(item_cast<const Note*>(item), static_cast<Note::LayoutData*>(ldata));
        break;
    case ElementType::NOTEDOT:
        layoutNoteDot(item_cast<const NoteDot*>(item), static_cast<NoteDot::LayoutData*>(ldata));
        break;
    case ElementType::NOTEHEAD:
        layoutSymbol(item_cast<const NoteHead*>(item), static_cast<NoteHead::LayoutData*>(ldata), ctx);
        break;
    case ElementType::NOTELINE:
        layoutNoteLine(item_cast<NoteLine*>(item), ctx);
        break;
    case ElementType::NOTELINE_SEGMENT:
        layoutNoteLineSegment(item_cast<NoteLineSegment*>(item), ctx);
        break;
    case ElementType::ORNAMENT:
        layoutOrnament(item_cast<const Ornament*>(item), static_cast<Ornament::LayoutData*>(ldata), ctx);
        break;
    case ElementType::OTTAVA:           layoutOttava(item_cast<Ottava*>(item), ctx);
        break;
    case ElementType::OTTAVA_SEGMENT:   layoutOttavaSegment(item_cast<OttavaSegment*>(item), ctx);
        break;
    case ElementType::PALM_MUTE:        layoutPalmMute(item_cast<PalmMute*>(item), ctx);
        break;
    case ElementType::PALM_MUTE_SEGMENT: layoutPalmMuteSegment(item_cast<PalmMuteSegment*>(item), ctx);
        break;
    case ElementType::PAGE_LOCK_INDICATOR:
        layoutPageLockIndicator(item_cast<const PageLockIndicator*>(item), static_cast<PageLockIndicator::LayoutData*>(ldata));
        break;
    case ElementType::PARENTHESIS:      layoutParenthesis(item_cast<Parenthesis*>(item), static_cast<Parenthesis::LayoutData*>(ldata), ctx);
        break;
    case ElementType::PEDAL:            layoutPedal(item_cast<Pedal*>(item), ctx);
        break;
    case ElementType::PEDAL_SEGMENT:    layoutPedalSegment(item_cast<PedalSegment*>(item), ctx);
        break;
    case ElementType::PICK_SCRAPE_SEGMENT: layoutPickScrapeSegment(item_cast<PickScrapeSegment*>(item), ctx);
        break;
    case ElementType::PLAY_COUNT_TEXT:
        layoutPlayCountText(item_cast<PlayCountText*>(item), static_cast<PlayCountText::LayoutData*>(ldata));
        break;
    case ElementType::PLAYTECH_ANNOTATION:
        layoutPlayTechAnnotation(item_cast<const PlayTechAnnotation*>(item), static_cast<PlayTechAnnotation::LayoutData*>(ldata));
        break;
    case ElementType::RASGUEADO_SEGMENT: layoutRasgueadoSegment(item_cast<RasgueadoSegment*>(item), ctx);
        break;
    case ElementType::REHEARSAL_MARK:
        layoutRehearsalMark(item_cast<const RehearsalMark*>(item), static_cast<RehearsalMark::LayoutData*>(ldata));
        break;
    case ElementType::REST:
        layoutRest(item_cast<const Rest*>(item), static_cast<Rest::LayoutData*>(ldata), ctx);
        break;
    case ElementType::SHADOW_NOTE:      layoutShadowNote(item_cast<ShadowNote*>(item), ctx);
        break;
    case ElementType::SLUR:             layoutSlur(item_cast<Slur*>(item), ctx);
        break;
    case ElementType::SPACER:           layoutSpacer(item_cast<Spacer*>(item), ctx);
        break;
    case ElementType::STAFF_STATE:
        layoutStaffState(item_cast<const StaffState*>(item), static_cast<StaffState::LayoutData*>(ldata));
        break;
    case ElementType::STAFF_TEXT:
        layoutStaffText(item_cast<const StaffText*>(item), static_cast<StaffText::LayoutData*>(ldata));
        break;
    case ElementType::STAVE_SHARING_LABEL:
        layoutStaveSharingLabel(item_cast<const StaveSharingLabel*>(item), static_cast<StaffText::LayoutData*>(ldata));
        break;
    case ElementType::STAFFTYPE_CHANGE:
        layoutStaffTypeChange(item_cast<const StaffTypeChange*>(item), static_cast<StaffTypeChange::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::SOUND_FLAG:
        layoutSoundFlag(item_cast<const SoundFlag*>(item), static_cast<SoundFlag::LayoutData*>(ldata));
        break;
    case ElementType::STEM:
        layoutStem(item_cast<const Stem*>(item), static_cast<Stem::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::STEM_SLASH:
        layoutStemSlash(item_cast<const StemSlash*>(item), static_cast<StemSlash::LayoutData*>(ldata), ctx.conf());
        break;
    case ElementType::STICKING:
        layoutSticking(item_cast<const Sticking*>(item), static_cast<Sticking::LayoutData*>(ldata));
        break;
    case ElementType::STRING_TUNINGS:
        layoutStringTunings(item_cast<StringTunings*>(item), ctx);
        break;
    case ElementType::SYMBOL:
        layoutSymbol(item_cast<const Symbol*>(item), static_cast<Symbol::LayoutData*>(ldata), ctx);
        break;
    case ElementType::FSYMBOL:
        layoutFSymbol(item_cast<const FSymbol*>(item), static_cast<FSymbol::LayoutData*>(ldata));
        break;
    case ElementType::SYSTEM_DIVIDER:
        layoutSystemDivider(item_cast<const SystemDivider*>(item), static_cast<SystemDivider::LayoutData*>(ldata), ctx);
        break;
    case ElementType::SYSTEM_TEXT:
        layoutSystemText(item_cast<const SystemText*>(item), static_cast<SystemText::LayoutData*>(ldata));
        break;
    case ElementType::TAPPING:
        layoutTapping(toTapping(item), static_cast<Tapping::LayoutData*>(ldata), ctx);
        break;
    case ElementType::TAPPING_HALF_SLUR:
        layoutTappingHalfSlur(toTappingHalfSlur(item));
        break;
    case ElementType::TEMPO_TEXT:
        layoutTempoText(item_cast<const TempoText*>(item), static_cast<TempoText::LayoutData*>(ldata));
        break;
    case ElementType::TEXT:
        layoutText(item_cast<const Text*>(item), static_cast<Text::LayoutData*>(ldata));
        break;
    case ElementType::TEXTLINE:         layoutTextLine(item_cast<TextLine*>(item), ctx);
        break;
    case ElementType::TEXTLINE_SEGMENT: layoutTextLineSegment(item_cast<TextLineSegment*>(item), ctx);
        break;
    case ElementType::TIE:              layoutTie(item_cast<Tie*>(item), ctx);
        break;
    case ElementType::TIMESIG:
        layoutTimeSig(item_cast<const TimeSig*>(item), static_cast<TimeSig::LayoutData*>(ldata), ctx);
        break;
    case ElementType::TIME_TICK_ANCHOR: layoutTimeTickAnchor(static_cast<TimeTickAnchor*>(item), ctx);
        break;
    case ElementType::TREMOLO_SINGLECHORD: layoutTremoloSingle(item_cast<const TremoloSingleChord*>(item),
                                                               static_cast<TremoloSingleChord::LayoutData*>(ldata), ctx);
        break;
    case ElementType::TREMOLO_TWOCHORD:    layoutTremoloTwo(item_cast<TremoloTwoChord*>(item), ctx);
        break;
    case ElementType::TREMOLOBAR:
        layoutTremoloBar(item_cast<const TremoloBar*>(item), static_cast<TremoloBar::LayoutData*>(ldata));
        break;
    case ElementType::TRILL:            layoutTrill(item_cast<Trill*>(item), ctx);
        break;
    case ElementType::TRILL_SEGMENT:    layoutTrillSegment(item_cast<TrillSegment*>(item), ctx);
        break;
    case ElementType::TRIPLET_FEEL:
        layoutTripletFeel(item_cast<const TripletFeel*>(item), static_cast<TripletFeel::LayoutData*>(ldata));
        break;
    case ElementType::TUPLET:           layoutTuplet(item_cast<Tuplet*>(item), ctx);
        break;
    case ElementType::VIBRATO:          layoutVibrato(item_cast<Vibrato*>(item), ctx);
        break;
    case ElementType::VIBRATO_SEGMENT:  layoutVibratoSegment(item_cast<VibratoSegment*>(item), ctx);
        break;
    case ElementType::VOLTA:            layoutVolta(item_cast<Volta*>(item), ctx);
        break;
    case ElementType::VOLTA_SEGMENT:    layoutVoltaSegment(item_cast<VoltaSegment*>(item), ctx);
        break;
    case ElementType::WHAMMY_BAR:       layoutLine(item_cast<WhammyBar*>(item), ctx);
        break;
    case ElementType::WHAMMY_BAR_SEGMENT: layoutWhammyBarSegment(item_cast<WhammyBarSegment*>(item), ctx);
        break;
    default:
        LOGE() << "not found in layout types item: " << item->typeName();
        DO_ASSERT(false);
    }
}

void TLayout::layoutAccidental(const Accidental* item, Accidental::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    ldata->syms.clear();

    // TODO: remove Accidental in layout
    // don't show accidentals for tab or slash notation; Jianpu shows its
    // accidental as part of the digit label instead of this glyph
    if (item->onTabStaff() || item->onJianpuStaff() || (item->note() && item->note()->fixed())) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);
    ldata->setPos(PointF());

    if (item->accidentalType() == AccidentalType::NONE) {
        return;
    }

    UNUSED(conf);
    ldata->column = 0;

    Shape shape;
    SymId mainSym = item->symId();
    Accidental::LayoutData::Sym ms(mainSym, 0.0, 0.0);
    ldata->syms.push_back(ms);
    shape.add(item->symShapeWithCutouts(mainSym));

    ldata->setShape(shape);
}

void TLayout::layoutActionIcon(const ActionIcon* item, ActionIcon::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    FontMetrics fontMetrics(item->iconFont());
    ldata->setBbox(fontMetrics.boundingRect(Char(item->icon())));
    ldata->setPos(PointF());
}

void TLayout::layoutAmbitus(const Ambitus* item, Ambitus::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    const double spatium = item->spatium();
    const double headWdt = item->headWidth();

    Accidental::LayoutData* topAccData = item->topAccidental()->mutldata();
    Accidental::LayoutData* bottomAccData = item->bottomAccidental()->mutldata();

    ldata->setPos(PointF());

    //
    // NOTEHEADS Y POS
    //
    {
        const Fraction tick = item->segment()->tick();
        const Staff* stf = ctx.dom().staff(item->staffIdx());
        const ClefType clf = stf->clef(tick);
        const Key key = stf->key(tick);
        const double lineDist = stf->lineDistance(tick) * spatium;

        // top notehead
        if (!pitchIsValid(item->topPitch()) || !tpcIsValid(item->topTpc())) {
            ldata->topPos.setY(0.0); // if uninitialized, set to top staff line
        } else {
            int topLine = Ambitus::staffLine(item->topTpc(), item->topPitch(), clf);
            ldata->topPos.setY(topLine * lineDist * 0.5);
            // compute accidental
            AccidentalType accidType = Ambitus::accidentalType(item->topTpc(), key);
            item->topAccidental()->setAccidentalType(accidType);
            TLayout::layoutAccidental(item->topAccidental(), topAccData, ctx.conf());
            topAccData->setPosY(ldata->topPos.y());
        }

        // bottom notehead
        if (!pitchIsValid(item->bottomPitch()) || !tpcIsValid(item->bottomTpc())) {
            const int numOfLines = stf->lines(tick);
            ldata->bottomPos.setY((numOfLines - 1) * lineDist);         // if uninitialized, set to last staff line
        } else {
            int bottomLine = Ambitus::staffLine(item->bottomTpc(), item->bottomPitch(), clf);
            ldata->bottomPos.setY(bottomLine * lineDist * 0.5);
            // compute accidental
            AccidentalType accidType = Ambitus::accidentalType(item->bottomTpc(), key);
            item->bottomAccidental()->setAccidentalType(accidType);
            TLayout::layoutAccidental(item->bottomAccidental(), bottomAccData, ctx.conf());
            bottomAccData->setPosY(ldata->bottomPos.y());
        }
    }

    //
    // NOTEHEAD X POS
    //
    // Note: manages colliding accidentals
    //
    {
        double accNoteDist = item->absoluteFromSpatium(ctx.conf().styleS(Sid::accidentalNoteDistance));
        double xAccidOffTop = topAccData->bbox().width() + accNoteDist;
        double xAccidOffBottom = bottomAccData->bbox().width() + accNoteDist;

        // if top accidental extends down more than bottom accidental extends up,
        // AND ambitus is not leaning right, bottom accidental needs to be displaced
        bool collision = (item->direction() != DirectionH::RIGHT)
                         && (topAccData->pos().y() + topAccData->bbox().y() + topAccData->bbox().height()
                             > bottomAccData->pos().y() + bottomAccData->bbox().y());
        if (collision) {
            // displace bottom accidental (also attempting to 'undercut' flats)
            AccidentalType bottomAccType = item->bottomAccidental()->accidentalType();
            xAccidOffBottom = xAccidOffTop + ((bottomAccType == AccidentalType::FLAT
                                               || bottomAccType == AccidentalType::FLAT2
                                               || bottomAccType == AccidentalType::NATURAL)
                                              ? bottomAccData->bbox().width() * 0.5 : bottomAccData->bbox().width());
        }

        switch (item->direction()) {
        case DirectionH::AUTO:                   // noteheads one above the other
            // left align noteheads and right align accidentals 'hanging' on the left
            ldata->topPos.setX(0.0);
            ldata->bottomPos.setX(0.0);
            topAccData->setPosX(-xAccidOffTop);
            bottomAccData->setPosX(-xAccidOffBottom);
            break;
        case DirectionH::LEFT:                   // top notehead at the left of bottom notehead
            // place top notehead at left margin; bottom notehead at right of top head;
            // top accid. 'hanging' on left of top head and bottom accid. 'hanging' at left of bottom head
            ldata->topPos.setX(0.0);
            ldata->bottomPos.setX(headWdt);
            topAccData->setPosX(-xAccidOffTop);
            bottomAccData->setPosX(collision ? -xAccidOffBottom : headWdt - xAccidOffBottom);
            break;
        case DirectionH::RIGHT:                  // top notehead at the right of bottom notehead
            // bottom notehead at left margin; top notehead at right of bottomnotehead
            // top accid. 'hanging' on left of top head and bottom accid. 'hanging' at left of bottom head
            ldata->topPos.setX(headWdt);
            ldata->bottomPos.setX(0.0);
            topAccData->setPosX(headWdt - xAccidOffTop);
            bottomAccData->setPosX(-xAccidOffBottom);
            break;
        }
    }

    // LINE
    // compute line from top note centre to bottom note centre
    {
        LineF fullLine(ldata->topPos.x() + headWdt * 0.5,
                       ldata->topPos.y(),
                       ldata->bottomPos.x() + headWdt * 0.5,
                       ldata->bottomPos.y());
        // shorten line on each side by offsets
        double yDelta = ldata->bottomPos.y() - ldata->topPos.y();
        if (!muse::RealIsNull(yDelta)) {
            double off = Ambitus::LINEOFFSET_DEFAULT.toAbsolute(spatium);
            PointF p1 = fullLine.pointAt(off / yDelta);
            PointF p2 = fullLine.pointAt(1 - (off / yDelta));
            ldata->line = LineF(p1, p2);
        } else {
            ldata->line = fullLine;
        }
    }

    // BBOX
    {
        RectF headRect(0, -0.5 * spatium, headWdt, 1 * spatium);
        ldata->setBbox(headRect.translated(ldata->topPos).united(headRect.translated(ldata->bottomPos))
                       .united(topAccData->bbox().translated(topAccData->pos()))
                       .united(bottomAccData->bbox().translated(bottomAccData->pos())));
    }

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutArpeggio(const Arpeggio* item, Arpeggio::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);

    //! NOTE Can be edited and relayout,
    //! in this case the reset layout data has not yet been done
//    if (ldata->isValid()) {
//        return;
//    }

    if (conf.styleB(Sid::arpeggioHiddenInStdIfTab)) {
        if (item->staff() && item->staff()->isPitchedStaff(item->tick())) {
            for (Staff* s : item->staff()->staffList()) {
                if (s->onSameScore(item) && s->isTabStaff(item->tick()) && s->visible()) {
                    ldata->setIsSkipDraw(true);
                }
            }
        }
    }
    ldata->setIsSkipDraw(false);
    if (!ldata->isSetPos()) {
        ldata->setPos(PointF());
    }

    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    //! NOTE Must already be set previously
    Chord* parentChord = item->chord();
    LD_CONDITION(parentChord->upNote()->ldata()->isSetPos());
    LD_CONDITION(parentChord->downNote()->ldata()->isSetPos());

    auto symbolLine = [](const std::shared_ptr<const IEngravingFont>& f, Arpeggio::LayoutData* data, SymId end, SymId fill)
    {
        data->symbols.clear();

        double w = data->bottom - data->top;
        double w1 = f->advance(end, data->magS);
        double w2 = f->advance(fill, data->magS);
        int n = lrint((w - w1) / w2);
        for (int i = 0; i < n; ++i) {
            data->symbols.push_back(fill);
        }
        data->symbols.push_back(end);
    };

    ldata->arpeggioHeight = ArpeggioLayout::computeHeight(item);
    ldata->top = ArpeggioLayout::calcTop(item, conf);
    ldata->bottom = ArpeggioLayout::calcBottom(item, ldata->arpeggioHeight, conf);

    ldata->setMag(item->staff() ? item->staff()->staffMag(item->tick()) : item->mag());
    ldata->magS = conf.magS(ldata->mag());

    std::shared_ptr<const IEngravingFont> font = conf.engravingFont();
    switch (item->arpeggioType()) {
    case ArpeggioType::NORMAL: {
        symbolLine(font, ldata, SymId::wiggleArpeggiatoUp, SymId::wiggleArpeggiatoUp);
        // string is rotated -90 degrees
        ldata->symsBBox = font->bbox(ldata->symbols, ldata->magS);
        ldata->setBbox(RectF(0.0, -ldata->symsBBox.x() + ldata->top, ldata->symsBBox.height(), ldata->symsBBox.width()));
    } break;

    case ArpeggioType::UP: {
        symbolLine(font, ldata, SymId::wiggleArpeggiatoUpArrow, SymId::wiggleArpeggiatoUp);
        // string is rotated -90 degrees
        ldata->symsBBox = font->bbox(ldata->symbols, ldata->magS);
        ldata->setBbox(RectF(0.0, -ldata->symsBBox.x() + ldata->top, ldata->symsBBox.height(), ldata->symsBBox.width()));
    } break;

    case ArpeggioType::DOWN: {
        symbolLine(font, ldata, SymId::wiggleArpeggiatoUpArrow, SymId::wiggleArpeggiatoUp);
        // string is rotated +90 degrees (so that UpArrow turns into a DownArrow)
        ldata->symsBBox = font->bbox(ldata->symbols, ldata->magS);
        ldata->setBbox(RectF(0.0, ldata->symsBBox.x() + ldata->top, ldata->symsBBox.height(), ldata->symsBBox.width()));
    } break;

    case ArpeggioType::UP_STRAIGHT: {
        double x1 = item->spatium() * 0.5;
        ldata->symsBBox = font->bbox(SymId::arrowheadBlackUp, ldata->magS);
        double w = ldata->symsBBox.width();
        ldata->setBbox(RectF(x1 - w * 0.5, ldata->top, w, ldata->bottom));
    } break;

    case ArpeggioType::DOWN_STRAIGHT: {
        double x1 = item->spatium() * 0.5;
        ldata->symsBBox = font->bbox(SymId::arrowheadBlackDown, ldata->magS);
        double w = ldata->symsBBox.width();
        ldata->setBbox(RectF(x1 - w * 0.5, ldata->top, w, ldata->bottom));
    } break;

    case ArpeggioType::BRACKET: {
        double w  = conf.styleS(Sid::arpeggioHookLen).val() * item->spatium();
        ldata->setBbox(RectF(0.0, ldata->top, w, ldata->bottom));
    } break;
    }

    ldata->setShape(Shape(ldata->bbox(), item));

    if ((item->leftParen() || item->rightParen()) && item->score()) {
        LayoutContext ctx(item->score());
        ParenthesisLayout::layoutParentheses(item, ctx);
    }

    // Loop through staves spanned & regenerate chord shape
    // This makes sure the arpeggio's shape is added to the shape of each chord it spans
    Chord* chord = item->chord();
    Segment* seg = chord->segment();
    staff_idx_t staveSpan = (item->track() + item->span() - 1) / VOICES;
    for (staff_idx_t staffIdx = item->staffIdx(); staffIdx <= staveSpan; staffIdx++) {
        seg->createShape(staffIdx);
    }
}

static void stripBracketAndArpeggioShapes(Shape& shape)
{
    shape.remove_if([](const ShapeElement& el) {
        const EngravingItem* elItem = el.item();
        if (!elItem) {
            return false;
        }
        if (elItem->isChordBracket() || elItem->isArpeggio()) {
            return true;
        }
        if (elItem->isParenthesis()) {
            const EngravingItem* parenOwner = elItem->ownershipParentItem();
            return parenOwner && (parenOwner->isChordBracket() || parenOwner->isArpeggio());
        }
        return false;
    });
}

static Shape getChordsShape(const ChordBracket* item)
{
    Chord* owner = item->chord();
    Shape result = owner->shape();
    stripBracketAndArpeggioShapes(result);
    if (!owner->segment() || !owner->staff()) {
        return result;
    }

    const track_idx_t startTrack = staff2track(owner->staffIdx());
    const track_idx_t endTrack = startTrack + VOICES;

    for (track_idx_t track = startTrack; track < endTrack; ++track) {
        EngravingItem* e = owner->segment()->element(track);
        if (track == owner->track()) {
            continue;
        }

        if (!e || !e->isChord()) {
            continue;
        }

        Chord* chord = toChord(e);
        if (chord->vStaffIdx() != owner->vStaffIdx()) {
            continue;
        }

        Shape chordShape = chord->shape();
        stripBracketAndArpeggioShapes(chordShape);
        chordShape.translate(chord->pos() - owner->pos());
        result.add(chordShape);
    }

    return result;
}

void TLayout::layoutChordBracket(const ChordBracket* item, Arpeggio::LayoutData* ldata, const LayoutConfiguration& conf)
{
    double spatium = item->spatium();
    ldata->arpeggioHeight = ArpeggioLayout::computeHeight(item);
    ldata->top = ArpeggioLayout::calcTop(item, conf) - 0.25 * spatium;
    ldata->bottom = ArpeggioLayout::calcBottom(item, ldata->arpeggioHeight, conf) + 0.5 * spatium;

    const double minLen = 2 * item->spatium();
    double diff = minLen - std::abs(ldata->bottom);
    if (diff > 0) {
        ldata->bottom += diff;
        if (item->hookPos() == DirectionV::DOWN) {
            ldata->top -= diff;
        } else if (item->hookPos() == DirectionV::AUTO) {
            ldata->top -= 0.5 * diff;
        }
    }

    ldata->setMag(item->staff() ? item->staff()->staffMag(item->tick()) : item->mag());
    ldata->magS = conf.magS(ldata->mag());

    ldata->setShape(Shape(RectF(0.0, ldata->top, item->absoluteFromSpatium(item->hookLength()), ldata->bottom).normalized(), item));

    if ((item->leftParen() || item->rightParen()) && item->score()) {
        LayoutContext ctx(item->score());
        ParenthesisLayout::layoutParentheses(item, ctx);
    }

    const Note* upnote = item->chord()->upNote();
    ldata->setPosY(upnote->y() + upnote->ldata()->bbox().top());

    Shape chordShape = getChordsShape(item);
    Shape itemShape = item->shape().translated(PointF(0.0, item->ldata()->pos().y()));
    if (item->rightSide()) {
        double x = HorizontalSpacing::minHorizontalDistance(chordShape, itemShape, spatium);
        x = std::max(x, 0.0);
        ldata->setPosX(x);
    } else {
        double x = HorizontalSpacing::minHorizontalDistance(itemShape, chordShape, spatium);
        x = std::max(x, 0.0);
        ldata->setPosX(-x);
    }

    // Loop through staves spanned & regenerate chord shape
    // This makes sure the arpeggio's shape is added to the shape of each chord it spans
    Chord* chord = item->chord();
    Segment* seg = chord->segment();
    staff_idx_t staveSpan = (item->track() + item->span() - 1) / VOICES;
    for (staff_idx_t staffIdx = item->staffIdx(); staffIdx <= staveSpan; staffIdx++) {
        seg->createShape(staffIdx);
    }
}

void TLayout::layoutArticulation(Articulation* item, Articulation::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    if (item->isHiddenOnTabStaff()) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);
    ldata->setPos(PointF());

    //! NOTE Must already be set previously
    LD_CONDITION(ldata->symId.has_value());

    if (item->textType() != ArticulationTextType::NO_TEXT) {
        if (!item->text()) {
            Text* text = new Text(item, TextStyleType::ARTICULATION);
            static const ElementStyle elementStyle;
            text->initElementStyle(&elementStyle);
            item->setText(text);
        }

        Text* text = item->text();
        text->setXmlText(TConv::text(item->textType()));
        text->setTrack(item->track());
        text->setOwnershipParent(item);
        text->setSelected(item->selected());

        TextLayout::layoutBaseTextBase(item->text(), item->text()->mutldata());
    }

    fillArticulationShape(item, ldata);
}

void TLayout::fillArticulationShape(const Articulation* item, Articulation::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);

    SymId sym = item->symId();
    if (sym == SymId::articAccentAbove || sym == SymId::articAccentBelow) {
        RectF symBbox = item->symBbox(sym);
        double width = symBbox.width();
        double height = symBbox.height();
        double thirdWidth = width / 3;
        double thirdHeight = height / 3;
        RectF base = RectF(0.0, 0.0, thirdWidth, height);
        RectF center = RectF(thirdWidth, thirdHeight, thirdWidth, thirdHeight);
        RectF tip = RectF(2 * thirdWidth, 1.25 * thirdHeight, thirdWidth, 0.5 * thirdHeight);
        Shape shape;
        shape.add(base, item);
        shape.add(center, item);
        shape.add(tip, item);
        PointF translate(0.0, sym == SymId::articAccentAbove ? -height : 0.0);
        ldata->setShape(shape.translate(translate));
    } else if (item->textType() == ArticulationTextType::NO_TEXT) {
        ldata->setShape(Shape(item->symBbox(sym), item));
    } else {
        ldata->setShape(Shape(item->text()->ldata()->bbox(), item));
    }
}

static double barLineWidth(const BarLine* item, const MStyle& style, double dotWidth)
{
    double w = 0.0;
    switch (item->barLineType()) {
    case BarLineType::DOUBLE:
        w = style.styleAbsolute(Sid::doubleBarWidth) * 2.0
            + style.styleAbsolute(Sid::doubleBarDistance);
        break;
    case BarLineType::DOUBLE_HEAVY:
        w = style.styleAbsolute(Sid::endBarWidth) * 2.0
            + style.styleAbsolute(Sid::endBarDistance);
        break;
    case BarLineType::END_START_REPEAT:
        w = style.styleAbsolute(Sid::endBarWidth)
            + style.styleAbsolute(Sid::barWidth) * 2.0
            + style.styleAbsolute(Sid::endBarDistance) * 2.0
            + style.styleAbsolute(Sid::repeatBarlineDotSeparation) * 2.0
            + dotWidth * 2;
        break;
    case BarLineType::START_REPEAT:
    case BarLineType::END_REPEAT:
        w = style.styleAbsolute(Sid::endBarWidth)
            + style.styleAbsolute(Sid::barWidth)
            + style.styleAbsolute(Sid::endBarDistance)
            + style.styleAbsolute(Sid::repeatBarlineDotSeparation)
            + dotWidth;
        break;
    case BarLineType::END:
    case BarLineType::REVERSE_END:
        w = style.styleAbsolute(Sid::endBarWidth)
            + style.styleAbsolute(Sid::barWidth)
            + style.styleAbsolute(Sid::endBarDistance);
        break;
    case BarLineType::BROKEN:
        w = style.styleAbsolute(Sid::dashBarWidth);
        break;
    case BarLineType::NORMAL:
    case BarLineType::DOTTED:
        w = style.styleAbsolute(Sid::barWidth);
        break;
    case BarLineType::HEAVY:
        w = style.styleAbsolute(Sid::endBarWidth);
        break;
    }
    return w;
}

void TLayout::layoutBarLine(const BarLine* item, BarLine::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    // barlines hidden on this staff
    if (item->staff() && item->segment()) {
        if ((!item->staff()->staffTypeForElement(item)->showBarlines() && item->segment()->segmentType() == SegmentType::EndBarLine)
            || (item->staff()->hideSystemBarLine() && item->segment()->segmentType() == SegmentType::BeginBarLine)) {
            ldata->setPos(PointF());
            ldata->setBbox(RectF());
            ldata->setIsSkipDraw(true);
            return;
        }
    }

    ldata->setIsSkipDraw(false);
    ldata->setPos(PointF());

    // Check conditions

    //! NOTE Here the goal is not just to check whether the conditions are met,
    //! but the goal is to clearly show these conditions to the developer.
    for (const EngravingItem* e : *item->el()) {
        switch (e->type()) {
        case ElementType::ARTICULATION:
            // form Articulation layout
            LD_CONDITION(item_cast<const Articulation*>(e)->ldata()->symId.has_value());
            break;
        case ElementType::SYMBOL:
            LD_INDEPENDENT;
            break;
        case ElementType::IMAGE:
            // will be done
            // LD_CONDITION(parentLD->isSetBbox());
            LD_INDEPENDENT;
            break;
        default:
            UNREACHABLE;
        }
    }

    ldata->setMag(ctx.conf().styleB(Sid::scaleBarlines) && item->staff() ? item->staff()->staffMag(item->tick()) : 1.0);
    // Note: the true values of y1 and y2 are computed in layout2() (can be done only
    // after staff distances are known). This is a temporary layout.
    const double spatium = item->spatium();

    ldata->y1 = spatium * .5 * item->spanFrom();
    ldata->y2 = spatium * .5 * (8.0 + item->spanTo());

    const IEngravingFontPtr font = ctx.engravingFont();
    const double magS = ctx.conf().magS(ldata->mag());

    double w = barLineWidth(item, ctx.conf().style(), font->width(SymId::repeatDot, magS)) * ldata->mag();
    RectF r(0.0, ldata->y1, w, ldata->y2 - ldata->y1);

    if (ctx.conf().styleB(Sid::repeatBarTips)) {
        switch (item->barLineType()) {
        case BarLineType::START_REPEAT: {
            r.unite(font->bbox(SymId::bracketTop, magS).translated(0, ldata->y1));
        } break;
        case BarLineType::END_REPEAT: {
            double w1 = font->width(SymId::reversedBracketTop, magS) - w;
            r.unite(font->bbox(SymId::reversedBracketTop, magS).translated(-w1, ldata->y1));
        } break;
        case BarLineType::END_START_REPEAT: {
            double w1 = font->width(SymId::reversedBracketTop, magS) - w;
            r.unite(font->bbox(SymId::reversedBracketTop, magS).translated(-w1, ldata->y1));
            r.unite(font->bbox(SymId::bracketTop, magS).translated(0, ldata->y1));
        } break;
        default:
            break;
        }
    }

    ldata->setBbox(r);

    updateBarlineShape(item, ldata, ctx);

    //! NOTE The types are listed here explicitly to show what types there are (see add method)
    //! and accordingly show what the barline layout depends on.
    for (EngravingItem* e : *item->el()) {
        switch (e->type()) {
        case ElementType::ARTICULATION: {
            Articulation* a = item_cast<Articulation*>(e);
            Articulation::LayoutData* aldata = a->mutldata();
            TLayout::layoutArticulation(a, aldata);
            DirectionV dir = a->direction();
            double distance = 0.5 * spatium;
            double x = /*barline*/ ldata->bbox().width() * 0.5;
            if (dir == DirectionV::DOWN) {
                double botY = ldata->y2 + distance;
                aldata->setPos(PointF(x, botY));
            } else {
                double topY = ldata->y1 - distance;
                aldata->setPos(PointF(x, topY));
            }
        } break;
        case ElementType::SYMBOL: {
            Symbol* sb = item_cast<Symbol*>(e);
            TLayout::layoutSymbol(sb, sb->mutldata(), ctx);
        } break;
        case ElementType::IMAGE: {
            Image* im = item_cast<Image*>(e);
            TLayout::layoutImage(im, im->mutldata());
        } break;
        default:
            UNREACHABLE;
        }
    }

    if (!item->segment()) {
        return;
    }

    if (Fermata* fermata = toFermata(item->segment()->findAnnotation(ElementType::FERMATA, item->track(), item->track() + VOICES))) {
        layoutFermata(fermata, fermata->mutldata(), ctx);
    }
}

void TLayout::updateBarlineShape(const BarLine* item, BarLine::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    RectF bb = ldata->bbox();
    if (item->staff()) {
        // actual height may include span to next staff
        // but this should not be included in shapes or skylines
        double sp = item->spatium();
        int span = item->staff()->lines(item->tick()) - 1;
        int sFrom;
        int sTo;
        if (span == 0 && item->spanTo() == 0) {
            sFrom = BARLINE_SPAN_1LINESTAFF_FROM;
            sTo = item->spanStaff() ? 0 : BARLINE_SPAN_1LINESTAFF_TO;
        } else {
            sFrom = item->spanFrom();
            sTo = item->spanStaff() ? 0 : item->spanTo();
        }
        double y = sp * sFrom * 0.5;
        double h = sp * (span + (sTo - sFrom) * 0.5);
        if (ctx.conf().styleB(Sid::repeatBarTips)) {
            switch (item->barLineType()) {
            case BarLineType::START_REPEAT:
            case BarLineType::END_REPEAT:
            case BarLineType::END_START_REPEAT: {
                if (item->isTop()) {
                    double top = item->symBbox(SymId::bracketTop).height();
                    y -= top;
                    h += top;
                }
                if (item->isBottom()) {
                    double bottom = item->symBbox(SymId::bracketBottom).height();
                    h += bottom;
                }
            }
            default:
                break;
            }
        }
        bb.setTop(y);
        bb.setHeight(h);
    }

    ldata->setShape(Shape(bb, item));
}

//---------------------------------------------------------
//    called after system layout; set vertical dimensions
//---------------------------------------------------------
void TLayout::layoutBarLine2(BarLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    BarLine::LayoutData* ldata = item->mutldata();

    if (ldata->isSkipDraw()) {
        return;
    }

    item->calcY();
    RectF bbox = ldata->bbox();
    bbox.setTop(ldata->y1);
    bbox.setBottom(ldata->y2);

    if (ctx.conf().styleB(Sid::repeatBarTips)) {
        switch (item->barLineType()) {
        case BarLineType::START_REPEAT:
            bbox.unite(item->symBbox(SymId::bracketTop).translated(0, ldata->y1));
            bbox.unite(item->symBbox(SymId::bracketBottom).translated(0, ldata->y2));
            break;
        case BarLineType::END_REPEAT:
        {
            double w1 = item->symBbox(SymId::reversedBracketTop).x() - bbox.x();
            bbox.unite(item->symBbox(SymId::reversedBracketTop).translated(-w1, ldata->y1));
            bbox.unite(item->symBbox(SymId::reversedBracketBottom).translated(-w1, ldata->y2));
            break;
        }
        case BarLineType::END_START_REPEAT:
        {
            double w1 = item->symBbox(SymId::reversedBracketTop).x() - bbox.x();
            bbox.unite(item->symBbox(SymId::reversedBracketTop).translated(-w1, ldata->y1));
            bbox.unite(item->symBbox(SymId::reversedBracketBottom).translated(-w1, ldata->y2));
            bbox.unite(item->symBbox(SymId::bracketTop).translated(0, ldata->y1));
            bbox.unite(item->symBbox(SymId::bracketBottom).translated(0, ldata->y2));
            break;
        }
        default:
            break;
        }
    }

    ldata->setBbox(bbox);
}

void TLayout::layoutBeam(Beam* item, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    BeamLayout::layout(item, ctx);
}

void TLayout::layoutBeam1(Beam* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    BeamLayout::layout1(item, ctx);
}

void TLayout::layoutBend(const Bend* item, Bend::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    LD_CONDITION(item->note()->ldata()->isSetPos());
    LD_CONDITION(item->note()->ldata()->isSetBbox());

    double spatium = item->spatium();
    double lw = item->absoluteFromSpatium(item->lineWidth());

    const Note::LayoutData* noteLD = item->note()->ldata();
    PointF notePos = noteLD->pos();
    notePos.ry() = std::max(notePos.y(), 0.0);

    ldata->noteWidth = noteLD->bbox().width();
    ldata->notePos = notePos;

    RectF bb;

    FontMetrics fm(item->font(spatium));

    size_t n = item->points().size();
    double x = ldata->noteWidth;
    double y = -spatium * .8;
    double x2 = 0.0, y2 = 0.0;

    double aw = spatium * .5;
    PolygonF arrowUp;
    arrowUp << PointF(0, 0) << PointF(aw * .5, aw) << PointF(-aw * .5, aw);
    PolygonF arrowDown;
    arrowDown << PointF(0, 0) << PointF(aw * .5, -aw) << PointF(-aw * .5, -aw);

    for (size_t pt = 0; pt < n; ++pt) {
        if (pt == (n - 1)) {
            break;
        }
        int pitch = item->points().at(pt).pitch;
        if (pt == 0 && pitch) {
            y2 = -ldata->notePos.y() - spatium * 2;
            x2 = x;
            bb.unite(RectF(x, y, x2 - x, y2 - y));

            bb.unite(arrowUp.translated(x2, y2 + spatium * .2).boundingRect());

            int idx = (pitch + 12) / 25;
            const char* l = Bend::label[idx];
            bb.unite(fm.boundingRect(String::fromAscii(l)));
            y = y2;
        }
        if (pitch == item->points().at(pt + 1).pitch) {
            if (pt == (n - 2)) {
                break;
            }
            x2 = x + spatium;
            y2 = y;
            bb.unite(RectF(x, y, x2 - x, y2 - y));
        } else if (pitch < item->points().at(pt + 1).pitch) {
            // up
            x2 = x + spatium * .5;
            y2 = -ldata->notePos.y() - spatium * 2;
            double dx = x2 - x;
            double dy = y2 - y;

            PainterPath path;
            path.moveTo(x, y);
            path.cubicTo(x + dx / 2, y, x2, y + dy / 4, x2, y2);
            bb.unite(path.boundingRect());
            bb.unite(arrowUp.translated(x2, y2 + spatium * .2).boundingRect());

            int idx = (item->points().at(pt + 1).pitch + 12) / 25;
            const char* l = Bend::label[idx];
            bb.unite(fm.boundingRect(String::fromAscii(l)));
        } else {
            // down
            x2 = x + spatium * .5;
            y2 = y + spatium * 3;
            double dx = x2 - x;
            double dy = y2 - y;

            PainterPath path;
            path.moveTo(x, y);
            path.cubicTo(x + dx / 2, y, x2, y + dy / 4, x2, y2);
            bb.unite(path.boundingRect());

            bb.unite(arrowDown.translated(x2, y2 - spatium * .2).boundingRect());
        }
        x = x2;
        y = y2;
    }
    bb.adjust(-lw, -lw, lw, lw);

    ldata->setBbox(bb);
    ldata->setPos(PointF());
}

void TLayout::layoutHBox(const HBox* item, HBox::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    BoxLayout::layoutHBox(item, ldata, ctx);
}

void TLayout::layoutVBox(const VBox* item, VBox::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    BoxLayout::layoutVBox(item, ldata, ctx);
}

void TLayout::layoutFBox(const FBox* item, FBox::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    BoxLayout::layoutFBox(item, ldata, ctx);
}

void TLayout::layoutTBox(const TBox* item, TBox::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    BoxLayout::layoutTBox(item, ldata, ctx);
}

// Tick at which to look up the staff type of a line segment's own system
static Fraction staffTickForSegment(const LineSegment* item)
{
    // A continuation segment may be on a system whose staff type differs from the one at the spanner's start
    if (!item->isSingleBeginType() && item->system()) {
        if (const Measure* m = item->system()->firstMeasure()) {
            return m->tick();
        }
    }
    return item->tick();
}

void TLayout::layoutBoxLineSegment(BoxLineSegment* item, LayoutContext&)
{
    LAYOUT_CALL_ITEM(item);
    BoxLineSegment::LayoutData* ldata = item->mutldata();
    const BoxLine* box = item->boxLine();

    const Fraction tick = staffTickForSegment(item);

    if (item->staff()) {
        ldata->setMag(item->staff()->staffMag(tick));
    }
    const double staffHeight = item->staff() ? item->staff()->staffHeight(tick) : 0.0;
    if (box->centerOnStaff()) {
        ldata->setPosY(0.5 * staffHeight);
    } else if (box->placeBelow()) {
        ldata->setPosY(staffHeight);
    }

    ldata->move(item->defaultPos());
    ldata->moveY(item->staffOffsetY());

    const double w = item->pos2().x();
    const double h = item->absoluteFromSpatium(box->boxHeight());

    // Line y is the box's vertical centre when centred on the staff,
    // otherwise its bottom edge when above and its top edge when below
    if (box->centerOnStaff()) {
        ldata->rect = RectF(0.0, -0.5 * h, w, h);
    } else {
        ldata->rect = box->placeAbove() ? RectF(0.0, -h, w, h) : RectF(0.0, 0.0, w, h);
    }
    ldata->closedLeft  = item->isSingleBeginType();
    ldata->closedRight = item->isSingleEndType();

    const RectF& r = ldata->rect;
    const double lw2 = 0.5 * item->absoluteFromSpatium(box->lineWidth());
    Shape shape;
    shape.add(RectF(r.left(), r.top(), r.width(), 0.0).padded(lw2), item);
    shape.add(RectF(r.left(), r.bottom(), r.width(), 0.0).padded(lw2), item);
    if (ldata->closedLeft) {
        shape.add(RectF(r.left(), r.top(), 0.0, r.height()).padded(lw2), item);
    }
    if (ldata->closedRight) {
        shape.add(RectF(r.right(), r.top(), 0.0, r.height()).padded(lw2), item);
    }
    ldata->setShape(shape);

    if (item->autoplaceApplies()) {
        Autoplace::autoplaceSpannerSegment(item, ldata);
    }
}

void TLayout::layoutBoxLine(BoxLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(static_cast<SLine*>(item), ctx);
}

void TLayout::layoutBracket(const Bracket* item, Bracket::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    LD_CONDITION(ldata->bracketHeight.has_value());
    if (!ldata->bracketHeight.has_value()) {
        return;
    }

    const_cast<Bracket*>(item)->setVisible(item->bi()->visible());

    ldata->braceSymbol = item->braceSymbol();

    switch (item->bracketType()) {
    case BracketType::BRACE: {
        String musicalSymbolFont = conf.styleSt(Sid::musicalSymbolFont);
        if (musicalSymbolFont == "Emmentaler" || musicalSymbolFont == "Gonville") {
            ldata->braceSymbol = SymId::noSym;
            double w = conf.styleAbsolute(Sid::akkoladeWidth);
            double h2 = ldata->bracketHeight * 0.5;

#define XM(a) (a + 700) * w / 700
#define YM(a) (a + 7100) * h2 / 7100

            PainterPath path;
            path.moveTo(XM(-8), YM(-2048));
            path.cubicTo(XM(-8), YM(-3192), XM(-360), YM(-4304), XM(-360), YM(-5400));                 // c 0
            path.cubicTo(XM(-360), YM(-5952), XM(-264), YM(-6488), XM(32), YM(-6968));                 // c 1
            path.cubicTo(XM(36), YM(-6974), XM(38), YM(-6984), XM(38), YM(-6990));                     // c 0
            path.cubicTo(XM(38), YM(-7008), XM(16), YM(-7024), XM(0), YM(-7024));                      // c 0
            path.cubicTo(XM(-8), YM(-7024), XM(-22), YM(-7022), XM(-32), YM(-7008));                   // c 1
            path.cubicTo(XM(-416), YM(-6392), XM(-544), YM(-5680), XM(-544), YM(-4960));               // c 0
            path.cubicTo(XM(-544), YM(-3800), XM(-168), YM(-2680), XM(-168), YM(-1568));               // c 0
            path.cubicTo(XM(-168), YM(-1016), XM(-264), YM(-496), XM(-560), YM(-16));                  // c 1
            path.lineTo(XM(-560), YM(0));                    //  l 1
            path.lineTo(XM(-560), YM(16));                   //  l 1
            path.cubicTo(XM(-264), YM(496), XM(-168), YM(1016), XM(-168), YM(1568));                   // c 0
            path.cubicTo(XM(-168), YM(2680), XM(-544), YM(3800), XM(-544), YM(4960));                  // c 0
            path.cubicTo(XM(-544), YM(5680), XM(-416), YM(6392), XM(-32), YM(7008));                   // c 1
            path.cubicTo(XM(-22), YM(7022), XM(-8), YM(7024), XM(0), YM(7024));                        // c 0
            path.cubicTo(XM(16), YM(7024), XM(38), YM(7008), XM(38), YM(6990));                        // c 0
            path.cubicTo(XM(38), YM(6984), XM(36), YM(6974), XM(32), YM(6968));                        // c 1
            path.cubicTo(XM(-264), YM(6488), XM(-360), YM(5952), XM(-360), YM(5400));                  // c 0
            path.cubicTo(XM(-360), YM(4304), XM(-8), YM(3192), XM(-8), YM(2048));                      // c 0
            path.cubicTo(XM(-8), YM(1320), XM(-136), YM(624), XM(-512), YM(0));                        // c 1
            path.cubicTo(XM(-136), YM(-624), XM(-8), YM(-1320), XM(-8), YM(-2048));                    // c 0*/
            ldata->path = path;
            ldata->setBbox(path.boundingRect());
            ldata->shape.add(ldata->bbox());
            ldata->bracketWidth = w + conf.styleAbsolute(Sid::akkoladeBarDistance);
        } else {
            if (item->braceSymbol() == SymId::noSym) {
                ldata->braceSymbol = SymId::brace;
            }
            double h = ldata->bracketHeight;
            double w = item->symWidth(ldata->braceSymbol) * item->magx();
            ldata->setBbox(RectF(0, 0, w, h));
            ldata->shape.add(ldata->bbox());
            ldata->bracketWidth = w + conf.styleAbsolute(Sid::akkoladeBarDistance);
        }
    }
    break;
    case BracketType::NORMAL: {
        double w = conf.styleAbsolute(Sid::bracketWidth) * .5;
        double bd = item->spatium() * (conf.styleSt(Sid::musicalSymbolFont) == "Leland" ? .5 : .25);

        Shape shape = RectF(-w, -bd, w * 2, 2 * (ldata->bracketHeight * 0.5 + bd));
        shape.add(item->symBbox(SymId::bracketTop).translated(PointF(-w, -bd)));
        shape.add(item->symBbox(SymId::bracketBottom).translated(PointF(-w, bd + ldata->bracketHeight)));
        ldata->setShape(shape);

        ldata->bracketWidth = conf.styleAbsolute(Sid::bracketWidth) + conf.styleAbsolute(Sid::bracketDistance);
    }
    break;
    case BracketType::SQUARE:
    {
        double w = conf.styleAbsolute(Sid::staffLineWidth) * .5;
        double x = -w;
        double y = -w;
        double h = (ldata->bracketHeight * 0.5 + w) * 2;
        w += (.5 * item->spatium() + 2 * w);
        ldata->setBbox(RectF(x, y, w, h));
        ldata->shape.add(ldata->bbox());

        ldata->bracketWidth = conf.styleAbsolute(Sid::staffLineWidth) / 2 + 0.5 * item->spatium();
    }
    break;
    case BracketType::LINE: {
        double _spatium = item->spatium();
        double w = 0.67 * conf.styleAbsolute(Sid::bracketWidth) * .5;
        double x = -w;
        double bd = _spatium * .25;
        double y = -bd;
        double h = (-y + ldata->bracketHeight * 0.5) * 2;
        ldata->setBbox(RectF(x, y, w, h));
        ldata->shape.add(ldata->bbox());

        ldata->bracketWidth = 0.67 * conf.styleAbsolute(Sid::bracketWidth) + conf.styleAbsolute(Sid::bracketDistance);
    }
    break;
    case BracketType::GROUP:
        layoutGroupBracket(item, ldata, conf);
        break;
    case BracketType::NO_BRACKET:
        break;
    }
}

void TLayout::layoutGroupBracket(const Bracket* item, Bracket::LayoutData* ldata, const LayoutConfiguration& conf)
{
    BracketItem* bracketItem = item->bracketItem();

    double w = conf.styleAbsolute(Sid::groupBracketLineWidth) * 0.5;
    double x = 0.0;
    double y = -w;
    double h = (ldata->bracketHeight * 0.5 + w) * 2;
    double width = conf.styleAbsolute(Sid::groupBracketHookLen);

    ldata->bracketWidth = std::max(width, 2 * w);

    Shape shape;
    shape.add(RectF(x, y, width, h), item);
    ldata->setShape(shape);

    if (!item->text()) {
        Text* bracketText = new Text(const_cast<Bracket*>(item), TextStyleType::GROUP_BRACKET);
        bracketText->setSelected(item->selected());
        bracketText->setGenerated(true);
        const_cast<Bracket*>(item)->setText(bracketText);
    }

    Text* text = item->text();
    text->setVisible(bracketItem->visible() && bracketItem->showText());
    text->setAlign(Align(text->align().horizontal, AlignV::VCENTER));
    text->setPosition(AlignH::HCENTER);

    Orientation textOrientation = conf.styleV(Sid::groupBracketTextOrientation).value<Orientation>();
    text->setTextAngle(textOrientation == Orientation::VERTICAL ? -90.0 : 0.0);

    double textPadding = 0.5 * item->spatium();
    double bracketHeight = item->ldata()->bbox().height();
    double minHeight = bracketHeight - 6 * textPadding;

    if (textOrientation == Orientation::HORIZONTAL) {
        text->setXmlText(item->labelType() == InstrumentNameType::LONG ? bracketItem->longName() : bracketItem->shortName());
        layoutText(text, text->mutldata());
    } else {
        // Vertical labels ignore labelType(): use the long name if it fits, otherwise the short name
        text->setXmlText(bracketItem->longName());
        layoutText(text, text->mutldata());
        if (text->ldata()->bbox().height() > minHeight) {
            text->setXmlText(bracketItem->shortName());
            layoutText(text, text->mutldata());
        }
    }

    text->mutldata()->setPosY(bracketHeight / 2);

    switch (conf.styleV(Sid::groupBracketTextAlign).value<DirectionH>()) {
    case DirectionH::AUTO:
    {
        text->mutldata()->setPosX(0.0);
        if (text->visible()) {
            RectF mask = text->ldata()->bbox().translated(text->pos()).padded(textPadding);
            ldata->setMask(mask);
        }
        break;
    }
    case DirectionH::LEFT:
        text->mutldata()->setPosX(-text->mutldata()->bbox().right() - textPadding);
        break;
    case DirectionH::RIGHT:
        text->mutldata()->setPosX(-text->mutldata()->bbox().left() + textPadding);
    }

    shape.add(text->ldata()->shape().translated(text->pos()));
    ldata->setShape(shape);
}

void TLayout::layoutBreath(const Breath* item, Breath::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    const LayoutConfiguration& conf = ctx.conf();

    const double voiceOffset = item->placeBelow() ? item->staff()->staffHeight(item->tick()) : 0.0;
    if (item->isCaesura()) {
        if (item->symId() == SymId::chantCaesura) {
            // special handling for chant caesura, which is higher than the normal one
            ldata->setPosY(1.5 * item->spatium() + voiceOffset);
        } else {
            ldata->setPosY(item->symHeight(item->symId()) / 2 + voiceOffset);
        }
    } else if ((conf.styleSt(Sid::musicalSymbolFont) == "Emmentaler") && (item->symId() == SymId::breathMarkComma)) {
        const double shift = item->placeBelow() ? -0.5 * item->spatium() + item->symHeight(item->symId()) : 0.5 * item->spatium();
        ldata->setPosY(shift + voiceOffset);
    } else {
        const double shift = item->placeBelow() ? 0.5 * item->spatium() + item->symHeight(item->symId()) : -0.5 * item->spatium();
        ldata->setPosY(shift + voiceOffset);
    }

    ldata->setBbox(item->symBbox(item->symId()));

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
        Shape combined(ldata->bbox(), item);
        for (const Parenthesis* p : { item->leftParen(), item->rightParen() }) {
            if (p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                combined.add(p->shape().translated(p->pos()));
            }
        }
        ldata->setShape(combined);
    }

    ldata->setPosX(-ldata->bbox().right());
}

void TLayout::layoutChord(Chord* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    ChordLayout::layout(item, ctx);
}

void TLayout::layoutChordLine(const ChordLine* item, ChordLine::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    Note* note = nullptr;
    const double spatium = item->spatium();

    if (item->note()) {
        note = item->chord()->findNote(item->note()->pitch());
    }

    if (!note) {
        note = item->chord()->upNote();
    }

    const Note::LayoutData* noteLD = note->ldata();

    //! NOTE Temporary, instead of item->chord()->shape()
    LD_CONDITION(item->chord()->ldata()->isSetBbox());

    LD_CONDITION(noteLD->isSetPos());
    LD_CONDITION(noteLD->isSetBbox());

    ldata->setMag(item->chord()->mag());

    layoutChordLinePath(item, ldata, spatium, item->chordMag());

    double x = 0.0;
    double y = noteLD->pos().y();
    double horOffset = 0.33 * spatium;         // one third of a space away from the note
    double vertOffset = 0.25 * spatium;         // one quarter of a space from the center line
    // Get chord shape
    Shape chordShape = item->chord()->shape();
    // ...but remove from the shape items that the chordline shouldn't try to avoid
    // (especially the chordline itself)
    chordShape.remove_if([](ShapeElement& shapeEl){
        if (!shapeEl.item()) {
            return true;
        }
        const EngravingItem* item = shapeEl.item();
        if (item->isChordLine() || item->isHarmony() || item->isLyrics()) {
            return true;
        }
        return false;
    });

    const RectF r = item->isWavy() ? conf.engravingFont()->bbox(item->waveSym(), item->magS()) : ldata->path.boundingRect();

    y += item->isBelow() ? vertOffset : -vertOffset;

    const double yBelow = y + r.height();
    double chordEdge
        = item->isToTheLeft() ? chordShape.leftMostEdgeAtHeight(y, yBelow) : chordShape.rightMostEdgeAtHeight(y, yBelow);

    if (!item->isToTheLeft()) {
        // Always place lines to the right of dots
        double xMin = chordShape.left();
        for (ShapeElement& shapeEl : chordShape.elements()) {
            if (!shapeEl.item() || !shapeEl.item()->isNoteDot()) {
                continue;
            }

            xMin = std::max(xMin, shapeEl.right());
        }
        chordEdge = std::max(chordEdge, xMin);
    }

    x += item->isToTheLeft() ? chordEdge - horOffset : chordEdge + horOffset;
    ldata->setPos(x, y);

    if (!item->isWavy()) {
        int x1 = 0, y1 = 0, width = 0, height = 0;

        x1 = r.x();
        y1 = r.y();
        width = r.width();
        height = r.height();
        ldata->setBbox(x1, y1, width, height);
    } else {
        // Align an eighth space above/below the centre of the note
        if (item->isBelow()) {
            ldata->moveY(r.height() - spatium * 0.125);
        } else {
            ldata->moveY(spatium * 0.075);
        }

        if (item->isToTheLeft()) {
            ldata->moveX(-r.width());
        }

        ldata->setBbox(r);
    }

    if ((item->leftParen() || item->rightParen()) && item->score()) {
        LayoutContext ctx(item->score());
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutChordLinePath(const ChordLine* item, ChordLine::LayoutData* ldata, double spatium, double mag)
{
    ldata->path = PainterPath();
    if (item->chordLineType() == ChordLineType::NOTYPE || item->isWavy()) {
        return;
    }

    const ChordLine::Points defaultPoints = item->defaultPoints();
    const ChordLine::Points& offsets = item->bezierOffsets();
    ChordLine::Points points;
    for (size_t i = 0; i < points.size(); ++i) {
        points[i] = (defaultPoints[i] * spatium + offsets[i]) * mag;
    }

    PainterPath path;
    path.moveTo(points[size_t(ChordLine::Point::START)]);
    if (item->isStraight()) {
        path.lineTo(points[size_t(ChordLine::Point::END)]);
    } else {
        path.cubicTo(points[size_t(ChordLine::Point::BEZIER1)], points[size_t(ChordLine::Point::BEZIER2)],
                     points[size_t(ChordLine::Point::END)]);
    }
    ldata->path = path;
}

void TLayout::layoutClef(const Clef* item, Clef::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    // determine current number of lines and line distance
    int lines = 5;
    Spatium lineDist = 1.0_sp;
    int stepOffset = 0;
    Spatium staffOffsetY = 0_sp;

    Segment* clefSeg  = item->segment();

    // check clef visibility and type compatibility
    if (clefSeg && item->staff()) {
        StaffType* stVisibility = item->staff()->staffType(item->tick());
        bool show = stVisibility->genClef();            // check staff type allows clef display

        const bool endOfMeasureClef = clefSeg->rtick() == clefSeg->measure()->ticks();
        const Fraction tick = endOfMeasureClef && !item->isTrailer() ? item->tick() : clefSeg->measure()->tick();

        const Fraction tickPrev = tick - Fraction::eps();

        if (item->staff()->isJianpuStaff(tick)) {
            ldata->setShape(Shape());
            ldata->setBbox(RectF());
            ldata->symId = SymId::noSym;
            return; // Jianpu do not need to show clef
        }

        const StaffType* st = item->staff()->staffType(tick);
        const StaffType* stPrev = !tickPrev.negative() ? item->staff()->staffType(tickPrev) : nullptr;
        StaffGroup staffGroup = st->group();
        const bool hideClef = st->isTabStaff() ? conf.styleB(Sid::hideTabClefAfterFirst) : !conf.styleB(Sid::genClef);

        // if not tab, use instrument->useDrumset to set staffGroup (to allow pitched to unpitched in same staff)
        if (staffGroup != StaffGroup::TAB) {
            staffGroup = item->originPart()->instrument(item->tick())->useDrumset() ? StaffGroup::PERCUSSION : StaffGroup::STANDARD;
        }

        // check clef is compatible with staff type group:
        if (ClefInfo::staffGroup(item->clefType()) != staffGroup) {
            if (tick > Fraction(0, 1) && (!item->generated() || hideClef)) {     // if clef is not generated, hide it
                show = false;
            } else {                            // if generated, replace with initial clef type
                // TODO : instead of initial staff clef (which is assumed to be compatible)
                // use the last compatible clef previously found in staff
                const_cast<Clef*>(item)->setClefType(item->staff()->clefType(Fraction(0, 1)));
            }
        }

        // if clef not to show or not compatible with staff group
        if (!show) {
            ldata->setShape(Shape());
            ldata->setBbox(RectF());
            ldata->symId = SymId::noSym;
            LOGD("invisible clef at tick %d(%d) staff %zu",
                 item->segment()->tick().ticks(), item->segment()->tick().ticks() / 1920, item->staffIdx());
            return;
        }
        lines      = st->lines();             // init values from staff type
        lineDist   = st->lineDistance();
        stepOffset = st->stepOffset();

        const Spatium stOffset = st->yoffset();
        const Spatium stPrevOffset = stPrev && clefSeg->rtick() != Fraction(0, 1) ? stPrev->yoffset() : 0.0_sp;
        staffOffsetY = item->isHeader() ? 0.0_sp : stOffset - stPrevOffset;
    }

    double _spatium = item->spatium();
    Spatium yoff     = 0.0_sp;
    if (item->clefType() != ClefType::INVALID && item->clefType() != ClefType::MAX) {
        ldata->symId = ClefInfo::symId(item->clefType());
        yoff = lineDist * (5 - ClefInfo::line(item->clefType()));
    } else {
        ldata->symId = SymId::noSym;
    }

    switch (item->clefType()) {
    case ClefType::C_19C:                                    // 19th C clef is like a G clef
        yoff = lineDist * 1.5;
        break;
    case ClefType::TAB:                                     // TAB clef
    case ClefType::TAB4:                                    // TAB clef 4 strings
    case ClefType::TAB_SERIF:                               // TAB clef alternate style
    case ClefType::TAB4_SERIF:                              // TAB clef alternate style
        // on tablature, position clef at half the number of spaces * line distance
        yoff = lineDist * (lines - 1) * .5;
        stepOffset = 0;           //  ignore stepOffset for TAB and percussion clefs
        break;
    case ClefType::PERC:                                   // percussion clefs
    case ClefType::PERC2:
        yoff = lineDist * (lines - 1) * 0.5;
        stepOffset = 0;
        break;
    case ClefType::INVALID:
    case ClefType::MAX:
        LOGD("Clef::layout: invalid type");
        return;
    default:
        break;
    }
    // clefs on palette or at start of system/measure are left aligned
    // other clefs are right aligned
    Shape shape(item->symShapeWithCutouts(ldata->symId));
    bool isMidMeasureClef = item->isMidMeasureClef();
    double x = isMidMeasureClef ? -shape.right() : 0.0;
    ldata->setPos(PointF(x, (yoff + (Spatium(stepOffset) * 0.5) + staffOffsetY).toAbsolute(_spatium)));
    if (item->isMidMeasureClef()) {
        ldata->setShape(shape);
    } else {
        ldata->setBbox(item->symBbox(ldata->symId));
    }
}

void TLayout::layoutCapo(const Capo* item, Capo::LayoutData* ldata, const LayoutContext&)
{
    LAYOUT_CALL_ITEM(item);
    //! NOTE Looks like it doesn't belong here
    if (item->shouldAutomaticallyGenerateText() || item->empty()) {
        if (const Part* part = item->originPart()) {
            if (const StringData* stringData = part->stringData(item->tick(), item->staff()->idx())) {
                String text = item->generateText(stringData->strings());
                const_cast<Capo*>(item)->setXmlText(text);
            }
        }
    }

    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace()) {
        const Segment* s = item->segment();
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutDeadSlapped(const DeadSlapped* item, DeadSlapped::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    const double deadSlappedWidth = item->spatium() * 2;
    RectF rect = RectF(0, 0, deadSlappedWidth, item->staff()->staffHeight());
    ldata->setBbox(rect);
    ldata->setPos(PointF());

    // fillPath
    {
        constexpr double crossThinknessPercentage = 0.1;
        double height = rect.height();
        double width = rect.width();
        double crossThickness = width * crossThinknessPercentage;

        PointF topLeft = PointF(rect.x(), rect.y());
        PointF bottomRight = topLeft + PointF(width, height);
        PointF topRight = topLeft + PointF(width, 0);
        PointF bottomLeft = topLeft + PointF(0, height);
        PointF offsetX = PointF(crossThickness, 0);

        PainterPath path1;
        path1.moveTo(topLeft);
        path1.lineTo(topLeft + offsetX);
        path1.lineTo(bottomRight);
        path1.lineTo(bottomRight - offsetX);
        path1.lineTo(topLeft);

        PainterPath path2;
        path2.moveTo(topRight);
        path2.lineTo(topRight - offsetX);
        path2.lineTo(bottomLeft);
        path2.lineTo(bottomLeft + offsetX);
        path2.lineTo(topRight);

        ldata->path1 = path1;
        ldata->path2 = path2;
    }
}

void TLayout::layoutJianpuDurationLine(JianpuDurationLine* item, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    double mag = item->mag();
    JianpuDurationLine::LayoutData* ldata = item->mutldata();
    ldata->setMag(mag);
    ldata->lineWidth = ctx.conf().styleAbsolute(Sid::jianpuDurationLineThickness) * mag;
    if (item->staff()) {
        const_cast<JianpuDurationLine*>(item)->setColor(item->staff()->staffType(item->tick())->color());
    }

    double w2 = ldata->lineWidth * .5;
    ldata->setBbox(0, -w2, ldata->len, 2 * w2);
}

void TLayout::layoutDynamic(Dynamic* item, Dynamic::LayoutData* ldata, const LayoutConfiguration& conf)
{
    DynamicsLayout::layoutDynamic(item, ldata, conf);
}

void TLayout::layoutExpression(const Expression* item, Expression::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    const_cast<Expression*>(item)->setPlacementBasedOnVoiceAssignment(item->style().styleV(
                                                                          Sid::dynamicsHairpinVoiceBasedPlacement).value<DirectionV>());

    TextLayout::layoutBaseTextBase(item, ldata);

    const Segment* segment = item->segment();

    if (item->align().horizontal != AlignH::LEFT) {
        Chord* chordToAlign = nullptr;
        // Look for chord in this staff
        track_idx_t startTrack = track2staff(item->staffIdx());
        track_idx_t endTrack = startTrack + VOICES;
        for (track_idx_t track = startTrack; track < endTrack; ++track) {
            EngravingItem* e = segment->element(track);
            if (e && e->isChord()) {
                chordToAlign = toChord(e);
                break;
            }
        }

        if (chordToAlign && !chordToAlign->notes().empty()) {
            const Note* note = chordToAlign->notes().at(0);
            double headWidth = note->headWidth();
            bool center = item->align().horizontal == AlignH::HCENTER;
            ldata->moveX(headWidth * (center ? 0.5 : 1));
        }
    }

    ldata->disconnectSnappedItems();

    if (!item->autoplace()) {
        return;
    }

    const Segment* s = item->segment();
    const Measure* m = s->measure();
    LD_CONDITION(ldata->isSetPos());
    LD_CONDITION(m->ldata()->isSetPos());
    LD_CONDITION(s->ldata()->isSetPos());

    Dynamic* dynamic = toDynamic(segment->findAnnotation(ElementType::DYNAMIC, item->track(), item->track()));
    if (!dynamic) {
        Segment* timeTickSeg = m->findSegmentR(SegmentType::TimeTick, s->rtick());
        dynamic = timeTickSeg ? toDynamic(timeTickSeg->findAnnotation(ElementType::DYNAMIC, item->track(), item->track())) : nullptr;
    }
    if (!dynamic || dynamic->placeAbove() != item->placeAbove() || dynamic->voiceAssignment() != item->voiceAssignment()
        || !dynamic->visible()) {
        Autoplace::autoplaceSegmentElement(item, ldata);
        return;
    }

    LD_CONDITION(dynamic->ldata()->isSetBbox()); // dynamic->shape()
    LD_CONDITION(dynamic->ldata()->isSetPos());

    // If there is a dynamic on same segment and track make space for it horizontally
    double padding = item->computeDynamicExpressionDistance(dynamic);
    double dynamicRight = dynamic->shape().translate(dynamic->pos()).right();
    double expressionLeft = item->shape().bbox().translated(item->pos()).left();
    double difference = expressionLeft - dynamicRight - padding;
    ldata->moveX(-difference);

    if (item->snapToDynamics()) {
        ldata->connectItemSnappedBefore(dynamic);
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutFermata(const Fermata* item, Fermata::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    const StaffType* stType = item->staffType();
    if (stType && stType->isHiddenElementOnTab(Sid::fermataShowTabCommon, Sid::fermataShowTabSimple)) {
        ldata->setIsSkipDraw(true);
        for (Parenthesis* p : { item->leftParen(), item->rightParen() }) {
            if (p) {
                p->mutldata()->reset();
                p->mutldata()->setIsSkipDraw(true);
            }
        }
        return;
    }
    ldata->setIsSkipDraw(false);
    ldata->setPos(PointF());

    double x = 0.0;
    double y = item->placeAbove() ? 0.0 : item->staff()->staffHeight(item->tick());
    const Segment* s = item->segment();
    const track_idx_t layoutParentTrack = s->isType(SegmentType::BarLineTypes) ? item->staffIdx() * VOICES : item->track();
    const EngravingItem* e = s->element(layoutParentTrack);

    if (e) {
        LD_CONDITION(e->ldata()->isSetBbox()); // e->shape()
        LD_CONDITION(e->ldata()->isSetPos());

        if (e->isChord()) {
            const Chord* chord = toChord(e);
            x = chord->x() + ChordLayout::centerX(chord);
        } else if (e->isRest()) {
            const Rest* rest = toRest(e);
            x = rest->x() + rest->centerX();
        } else {
            x = e->x() + e->shape().left() + e->width() * item->staff()->staffMag(Fraction(0, 1)) * .5;
        }
    }

    ldata->symId = Fermata::symIdForFermataType(item->fermataType(), item->placeAbove());
    ldata->setShape(Shape(item->symBbox(ldata->symId), item));
    x -= 0.5 * ldata->bbox().width();

    ldata->setPos(x, y);

    PointF defaultPos = item->defaultPos();
    ldata->move(defaultPos);

    // Lay out Fermata parentheses before Autoplace so fermata + brackets shift and protect the staff skyline together.
    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
        Shape combined = ldata->shape();
        for (const Parenthesis* p : { item->leftParen(), item->rightParen() }) {
            if (p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                combined.add(p->shape().translated(p->pos()));
            }
        }
        ldata->setShape(combined);
    }

    if (item->autoplace()) {
        const Segment* s2 = item->segment();
        const Measure* m = s2->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s2->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

//---------------------------------------------------------
//   FiguredBassItem layout
//    creates the display text (set as element text) and computes
//    the horiz. offset needed to align the right part as well as the vert. offset
//---------------------------------------------------------
void TLayout::layoutFiguredBassItem(const FiguredBassItem* item, FiguredBassItem::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    // construct font metrics
    int fontIdx = 0;
    Font f(FiguredBass::FBFonts().at(fontIdx).family, Font::Type::Tablature);

    // font size in pixels, scaled according to spatium()
    // (use the same font selection as used in draw() below)
    double m = ctx.conf().styleD(Sid::figuredBassFontSize) * item->spatium() / item->defaultSpatium();
    f.setPointSizeF(m);
    FontMetrics fm(f);

    String str;
    double x = item->symWidth(SymId::noteheadBlack) * .5;
    double x1 = 0.0;
    double x2 = 0.0;

    // create display text
    int font = 0;
    int style = ctx.conf().styleI(Sid::figuredBassStyle);

    if (item->parenth1() != FiguredBassItem::Parenthesis::NONE) {
        str.append(FiguredBass::FBFonts().at(font).displayParenthesis[int(item->parenth1())]);
    }

    // prefix
    if (item->prefix() != FiguredBassItem::Modifier::NONE) {
        // if no digit, the string created so far 'hangs' to the left of the note
        if (item->digit() == FBIDigitNone) {
            x1 = fm.width(str);
        }
        str.append(FiguredBass::FBFonts().at(font).displayAccidental[int(item->prefix())]);
        // if no digit, the string from here onward 'hangs' to the right of the note
        if (item->digit() == FBIDigitNone) {
            x2 = fm.width(str);
        }
    }

    if (item->parenth2() != FiguredBassItem::Parenthesis::NONE) {
        str.append(FiguredBass::FBFonts().at(font).displayParenthesis[int(item->parenth2())]);
    }

    // digit
    if (item->digit() != FBIDigitNone) {
        // if some digit, the string created so far 'hangs' to the left of the note
        x1 = fm.width(str);
        // if suffix is a combining shape, combine it with digit (multi-digit numbers cannot be combined)
        // unless there is a parenthesis in between
        if ((item->digit() < 10)
            && (item->suffix() == FiguredBassItem::Modifier::CROSS
                || item->suffix() == FiguredBassItem::Modifier::BACKSLASH
                || item->suffix() == FiguredBassItem::Modifier::SLASH)
            && item->parenth3() == FiguredBassItem::Parenthesis::NONE) {
            str.append(FiguredBass::FBFonts().at(font).displayDigit[style][item->digit()][int(item->suffix())
                                                                                          - (int(FiguredBassItem::Modifier::CROSS)
                                                                                             - 1)]);
        }
        // if several digits or no shape combination, convert _digit to font styled chars
        else {
            String digits;
            int digit = item->digit();
            while (true) {
                digits.prepend(FiguredBass::FBFonts().at(font).displayDigit[style][(digit % 10)][0]);
                digit /= 10;
                if (digit == 0) {
                    break;
                }
            }
            str.append(digits);
        }
        // if some digit, the string from here onward 'hangs' to the right of the note
        x2 = fm.width(str);
    }

    if (item->parenth3() != FiguredBassItem::Parenthesis::NONE) {
        str.append(FiguredBass::FBFonts().at(font).displayParenthesis[int(item->parenth3())]);
    }

    // suffix
    // append only if non-combining shape or cannot combine (no digit or parenthesis in between)
    if (item->suffix() != FiguredBassItem::Modifier::NONE
        && ((item->suffix() != FiguredBassItem::Modifier::CROSS
             && item->suffix() != FiguredBassItem::Modifier::BACKSLASH
             && item->suffix() != FiguredBassItem::Modifier::SLASH)
            || item->digit() == FBIDigitNone
            || item->parenth3() != FiguredBassItem::Parenthesis::NONE)) {
        str.append(FiguredBass::FBFonts().at(font).displayAccidental[int(item->suffix())]);
    }

    if (item->parenth4() != FiguredBassItem::Parenthesis::NONE) {
        str.append(FiguredBass::FBFonts().at(font).displayParenthesis[int(item->parenth4())]);
    }

    //! NOTE Look like, this text not layout data (not depends by position)
    ldata->displayText = str;             // this text will be displayed

    if (str.size()) {                     // if some text
        x = x - (x1 + x2) * 0.5;          // position the text so that [x1<-->x2] is centered below the note
    } else {                              // if no text (but possibly a line)
        x = 0;                            // start at note left margin
    }
    // vertical position
    double h = fm.lineSpacing();
    h *= ctx.conf().styleD(Sid::figuredBassLineHeight);
    double y = 0.0;
    if (ctx.conf().styleI(Sid::figuredBassAlignment) == 0) {          // top alignment: stack down from first item
        y = h * item->ord();
    } else {                                                      // bottom alignment: stack up from last item
        y = -h * (item->figuredBass()->itemsCount() - item->ord());
    }
    ldata->setPos(x, y);
    // determine bbox from text width
//      w = fm.width(str);
    double w = fm.width(str);
    ldata->textWidth = w;
    // if there is a cont.line, extend width to cover the whole FB element duration line
    int lineLen = 0;
    if (item->contLine() != FiguredBassItem::ContLine::NONE
        && (lineLen = item->figuredBass()->ldata()->lineLength(0)) > w) {
        w = lineLen;
    }
    ldata->setBbox(0, 0, w, h);
}

//    lays out the duration indicator line(s), filling the _lineLengths array
//    and the length of printed lines (used by continuation lines)

static void layoutLines(const FiguredBass* item, FiguredBass::LayoutData* ldata, const LayoutContext& ctx)
{
    std::vector<double> lineLengths = ldata->lineLengths;
    if (item->ticks() <= Fraction(0, 1) || !item->segment()) {
        lineLengths.resize(1);                             // be sure to always have
        lineLengths[0] = 0;                                // at least 1 item in array
        ldata->lineLengths = lineLengths;
        return;
    }

    ChordRest* lastCR  = nullptr;                         // the last ChordRest of this
    Segment* nextSegm = nullptr;                          // the Segment beyond this' segment
    Fraction nextTick = item->segment()->tick() + item->ticks();       // the tick beyond this' duration

    // locate the measure containing the last tick of this; it is either:
    // the same measure containing nextTick, if nextTick is not the first tick of a measure
    //    (and line should stop right before it)
    // or the previous measure, if nextTick is the first tick of a measure
    //    (and line should stop before any measure terminal segment (bar, clef, ...) )

    const Measure* m = ctx.dom().tick2measure(nextTick - Fraction::eps());
    if (m) {
        // locate the first segment (of ANY type) right after this' last tick
        for (nextSegm = m->first(SegmentType::All); nextSegm; nextSegm = nextSegm->next()) {
            if (nextSegm->tick() >= nextTick) {
                break;
            }
        }
        // locate the last ChordRest of this
        if (nextSegm) {
            track_idx_t startTrack = trackZeroVoice(item->track());
            track_idx_t endTrack = startTrack + VOICES;
            for (const Segment* seg = nextSegm->prev1(); seg; seg = seg->prev1()) {
                for (track_idx_t t = startTrack; t < endTrack; ++t) {
                    EngravingItem* el = seg->element(t);
                    if (el && el->isChordRest()) {
                        lastCR = toChordRest(el);
                        break;
                    }
                }
                if (lastCR) {
                    break;
                }
            }
        }
    }
    if (!m || !nextSegm) {
        LOGD("FiguredBass layout: no segment found for tick %d", nextTick.ticks());
        lineLengths.resize(1);                             // be sure to always have
        lineLengths[0] = 0;                                // at least 1 item in array
        ldata->lineLengths = lineLengths;
        return;
    }

    // get length of printed lines from horiz. page position of lastCR
    // (enter a bit 'into' the ChordRest for clarity)
    double printedLineLength = lastCR ? lastCR->pageX() - item->pageX() + 1.5 * item->spatium() : 3 * item->spatium();
    ldata->printedLineLength = printedLineLength;

    // get duration indicator line from page position of nextSegm
    // TODO: lines on the following systems, when the duration ends on another system. The systems after
    // the item's own may not have been laid out yet, so this needs an approach like that for spanners.
    if (nextSegm->measure()->system() != item->segment()->measure()->system()) {
        nextSegm = item->segment()->next1();
    }
    int len = nextSegm->pageX() - item->pageX() - 4;               // stop 4 raster units before next segm
    ldata->lineLengths = { static_cast<double>(len) };
}

void TLayout::layoutFiguredBass(const FiguredBass* item, FiguredBass::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    // VERTICAL POSITION:
    const double y = ctx.conf().styleD(Sid::figuredBassYOffset) * item->spatium();
    ldata->setPos(PointF(0.0, y));

    // BOUNDING BOX and individual item layout (if required)
    TextLayout::layoutBaseTextBase1(item, ldata);  // prepare structs and data expected by Text methods
    ldata->move(item->defaultPos());
    // if element could be parsed into items, layout each element
    // Items list will be empty in edit mode (see FiguredBass::startEdit).
    // TODO: consider disabling specific layout in case text style is changed (tid() != TextStyleName::FIGURED_BASS).
    if (item->items().size() > 0) {
        Shape shape;
        layoutLines(item, ldata, ctx);
        // layout each item and enlarge bbox to include items bboxes
        for (FiguredBassItem* fit : item->items()) {
            FiguredBassItem::LayoutData* fildata = fit->mutldata();
            layoutFiguredBassItem(fit, fildata, ctx);
            shape.add(fildata->bbox().translated(fit->pos()), fit);
        }
        ldata->setShape(shape);
    }

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutFingering(const Fingering* item, Fingering::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    Fraction tick = item->ownershipParentItem()->tick();
    const Staff* st = item->staff();
    if (st && st->isTabStaff(tick)
        && (!st->staffType(tick)->showTabFingering() || item->textStyleType() == TextStyleType::STRING_NUMBER)) {
        ldata->setIsSkipDraw(true);
        for (Parenthesis* p : { item->leftParen(), item->rightParen() }) {
            if (p) {
                p->mutldata()->reset();
                p->mutldata()->setIsSkipDraw(true);
            }
        }
        return;
    }
    ldata->setIsSkipDraw(false);

    TextLayout::layoutBaseTextBase(item, ldata);
    ldata->setPosY(0.0); // handle placement below

    if (item->autoplace()) {
        const Note* note  = item->note();
        const Chord* chord = note->chord();

        bool voices  = chord->measure()->hasVoices(chord->staffIdx(), chord->tick(), chord->actualTicks());
        bool tight   = voices && chord->notes().size() == 1 && !chord->beam() && item->textStyleType() != TextStyleType::STRING_NUMBER;

        double headWidth = note->bboxRightPos();

        // temporarily exclude self from chord shape
        const_cast<Fingering*>(item)->setAutoplace(false);

        if (item->layoutType() == ElementType::CHORD) {
            bool above = item->placeAbove();
            const Stem* stem = chord->stem();
            const Segment* segment = chord->segment();
            const Measure* measure = segment->measure();
            double sp = item->spatium();
            double md = item->minDistance().val() * sp;
            const SysStaff* ss = measure->system()->staff(chord->vStaffIdx());
            const Staff* vStaff = chord->staff();           // TODO: use current height at tick

            LD_CONDITION(measure->ldata()->isSetPos());
            LD_CONDITION(segment->ldata()->isSetPos());
            LD_CONDITION(chord->ldata()->isSetPos());
            LD_CONDITION(note->ldata()->isSetPos());
            LD_CONDITION(note->ldata()->isSetBbox());
            //! NOTE A lot of spam
            // LD_CONDITION(note->ldata()->mirror.has_value());
            if (stem) {
                LD_CONDITION(stem->ldata()->isSetPos());
                LD_CONDITION(stem->ldata()->isSetBbox());
            }
            LD_CONDITION(chord->upNote()->ldata()->isSetBbox());
            LD_CONDITION(chord->upNote()->ldata()->isSetPos());
            LD_CONDITION(chord->downNote()->ldata()->isSetBbox());
            LD_CONDITION(chord->downNote()->ldata()->isSetPos());

            if (note->ldata()->mirror.value(LD_ACCESS::BAD)) {
                ldata->moveX(-note->ldata()->pos().x());
            }
            ldata->moveX(headWidth * .5);
            if (above) {
                if (tight) {
                    if (chord->stem()) {
                        ldata->moveX(-0.8 * sp);
                    }
                    ldata->moveY(-1.5 * sp);
                } else {
                    RectF r = ldata->bbox().translated(measure->pos() + segment->pos() + chord->pos() + note->pos() + item->pos());
                    SkylineLine sk(false);
                    sk.add(r, const_cast<Fingering*>(item));
                    double d = sk.minDistance(ss->skyline().north());
                    double yd = 0.0;
                    if (d > 0.0 && item->isStyled(Pid::MIN_DISTANCE)) {
                        yd -= d + item->ldata()->bbox().height() * .25;
                    }
                    // force extra space above staff & chord (but not other fingerings)
                    double top = 0.0;
                    if (chord->up() && chord->beam() && stem) {
                        top = std::min(0.0, stem->y() + stem->ldata()->bbox().top());
                    } else {
                        const Note* un = chord->upNote();
                        top = std::min(0.0, un->y() + un->ldata()->bbox().top());
                    }
                    top -= md;
                    double diff = (ldata->bbox().bottom() + ldata->pos().y() + yd + note->y()) - top;
                    if (diff > 0.0) {
                        yd -= diff;
                    }
                    ldata->moveY(yd);
                }
            } else {
                if (tight) {
                    if (chord->stem()) {
                        ldata->moveX(0.8 * sp);
                    }
                    ldata->moveY(1.5 * sp);
                } else {
                    RectF r = ldata->bbox().translated(measure->pos() + segment->pos() + chord->pos() + note->pos() + item->pos());
                    SkylineLine sk(true);
                    sk.add(r, const_cast<Fingering*>(item));
                    double d = ss->skyline().south().minDistance(sk);
                    double yd = 0.0;
                    if (d > 0.0 && item->isStyled(Pid::MIN_DISTANCE)) {
                        yd += d + item->ldata()->bbox().height() * .25;
                    }
                    // force extra space below staff & chord (but not other fingerings)
                    double bottom;
                    if (!chord->up() && chord->beam() && stem) {
                        bottom = std::max(vStaff->staffHeight(item->tick()), stem->y() + stem->ldata()->bbox().bottom());
                    } else {
                        const Note* dn = chord->downNote();
                        bottom = std::max(vStaff->staffHeight(item->tick()), dn->y() + dn->ldata()->bbox().bottom());
                    }
                    bottom += md;
                    double diff = bottom - (ldata->bbox().top() + ldata->pos().y() + yd + note->y());
                    if (diff > 0.0) {
                        yd += diff;
                    }
                    ldata->moveY(yd);
                }
            }
        } else if (item->textStyleType() == TextStyleType::LH_GUITAR_FINGERING) {
            // place to left of note
            double left = note->shape().left();
            if (left + note->x() < 0.0) {
                ldata->moveX(left);
            } else {
                ldata->moveX(-note->x());
            }
        }
        // for other fingering styles, do not autoplace

        // restore autoplace
        const_cast<Fingering*>(item)->setAutoplace(true);
    }
}

void TLayout::layoutFretDiagram(const FretDiagram* item, FretDiagram::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    double spatium  = item->spatium() * item->userMag();
    ldata->stringLineWidth = spatium * 0.08;
    ldata->nutLineWidth = ((item->fretOffset() || !item->showNut()) ? ldata->stringLineWidth
                           : ctx.conf().styleAbsolute(Sid::fretNutThickness) * item->userMag());
    ldata->nutY = -0.5 * (ldata->nutLineWidth - ldata->stringLineWidth);
    ldata->stringDist = ctx.conf().styleAbsolute(Sid::fretStringSpacing) * item->userMag();
    ldata->fretDist = ctx.conf().styleAbsolute(Sid::fretFretSpacing) * item->userMag();
    ldata->markerSize = ldata->stringDist * .8;
    ldata->markerY = ldata->nutY - 0.5 * ldata->nutLineWidth - ldata->markerSize - 0.20 * spatium;
    bool extendedStyle = item->style().styleB(Sid::fretStyleExtended);
    ldata->stringExtendTop = item->fretOffset() && extendedStyle ? -spatium * .2 : 0.0;
    ldata->stringExtendBottom = extendedStyle ? 0.5 * ldata->fretDist : 0.0;
    ldata->dotDiameter = ctx.conf().styleAbsolute(Sid::fretDotSpatiumSize) * item->userMag();
    ldata->gridHeight = 0.0;

    double shapeMarginAboveDiagram = ldata->fretDist * 1.5;
    double w = ldata->stringDist * (item->strings() - 1) + ldata->markerSize;
    double h = item->frets() * ldata->fretDist + ldata->stringExtendBottom + 0.5 * ldata->stringLineWidth + shapeMarginAboveDiagram;
    double y = -shapeMarginAboveDiagram;
    double x = -(ldata->markerSize * .5);

    bool isVertical = item->orientation() == Orientation::VERTICAL;

    // Allocate space for fret offset number
    if (item->fretOffset() > 0) {
        double padding = 0.4 * ldata->stringDist;
        for (auto i : item->barres()) {
            FretItem::Barre barre = i.second;
            if (!barre.exists()) {
                continue;
            }
            if ((barre.startString == 0 && item->numPos() == 0)
                || ((barre.endString == -1 || barre.endString == item->strings() - 1) && item->numPos() == 1)) {
                padding += 0.20 * ldata->dotDiameter * ctx.conf().styleD(Sid::barreLineWidth);
                break;
            }
        }
        Font scaledFont(item->fretNumFont());
        FontMetrics fm2(scaledFont);
        String fretText = String::number(item->fretOffset() + 1);
        if (ctx.conf().styleB(Sid::fretUseCustomSuffix)) {
            fretText += ctx.conf().styleSt(Sid::fretCustomSuffix);
        }
        ldata->fretText = fretText;
        double numw = isVertical ? fm2.width(fretText) : fm2.tightBoundingRect(fretText).height();
        double xdiff = numw + padding;
        w += xdiff;
        x += (item->numPos() == 0) == isVertical ? -xdiff : 0;
        ldata->fretNumPadding = padding;
    }

    if (!isVertical) {
        double tempW = w,
               tempX = x;
        w = h;
        h = tempW;
        x = y;
        y = tempX;
    }

    // When changing how bbox is calculated, don't forget to update the centerX and rightX methods too.
    Shape shape;
    shape.add(RectF(x, y, w, h), item);

    ldata->gridHeight = h;

    ldata->fingeringItems.clear();
    if (item->showFingering()) {
        const double padding = 0.2 * spatium;
        Font fingeringFont = item->fingeringFont();
        FontMetrics fontMetrics(fingeringFont);
        double fontHeight = fontMetrics.capHeight();
        for (size_t i = 0; i < item->fingering().size(); ++i) {
            int finger = item->fingering()[i];
            if (finger == 0) {
                continue;
            }
            String fingerS = String::number(finger);
            double width = fontMetrics.width(fingerS);
            double digitHeight = fontMetrics.tightBoundingRect(fingerS).height();
            double xOff = -0.5 * width;
            double fingerX = isVertical ? (item->strings() - i - 1) * ldata->stringDist + xOff : x + w + padding;
            double fingerY = isVertical ? y + h + fontHeight + padding : i * ldata->stringDist + 0.5 * digitHeight;
            ldata->fingeringItems.push_back(FretDiagram::FingeringItem(fingerS, PointF(fingerX, fingerY)));
            shape.add(ShapeElement(fontMetrics.tightBoundingRect(fingerS).translated(PointF(fingerX, fingerY)), item));
        }
    }

    ldata->setShape(shape);

    if (item->ownershipParent()->isSegment()) {
        // We need to get the width of the notehead/rest in order to position the fret diagram correctly
        Segment* pSeg = item->segment();
        double noteheadWidth = 0.0;
        if (pSeg->isChordRestType()) {
            staff_idx_t idx = item->staff()->idx();
            for (EngravingItem* e = pSeg->firstElementOfSegment(idx); e; e = pSeg->nextElementOfSegment(e, idx)) {
                if (e->isRest()) {
                    const Rest* r = toRest(e);
                    LD_CONDITION(r->ldata()->sym.has_value());
                    noteheadWidth = item->symWidth(r->ldata()->sym());
                    break;
                } else if (e->isNote()) {
                    Note* n = toNote(e);
                    noteheadWidth = n->headWidth();
                    break;
                }
            }
        }
        if (RealIsNull(noteheadWidth)) {
            // If note or rest not found, use standard notehead width
            noteheadWidth = item->symWidth(SymId::noteheadBlack);
        }

        ldata->setPos((noteheadWidth - item->mainWidth()) / 2, -(ldata->shape().bottom() + item->styleP(Sid::fretY)));
    }

    // Lay out FretDiagram parentheses before embedded Harmony placement so Harmony clears the diagram brackets
    // while keeping the embedded Harmony outside the FretDiagram parentheses.
    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
        Shape combined = ldata->shape();
        for (const Parenthesis* p : { item->leftParen(), item->rightParen() }) {
            if (p && p->addToSkyline() && !p->ldata()->isSkipDraw() && !p->shape().empty()) {
                combined.add(p->shape().translated(p->pos()));
            }
        }
        ldata->setShape(combined);
    }

    Harmony* harmony = item->harmony();
    if (harmony) {
        TLayout::layoutHarmony(harmony, harmony->mutldata(), ctx);
        if (item->visible() && harmony->autoplace()) {
            RectF harmBbox = harmony->ldata()->bbox().translated(harmony->pos());
            for (const Parenthesis* p : { harmony->leftParen(), harmony->rightParen() }) {
                if (p && !p->ldata()->isSkipDraw() && p->ldata()->bbox().isValid()) {
                    harmBbox.unite(p->ldata()->bbox().translated(p->pos() + harmony->pos()));
                }
            }
            double vertDist = ldata->bbox().top() - harmBbox.bottom();
            double diff = vertDist - harmony->minDistance().val() * item->spatium();
            if (diff < 0) {
                harmony->mutldata()->moveY(diff);
            }
        }
    }

    ldata->slurPaths.clear();
    for (auto i : item->barres()) {
        FretItem::Barre barre = i.second;
        if (!barre.exists()) {
            continue;
        }
        int startString = barre.startString;
        int endString = barre.endString != -1 ? barre.endString : item->strings() - 1;
        int fret = i.first;
        bool slurStyleBarre = ctx.conf().styleB(Sid::barreAppearanceSlur);
        for (int string = startString; string <= endString; ++string) {
            if (slurStyleBarre) {
                const_cast<FretDiagram*>(item)->addDotForDotStyleBarre(string, fret);
            } else {
                const_cast<FretDiagram*>(item)->removeDotForDotStyleBarre(string, fret);
            }
        }
        int length = endString - startString;
        double insetX = (length < 2 ? 1.25 : 2) * ldata->stringLineWidth;
        double insetY = fret == 1 ? ldata->nutLineWidth + ldata->stringLineWidth : length < 2 ? 2 * ldata->stringLineWidth : insetX;
        double startX = startString * ldata->stringDist + insetX;
        double endX = (endString) * ldata->stringDist - insetX;
        double shoulderXoffset = 0.2 * (endX - startX);
        double startEndY = (fret - 1) * ldata->fretDist - insetY;
        double shoulderY = startEndY - (length < 2 ? 0.3 : length < 3 ? 0.4 : 0.5) * ldata->fretDist;
        double slurThickness = (length < 2 ? 0.08 : 0.1) * item->spatium() * item->userMag();
        double shoulderYfor = shoulderY - slurThickness;
        double shoulderYback = shoulderY + slurThickness;
        PointF bezier1for = PointF(startX + shoulderXoffset, shoulderYfor);
        PointF bezier2for = PointF(endX - shoulderXoffset, shoulderYfor);
        PointF bezier1back = PointF(startX + shoulderXoffset, shoulderYback);
        PointF bezier2back = PointF(endX - shoulderXoffset, shoulderYback);
        PainterPath slurPath = PainterPath();
        slurPath.moveTo(startX, startEndY);
        slurPath.cubicTo(bezier1for, bezier2for, PointF(endX, startEndY));
        slurPath.cubicTo(bezier2back, bezier1back, PointF(startX, startEndY));
        ldata->slurPaths.push_back(slurPath);
    }
}

void TLayout::layoutGlissando(Glissando* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    if (item->startElement()) {
        item->setTick(item->startElement()->tick());
    }

    if (item->endElement()) {
        item->setTick2(item->endElement()->tick());
    }

    TLayout::layoutLine(const_cast<Glissando*>(item), ctx);

    if (item->spannerSegments().empty()) {
        LOGD("no segments");
        return;
    }
    Glissando::LayoutData* ldata = item->mutldata();
    ldata->setPos(0.0, 0.0);

    String instrId = item->staff()->part()->instrumentId(item->tick());
    bool harpStaff = instrId == "harp";
    if (!item->isHarpGliss().has_value()) {
        item->setIsHarpGliss(harpStaff);
    } else {
        if (harpStaff != item->isHarpGliss().value()) {
            // Preserve whether this gliss has its default playback style
            bool defaultStyle = false;
            if (item->isStyled(Pid::GLISS_STYLE)) {
                defaultStyle = true;
            }
            item->setIsHarpGliss(harpStaff);
            if (defaultStyle) {
                item->resetProperty(Pid::GLISS_STYLE);
            }

            // Make sure harp glisses can only be diatonic and chromatic
            GlissandoStyle glissStyle = item->glissandoStyle();
            if (item->isHarpGliss().value()
                && (glissStyle != GlissandoStyle::DIATONIC
                    && glissStyle != GlissandoStyle::CHROMATIC)) {
                item->setGlissandoStyle(GlissandoStyle::DIATONIC);
            }
        }
    }

    layoutNoteAnchoredLine(item, ldata, ctx);

    ChordLayout::addLineAttachPoints(item);
}

void TLayout::layoutGlissandoSegment(GlissandoSegment* item, LayoutContext&)
{
    LAYOUT_CALL_ITEM(item);

    GlissandoSegment::LayoutData* ldata = item->mutldata();
    if (item->pos2().x() <= 0) {
        ldata->setBbox(RectF());
        return;
    }

    if (item->staff()) {
        ldata->setMag(item->staff()->staffMag(item->tick()));
    }
    RectF r = RectF(0.0, 0.0, item->pos2().x(), item->pos2().y()).normalized();
    double lw = item->absoluteFromSpatium(item->lineWidth()) * .5;
    item->setbbox(r.adjusted(-lw, -lw, lw, lw));
}

void TLayout::layoutGraceNotesGroup(GraceNotesGroup* item, LayoutContext& ctx)
{
    const StaffType* staffType = item->parent()->staffType();
    if (staffType->isTabStaff() && !item->empty()) {
        const Staff* staff = item->parent()->staff();
        if (staff->links()) {
            for (EngravingObject* linkedSt : *staff->links()) {
                Staff* linkedStaff = toStaff(linkedSt);
                if (linkedStaff->score() == staff->score() && !linkedStaff->staffType()->isTabStaff()
                    && linkedStaff->idx() < staff->idx()) {
                    // HACK: align grace notes in TAB to their linked notation staff.
                    // CAUTION: Works only if notation staff is above the TAB.
                    // TODO: refactor grace notes to allow doing this properly.
                    alignTabGraceNotesToMainStave(item, linkedStaff);
                    return;
                }
            }
        }
    }

    LAYOUT_CALL_ITEM(item);
    Shape _shape;
    for (size_t i = item->size() - 1; i != muse::nidx; --i) {
        Chord* grace = item->at(i);
        Shape graceShape = grace->shape();
        Shape groupShape = _shape;
        groupShape.remove_if([grace](ShapeElement& s) {
            if (!s.item() || (s.item()->isStem() && s.item()->vStaffIdx() != grace->vStaffIdx())) {
                return true;
            }
            return false;
        });
        double offset;
        offset = -std::max(HorizontalSpacing::minHorizontalDistance(graceShape, groupShape, grace->spatium()), 0.0);
        // Adjust spacing for cross-beam situations
        if (i < item->size() - 1 && grace->stem()) {
            Chord* prevGrace = item->at(i + 1);
            if (prevGrace->up() != grace->up()) {
                double crossCorrection = grace->notes().front()->headWidth() - grace->stem()->width();
                if (prevGrace->up() && !grace->up()) {
                    offset += crossCorrection;
                } else {
                    offset -= crossCorrection;
                }
            }
        }
        _shape.add(graceShape.translate(PointF(offset, 0.0)));
        double xpos = offset - item->parent()->rxoffset() - item->parent()->ldata()->pos().x();
        grace->setPos(xpos, 0.0);
    }

    const Segment* appendedSeg = item->appendedSegment();
    Chord* parentChord = toChord(item->parent());
    Shape staffShape = appendedSeg->staffShape(parentChord->staffIdx());
    bool isTabStaff = parentChord->staffType() && parentChord->staffType()->isTabStaff();
    if (isTabStaff) {
        staffShape.remove_if([](ShapeElement& el) {
            // Ignore stems on tab staves
            return el.item() && el.item()->isStem();
        });
    }
    double _shapeSpatium = HorizontalSpacing::shapeSpatium(_shape);
    double xPos = -HorizontalSpacing::minHorizontalDistance(_shape, staffShape, _shapeSpatium);

    // If the parent chord is cross-staff, also check against shape in the other staff and take the minimum
    if (item->parent()->staffMove() != 0) {
        double xPosCross = -HorizontalSpacing::minHorizontalDistance(_shape,
                                                                     appendedSeg->staffShape(item->parent()->vStaffIdx()),
                                                                     _shapeSpatium);
        xPos = std::min(xPos, xPosCross);
    }
    // Same if the grace note itself is cross-staff
    Chord* firstGN = item->back();
    if (firstGN->staffMove() != 0) {
        double xPosCross = -HorizontalSpacing::minHorizontalDistance(_shape,
                                                                     appendedSeg->staffShape(firstGN->vStaffIdx()),
                                                                     _shapeSpatium);
        xPos = std::min(xPos, xPosCross);
    }
    // Safety net in case the shape checks don't succeed
    xPos = std::min(xPos, -double(ctx.conf().styleAbsolute(Sid::graceToMainNoteDist) + firstGN->notes().front()->headWidth() / 2));

    item->setPos(xPos, 0.0);

    if (isTabStaff) {
        ChordLayout::layoutStem(parentChord, ctx);
    }
}

void TLayout::layoutGraceNotesGroup2(const GraceNotesGroup* item, GraceNotesGroup::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    //! NOTE A lot of spam
    // LD_CONDITION(ldata->isSetPos());

    Shape shape(Shape::Type::Composite);
    for (const Chord* grace : *item) {
        LD_CONDITION(grace->ldata()->isSetShape());
        LD_CONDITION(grace->ldata()->isSetPos());

        shape.add(grace->shape(LD_ACCESS::PASS).translate(grace->pos() - item->pos()));
    }
    ldata->setShape(shape);
}

void TLayout::alignTabGraceNotesToMainStave(GraceNotesGroup* graceNotes, const Staff* notationStaff)
{
    // HACK: align grace notes in TAB to their linked notation staff.
    // CAUTION: Works only if notation staff is above the TAB.
    // TODO: refactor grace notes to allow doing this properly.

    for (Chord* grace : *graceNotes) {
        Chord* linkedGrace = toChord(grace->findLinkedInStaff(notationStaff));
        if (!linkedGrace) {
            continue;
        }
        PointF linkedGracePos = linkedGrace->ldata()->pos();
        grace->setPos(linkedGracePos);
    }
}

void TLayout::manageTempoChangeSnapping(GradualTempoChangeSegment* item, LayoutContext& ctx)
{
    GradualTempoChangeSegment::LayoutData* ldata = item->mutldata();

    ldata->disconnectSnappedItems();
    GradualTempoChangeSegment* tempoChangeSegmentSnappedBefore = item->findElementToSnapBefore();
    if (tempoChangeSegmentSnappedBefore) {
        ldata->connectItemSnappedBefore(tempoChangeSegmentSnappedBefore);
        doLayoutGradualTempoChangeSegment(tempoChangeSegmentSnappedBefore, ctx);
    }

    TempoText* tempoTextSnappedAfter = item->findElementToSnapAfter();
    if (tempoTextSnappedAfter) {
        ldata->connectItemSnappedAfter(tempoTextSnappedAfter);
    }
}

void TLayout::doLayoutGradualTempoChangeSegment(GradualTempoChangeSegment* item, LayoutContext& ctx)
{
    GradualTempoChangeSegment::LayoutData* ldata = item->mutldata();
    ldata->setPosY(0.0);

    auto extendLineToSnappedItemAfter = [item](EngravingItem* itemAfter) {
        assert(itemAfter->isGradualTempoChangeSegment() || itemAfter->isTempoText());
        if (item->tempoChange()->adjustForRehearsalMark(false)
            || itemAfter->findAncestor(ElementType::SYSTEM) != item->system()) {
            return;
        }

        double xItemPos = itemAfter->pageX() - item->system()->pageX();
        double itemLeftEdge = xItemPos + itemAfter->ldata()->bbox().left();

        double padding = item->spatium();
        if (itemAfter->isTempoText()) {
            const double fontSizeScaleFactor = toTempoText(itemAfter)->size() / 10.0;
            padding = item->spatium() * fontSizeScaleFactor;
        } else if (itemAfter->isGradualTempoChangeSegment()) {
            Text* startText = toGradualTempoChangeSegment(itemAfter)->text();
            if (startText) {
                const double fontSizeScaleFactor = startText->size() / 10.0;
                padding = item->spatium() * fontSizeScaleFactor;
            }
        }

        double maxTempoLineEnd = itemLeftEdge - padding;
        double xEndDiff = maxTempoLineEnd - (item->pos().x() + item->pos2().x());
        item->rxpos2() += xEndDiff;
    };

    if (ldata->itemSnappedAfter() && ldata->itemSnappedAfter()->isTempoText()) {
        TempoText* tempoTextSnappedAfter = toTempoText(ldata->itemSnappedAfter());
        extendLineToSnappedItemAfter(tempoTextSnappedAfter);
    } else if (ldata->itemSnappedAfter() && ldata->itemSnappedAfter()->isGradualTempoChangeSegment()) {
        GradualTempoChangeSegment* tempoChangeSegmentSnappedAfter = toGradualTempoChangeSegment(ldata->itemSnappedAfter());
        extendLineToSnappedItemAfter(tempoChangeSegmentSnappedAfter);
    }

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutGradualTempoChangeSegment(GradualTempoChangeSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    manageTempoChangeSnapping(item, ctx);

    doLayoutGradualTempoChangeSegment(item, ctx);
}

void TLayout::layoutGradualTempoChange(GradualTempoChange* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutGuitarBend(GuitarBend* item, LayoutContext& ctx, System* system)
{
    LAYOUT_CALL_ITEM(item);
    item->computeBendAmount();

    GuitarBendLayout::updateSegmentsAndLayout(item, ctx, system);

    item->updateHoldLine();
    if (item->holdLine()) {
        GuitarBendLayout::updateSegmentsAndLayout(item->holdLine(), ctx, system);
    }
}

void TLayout::layoutGuitarBendSegment(GuitarBendSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    bool tabStaff = item->staffType()->isTabStaff();
    if (tabStaff) {
        GuitarBendLayout::layoutTabStaff(item, ctx);
    } else {
        GuitarBendLayout::layoutStandardStaff(item, ctx);
    }

    SysStaff* staff = item->system()->staff(item->staffIdx());
    Skyline& skyline = staff->skyline();
    SkylineLine& skylineLine = tabStaff ? skyline.north() : (item->guitarBend()->ldata()->up() ? skyline.north() : skyline.south());
    skylineLine.add(item->shape().translate(item->pos()));

    fillGuitarBendSegmentShape(item, item->mutldata());
}

void TLayout::fillGuitarBendSegmentShape(const GuitarBendSegment* item, GuitarBendSegment::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    Shape shape;

    const PainterPath& path = ldata->path();
    if (path.elementCount() < 2) {
        shape.add(ldata->bbox(), item);
    } else {
        shape.addPath(path, 0.5 * item->lineWidth(), 0.5 * item->spatium(), item);

        const PolygonF& arrow = ldata->arrow();
        if (!arrow.empty() && item->staff()->isTabStaff(item->tick())) {
            shape.add(arrow.boundingRect(), item);
        }
    }

    if (!item->bendText()->empty()) {
        shape.add(item->bendText()->shape().translate(item->bendText()->pos()));
    }
    ldata->setShape(shape);
}

void TLayout::layoutHairpinSegment(HairpinSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    HairpinSegment::LayoutData* ldata = item->mutldata();

    const StaffType* stType = item->staffType();

    if (stType && stType->isHiddenElementOnTab(Sid::hairpinShowTabCommon, Sid::hairpinShowTabSimple)) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);

    const double _spatium = item->spatium();

    ldata->disconnectSnappedItems();

    manageHairpinSnapping(item, ctx);

    HairpinType type = item->hairpin()->hairpinType();
    if (item->hairpin()->isLineType()) {
        item->setTwoLines(false);
        layoutTextLineBaseSegment(item, ctx);
        item->setDrawCircledTip(false);
        item->setCircledTipRadius(0.0);
    } else {
        item->setTwoLines(true);

        item->hairpin()->setBeginTextAlign({ AlignH::LEFT, AlignV::VCENTER });
        item->hairpin()->setEndTextAlign({ AlignH::RIGHT, AlignV::VCENTER });
        item->hairpin()->setBeginTextPosition(AlignH::LEFT);
        item->hairpin()->setEndTextPosition(AlignH::RIGHT);

        double x1 = 0.0;
        layoutTextLineBaseSegment(item, ctx);
        if (!item->text()->empty()) {
            x1 = item->text()->width() + _spatium * .5;
        }

        Transform t;
        double h1 = item->hairpin()->hairpinHeight().val() * _spatium * .5;
        double h2 = item->hairpin()->hairpinContHeight().val() * _spatium * .5;

        double x = item->pos2().x();
        if (!item->endText()->empty()) {
            x -= (item->endText()->width() + _spatium * .5);             // 0.5 spatium distance
        }
        if (x < _spatium) {               // minimum size of hairpin
            x = _spatium;
        }
        double y = item->pos2().y();
        double len = sqrt(x * x + y * y);
        t.rotateRadians(asin(y / len));

        item->setDrawCircledTip(item->hairpin()->hairpinCircledTip());
        item->setCircledTipRadius(item->drawCircledTip() ? 0.6 * _spatium * .5 : 0.0);

        LineF l1, l2;

        switch (type) {
        case HairpinType::CRESC_HAIRPIN: {
            switch (item->spannerSegmentType()) {
            case SpannerSegmentType::SINGLE:
            case SpannerSegmentType::BEGIN: {
                l1.setLine(x1 + item->circledTipRadius() * 2.0, 0.0, len, h1);
                l2.setLine(x1 + item->circledTipRadius() * 2.0, 0.0, len, -h1);
                PointF circledTip;
                circledTip.setX(x1 + item->circledTipRadius());
                circledTip.setY(0.0);
                item->setCircledTip(circledTip);
            } break;

            case SpannerSegmentType::MIDDLE:
            case SpannerSegmentType::END:
                item->setDrawCircledTip(false);
                l1.setLine(x1,  h2, len, h1);
                l2.setLine(x1, -h2, len, -h1);
                break;
            }
        }
        break;
        case HairpinType::DIM_HAIRPIN: {
            switch (item->spannerSegmentType()) {
            case SpannerSegmentType::SINGLE:
            case SpannerSegmentType::END: {
                l1.setLine(x1,  h1, len - item->circledTipRadius() * 2, 0.0);
                l2.setLine(x1, -h1, len - item->circledTipRadius() * 2, 0.0);
                PointF circledTip;
                circledTip.setX(len - item->circledTipRadius());
                circledTip.setY(0.0);
                item->setCircledTip(circledTip);
            } break;
            case SpannerSegmentType::BEGIN:
            case SpannerSegmentType::MIDDLE:
                item->setDrawCircledTip(false);
                l1.setLine(x1,  h1, len, +h2);
                l2.setLine(x1, -h1, len, -h2);
                break;
            }
        }
        break;
        default:
            break;
        }

        // Do Coord rotation
        l1 = t.map(l1);
        l2 = t.map(l2);
        if (item->drawCircledTip()) {
            item->setCircledTip(t.map(item->circledTip()));
        }

        ldata->points[0] = l1.p1();
        ldata->points[1] = l1.p2();
        ldata->points[2] = l2.p1();
        ldata->points[3] = l2.p2();
        ldata->npoints   = 4;

        ldata->joinedHairpin.clear();
        if (item->spannerSegmentType() != SpannerSegmentType::MIDDLE) {
            if (type == HairpinType::DIM_HAIRPIN && item->spannerSegmentType() != SpannerSegmentType::BEGIN) {
                ldata->joinedHairpin << ldata->points[0] << ldata->points[1] << ldata->points[2]; // [top-left, joint, bottom-left]
            } else if (type == HairpinType::CRESC_HAIRPIN && item->spannerSegmentType() != SpannerSegmentType::END) {
                ldata->joinedHairpin << ldata->points[1] << ldata->points[0] << ldata->points[3]; // [top-right, joint, bottom-right]
            }
        }

        RectF r = RectF(l1.p1(), l1.p2()).normalized().united(RectF(l2.p1(), l2.p2()).normalized());
        if (!item->text()->empty()) {
            r.unite(item->text()->ldata()->bbox());
        }
        if (!item->endText()->empty()) {
            r.unite(item->endText()->ldata()->bbox().translated(x + item->endText()->ldata()->bbox().width(), 0.0));
        }
        double w  = item->absoluteFromSpatium(ctx.conf().styleS(Sid::hairpinLineWidth));
        item->setbbox(r.adjusted(-w * .5, -w * .5, w, w));
    }

    if (!item->ownershipParent()) {
        item->setPos(PointF());
        item->roffset() = PointF();
        return;
    }

    if (item->autoplace()) {
        Autoplace::autoplaceSpannerSegment(item, ldata);
    }
}

void TLayout::manageHairpinSnapping(HairpinSegment* item, LayoutContext& ctx)
{
    HairpinSegment::LayoutData* ldata = item->mutldata();

    EngravingItem* possibleSnapBeforeElement = nullptr;
    EngravingItem* possibleSnapAfterElement = nullptr;
    if (item->isSingleBeginType()) {
        possibleSnapBeforeElement = item->findElementToSnapBefore();
    }
    if (item->isSingleEndType() && item->hairpin()->ticks().isNotZero()) {
        possibleSnapAfterElement = item->findElementToSnapAfter();
    }

    bool doSnapBefore = possibleSnapBeforeElement && item->hairpin()->snapToItemBefore();
    if (doSnapBefore && possibleSnapBeforeElement->isHairpinSegment()) {
        doSnapBefore = doSnapBefore && toHairpinSegment(possibleSnapBeforeElement)->hairpin()->snapToItemAfter()
                       && possibleSnapBeforeElement->ldata()->itemSnappedBefore() != item;
    }

    if (doSnapBefore) {
        ldata->connectItemSnappedBefore(possibleSnapBeforeElement);
    }

    bool doSnapAfter = possibleSnapAfterElement && item->hairpin()->snapToItemAfter();
    if (doSnapAfter && possibleSnapAfterElement->isHairpinSegment()) {
        doSnapAfter = doSnapAfter && toHairpinSegment(possibleSnapAfterElement)->hairpin()->snapToItemBefore()
                      && possibleSnapAfterElement->ldata()->itemSnappedAfter() != item;
    }

    if (doSnapAfter) {
        ldata->connectItemSnappedAfter(possibleSnapAfterElement);
    }

    if (!item->autoplace()) {
        return;
    }

    double mag = item->staff()->staffMag(item);
    double hairpinDistToDynOrExpr = ctx.conf().style().styleAbsolute(Sid::autoplaceHairpinDynamicsDistance) * mag;

    bool makeSpaceBefore = possibleSnapBeforeElement && possibleSnapBeforeElement->isTextBase()
                           && possibleSnapBeforeElement->autoplace();

    if (makeSpaceBefore && possibleSnapBeforeElement->findAncestor(ElementType::SYSTEM) == item->system()) {
        double xItemPos = possibleSnapBeforeElement->pageX() - item->system()->pageX();
        double itemRightEdge = xItemPos + possibleSnapBeforeElement->shape().bbox().right();
        double xMinHairpinStart = itemRightEdge + hairpinDistToDynOrExpr;
        double xStartDiff = ldata->pos().x() - xMinHairpinStart;
        if (xStartDiff < 0) {
            ldata->setPosX(xMinHairpinStart);
            item->rxpos2() += xStartDiff;
        }
    }

    bool makeSpaceAfter = possibleSnapAfterElement && possibleSnapAfterElement->isTextBase()
                          && possibleSnapAfterElement->autoplace();

    if (makeSpaceAfter && possibleSnapAfterElement->findAncestor(ElementType::SYSTEM) == item->system()) {
        double xItemPos = possibleSnapAfterElement->pageX() - item->system()->pageX();
        double itemLeftEdge = xItemPos + possibleSnapAfterElement->shape().bbox().left();
        double xMaxHairpinEnd = itemLeftEdge - hairpinDistToDynOrExpr;
        double xEndDiff = xMaxHairpinEnd - (item->pos().x() + item->pos2().x());
        const double EXTEND_THRESHOLD = 3.0 * item->spatium();
        if (xEndDiff < 0) {
            item->rxpos2() += xEndDiff;
        } else if (item->hairpin()->snapToItemAfter() && xEndDiff > EXTEND_THRESHOLD) {
            item->rxpos2() += xEndDiff;
        }
    }
}

void TLayout::layoutHairpin(Hairpin* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    item->setPos(0.0, 0.0);
    layoutTextLineBase(item, ctx);
}

void TLayout::layoutHammerOnPullOff(HammerOnPullOff* item, LayoutContext& ctx)
{
    layoutSlur(toSlur(item), ctx);
}

void TLayout::layoutHammerOnPullOffSegment(HammerOnPullOffSegment* item, LayoutContext& ctx)
{
    // The layout of the slur has already been done. Here we layout the H/P letters.
    item->updateHopoText();

    System* system = item->system();
    Fraction systemEndTick = system->endTick();
    Skyline& sk = system->staff(item->staffIdx())->skyline();

    for (HammerOnPullOffText* hopoText : item->hopoText()) {
        bool above = hopoText->placeAbove();

        Align align;
        align.vertical = AlignV::BASELINE;
        align.horizontal = AlignH::HCENTER;
        hopoText->setPosition(AlignH::HCENTER);
        hopoText->setAlign(align);
        layoutItem(hopoText, ctx);

        const Chord* startChord = hopoText->startChord();
        const Chord* endChord = hopoText->endChord();
        double startX = startChord->systemPos().x() + startChord->upNote()->headWidth();
        double endX = startX;
        if (endChord->tick() < systemEndTick) {
            endX = endChord->systemPos().x();
        } else {
            // The last endChord of this segment is in next system. Use end barline instead.
            Segment* endSeg = system->lastMeasure()->last(SegmentType::BarLineTypes);
            endX = endSeg ? endSeg->systemPos().x() : endX;
        }
        if (startChord->stem() && endChord->stem() && startChord->up() == above && endChord->up() == above) {
            // Mid-way between centered on the notes and centered on the stems
            endX += (above ? 0.5 : -0.5) * endChord->upNote()->headWidth();
        }
        double centerX = 0.5 * (startX + endX);

        double vertPadding = 0.5 * item->spatium();
        Shape hopoTextShape = hopoText->ldata()->shape().translated(PointF(centerX, 0.0));
        SkylineLine& skl = above ? sk.north() : sk.south();
        SkylineLine skyline = skl.getFilteredCopy([](const ShapeElement& el) {
            return el.item() && el.item()->isArticulationFamily();
        });

        double y = above ? -skyline.minDistanceToShapeAbove(hopoTextShape) : skyline.minDistanceToShapeBelow(hopoTextShape);
        y += above ? -vertPadding : vertPadding;
        y = above ? std::min(y, -vertPadding) : std::max(y, item->staff()->staffHeight(item->tick()) + vertPadding);

        Note* startNote = above ? startChord->upNote() : startChord->downNote();
        Note* endNote = above ? endChord->upNote() : endChord->downNote();
        double yNoteLimit = above ? std::min(startNote->y(), endNote->y()) - 2 * vertPadding
                            : std::max(startNote->y(), endNote->y()) + 2 * vertPadding;
        y = above ? std::min(y, yNoteLimit) : std::max(y, yNoteLimit);

        hopoText->mutldata()->setPos(centerX, y);

        hopoTextShape.translateY(y);
        skl.add(hopoTextShape);
    }

    Shape hopoSegmentShape = item->mutldata()->shape();
    for (HammerOnPullOffText* hopoText : item->hopoText()) {
        hopoSegmentShape.add(hopoText->ldata()->shape().translated(hopoText->pos()));
    }

    item->mutldata()->setShape(hopoSegmentShape);
}

void TLayout::layoutHammerOnPullOffText(HammerOnPullOffText* item, LayoutContext& ctx)
{
    TextLayout::layoutBaseTextBase(item, ctx);
}

void TLayout::layoutHarpPedalDiagram(const HarpPedalDiagram* item, HarpPedalDiagram::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    const_cast<HarpPedalDiagram*>(item)->updateDiagramText();

    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();

        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutHarmonicMarkSegment(HarmonicMarkSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    HarmonicMarkSegment::LayoutData* ldata = item->mutldata();
    const StaffType* stType = item->staffType();
    if (stType
        && (!stType->isTabStaff()
            || stType->isHiddenElementOnTab(Sid::harmonicMarkShowTabCommon, Sid::harmonicMarkShowTabSimple))) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutHarmony(Harmony* item, Harmony::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    HarmonyLayout::layoutHarmony(item, ldata, ctx);
}

void TLayout::layoutHook(const Hook* item, Hook::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    ldata->setBbox(item->symBbox(item->sym()));
}

void TLayout::layoutImage(const Image* item, Image::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->layoutParent()) {
        return;
    }

    ldata->setPos(0.0, 0.0);
    const_cast<Image*>(item)->init();

    SizeF imageSize = item->size();

    // if autoscale && inside a box, scale to box relevant size
    if (item->autoScale()
        && ((item->layoutParent()->isHBox() || item->layoutParent()->isVBox()))) {
        const EngravingItem::LayoutData* parentLD = item->layoutParent()->ldata();

        LD_CONDITION(parentLD->isSetBbox());

        if (item->lockAspectRatio()) {
            double f = item->sizeIsSpatium() ? item->spatium() : DPMM;
            SizeF size(item->imageSize());
            double ratio = size.width() / size.height();
            double w = parentLD->bbox().width();
            double h = parentLD->bbox().height();
            if ((w / h) < ratio) {
                imageSize.setWidth(w / f);
                imageSize.setHeight((w / ratio) / f);
            } else {
                imageSize.setHeight(h / f);
                imageSize.setWidth(h * ratio / f);
            }
        } else {
            imageSize = item->pixel2size(parentLD->bbox().size());
        }
    }

    const_cast<Image*>(item)->setSize(imageSize);

    // in any case, adjust position relative to parent
    ldata->setBbox(RectF(PointF(), item->size2pixel(imageSize)));
}

void TLayout::layoutInstrumentChange(const InstrumentChange* item, InstrumentChange::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutInstrumentName(const InstrumentName* item, InstrumentName::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;
    //! NOTE There are problems, an investigation is required
//    if (ldata->isValid()) {
//        return;
//    }

    TextLayout::layoutBaseTextBase(item, ldata);
}

void TLayout::layoutJump(const Jump* item, Jump::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_CONDITION(item->layoutParent()->ldata()->isSetBbox());

    TextLayout::layoutBaseTextBase(item, ldata);

    AlignH position = item->position();

    // ignore courtesy keysig, timesig, but fall back if needed
    Measure* measure = toMeasure(item->parent());
    const BarLine* bl = measure->endBarLine();
    double xAdj = bl ? bl->segment()->x() + bl->ldata()->bbox().width() : measure->width();

    bool avoidBarline = item->staffIdx() != 0 && position != AlignH::HCENTER;
    if (avoidBarline) {
        bool startRepeat = measure->repeatStart();
        bool endRepeat = measure->repeatEnd();
        staff_idx_t blAboveIdx = item->staffIdx() - 1;

        const double fontSizeScaleFactor = item->size() / 10.0;
        double padding = (startRepeat || endRepeat) ? 0.0 : 0.5 * item->spatium() * fontSizeScaleFactor;

        if (position == AlignH::LEFT) {
            const BarLine* blAbove = startRepeat || !measure->prevMeasure()
                                     ? measure->startBarLine(blAboveIdx) : measure->prevMeasure()->endBarLine(blAboveIdx);
            double blWidth = (startRepeat && blAbove) ? blAbove->width() : 0.0;
            xAdj += padding + blWidth;
        } else if (position == AlignH::RIGHT) {
            const BarLine* blAbove = measure->endBarLine(blAboveIdx);
            double blWidth = blAbove ? blAbove->width() : 0.0;
            xAdj -= blWidth + padding;
        }
    }
    ldata->moveX(xAdj);

    if (item->autoplace()) {
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(ldata->isSetBbox());
        LD_CONDITION(measure->ldata()->isSetPos());
    }

    Autoplace::autoplaceMeasureElement(item, ldata);
}

static void keySigAddLayout(const KeySig* item, const LayoutConfiguration& conf, SymId sym, int line, KeySig::LayoutData* ldata)
{
    double _spatium = item->spatium();
    double step = _spatium * (item->staff() ? item->staff()->staffTypeForElement(item)->lineDistance().val() * 0.5 : 0.5);
    KeySym ks;
    ks.sym = sym;
    Spatium x = 0.0_sp;
    if (!ldata->keySymbols.empty()) {
        const KeySym& previous = ldata->keySymbols.back();
        Spatium accidentalGap = conf.styleS(Sid::keysigAccidentalDistance);
        if (previous.sym != sym) {
            accidentalGap *= 2;
        } else if (previous.sym == SymId::accidentalNatural && sym == SymId::accidentalNatural) {
            accidentalGap = conf.styleS(Sid::keysigNaturalDistance);
        }
        Spatium previousWidth = Spatium::fromAbsolute(item->symWidth(previous.sym), _spatium);
        x = previous.xPos + previousWidth + accidentalGap;
        bool isAscending = line < previous.line;
        SmuflAnchorId currentCutout = isAscending ? SmuflAnchorId::cutOutSW : SmuflAnchorId::cutOutNW;
        SmuflAnchorId previousCutout = isAscending ? SmuflAnchorId::cutOutNE : SmuflAnchorId::cutOutSE;
        PointF cutout = item->symSmuflAnchor(sym, currentCutout);
        double currentCutoutY = line * step + cutout.y();
        double previousCutoutY = previous.line * step + item->symSmuflAnchor(previous.sym, previousCutout).y();
        if ((isAscending && currentCutoutY < previousCutoutY) || (!isAscending && currentCutoutY > previousCutoutY)) {
            x -= Spatium::fromAbsolute(cutout.x(), _spatium);
        }
    }
    ks.xPos = x;
    ks.line = line;
    ldata->keySymbols.push_back(ks);
}

void TLayout::layoutKeySig(const KeySig* item, KeySig::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    //! NOTE There are problems, an investigation is required
//    if (ldata->isValid()) {
//        return;
//    }

    ldata->setBbox(RectF());
    ldata->keySymbols.clear();
    ldata->jianpuLabel = String();

    const Staff* staff = item->staff();
    const StaffType* stVisibility = staff ? staff->staffType(item->tick()) : nullptr;
    if (stVisibility && !stVisibility->genKeysig()) {
        return;
    }

    const StaffType* st = item->staffType();
    double spatium = item->spatium();

    if (staff && staff->isJianpuStaff(item->tick())) {
        // Jianpu staves show a numbering label (e.g. "1=C") in place of the standard ♭/♯ symbols
        ldata->jianpuLabel = jianpuKeyLabel(item->keySigEvent());

        const double height = (st ? st->jianpuBoxH() : spatium) * item->mag();
        double width = 0.0;
        if (!ldata->jianpuLabel.isEmpty()) {
            Font font(st ? st->jianpuFont() : Font());
            font.setPointSizeF(font.pointSizeF() * item->mag());
            width = FontMetrics(font).width(ldata->jianpuLabel);
        }
        ldata->setPosY(item->staffOffsetY());
        ldata->setBbox(0.0, -height * 0.5, width, height);
        return;
    }

    const Segment* s = item->segment();
    track_idx_t track = item->track();
    double step = spatium * (st ? st->lineDistance().val() * 0.5 : 0.5);

    // determine current clef for this staff
    ClefType clef = ClefType::G;
    if (item->staff()) {
        // Look for a clef before the key signature at the same tick
        Clef* c = nullptr;
        if (s) {
            for (Segment* seg = s->prev1(); !c && seg && seg->tick() == item->tick(); seg = seg->prev1()) {
                const bool isClefSeg = seg->isClefType() || seg->isHeaderClefType()
                                       || (seg->isClefRepeatAnnounceType() && s->isKeySigRepeatAnnounceType());
                if (seg->enabled() && isClefSeg) {
                    c = toClef(seg->element(track));
                }
            }
        }
        // If no clef found, get the clef type from the clefs list (using the previous tick)
        clef = c ? c->clefType() : item->staff()->clef(item->tick() - Fraction::eps());
    }

    int t1 = int(item->key());
    const signed char* lines = ClefInfo::lines(clef);

    if (item->isCustom() && !item->isAtonal()) {
        Spatium accidentalGap = conf.styleS(Sid::keysigAccidentalDistance);
        // add standard key accidentals first, if necessary
        for (int i = 1; i <= std::abs(t1) && std::abs(t1) <= 7; ++i) {
            bool drop = false;
            for (const CustDef& cd: item->customKeyDefs()) {
                int degree = item->degInKey(cd.degree);
                // if custom keysig accidental takes place, don't create tonal accidental
                if ((degree * 2 + 2) % 7 == (t1 < 0 ? 8 - i : i) % 7) {
                    drop = true;
                    break;
                }
            }
            if (!drop) {
                KeySym ks;
                int lineIndexOffset = t1 > 0 ? -1 : 6;
                ks.sym = t1 > 0 ? SymId::accidentalSharp : SymId::accidentalFlat;
                ks.line = lines[lineIndexOffset + i];
                if (!ldata->keySymbols.empty()) {
                    const KeySym& previous = ldata->keySymbols.back();
                    Spatium previousWidth = Spatium::fromAbsolute(item->symWidth(previous.sym), spatium);
                    ks.xPos = previous.xPos + previousWidth + accidentalGap;
                } else {
                    ks.xPos = 0_sp;
                }
                // TODO octave metters?
                ldata->keySymbols.push_back(ks);
            }
        }
        for (const CustDef& cd : item->customKeyDefs()) {
            SymId sym = item->symInKey(cd.sym, cd.degree);
            int degree = item->degInKey(cd.degree);
            bool flat = std::string(SymNames::nameForSymId(sym).ascii()).find("Flat") != std::string::npos;
            int accIdx = (degree * 2 + 1) % 7; // C D E F ... index to F C G D index
            accIdx = flat ? 13 - accIdx : accIdx;
            int line = lines[accIdx] + cd.octAlt * 7;
            Spatium xpos = cd.xAlt;
            if (!ldata->keySymbols.empty()) {
                const KeySym& previous = ldata->keySymbols.back();
                Spatium previousWidth = Spatium::fromAbsolute(item->symWidth(previous.sym), spatium);
                xpos += previous.xPos + previousWidth + accidentalGap;
            }
            // if translated symbol if out of range, add key accidental followed by untranslated symbol
            if (sym == SymId::noSym) {
                KeySym ks;
                ks.line = line;
                ks.xPos = xpos;
                // for quadruple sharp use two double sharps
                if (cd.sym == SymId::accidentalTripleSharp) {
                    ks.sym = SymId::accidentalDoubleSharp;
                    sym = SymId::accidentalDoubleSharp;
                } else {
                    ks.sym = t1 > 0 ? SymId::accidentalSharp : SymId::accidentalFlat;
                    sym = cd.sym;
                }
                ldata->keySymbols.push_back(ks);
                xpos += Spatium(t1 < 0 ? 0.7 : 1); // flats closer
            }
            // create symbol; natural only if is user defined
            if (sym != SymId::accidentalNatural || sym == cd.sym) {
                KeySym ks;
                ks.sym = sym;
                ks.line = line;
                ks.xPos = xpos;
                ldata->keySymbols.push_back(ks);
            }
        }
    } else {
        auto layoutSharpsFlats = [&]() {
            if (std::abs(t1) > 7) {
                LOGD("illegal t1 key %d", t1);
                return;
            }
            SymId symbol = t1 > 0 ? SymId::accidentalSharp : SymId::accidentalFlat;
            int lineIndexOffset = t1 > 0 ? 0 : 7;
            for (int i = 0; i < std::abs(t1); ++i) {
                keySigAddLayout(item, conf, symbol, lines[lineIndexOffset + i], ldata);
            }
        };

        // Naturals are shown if:
        // Key signature is courtesy, mid-measure or prev. measure has no section break and no courtesy keysig.
        // AND we're not force hiding naturals (continuous mode)
        // AND key sig is CMaj/Amin OR style says they are on
        const Measure* pm = item->measure() ? item->measure()->prevMeasureMM() : nullptr;
        const bool isCourtesy = s && (s->isType(SegmentType::CourtesyKeySigTypes) || !s->rtick().isZero());
        const bool prevTrailerCourtesy = pm && !pm->sectionBreak() && (!pm->trailer() || !pm->hasCourtesyKeySig());
        if (!item->hideNaturals() && track != muse::nidx
            && (conf.styleI(Sid::keySigNaturals) != int(KeySigNatural::NONE) || (t1 == 0))
            && (isCourtesy || prevTrailerCourtesy)) {
            KeySigEvent prevKsEvent = item->staff() ? item->staff()->keySigEvent(item->tick() - Fraction::eps()) : KeySigEvent();
            int t2 = int(prevKsEvent.key());

            // Handle naturals in continuation courtesy
            if (pm && s && s->isType(SegmentType::KeySigStartRepeatAnnounce)) {
                Segment* prevCourtesySeg = pm->findSegmentR(SegmentType::KeySigRepeatAnnounce, pm->ticks());
                if (prevCourtesySeg && prevCourtesySeg->element(track)) {
                    t2 = int(toKeySig(prevCourtesySeg->element(track))->key());
                }
            }
            // Don't show naturals when going from sharps to flats, if style says so
            const bool sameAccidentals = t1 * t2 >= 0;
            if (t2 != 0 && (sameAccidentals || conf.styleB(Sid::keySigShowNaturalsChangingSharpsFlats))) {
                auto key2accidentals = [](int key) -> int {
                    switch (std::abs(key)) {
                    case 7: return 0x7f;
                    case 6: return 0x3f;
                    case 5: return 0x1f;
                    case 4: return 0xf;
                    case 3: return 0x7;
                    case 2: return 0x3;
                    case 1: return 0x1;
                    case 0: return 0;
                    default:
                        LOGD("illegal key %d", key);
                        return 0;
                    }
                };

                int naturals = key2accidentals(t2);
                // remove redundant naturals
                if (!((t1 > 0) ^ (t2 > 0))) {
                    naturals &= ~key2accidentals(t1);
                }
                auto layoutNaturals = [&]() {
                    int lineIndexOffset = t2 > 0 ? 0 : 7;
                    for (int i = 0; i < 7; ++i) {
                        if (naturals & (1 << i)) {
                            keySigAddLayout(item, conf, SymId::accidentalNatural, lines[i + lineIndexOffset], ldata);
                        }
                    }
                };
                // Naturals should go BEFORE accidentals if style says so
                // or going from sharps to flats or vice versa (i.e. t1 & t2 have opposite signs)
                if (conf.styleI(Sid::keySigNaturals) == int(KeySigNatural::BEFORE) || !sameAccidentals) {
                    layoutNaturals();
                    layoutSharpsFlats();
                } else {
                    layoutSharpsFlats();
                    layoutNaturals();
                }
            } else if (prevKsEvent.custom()) {
                Fraction prevKeyTick = Fraction::fromTicks(item->staff()->keyList().currentKeyTick(
                                                               (item->tick() - Fraction::eps()).ticks()));
                Segment* prevKsSeg = item->score()->tick2segment(prevKeyTick, true, SegmentType::KeySig);
                if (prevKsSeg) {
                    KeySig* prevCustomKeySig = toKeySig(prevKsSeg->element(item->track()));
                    if (prevCustomKeySig) {
                        for (KeySym keySym : prevCustomKeySig->ldata()->keySymbols) {
                            if (keySym.sym != SymId::accidentalNatural) {
                                keySigAddLayout(item, conf, SymId::accidentalNatural, keySym.line, ldata);
                            }
                        }
                    }
                }
            }
        }

        // No naturals were added, so just create a regular keysig
        if (ldata->keySymbols.empty()) {
            layoutSharpsFlats();
        }
    }

    ldata->setPosY((st ? step * st->stepOffset() : 0.0) + item->staffOffsetY());

    Shape keySigShape;
    for (const KeySym& ks : ldata->keySymbols) {
        double x = ks.xPos.toAbsolute(spatium);
        double y = ks.line * step;
        Shape ksShape = item->symShapeWithCutouts(ks.sym);
        for (const ShapeElement& ksElem : ksShape.elements()) {
            keySigShape.add(ksElem.translated(x, y), item);
        }
    }
    ldata->setShape(keySigShape);
}

void TLayout::layoutLaissezVib(LaissezVib* item)
{
    UNUSED(item);
}

void TLayout::layoutLayoutBreak(const LayoutBreak* item, LayoutBreak::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid() || !item->configuration()->canLayoutIcons()) {
        return;
    }

    FontMetrics metrics(item->font());
    RectF bbox = metrics.boundingRect(item->iconCode());
    ldata->setShape(Shape(bbox, item));
}

void TLayout::layoutSystemIndicatorIcon(const SystemIndicatorIcon* item, IndicatorIcon::LayoutData* ldata)
{
    if (!item->configuration()->canLayoutIcons()) {
        return;
    }

    const MeasureBase* endMB = nullptr;

    Shape shape;

    const FontMetrics metrics(item->font());
    const RectF iconBox = metrics.boundingRect(item->iconCode());
    shape.add(iconBox, item);

    if (item->isSystemLockIndicator()) {
        const SystemLockIndicator* sli = toSystemLockIndicator(item);
        endMB = sli->systemLock()->endMB();
        if (item->selected()) {
            // Draw the range rect...
            const RangeLock* lock = sli->systemLock();

            double xStart = lock->startMB()->x();
            double xEnd = lock->endMB()->x() + lock->endMB()->width();

            double width = xEnd - xStart;
            double height = iconBox.height() + sli->spatium();

            double y = iconBox.top() - 0.5 * sli->spatium();

            ldata->rangeRect = RectF(xStart, y, width, height).translated(-sli->x(), 0.0);
            shape.add(ldata->rangeRect);
        }
    } else {
        endMB = item->system()->last();
    }

    ldata->setShape(shape);

    const double spatium = item->spatium();

    double x = endMB->x() + endMB->width();
    x -= iconBox.right() + 0.5 * spatium;

    double xOffset = endMB->x() + endMB->width();
    for (EngravingItem* el : endMB->el()) {
        if (el->isLayoutBreak()) {
            xOffset = std::min(xOffset, endMB->x() + el->x() + el->ldata()->bbox().left() - spatium);
        }
    }

    for (const SystemLockIndicator* sli : item->system()->systemLockIndicators()) {
        if (sli != item && sli->systemLock()->endMB() == endMB) {
            const double sliWidth = FontMetrics(sli->font()).boundingRect(sli->iconCode()).width();
            // TODO: Rough spacing here
            xOffset -= (sliWidth * 2) - spatium;
        }
    }

    x = std::min(x, xOffset - iconBox.right());

    ldata->setPos(PointF(x, -2.5 * spatium));

    // Ensure it goes behind notation and LayoutBreak
    const_cast<SystemIndicatorIcon*>(item)->setZ(-100);
}

void TLayout::layoutStaveSharingChange(const StaveSharingChange* item, IndicatorIcon::LayoutData* ldata)
{
    if (!item->configuration()->canLayoutIcons()) {
        return;
    }

    const FontMetrics metrics(item->font());
    const RectF iconBox = metrics.boundingRect(item->iconCode());

    Shape shape;
    shape.add(iconBox, item);
    ldata->setShape(shape);
    ldata->setPos(PointF(0.0, -2.5 * item->spatium()));

    Autoplace::autoplaceSegmentElement(item, ldata, false);
}

static void _layoutLedgerLine(const LedgerLine* item, const LayoutContext& ctx, LedgerLine::LayoutData* ldata)
{
    double chordMag = item->chord()->mag();
    ldata->setMag(chordMag);
    ldata->lineWidth = ctx.conf().styleAbsolute(Sid::ledgerLineWidth) * chordMag;
    if (item->staff()) {
        const_cast<LedgerLine*>(item)->setColor(item->staff()->staffType(item->tick())->color());
    }
    double w2 = ldata->lineWidth * .5;

    if (item->vertical()) {
        ldata->setBbox(-w2, 0, w2, item->len());
    } else {
        ldata->setBbox(0, -w2, item->len(), 2 * w2);
    }
}

void TLayout::layoutLedgerLine(LedgerLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    _layoutLedgerLine(item, ctx, item->mutldata());
}

void TLayout::layoutLetRing(LetRing* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutLetRingSegment(LetRingSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    HarmonicMarkSegment::LayoutData* ldata = item->mutldata();

    const StaffType* stType = item->staffType();

    if (stType && stType->isHiddenElementOnTab(Sid::letRingShowTabCommon, Sid::letRingShowTabSimple)) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutLineSegment(LineSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutItem(item, ctx);
}

void TLayout::layoutLyrics(Lyrics* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LyricsLayout::layout(item, ctx);
}

void TLayout::layoutLyricsLine(LyricsLine* item)
{
    LAYOUT_CALL_ITEM(item);
    LyricsLayout::layout(item);
}

void TLayout::layoutLyricsLineSegment(LyricsLineSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LyricsLayout::layout(item, ctx);
}

void TLayout::layoutMarker(Marker* item, Marker::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    MarkerLayout::layoutMarker(item, ldata, ctx);
}

void TLayout::layoutMeasureBase(MeasureBase* item, LayoutContext& ctx)
{
    layoutItem(item, ctx);
}

void TLayout::layoutBaseMeasureBase(const MeasureBase* item, MeasureBase::LayoutData* ldata, LayoutContext& ctx)
{
    LD_CONDITION(ldata->isSetBbox());

    double x = ldata->bbox().width();
    for (EngravingItem* e : item->el()) {
        if (e->isLayoutBreak()) {
            TLayout::layoutItem(e, ctx);
            EngravingItem::LayoutData* eldata = e->mutldata();
            double spatium = item->spatium();
            double y = 0.0;
            if (toLayoutBreak(e)->isNoBreak()) {
                x -= eldata->bbox().right() * .5;
            } else {
                x -= eldata->bbox().right() + 0.5 * spatium;
            }
            y = -2.5 * spatium;
            eldata->setPos(x, y);
            x += eldata->bbox().left() - 0.5 * spatium;
        } else if (e->isMarker() || e->isJump()) {
        } else {
            layoutItem(e, ctx);
        }
    }
}

void TLayout::layoutMeasureNumber(MeasureNumber* item, MeasureNumber::LayoutData* ldata, const LayoutContext& ctx)
{
    MeasureNumberLayout::layoutMeasureNumber(item,  ldata, ctx);
}

void TLayout::layoutMeasureRepeat(const MeasureRepeat* item, MeasureRepeat::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    //! NOTE The types are listed here explicitly to show what types there are (see Rest::add method)
    //! and accordingly show what depends on.
    for (EngravingItem* e : item->el()) {
        switch (e->type()) {
        case ElementType::DEAD_SLAPPED: {
            DeadSlapped* ds = item_cast<DeadSlapped*>(e);
            LD_INDEPENDENT;
            layoutDeadSlapped(ds, ds->mutldata());
        } break;
        case ElementType::SYMBOL: {
            Symbol* s = item_cast<Symbol*>(e);
            // LD_X not clear yet
            layoutSymbol(s, s->mutldata(), ctx);
        } break;
        case ElementType::IMAGE: {
            Image* im = item_cast<Image*>(e);
            LD_INDEPENDENT;
            layoutImage(im, im->mutldata());
        } break;
        default:
            UNREACHABLE;
        }
    }

    switch (item->numMeasures()) {
    case 1:
    {
        ldata->setSymId(SymId::repeat1Bar);
        if (ctx.conf().styleB(Sid::mrNumberSeries) && item->track() != muse::nidx) {
            int placeInSeries = 2; // "1" would be the measure actually being repeated
            staff_idx_t staffIdx = item->staffIdx();
            const Measure* m = item->measure();
            while (m && m->isOneMeasureRepeat(staffIdx) && m->prevIsOneMeasureRepeat(staffIdx)) {
                placeInSeries++;
                m = m->prevMeasure();
            }
            if (placeInSeries % ctx.conf().styleI(Sid::mrNumberEveryXMeasures) == 0) {
                if (ctx.conf().styleB(Sid::mrNumberSeriesWithParentheses)) {
                    ldata->setNumberSym(String(u"(%1)").arg(placeInSeries));
                } else {
                    ldata->setNumberSym(placeInSeries);
                }
            } else {
                ldata->clearNumberSym();
            }
        } else if (ctx.conf().styleB(Sid::oneMeasureRepeatShow1)) {
            ldata->setNumberSym(1);
        } else {
            ldata->clearNumberSym();
        }
        break;
    }
    case 2:
        ldata->setSymId(SymId::repeat2Bars);
        ldata->setNumberSym(item->numMeasures());
        break;
    case 4:
        ldata->setSymId(SymId::repeat4Bars);
        ldata->setNumberSym(item->numMeasures());
        break;
    default:
        ldata->setSymId(SymId::noSym); // should never happen
        ldata->clearNumberSym();
        break;
    }

    RectF bbox = item->symBbox(ldata->symId);

    if (item->track() != muse::nidx) { // if this is in score rather than a palette cell
        // For unknown reasons, the symbol has some offset in almost all SMuFL fonts
        // We compensate for it, to make sure the symbol is visually centered around the staff line
        double offset = (-bbox.top() - bbox.bottom()) / 2.0;

        const StaffType* staffType = item->staffType();

        // Only need to set y position here; x position is handled in MeasureLayout::layoutMeasureElements()
        ldata->setPos(0, std::floor(staffType->middleLine() / 2.0) * staffType->lineDistance().val() * item->spatium() + offset);
    }

    ChordLayout::fillShape(item, ldata, ctx.conf());

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutMeasureRepeatExtender(const MeasureRepeat* item, MeasureRepeat::LayoutData* ldata, const LayoutContext& ctx)
{
    ldata->extenderLineLeft = LineF();
    ldata->extenderLineRight = LineF();

    Measure* parentMeasure = item->measure();
    if (!parentMeasure) {
        return;
    }

    Measure* startMeasure = parentMeasure->prevMeasure();
    if (!startMeasure || startMeasure->system() != parentMeasure->system()) {
        return;
    }

    Measure* endMeasure = parentMeasure->nextMeasure();
    if (endMeasure) {
        endMeasure = endMeasure->nextMeasure();
    }
    if (!endMeasure || endMeasure->system() != parentMeasure->system()) {
        return;
    }

    // Reuse the function that calculates start and end pos for mmRests,
    // except start and end point are on different measures
    staff_idx_t staffIdx = item->staffIdx();
    double xStart = MeasureLayout::getMeasureStartEndPos(startMeasure, startMeasure->first(SegmentType::ChordRest), staffIdx,
                                                         /*needHeaderException*/ startMeasure->header(), /*modernMMrest*/ true, ctx).x1;
    double xEnd = MeasureLayout::getMeasureStartEndPos(endMeasure, endMeasure->first(SegmentType::ChordRest), staffIdx,
                                                       /*needHeaderException*/ false, /*modernMRest*/ true, ctx).x2;

    double margin = ctx.conf().styleAbsolute(Sid::multiMeasureRestMargin);
    xStart += margin;
    xEnd -= margin;

    double xItemInSysCoords = item->x() + item->segment()->x() + parentMeasure->x();

    PointF startPoint(xStart + startMeasure->x() - xItemInSysCoords, 0.0);
    PointF midPointL(-0.5 * item->spatium(), 0.0);
    ldata->extenderLineLeft = LineF(startPoint, midPointL);

    PointF midPointR(item->symWidth(ldata->symId) + 0.5 * item->spatium(), 0.0);
    PointF endPoint(xEnd + endMeasure->x() - xItemInSysCoords, 0.0);
    ldata->extenderLineRight = LineF(midPointR, endPoint);
}

void TLayout::layoutMMRest(const MMRest* item, MMRest::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    //! NOTE The types are listed here explicitly to show what types there are (see Rest::add method)
    //! and accordingly show what depends on.
    for (EngravingItem* e : item->el()) {
        switch (e->type()) {
        case ElementType::DEAD_SLAPPED: {
            DeadSlapped* ds = item_cast<DeadSlapped*>(e);
            LD_INDEPENDENT;
            layoutDeadSlapped(ds, ds->mutldata());
        } break;
        case ElementType::SYMBOL: {
            Symbol* s = item_cast<Symbol*>(e);
            // LD_X not clear yet
            layoutSymbol(s, s->mutldata(), ctx);
        } break;
        case ElementType::IMAGE: {
            Image* im = item_cast<Image*>(e);
            LD_INDEPENDENT;
            layoutImage(im, im->mutldata());
        } break;
        default:
            UNREACHABLE;
        }
    }

    LD_CONDITION(ldata->restWidth.has_value());

    //! NOTE This is not look like layout data, perhaps this is should be set not here
    ldata->number = item->measure()->mmRestCount();
    ldata->setNumberSym(ldata->number);
    ldata->yNumberPos = ctx.conf().styleAbsolute(Sid::mmRestNumberPos);

    const Staff* staff = item->staff();
    if (staff->lines(item->tick()) == 1) {
        ldata->yNumberPos = std::min(ldata->yNumberPos, -item->spatium());
    }

    if (item->isOldStyle()) {
        SymIdList restSyms;
        double symsWidth = 0.0;

        int remaining = ldata->number;
        double spacing = ctx.conf().styleAbsolute(Sid::mmRestOldStyleSpacing);
        SymId sym;

        while (remaining > 0) {
            if (remaining >= 4) {
                sym = SymId::restLonga;
                remaining -= 4;
            } else if (remaining >= 2) {
                sym = SymId::restDoubleWhole;
                remaining -= 2;
            } else {
                sym = SymId::restWhole;
                remaining -= 1;
            }

            restSyms.push_back(sym);
            symsWidth += item->symBbox(sym).width();

            if (remaining > 0) { // do not add spacing after last symbol
                symsWidth += spacing;
            }
        }

        ldata->restSyms = restSyms;
        ldata->symsWidth = symsWidth;
    }

    // Only need to set y position here; x position is handled in MeasureLayout::layoutMeasureElements()
    const StaffType* staffType = item->staffType();
    double midline = staffType->middleLine() / 2.0;
    if (item->isOldStyle()) {
        midline = std::max(1.0, midline);
    }
    ldata->setPos(0, midline * staffType->lineDistance().val() * item->spatium());

    ChordLayout::fillShape(item, ldata, ctx.conf());
}

void TLayout::layoutMMRestRange(MMRestRange* item, MMRestRange::LayoutData* ldata, const LayoutContext& ctx)
{
    MeasureNumberLayout::layoutMMRestRange(item, ldata, ctx);
}

void TLayout::layoutNote(const Note* item, Note::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (!ldata->isSetPos()) {
        ldata->setPos(PointF());
    }

    bool useTablature = item->staff() && item->staff()->isTabStaff(item->chord()->tick());
    bool useJianpu = item->staff() && item->staff()->isJianpuStaff(item->chord()->tick());
    ldata->useTablature.set_value(useTablature);
    ldata->fretString = String();
    ldata->jianpuDigit = String();
    ldata->jianpuAccidental = String();

    RectF noteBBox;
    if (useTablature) {
        if (item->displayFret() == Note::DisplayFretOption::Hide) {
            return;
        }

        const Staff* st = item->staff();
        const StaffType* tab = st->staffTypeForElement(item);
        // not complete but we need systems to be laid out to add parenthesis
        String fretString;
        if (item->fixed()) {
            fretString = u"/";
        } else {
            fretString = tab->fretString(std::fabs(item->fret()), item->string(), item->deadNote());

            if (item->negativeFretUsed() && !item->deadNote()) {
                fretString = u"-" + fretString;
            }

            if (item->displayFret() == Note::DisplayFretOption::ArtificialHarmonic) {
                fretString = String(u"%1 <%2>").arg(fretString, String::number(item->harmonicFret()));
            } else if (item->displayFret() == Note::DisplayFretOption::NaturalHarmonic) {
                fretString = String(u"<%1>").arg(String::number(item->harmonicFret()));
            }
        }
        ldata->fretString = fretString;

        double w = item->tabHeadWidth(tab);
        double mags = item->magS();
        double y = item->deadNote() ? tab->deadFretBoxY() : tab->fretBoxY();
        double height = item->deadNote() ? tab->deadFretBoxH() : tab->fretBoxH();

        noteBBox = RectF(0, y * mags, w, height * mags);
    } else if (useJianpu) {
        const Staff* st = item->staff();
        const StaffType* jianpu = st->staffTypeForElement(item);

        KeySigEvent ks = st->keySigEvent(item->chord()->tick());
        KeyMode mode;
        int tonicTpc;
        jianpuKeyMapping(ks, mode, tonicTpc);
        String accName, stepName;
        tpc2Jianpu(item->tpc(), tonicTpc, mode, accName, stepName);
        Tie* tieBack = item->tieBackNonPartial();
        if (tieBack && tieBack->startNote()->tpc() == item->tpc()) {
            // tied continuation: accidental was already shown on the tied-from note
            accName = String();
        }
        ldata->jianpuDigit = stepName;
        ldata->jianpuAccidental = jianpuAccidentalMark(accName);

        double width = item->headWidth();
        double height = jianpu->jianpuBoxH() * item->magS();

        noteBBox = RectF(0, -height * .5, width, height);
    } else {
        SymId nh = item->noteHead();
        ldata->cachedNoteheadSym.set_value(nh);

        if (item->isNoteName()) {
            ldata->cachedSymNull.set_value(SymId::noteEmptyBlack);
            NoteHeadType ht = item->headType() == NoteHeadType::HEAD_AUTO ? item->chord()->durationType().headType() : item->headType();
            if (ht == NoteHeadType::HEAD_WHOLE) {
                ldata->cachedSymNull.set_value(SymId::noteEmptyWhole);
            } else if (ht == NoteHeadType::HEAD_HALF) {
                ldata->cachedSymNull.set_value(SymId::noteEmptyHalf);
            }
        } else {
            ldata->cachedSymNull.set_value(SymId::noSym);
        }
        noteBBox = item->symBbox(nh);
    }

    ldata->setBbox(noteBBox);

    fillNoteShape(item, ldata);
}

void TLayout::fillNoteShape(const Note* item, Note::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    RectF noteBBox = ldata->bbox();

    Shape shape(Shape::Type::Composite);
    shape.add(noteBBox, item);

    for (const NoteDot* dot : item->dots()) {
        if (!dot->addToSkyline()) {
            continue;
        }
        shape.add(item->symBbox(SymId::augmentationDot).translated(dot->pos()), dot);
        if (const Parenthesis* lp = dot->leftParen(); lp && lp->addToSkyline()) {
            shape.add(lp->shape().translated(lp->pos() + dot->pos()));
        }
        if (const Parenthesis* rp = dot->rightParen(); rp && rp->addToSkyline()) {
            shape.add(rp->shape().translated(rp->pos() + dot->pos()));
        }
    }

    Accidental* acc = item->accidental();
    if (acc && acc->addToSkyline()) {
        shape.add(acc->ldata()->shape().translated(acc->pos()));
        if (const ParenthesisGroup* accGrp = acc->elementParenthesisGroup()) {
            const Chord* ch = item->chord();
            if (ch && ch->segment()) {
                const PointF noteInSegment = item->pos() + ch->pos();
                const RectF accInNote = acc->ldata()->bbox().translated(acc->pos());
                const bool isMulti = accGrp->size() > 1;
                for (const Parenthesis* p : { accGrp->leftParen(), accGrp->rightParen() }) {
                    if (!p || !p->addToSkyline() || p->ldata()->isSkipDraw() || p->shape().empty()) {
                        continue;
                    }
                    const PointF localPos = (p->pos() - p->ldata()->anchorOriginInMeasure) - noteInSegment;
                    if (isMulti && accInNote.isValid()) {
                        RectF pRect = p->ldata()->bbox().translated(localPos);
                        pRect.setTop(accInNote.top());
                        pRect.setBottom(accInNote.bottom());
                        shape.add(pRect, p);
                    } else {
                        shape.add(p->shape().translated(localPos));
                    }
                }
            }
        }
    }
    const LaissezVib* lv = item->laissezVib();
    const LaissezVibSegment* lvSeg = lv && !lv->segmentsEmpty() ? lv->frontSegment() : nullptr;
    if (lvSeg && lvSeg->addToSkyline()) {
        const PointF cornerClosestToNote = lv->up() ? lvSeg->shape().bbox().bottomLeft() : lvSeg->shape().bbox().topLeft();
        const PointF pos = lvSeg->ldata()->posRelativeToNote.value() - cornerClosestToNote;
        shape.add(lvSeg->shape().translate(pos));
    }
    for (auto e : item->el()) {
        if (e->addToSkyline()) {
            if (e->isFingering() && toFingering(e)->layoutType() != ElementType::NOTE) {
                continue;
            }
            shape.add(e->ldata()->bbox().translated(e->pos()), e);
        }
    }

    // This method is also called from SingleLayout, where `part` may be nullptr
    Part* part = item->part();
    if (part && part->instrument()->hasStrings()) {
        GuitarBend* bend = item->bendFor();
        if (bend && bend->addToSkyline() && bend->bendType() == GuitarBendType::SLIGHT_BEND && !bend->segmentsEmpty()) {
            GuitarBendSegment* bendSeg = toGuitarBendSegment(bend->frontSegment());
            // Semi-hack: the relative position of note and bend
            // isn't fully known yet, so we use an approximation
            double sp = item->spatium();
            PointF approxRelPos(noteBBox.width() + 0.25 * sp, -0.25 * sp);
            shape.add(bendSeg->shape().translate(approxRelPos));
        }
        GuitarBend* bendBack = item->bendBack();
        if (bendBack && bendBack->bendType() == GuitarBendType::SCOOP && !bendBack->segmentsEmpty()
            && item->findAncestor(ElementType::SYSTEM)) {
            GuitarBendSegment* seg = toGuitarBendSegment(bendBack->frontSegment());
            shape.add(seg->shape().translated(seg->pos() - item->systemPos()));
        }
    }

    for (JianpuOctaveDot* octaveDot : item->jianpuOctaveDots()) {
        shape.add(octaveDot->ldata()->bbox().translated(octaveDot->pos()), octaveDot);
    }

    ldata->setShape(shape);
}

void TLayout::layoutNoteDot(const NoteDot* item, NoteDot::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    ldata->setBbox(item->symBbox(SymId::augmentationDot));
}

void TLayout::layoutJianpuOctaveDot(JianpuOctaveDot* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    JianpuOctaveDot::LayoutData* ldata = item->mutldata();

    double mag = item->note()->mag();
    ldata->setMag(mag);
    ldata->radius = ctx.conf().styleAbsolute(Sid::jianpuOctaveDotRadius) * mag;

    double diameter = ldata->radius * 2;
    ldata->setBbox(0, -ldata->radius, ldata->len, diameter);
}

void TLayout::layoutOrnament(const Ornament* item, Ornament::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_CONDITION(ldata->symId.has_value());

    ldata->setShape(Shape());

    layoutArticulation(const_cast<Ornament*>(item), ldata);

    double _spatium = item->spatium();
    double vertMargin = 0.35 * _spatium;
    static constexpr double ornamentAccidentalMag = 0.6; // TODO: style?

    for (size_t i = 0; i < item->accidentalsAboveAndBelow().size(); ++i) {
        bool above = (i == 0);
        Accidental* accidental = item->accidentalsAboveAndBelow()[i];
        if (!accidental) {
            continue;
        }
        Accidental::LayoutData* accLData = accidental->mutldata();

        LD_CONDITION(accLData->isSetBbox());

        accidental->computeMag();

        accLData->setMag(accLData->mag() * ornamentAccidentalMag);
        accLData->syms.clear(); // Invalidate
        layoutAccidental(accidental, accLData, ctx.conf());
        const bool hasParens = accidental->leftParen() || accidental->rightParen();
        if (hasParens) {
            ParenthesisLayout::layoutParentheses(accidental, ctx);
            ParenthesisLayout::expandAccidentalShapeForParentheses(accidental);
        }
        Shape accidentalShape = accidental->shape();
        double minVertDist = above
                             ? accidentalShape.minVerticalDistance(Shape(ldata->bbox()))
                             : Shape(ldata->bbox()).minVerticalDistance(accidentalShape);

        const double accX = hasParens
                            ? (-accLData->bbox().center().x() + 0.5 * ldata->bbox().width())
                            : (-0.5 * accLData->bbox().width() + 0.5 * ldata->bbox().width());
        accLData->setPos(accX, above ? (-minVertDist - vertMargin) : (minVertDist + vertMargin));
    }

    Shape sh(Shape::Type::Composite);
    sh.add(ldata->bbox(), item); // from Articulation
    for (const Accidental* accidental : item->accidentalsAboveAndBelow()) {
        if (accidental && accidental->visible()) {
            LD_CONDITION(accidental->ldata()->isSetShape());
            LD_CONDITION(accidental->ldata()->isSetPos());
            sh.add(accidental->shape().translate(accidental->pos()));
        }
    }

    ldata->setShape(sh);
}

void TLayout::layoutOrnamentCueNote(Ornament* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    if (!item->ownershipParent()) {
        return;
    }

    Chord* parentChord = toChord(item->chordRest());
    Chord* cueNoteChord = item->cueNoteChord();

    if (!cueNoteChord) {
        return;
    }

    const std::vector<Note*>& notes = cueNoteChord->notes();
    Note* cueNote = notes.empty() ? nullptr : notes.front();

    if (!cueNote) {
        return;
    }

    ChordLayout::layoutChords3({ cueNoteChord }, { cueNote }, item->staff(), ctx);
    ChordLayout::layoutLedgerLines({ cueNoteChord }, ctx);
    AccidentalsLayout::layoutAccidentals({ cueNoteChord }, ctx);
    layoutChord(cueNoteChord, ctx);

    Shape noteShape = cueNoteChord->shape();
    Shape parentChordShape = parentChord->shape();
    double minDist = HorizontalSpacing::minHorizontalDistance(parentChordShape, noteShape, parentChord->spatium());
    // Check for possible other chords in same segment
    staff_idx_t startStaff = staff2track(parentChord->staffIdx());
    Segment* segment = parentChord->segment();
    for (staff_idx_t staff = startStaff; staff < startStaff + VOICES; ++staff) {
        ChordRest* cr = segment->element(staff) ? toChordRest(segment->element(staff)) : nullptr;
        if (cr) {
            minDist = std::max(minDist, HorizontalSpacing::minHorizontalDistance(cr->shape(), noteShape, cr->spatium()));
        }
    }
    cueNoteChord->mutldata()->setPosX(minDist);

    if (Measure* m = cueNoteChord->findMeasure()) {
        if (const ParenthesisGroup* grp = m->findParenthesisGroupForItem(cueNote)) {
            ParenthesisLayout::layoutParenthesisGroup(m, grp, ctx);
            ChordLayout::fillShape(cueNoteChord, cueNoteChord->mutldata(), ctx.conf());
        }
    }
}

void TLayout::layoutOttava(Ottava* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutOttavaSegment(OttavaSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    OttavaSegment::LayoutData* ldata = item->mutldata();

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutPageLockIndicator(const PageLockIndicator* item, PageLockIndicator::LayoutData* ldata)
{
    if (!item->configuration()->canLayoutIcons()) {
        return;
    }
    const Page* page = item->page();
    const System* sys = item->system();

    IF_ASSERT_FAILED(page && sys) {
        return;
    }

    Shape shape;

    const double spatium = item->spatium();

    const FontMetrics metrics(item->font());
    const RectF iconBox = metrics.boundingRect(item->iconCode());
    shape.add(iconBox, item);

    const double borderWidth = iconBox.height() + spatium;
    const double borderPadding = 2 * spatium;
    const double iconInset = (borderWidth - iconBox.width()) / 2;
    PointF posOnPage = PointF(page->width() - borderPadding - iconBox.width() - iconBox.left() - iconInset,
                              page->height() - borderPadding - iconInset);
    PointF posOnSystem = posOnPage - sys->pos();
    ldata->setPos(posOnSystem);

    if (item->selected()) {
        // Outer range rectangle
        RectF rangeRect = page->shape().bbox();
        PointF rectPagePos = rangeRect.topLeft() - ldata->pos() - sys->pos();
        rangeRect.translate(rectPagePos);
        rangeRect.adjust(borderPadding, borderPadding, -borderPadding, -borderPadding);
        ldata->rangeRect = rangeRect;

        // Inner rectangle cutout
        // Leaves border with rounded corners when painted
        RectF innerRect = rangeRect.adjusted(borderWidth, borderWidth, -borderWidth, -borderWidth);
        ldata->innerRangeRect = innerRect;
        shape.add(RectF(PointF(rangeRect.left(),  rangeRect.top()),     PointF(rangeRect.right(),   innerRect.top())));       // top
        shape.add(RectF(PointF(rangeRect.left(),  innerRect.bottom()),  PointF(rangeRect.right(),   rangeRect.bottom())));    // bottom
        shape.add(RectF(PointF(rangeRect.left(),  innerRect.top()),     PointF(innerRect.left(),    innerRect.bottom())));    // left
        shape.add(RectF(PointF(innerRect.right(), innerRect.top()),     PointF(rangeRect.right(),   innerRect.bottom())));     // right
    }

    ldata->setShape(shape);

    // Ensure it goes behind notation and LayoutBreak
    const_cast<PageLockIndicator*>(item)->setZ(-100);
}

void TLayout::layoutPalmMute(PalmMute* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutPalmMuteSegment(PalmMuteSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    PalmMuteSegment::LayoutData* ldata = item->mutldata();

    const StaffType* stType = item->staffType();

    if (stType && stType->isHiddenElementOnTab(Sid::palmMuteShowTabCommon, Sid::palmMuteShowTabSimple)) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutParenthesis(Parenthesis* item, Parenthesis::LayoutData* ldata, const LayoutContext& ctx)
{
    ParenthesisLayout::layoutParenthesis(item, ldata, ctx);
}

void TLayout::layoutPedal(Pedal* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutPedalSegment(PedalSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    PedalSegment::LayoutData* ldata = item->mutldata();

    layoutTextLineBaseSegment(item, ctx);

    Text* endText = item->endText();
    if (endText && !endText->empty() && ldata->npoints > 0) { // Rosette
        PointF endPoint = item->pos2();
        double endTextWidth = endText->ldata()->bbox().width();
        double xEndText = endPoint.x() - endTextWidth;
        if (const Text* startText = item->text()) {
            xEndText = std::max(xEndText, startText->ldata()->bbox().width());
        }
        endText->mutldata()->setPosX(xEndText);

        double lineTextGap = item->absoluteFromSpatium(item->getProperty(Pid::GAP_BETWEEN_TEXT_AND_LINE).value<Spatium>());
        PointF& endOfLine = ldata->points.at(ldata->npoints - 1);
        endOfLine.setX(xEndText - lineTextGap);

        // Recalculate shape after moving end text
        Shape sh = recalculateTextLineBaseSegmentShape(item);
        ldata->setShape(sh);
    }

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutPickScrapeSegment(PickScrapeSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    PickScrapeSegment::LayoutData* ldata = item->mutldata();
    layoutTextLineBaseSegment(item, ctx);
    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutPlayCountText(PlayCountText* item, TextBase::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    BarLine* bl = item->barline();
    Segment* seg = item->segment();

    TextLayout::layoutBaseTextBase(item, ldata);

    // Avoid incoming barlines from above
    double xAdj = 0.0;
    BarLine* blAbove = item->staffIdx() != 0 ? toBarLine(seg->element(staff2track(item->staffIdx() - 1))) : nullptr;
    if (blAbove && blAbove->spanStaff()) {
        xAdj = blAbove->width();
    }

    const double barlineWidth = bl->width();
    const double diff = item->width() - barlineWidth + xAdj;
    ldata->moveX(-diff);
}

void TLayout::layoutPlayTechAnnotation(const PlayTechAnnotation* item, PlayTechAnnotation::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->isHandbellsSymbol()) {
        Chord* chord = nullptr;
        Segment* seg = item->segment();
        track_idx_t sTrack = staff2track(item->staffIdx());
        track_idx_t eTrack = sTrack + VOICES;
        for (track_idx_t track = sTrack; track < eTrack; ++track) {
            if (seg->element(track) && seg->element(track)->isChord()) {
                chord = toChord(seg->element(track));
                break;
            }
        }
        double center = 0.0;
        if (chord) {
            Note* refNote = item->placeAbove() ? chord->upNote() : chord->downNote();
            center = 0.5 * refNote->width() + refNote->x() + chord->x();
        } else {
            center = 0.5 * item->score()->noteHeadWidth();
        }
        ldata->setPosX(center - 0.5 * (ldata->bbox().right() - ldata->bbox().left()));
    }

    if (item->autoplace()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutRasgueadoSegment(RasgueadoSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    RasgueadoSegment::LayoutData* ldata = item->mutldata();
    const StaffType* stType = item->staffType();

    if (stType && stType->isHiddenElementOnTab(Sid::rasgueadoShowTabCommon, Sid::rasgueadoShowTabSimple)) {
        ldata->setIsSkipDraw(true);
        return;
    }
    ldata->setIsSkipDraw(false);

    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutRehearsalMark(const RehearsalMark* item, RehearsalMark::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    const Segment* s = item->segment();

    LD_CONDITION(s->ldata()->isSetPos());

    if (!s->rtick().isZero()) {
        return;
    }

    // first CR of measure, alignment is hcenter or right (the usual cases)
    // align with barline, point just after header, or start of measure depending on context
    const Measure* m = s->measure();
    const Segment* header = s->prev();                // possibly just a start repeat
    while (header && header->isType(SegmentType::Duration)) {
        header = header->prev();
    }
    double measureX = -s->x();
    const Segment* repeat = m->findSegmentR(SegmentType::StartRepeatBarLine, Fraction(0, 1));

    if (repeat) {
        LD_CONDITION(repeat->ldata()->isSetPos());
    }

    double barlineX = repeat ? repeat->x() - s->x() : measureX;
    const System* sys = m->system();
    bool systemFirst = (sys && m->isFirstInSystem());

    if (!header || repeat || !systemFirst) {
        // no header, or header with repeat, or header mid-system - align with barline
        ldata->setPosX(barlineX);
        checkRehearsalMarkVSBigTimeSig(item, ldata);
        return;
    }

    // header at start of system
    // align to a point just after the header
    EngravingItem* e = header->element(item->track());

    if (e) {
        LD_CONDITION(e->ldata()->isSetBbox());
    }

    LD_CONDITION(header->ldata()->isSetBbox());

    double w = e ? e->ldata()->bbox().width() : header->ldata()->bbox().width();
    ldata->setPosX(header->x() + w - s->x());

    // special case for right aligned rehearsal marks at start of system
    // left align with start of measure if that is further left
    if (item->position() == AlignH::RIGHT) {
        ldata->setPosX(std::min(ldata->pos().x(), measureX + ldata->bbox().width()));
    }

    checkRehearsalMarkVSBigTimeSig(item, ldata);
}

void TLayout::checkRehearsalMarkVSBigTimeSig(const RehearsalMark* item, TextBase::LayoutData* ldata)
{
    if (item->score()->style().styleV(Sid::timeSigPlacement).value<TimeSigPlacement>() != TimeSigPlacement::ABOVE_STAVES) {
        return;
    }

    const Segment* s = item->segment();
    TimeSig* bigTimeSig = nullptr;
    for (const Segment* segment = s; segment && segment->tick() == s->tick(); segment = segment->prevActive()) {
        if (!segment->isType(SegmentType::TimeSigTypes)) {
            continue;
        }
        TimeSig* timeSig = toTimeSig(segment->element(item->track()));
        if (timeSig && timeSig->visible()) {
            bigTimeSig = timeSig;
            break;
        }
    }

    if (!bigTimeSig) {
        return;
    }

    double timeSigRightEdge = bigTimeSig->ldata()->bbox().translated(bigTimeSig->ldata()->pos()).right()
                              + bigTimeSig->segment()->x() - s->x();
    double rehMarkLeftEdge = ldata->bbox().translated(item->ldata()->pos()).left();
    double distance = rehMarkLeftEdge - timeSigRightEdge;
    const double margin = 0.5 * item->fontMetrics().xHeight();
    if (distance < margin) {
        ldata->moveX(margin - distance);
    }
}

void TLayout::layoutRest(const Rest* item, Rest::LayoutData* ldata, const LayoutContext& ctx)
{
    RestLayout::layoutRest(item, ldata, ctx);
}

void TLayout::layoutShadowNote(ShadowNote* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    if (!item->isValid()) {
        item->setbbox(RectF());
        return;
    }

    double _spatium = item->spatium();
    double mag = item->mag();
    RectF noteheadBbox = item->symBbox(item->noteheadSymbol());
    bool up = item->computeUp();
    bool isJianpu = item->staff() && item->staff()->isJianpuStaff(item->tick());

    // Layout dots
    double dotWidth = 0.0;
    if (item->duration().dots() > 0) {
        double noteheadWidth = noteheadBbox.width();
        double d  = ctx.conf().styleAbsolute(Sid::dotNoteDistance) * mag;
        double dd = ctx.conf().styleAbsolute(Sid::dotDotDistance) * mag;
        dotWidth = (noteheadWidth + d);
        if (item->hasFlag() && up) {
            dotWidth = std::max(dotWidth, noteheadWidth + item->symBbox(item->flagSym()).right());
        }
        for (int i = 0; i < item->duration().dots(); i++) {
            dotWidth += dd * i;
        }
    }

    RectF newBbox;
    newBbox.setRect(noteheadBbox.x(), noteheadBbox.y(), noteheadBbox.width() + dotWidth, noteheadBbox.height());

    // Layout stem and flag
    if (item->hasStem()) {
        double x = noteheadBbox.x();
        double w = noteheadBbox.width();

        double stemWidth = ctx.conf().styleAbsolute(Sid::stemWidth);
        double stemLength = (up ? -3.5 : 3.5) * _spatium;
        double stemAnchor = item->symSmuflAnchor(item->noteheadSymbol(), up ? SmuflAnchorId::stemUpSE : SmuflAnchorId::stemDownNW).y();

        newBbox |= RectF(up ? x + w - stemWidth : x,
                         stemAnchor,
                         stemWidth,
                         stemLength - stemAnchor);

        if (item->hasFlag()) {
            RectF flagBbox = item->symBbox(item->flagSym());
            newBbox |= RectF(up ? x + w - stemWidth : x,
                             stemAnchor + stemLength + flagBbox.y(),
                             flagBbox.width(),
                             flagBbox.height());
        }
    }

    int lineIdx = item->lineIndex();

    // Layout ledger lines if needed
    if (item->ledgerLinesVisible()) {
        double extraLen = ctx.conf().styleAbsolute(Sid::ledgerLineLength) * mag;
        double step = 0.5 * _spatium * item->staffType()->lineDistance().val();
        double yOffset = item->staffOffsetY();
        double x = noteheadBbox.x() - extraLen;
        double w = noteheadBbox.width() + 2 * extraLen;

        double lw = ctx.conf().styleAbsolute(Sid::ledgerLineWidth);

        // jianpu will show the 5-line staff with more extra length
        if (isJianpu) {
            x -= 2 * extraLen;
            w += 4 * extraLen;
        }

        RectF r(x, -lw * .5, w, lw);
        const int topLine = -2 + yOffset / step;
        for (int i = topLine; i >= lineIdx; i -= 2) {
            newBbox |= r.translated(PointF(0, step * (i - lineIdx)));
        }
        int l = item->staffType()->lines() * 2 + yOffset / step; // first ledger line below staff
        for (int i = l; i <= lineIdx; i += 2) {
            newBbox |= r.translated(PointF(0, step * (i - lineIdx)));
        }
    }

    // Layout accidental (Jianpu shows its accidental as part of the digit label instead)
    SymId acc = Accidental::subtype2symbol(item->accidentalType());
    if (!isJianpu && acc != SymId::noSym) {
        RectF symRect = item->symBbox(acc);
        double accWidth = symRect.width() + ctx.conf().styleAbsolute(Sid::accidentalNoteDistance) * mag;
        double dh = 0.0;

        if (symRect.y() < newBbox.y()) {
            dh = symRect.height() - (newBbox.y() - symRect.y());
            newBbox.setY(symRect.y());
        } else if (symRect.y() > newBbox.y()) {
            dh = newBbox.height() - (symRect.y() - newBbox.y());
        }

        newBbox.setX(newBbox.x() - accWidth);
        newBbox.setWidth(newBbox.width() + accWidth);
        newBbox.setHeight(newBbox.height() + dh);
    }

    // Layout jianpu
    RectF jianpuBbox(noteheadBbox.x(), 0, noteheadBbox.width(), 0);
    if (isJianpu) {
        const Staff* staff = item->staff();
        const StaffType* st = staff->staffTypeForElement(item);
        int dots = 0;

        // jianpu digit
        if (item->isRest()) {
            item->setJianpuDigit(String(u"0"));
            item->setJianpuAccidental(String());
        } else {
            item->setJianpuDigit(String());
            item->setJianpuAccidental(String());
            Score* score = item->score();
            Position pos;
            bool error = !(score && score->getPosition(&pos, item->pos(), item->track()) && pos.segment);
            NoteVal nval;
            if (!error) {
                nval = NoteInput::noteValForPosition(score, pos, item->accidentalType(), error);
            }
            if (!error) {
                bool concertPitch = ctx.conf().styleB(Sid::concertPitch);
                int tpc = nval.tpc(concertPitch);

                if (tpc != Tpc::TPC_INVALID) {
                    String accName, stepName;
                    const Fraction tick = pos.segment->tick();
                    KeySigEvent ks = staff->keySigEvent(tick);
                    KeyMode mode;
                    int tonicTpc;
                    jianpuKeyMapping(ks, mode, tonicTpc);
                    tpc2Jianpu(tpc, tonicTpc, mode, accName, stepName);
                    item->setJianpuDigit(stepName);
                    item->setJianpuAccidental(jianpuAccidentalMark(accName));

                    const Interval transpose = item->part()->instrument(tick)->transpose();
                    const int epitch = nval.pitch - (concertPitch ? 0 : transpose.chromatic);
                    const int referenceOctaveOffset = ClefInfo::octaveOffset(staff->clef(tick));
                    dots = -pitch2JianpuOctave(epitch, tpc, tonicTpc, mode, referenceOctaveOffset);
                }
            }
        }
        double dotDistance = ctx.conf().styleAbsolute(Sid::jianpuOctaveDotDistance) * mag;
        double lineDistance = ctx.conf().styleAbsolute(Sid::jianpuDiminutionBeamDistance) * mag;
        jianpuBbox.setHeight(st->jianpuBoxH() * mag + dotDistance);
        if (!up) {
            jianpuBbox.setY(noteheadBbox.y() - jianpuBbox.height()); // Jianpu is above the head note
        } else {
            jianpuBbox.setY(newBbox.y() + newBbox.height()); // Jianpu is under the head note
        }

        // jianpu diminution line
        int lines = jianpuDiminutionLinesForDuration(item->duration());
        item->setJianpuDiminutionLines(lines);

        // jianpu octave dots
        item->setJianpuOctaveDots(dots);

        // Always has one extra distance
        double extraHeight = (1 + abs(dots)) * dotDistance + lines * lineDistance;

        jianpuBbox.setHeight(jianpuBbox.height() + extraHeight);
        if (!up) {
            jianpuBbox.setY(jianpuBbox.y() - extraHeight); // Jianpu is above the head note
        }
        newBbox |= jianpuBbox;
    }

    const std::set<SymId>& articulationIds = item->articulationIds();
    if (articulationIds.empty()) {
        item->setbbox(newBbox);
        return;
    }

    // Layout articulations
    bool distantArticulations = false;
    double minDist = 0.4 * _spatium;
    if ((!up && lineIdx > 1) || (up && lineIdx < item->staffType()->bottomLine() - 1)) {
        minDist = _spatium;
    }

    // Extend bounding box for nearby articulations
    for (const SymId& artic: item->articulationIds()) {
        String articName = Articulation::symId2ArticulationName(artic);
        const double symH = item->symHeight(artic);
        if (articName == u"staccato" || articName == u"tenuto") {
            if (!up) {
                newBbox.setTop(newBbox.y() - minDist - symH);
            } else {
                newBbox.setBottom(newBbox.bottom() + minDist + symH);
            }
        } else {
            distantArticulations = true;
        }
    }

    // If there are any other articulations, extend bounding box to include whole staff
    // And extend further to include those articulations
    if (distantArticulations) {
        minDist = 0.4 * _spatium;
        const double staffTop = -_spatium * .5 * lineIdx;
        const double staffBottom = -_spatium * .5 * (item->staffType()->bottomLine() - lineIdx);
        if (newBbox.y() > staffTop) {
            newBbox.setTop(staffTop);
        }
        if (newBbox.bottom() < staffBottom) {
            newBbox.setBottom(staffBottom);
        }

        for (const SymId& artic: item->articulationIds()) {
            String articName = Articulation::symId2ArticulationName(artic);
            const double symH = item->symHeight(artic);
            bool isMarcato = Articulation::symId2ArticulationName(artic).contains(u"marcato");
            bool isLv = artic == SymId::articLaissezVibrerAbove || artic == SymId::articLaissezVibrerBelow;
            if (articName == u"staccato" || articName == u"tenuto") {
                continue;
            } else {
                if (!up || isMarcato) {
                    newBbox.setTop(newBbox.y() - minDist - symH);
                } else {
                    newBbox.setBottom(newBbox.bottom() + minDist + symH);
                }
            }
            if (isLv) {
                const double width = item->symWidth(artic) - item->symWidth(item->noteheadSymbol()) / 2;
                newBbox.setWidth(newBbox.width() + width);
            }
        }
    }

    item->setbbox(newBbox);
}

namespace {
// Horizontal inset for BEGIN/MIDDLE SLine endpoints so a generated closing parenthesis
// repeated at the system break stays clear of the end barline.
double systemBreakRightParenInset(const SLine* line, const LineSegment* seg, const LayoutContext& ctx)
{
    if (!line || !seg) {
        return 0.0;
    }

    const Parenthesis* leftCanon = line->leftParen();
    const Parenthesis* rightCanon = line->rightParen();
    if (!leftCanon || !rightCanon || !rightCanon->repeatAtSystemBreak()) {
        return 0.0;
    }

    const Parenthesis* refParen = (seg->rightParen() && seg->rightParen()->generated())
                                  ? seg->rightParen()
                                  : rightCanon;
    if (refParen->ldata()->isSkipDraw()) {
        return 0.0;
    }

    const double sp = rightCanon->spatium();
    double width = refParen->ldata()->bbox().isValid() ? refParen->ldata()->bbox().width() : 0.0;
    if (width <= 0.0) {
        width = (rightCanon->parenthesisStyle() == ParenthesisStyle::BRACKET)
                ? std::max(rightCanon->bracketHookLen().val(), rightCanon->bracketLineWidth().val()) * sp
                : 0.4 * sp;
    }

    const double intPad = ctx.conf().styleS(Sid::parenthesisInternalPadding).val() * sp;
    return width + intPad;
}
}

void TLayout::layoutLine(SLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    item->computeStartElement();
    item->computeEndElement();

    System* s1;
    System* s2;
    PointF p1(item->linePos(Grip::START, &s1));
    PointF p2(item->linePos(Grip::END,   &s2));

    const std::vector<System*>& systems = ctx.dom().systems();
    system_idx_t sysIdx1 = muse::indexOf(systems, s1);
    system_idx_t sysIdx2 = muse::indexOf(systems, s2);
    int segmentsNeeded = 0;

    if (sysIdx1 == muse::nidx || sysIdx2 == muse::nidx) {
        return;
    }

    for (system_idx_t i = sysIdx1; i <= sysIdx2; ++i) {
        if (systems.at(i)->vbox()) {
            continue;
        }
        ++segmentsNeeded;
    }

    int segCount = int(item->spannerSegments().size());

    if (segmentsNeeded != segCount) {
        item->fixupSegments(segmentsNeeded, [item]() { return item->createLineSegment(); });
        if (segmentsNeeded > segCount) {
            for (int i = segCount; i < segmentsNeeded; ++i) {
                LineSegment* lineSegm = item->segmentAt(i);
                // set user offset to previous segment's offset
                if (segCount > 0) {
                    lineSegm->setOffset(PointF(0, item->segmentAt(i - 1)->offset().y()));
                } else {
                    lineSegm->setOffset(PointF(0, item->offset().y()));
                }
            }
        }
    }

    int segIdx = 0;
    for (system_idx_t i = sysIdx1; i <= sysIdx2; ++i) {
        System* system = systems.at(i);
        if (system->vbox()) {
            continue;
        }
        LineSegment* lineSegm = item->segmentAt(segIdx++);
        lineSegm->setTrack(item->track());           // DEBUG
        lineSegm->moveToSystem(system);

        if (sysIdx1 == sysIdx2) {
            // single segment
            lineSegm->setSpannerSegmentType(SpannerSegmentType::SINGLE);
            double len = p2.x() - p1.x();
            // enforcing a minimum length would be possible but inadvisable
            // the line length calculations are tuned well enough that this should not be needed
            //if (anchor() == Anchor::SEGMENT && !isPedal())
            //      len = std::max(1.0 * spatium(), len);
            lineSegm->setPos(p1);
            lineSegm->setPos2(PointF(len, p2.y() - p1.y()));
        } else if (i == sysIdx1) {
            // start segment
            lineSegm->setSpannerSegmentType(SpannerSegmentType::BEGIN);
            lineSegm->setPos(p1);
            double x2 = system->endingXForOpenEndedLines();
            const double rightInset = systemBreakRightParenInset(item, lineSegm, ctx);
            if (rightInset > 0.0) {
                x2 = std::max(p1.x(), x2 - rightInset);
            }
            lineSegm->setPos2(PointF(x2 - p1.x(), 0.0));
        } else if (i > 0 && i != sysIdx2) {
            // middle segment
            lineSegm->setSpannerSegmentType(SpannerSegmentType::MIDDLE);
            double x1 = system->firstNoteRestSegmentX(true);
            double x2 = system->endingXForOpenEndedLines();
            const double rightInset = systemBreakRightParenInset(item, lineSegm, ctx);
            if (rightInset > 0.0) {
                x2 = std::max(x1, x2 - rightInset);
            }
            lineSegm->setPos(PointF(x1, p1.y()));
            lineSegm->setPos2(PointF(x2 - x1, 0.0));
        } else if (i == sysIdx2) {
            // end segment
            double minLen = 0.0;
            double x1 = system->firstNoteRestSegmentX(true);
            double len = std::max(minLen, p2.x() - x1);
            lineSegm->setSpannerSegmentType(SpannerSegmentType::END);
            lineSegm->setPos(PointF(p2.x() - len, p2.y()));
            lineSegm->setPos2(PointF(len, 0.0));
        }
        layoutLineSegment(lineSegm, ctx);
    }

    ParenthesisLayout::layoutSpannerParentheses(item, ctx);
}

void TLayout::layoutNoteAnchoredLine(SLine* item, EngravingItem::LayoutData* ldata, LayoutContext& ctx)
{
    double _spatium = item->spatium();
    Note* startAnchor = toNote(item->startElement());
    Note* endAnchor = toNote(item->endElement());
    Chord* startChord = startAnchor->chord();
    Chord* endChord = endAnchor->chord();
    LineSegment* startSeg = toLineSegment(item->frontSegment());
    LineSegment* endSeg = toLineSegment(item->backSegment());

    // Note: line segments are defined by
    // initial point: ipos() (relative to system origin)
    // ending point:  pos2() (relative to initial point)

    // LINE ENDING POINTS TO NOTEHEAD CENTRES

    // assume line goes from centre of initial note centre to centre of ending note:
    // move first segment origin and last segment ending point from notehead origin to notehead centre
    // For TAB: begin at the right-edge of initial note rather than centre
    PointF startOffset = (startChord->staff()->isTabStaff(startChord->tick()))
                         ? PointF(startAnchor->ldata()->bbox().right(), 0.0)
                         : PointF(startAnchor->headWidth() * 0.5, 0.0);

    PointF endOffset = PointF(endAnchor->headWidth() * 0.5, 0.0);

    // AVOID HORIZONTAL LINES

    // for microtonality read tuning, or check note accidental
    double startTune = startAnchor->tuning();
    double endTune = endAnchor->tuning();
    AccidentalType startAcc = startAnchor->accidentalType();
    AccidentalType endAcc = endAnchor->accidentalType();
    if (muse::RealIsNull(startTune) && Accidental::isMicrotonal(startAcc)) {
        startTune = Accidental::subtype2centOffset(startAcc);
    }
    if (muse::RealIsNull(endTune) && Accidental::isMicrotonal(endAcc)) {
        endTune = Accidental::subtype2centOffset(endAcc);
    }

    int upDown = (0 < (endAnchor->ppitch() - startAnchor->ppitch())) - ((endAnchor->ppitch() - startAnchor->ppitch()) < 0);
    // same note, so compare tunings
    if (upDown == 0) {
        upDown = (0 < (endTune - startTune)) - ((endTune - startTune) < 0);
    }

    // on TAB's, glissando are by necessity on the same string, this gives an horizontal glissando line;
    // make bottom end point lower and top ending point higher
    if (startChord->staff()->isTabStaff(startChord->tick())) {
        double yOff = startChord->staff()->lineDistance(startChord->tick()) * 0.4 * _spatium;
        startOffset.ry() += yOff * upDown;
        endOffset.ry() -= yOff * upDown;
    }
    // if not TAB, angle glissando between notes on the same line
    else {
        if (startAnchor->line() == endAnchor->line()) {
            startOffset.ry() += _spatium * 0.25 * upDown;
            endOffset.ry() -= _spatium * 0.25 * upDown;
        }
    }

    // move initial point of first segment and adjust its length accordingly
    startSeg->setPos(startSeg->ldata()->pos() + startOffset);
    startSeg->setPos2(startSeg->ipos2() - startOffset);
    // adjust ending point of last segment
    endSeg->setPos2(endSeg->ipos2() + endOffset);

    // INTERPOLATION OF INTERMEDIATE POINTS

    // get total x-width and total y-height of all segments
    double xTot = 0.0;
    for (SpannerSegment* segm : item->spannerSegments()) {
        xTot += segm->ipos2().x();
    }
    double startY   = startSeg->ldata()->pos().y();
    double yTot = endSeg->ldata()->pos().y() + endSeg->ipos2().y() - startY;
    yTot -= yStaffDifference(endSeg->system(), startSeg->system(), track2staff(item->track2()));
    double ratio = muse::divide(yTot, xTot, 1.0);
    // interpolate y-coord of intermediate points across total width and height
    double xCurr = 0.0;
    double yCurr;
    for (unsigned i = 0; i + 1 < item->spannerSegments().size(); i++) {
        SpannerSegment* segm = item->segmentAt(i);
        xCurr += segm->ipos2().x();
        yCurr = startY + ratio * xCurr;
        segm->rypos2() = yCurr - segm->ldata()->pos().y();           // position segm. end point at yCurr
        // next segment shall start where this segment stopped
        SpannerSegment* nextSeg = item->segmentAt(i + 1);
        yCurr += yStaffDifference(nextSeg->system(), segm->system(), track2staff(item->track2()));
        segm = nextSeg;
        segm->rypos2() += segm->ldata()->pos().y() - yCurr;          // adjust next segm. vertical length
        segm->mutldata()->setPosY(yCurr);                                // position next segm. start point at yCurr
    }

    // KEEP CLEAR OF ALL ELEMENTS OF THE CHORD
    // Remove offset already applied
    startOffset  *= -1.0;
    endOffset *= -1.0;
    // Look at chord shapes (but don't consider lyrics)
    Shape startCRShape = startChord->shape();
    startCRShape.remove_if([](ShapeElement& s) {
        if (!s.item() || s.item()->isLyrics()) {
            return true;
        } else {
            return false;
        }
    });

    double startYAbove = startAnchor->ldata()->pos().y() + startAnchor->ldata()->bbox().topRight().y();
    double startYBelow = startYAbove + startAnchor->ldata()->bbox().height();
    startOffset.rx() += startCRShape.rightMostEdgeAtHeight(startYAbove, startYBelow) - startAnchor->pos().x();
    if (!endChord->staff()->isTabStaff(endChord->tick())) {
        double endYAbove = endAnchor->ldata()->pos().y() + endAnchor->ldata()->bbox().topLeft().y();
        double endYBelow = endYAbove + endAnchor->ldata()->bbox().height();
        double noteMiddle = endYAbove + endAnchor->ldata()->bbox().height() / 2;
        if (upDown != 0) {
            int llWidth = ctx.conf().styleS(Sid::ledgerLineWidth).val() * _spatium;
            // Only check top/bottom half of note depending on line approach direction
            // to avoid clearing acidentals the line won't collide with
            endYAbove = upDown == 1 ? noteMiddle - llWidth : endYAbove;
            endYBelow = upDown == 1 ? endYBelow : noteMiddle + llWidth;
        }

        endOffset.rx() -= endAnchor->pos().x() - endChord->shape().leftMostEdgeAtHeight(endYAbove, endYBelow);
    }
    // Add note distance
    const double lineNoteDist = 0.25 * item->spatium(); // TODO: style
    startOffset.rx() += lineNoteDist;
    endOffset.rx() -= lineNoteDist;

    // apply offsets: shorten first segment by x1 (and proportionally y) and adjust its length accordingly
    startOffset.ry() = startSeg->ipos2().y() * muse::divide(startOffset.x(), startSeg->ipos2().x(), 1.0);
    startSeg->setPos(startSeg->ldata()->pos() + startOffset);
    startSeg->setPos2(startSeg->ipos2() - startOffset);
    // adjust last segment length by x2 (and proportionally y)
    endOffset.ry() = endSeg->ipos2().y() * muse::divide(endOffset.x(), endSeg->ipos2().x(), 1.0);
    endSeg->setPos2(endSeg->ipos2() + endOffset);

    for (SpannerSegment* segm : item->spannerSegments()) {
        TLayout::layoutItem(segm, ctx);
    }

    ParenthesisLayout::layoutSpannerParentheses(item, ctx);

    // Inset start/end segments so spanner parentheses keep external padding clear of the anchored chords
    if (item->leftParen() || item->rightParen()) {
        const double intPad = ctx.conf().styleAbsolute(Sid::parenthesisInternalPadding);
        const double extPad = ctx.conf().styleAbsolute(Sid::parenthesisExternalPadding);
        auto extraInset = [&](const Parenthesis* p) -> double {
            if (!p || p->ldata()->isSkipDraw() || !p->ldata()->bbox().isValid()) {
                return 0.0;
            }
            return std::max(0.0, extPad + p->ldata()->bbox().width() + intPad - lineNoteDist);
        };

        double extraLeft = extraInset(item->leftParen());
        double extraRight = extraInset(item->rightParen());
        if (startSeg == endSeg && extraLeft + extraRight > 0.0) {
            const double maxTotal = std::max(0.0, startSeg->ipos2().x() - 0.25 * _spatium);
            if (extraLeft + extraRight > maxTotal) {
                const double scale = muse::divide(maxTotal, extraLeft + extraRight, 0.0);
                extraLeft *= scale;
                extraRight *= scale;
            }
        }

        bool adjusted = false;
        if (extraLeft > 0.0 && startSeg->ipos2().x() > extraLeft) {
            const double dy = startSeg->ipos2().y() * muse::divide(extraLeft, startSeg->ipos2().x(), 0.0);
            startSeg->setPos(startSeg->ldata()->pos() + PointF(extraLeft, dy));
            startSeg->setPos2(startSeg->ipos2() - PointF(extraLeft, dy));
            TLayout::layoutItem(startSeg, ctx);
            adjusted = true;
        }
        if (extraRight > 0.0 && endSeg->ipos2().x() > extraRight) {
            const double dy = endSeg->ipos2().y() * muse::divide(extraRight, endSeg->ipos2().x(), 0.0);
            endSeg->setPos2(endSeg->ipos2() - PointF(extraRight, dy));
            TLayout::layoutItem(endSeg, ctx);
            adjusted = true;
        }
        if (adjusted) {
            ParenthesisLayout::layoutSpannerParentheses(item, ctx);
        }
    }

    // compute line bbox as the bbox of the last segment, relative to the end anchor note
    PointF endAnchorPagePos = endAnchor->pagePos();
    PointF endSystemPagePos;
    IF_ASSERT_FAILED(endChord->segment()->system()) {
        endSystemPagePos = endSeg->pos();
    } else {
        endSystemPagePos = endChord->segment()->system()->pagePos();
    }

    PointF endAnchorSystPos = endAnchorPagePos - endSystemPagePos;
    RectF r = RectF(endAnchorSystPos - endSeg->pos(), endAnchorSystPos - endSeg->pos() - endSeg->pos2()).normalized();
    double lw = item->absoluteFromSpatium(item->lineWidth()) * .5;
    ldata->setBbox(r.adjusted(-lw, -lw, lw, lw));
}

void TLayout::layoutNoteLine(NoteLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    if (item->startElement()) {
        item->setTick(item->startElement()->tick());
    }

    if (item->endElement()) {
        item->setTick2(item->endElement()->tick());
    }

    TLayout::layoutLine(item, ctx);

    if (item->lineEndPlacement() == NoteLineEndPlacement::OFFSET_ENDS) {
        layoutNoteAnchoredLine(item, item->mutldata(), ctx);
        ChordLayout::addLineAttachPoints(item);
    }
}

void TLayout::layoutNoteLineSegment(NoteLineSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);

    NoteLineSegment::LayoutData* ldata = item->mutldata();
    layoutTextLineBaseSegment(item, ctx);

    if (item->staff()) {
        ldata->setMag(item->staff()->staffMag(item->tick()));
    }
}

void TLayout::layoutSlur(Slur* item, LayoutContext& ctx)
{
    SlurTieLayout::createSlurSegments(item, ctx);
}

void TLayout::layoutSpacer(Spacer* item, LayoutContext&)
{
    LAYOUT_CALL_ITEM(item);
    Spacer::LayoutData* ldata = item->mutldata();

    double spatium = item->spatium();

    PainterPath path = PainterPath();
    double w = spatium;
    double b = w * .5;
    double h = item->ownershipParent() ? item->absoluteGap() : item->absoluteFromSpatium(std::min(item->gap(), 4.0_sp));        // limit length for palette

    switch (item->spacerType()) {
    case SpacerType::DOWN:
        path.lineTo(w, 0.0);
        path.moveTo(b, 0.0);
        path.lineTo(b, h);
        path.lineTo(0.0, h - b);
        path.moveTo(b, h);
        path.lineTo(w, h - b);
        break;
    case SpacerType::UP:
        path.moveTo(b, 0.0);
        path.lineTo(0.0, b);
        path.moveTo(b, 0.0);
        path.lineTo(w, b);
        path.moveTo(b, 0.0);
        path.lineTo(b, h);
        path.moveTo(0.0, h);
        path.lineTo(w, h);
        break;
    case SpacerType::FIXED:
        path.lineTo(w, 0.0);
        path.moveTo(b, 0.0);
        path.lineTo(b, h);
        path.moveTo(0.0, h);
        path.lineTo(w, h);
        break;
    }
    ldata->path = path;
    double lw = spatium * 0.4;
    RectF bb(0, 0, w, h);
    bb.adjust(-lw, -lw, lw, lw);
    ldata->setBbox(bb);

    item->setZ(0.0);
}

void TLayout::layoutSpanner(Spanner* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutItem(item, ctx);
}

void TLayout::layoutStaffLines(StaffLines* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutForWidth(item, item->measure()->width(), ctx);
}

void TLayout::layoutForWidth(StaffLines* item, double w, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    StaffLines::LayoutData* ldata = item->mutldata();
    const Staff* s = item->staff();
    double _spatium = item->spatium();
    double dist     = _spatium;
    item->setPos(PointF(0.0, 0.0));
    int _lines;
    if (s) {
        ldata->setMag(s->staffMag(item->measure()->tick()));
        item->setVisible(!s->isLinesInvisible(item->measure()->tick()));
        item->setColor(s->color(item->measure()->tick()));
        const StaffType* st = s->staffType(item->measure()->tick());
        dist *= st->lineDistance().val();
        _lines = st->lines();
        ldata->setPosY(st->yoffset().val() * _spatium);
//            if (_lines == 1)
//                  rypos() = 2 * _spatium;
    } else {
        _lines = 5;
        item->setColor(item->configuration()->defaultColor());
    }
    item->setLw(ctx.conf().styleS(Sid::staffLineWidth).val() * _spatium);
    double x1 = item->pos().x();
    double x2 = x1 + w;
    double y  = item->pos().y();
    ldata->setBbox(x1, -item->lw() * .5 + y, w, (_lines - 1) * dist + item->lw());

    std::vector<LineF> ll;
    for (int i = 0; i < _lines; ++i) {
        ll.push_back(LineF(x1, y, x2, y));
        y += dist;
    }
    item->setLines(ll);
}

void TLayout::layoutStaffState(const StaffState* item, StaffState::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    if (ldata->isValid()) {
        return;
    }

    double _spatium = item->spatium();
    ldata->lw = (_spatium * 0.3);
    double h  = _spatium * 4;
    double w  = _spatium * 2.5;
//      double w1 = w * .6;

    PainterPath path;
    switch (item->staffStateType()) {
    case StaffStateType::INSTRUMENT:
        path.lineTo(w, 0.0);
        path.lineTo(w, h);
        path.lineTo(0.0, h);
        path.lineTo(0.0, 0.0);
        path.moveTo(w * .5, h - _spatium * .5);
        path.lineTo(w * .5, _spatium * 2);
        path.moveTo(w * .5, _spatium * .8);
        path.lineTo(w * .5, _spatium * 1.0);
        break;

    case StaffStateType::TYPE:
        path.lineTo(w, 0.0);
        path.lineTo(w, h);
        path.lineTo(0.0, h);
        path.lineTo(0.0, 0.0);
        break;

    case StaffStateType::VISIBLE:
        path.lineTo(w, 0.0);
        path.lineTo(w, h);
        path.lineTo(0.0, h);
        path.lineTo(0.0, 0.0);
        break;

    case StaffStateType::INVISIBLE:
        path.lineTo(w, 0.0);
        path.lineTo(w, h);
        path.lineTo(0.0, h);
        path.lineTo(0.0, 0.0);
        break;

    default:
        LOGD("unknown layout break symbol");
        break;
    }

    ldata->path = path;

    RectF bb(0, 0, w, h);
    bb.adjust(-ldata->lw, -ldata->lw, ldata->lw, ldata->lw);
    ldata->setBbox(bb);
    ldata->setPos(0.0, _spatium * -6.0);
}

void TLayout::layoutStaffText(const StaffText* item, StaffText::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);

    if (SoundFlag* flag = item->soundFlag()) {
        layoutSoundFlag(flag, flag->mutldata());
    }
}

void TLayout::layoutStaveSharingLabel(const StaveSharingLabel* item, TextBase::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);
    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutStaffTypeChange(const StaffTypeChange* item, StaffTypeChange::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    double spatium = conf.spatium();
    ldata->setBbox(RectF(-item->lw() * .5, -item->lw() * .5, spatium * 2.5 + item->lw(), spatium * 2.5 + item->lw()));
    if (item->measure()) {
        double y = -1.5 * spatium - ldata->bbox().height() + item->measure()->system()->staff(item->staffIdx())->y();
        ldata->setPos(spatium * .8, y);
    } else {
        ldata->setPos(0.0, 0.0);
    }
}

void TLayout::layoutStem(const Stem* item, Stem::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);

    const bool up = item->up();
    const double _up = up ? -1.0 : 1.0;

    //Note* note = up ? item->chord()->downNote() : item->chord()->upNote();
    //! NOTE A lot of spam
    // LD_CONDITION(note->ldata()->mirror.has_value());

    double y1 = 0.0; // vertical displacement to match note attach point
    double y2 = _up * (item->length());

    bool isTabStaff = false;
    if (item->chord()) {
        ldata->setMag(item->chord()->mag());

        const Staff* staff = item->staff();
        const StaffType* staffType = staff ? staff->staffTypeForElement(item->chord()) : nullptr;
        isTabStaff = staffType && staffType->isTabStaff();

        if (isTabStaff) {
            if (staffType->stemThrough()) {
                // if stems through staves, gets Y pos. of stem-side note relative to chord other side
                const double staffLinesDistance = staffType->lineDistance().val() * item->spatium();
                y1 = (item->chord()->downString() - item->chord()->upString()) * _up * staffLinesDistance;

                // if fret marks above lines, raise stem beginning by 1/2 line distance
                if (!staffType->onLines()) {
                    y1 -= staffLinesDistance * 0.5;
                }

                // shorten stem by 1/2 lineDist to clear the note and a little more to keep 'air' between stem and note
                y1 += _up * staffLinesDistance * 0.7;
            }
            // in other TAB types, no correction
        } else { // non-TAB
            // move stem start to note attach point
            Note* note = up ? item->chord()->downNote() : item->chord()->upNote();
            if ((up && !note->ldata()->mirror.value(LD_ACCESS::BAD)) || (!up && note->ldata()->mirror.value(LD_ACCESS::BAD))) {
                y1 = note->stemUpSE().y();
            } else {
                y1 = note->stemDownNW().y();
            }

            ldata->setPosY(note->ldata()->pos().y());
        }

        const Hook* hook = item->chord()->hook();
        const Beam* beam = item->chord()->beam();
        if (hook && !beam) {
            y2 += hook->smuflAnchor().y();
        }

        if (beam) {
            y2 -= _up * beam->absoluteFromSpatium(conf.styleS(Sid::beamWidth)) * .5 * beam->mag();
        }
    }

    double lineWidthCorrection = item->lineWidthMag() * 0.5;
    double lineX = isTabStaff ? 0.0 : _up * lineWidthCorrection;

    LineF line = LineF(lineX, y1, lineX, y2);
    ldata->line = line;

    // compute line and bounding rectangle
    RectF rect(line.p1(), line.p2() + PointF(0.0, ldata->beamCorrection));
    ldata->setBbox(rect.normalized().adjusted(-lineWidthCorrection, 0, lineWidthCorrection, 0));
}

void TLayout::layoutStemSlash(const StemSlash* item, StemSlash::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    const Chord* c = item->chord();
    const Stem* stem = c->stem();
    const Hook* hook = c->hook();
    const Beam* beam = c->beam();

    LD_CONDITION(stem->ldata()->isSetPos());
    LD_CONDITION(stem->ldata()->isSetBbox());
    //  Notes without a stem (including whole notes) don't draw a slash.

    static constexpr double heightReduction = 0.66;
    static constexpr double angleIncrease = 1.2;
    static constexpr double lengthIncrease = 1.1;
    const double mag = c->mag();

    double up = c->up() ? -1 : 1;
    double stemTipY = c->up()
                      ? stem->ldata()->bbox().translated(stem->pos()).top()
                      : stem->ldata()->bbox().translated(stem->pos()).bottom();
    double leftHang = conf.noteHeadWidth() * mag / 2;
    double angle = conf.styleD(Sid::stemSlashAngle) * M_PI / 180; // converting to radians
    bool straight = conf.styleB(Sid::useStraightNoteFlags);
    double graceNoteMag = mag;

    double startX = stem->ldata()->bbox().translated(stem->pos()).right() - leftHang;
    double startY = stemTipY - up * graceNoteMag * conf.styleAbsolute(Sid::stemSlashPosition)
                    * (straight || !hook ? heightReduction : 1);

    double endX = 0;
    double endY = 0;

    if (hook) {
        auto musicFont = conf.styleSt(Sid::musicalSymbolFont);
        // HACK: adjust slash angle for fonts with "fat" hooks. In future, we must use smufl cutOut
        if (c->beams() >= 2 && !straight
            && (musicFont == "Bravura" || musicFont == "Finale Maestro" || musicFont == "Gonville")) {
            angle *= angleIncrease;
        }
        endX = hook->ldata()->bbox().translated(hook->ldata()->pos()).right(); // always ends at the right bbox margin of the hook
        endY = startY + up * (endX - startX) * tan(angle);
    } else if (beam) {
        PointF p1 = beam->startAnchor();
        PointF p2 = beam->endAnchor();
        double beamAngle = p2.x() > p1.x() ? atan((p2.y() - p1.y()) / (p2.x() - p1.x())) : 0;
        angle += up * beamAngle / 2;
        double length = 2 * item->spatium();
        bool obtuseAngle = (c->up() && beamAngle < 0) || (!c->up() && beamAngle > 0);
        if (obtuseAngle) {
            length *= lengthIncrease; // needs to be slightly longer
        }
        endX = startX + length * cos(angle);
        endY = startY + up * length * sin(angle);
    } else {
        double rightHang = (conf.noteHeadWidth() * mag / 2) - stem->width(); //  subtract the stem width so the slash is optically centered on the stem
        endX = stem->ldata()->bbox().translated(stem->pos()).right() + rightHang;
        endY = startY + up * (endX - startX) * tan(angle);
    }

    ldata->line = LineF(PointF(startX, startY), PointF(endX, endY));
    ldata->stemWidth = conf.styleAbsolute(Sid::stemSlashThickness) * graceNoteMag;

    RectF bbox = RectF(ldata->line.p1(), ldata->line.p2()).normalized();
    bbox = bbox.adjusted(-ldata->stemWidth / 2, -ldata->stemWidth / 2, ldata->stemWidth, ldata->stemWidth);
    ldata->setBbox(bbox);
}

void TLayout::layoutSticking(const Sticking* item, Sticking::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace() && item->ownershipParent()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutStringTunings(StringTunings* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    item->updateText();

    TextLayout::layoutBaseTextBase(item, ctx);

    double spatium = item->spatium();

    if (item->noStringVisible()) {
        Font font(item->font());

        RectF rect;
        rect.setTopLeft({ 0, item->ldata()->bbox().y() - 2.5 * spatium });
        rect.setSize({ spatium, 2.5 * spatium });

        item->setbbox(rect);
    }

    for (TextBlock& block : item->mutldata()->blocks) {
        for (TextFragment& fragment : block.fragments()) {
            Font font = fragment.font(item);
            if (font.type() == Font::Type::MusicSymbol) {
                // HACK: the music symbol doesn't have a good baseline
                // to go with text so we correct it here
                const double baselineAdjustment = 0.35 * spatium * item->symbolScale();
                fragment.pos.setY(fragment.pos.y() + baselineAdjustment);
            }
        }
    }

    double secondStringXAlign = 0.0;
    for (const TextFragment& fragment : item->fragmentList()) {
        if (fragment.font(item).type() == Font::Type::MusicSymbol) {
            secondStringXAlign = std::max(secondStringXAlign, fragment.pos.x());
        }
    }

    for (TextBlock& block : item->mutldata()->blocks) {
        double xMove = 0.0;
        for (TextFragment& fragment : block.fragments()) {
            if (block.fragments().front() == fragment) {  // skip first
                continue;
            }

            if (fragment.font(item).type() == Font::Type::MusicSymbol) {
                xMove = secondStringXAlign - fragment.pos.x();
            }
            fragment.pos.setX(fragment.pos.x() + xMove);
        }
    }

    Segment* parentSegment = item->segment();
    item->move(PointF(-parentSegment->x() + item->spatium(), 0.0));

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }

    Autoplace::autoplaceSegmentElement(item, item->mutldata());
}

void TLayout::layoutSoundFlag(const SoundFlag* item, SoundFlag::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);

    const Score* score = item->score();
    if (score && !score->showSoundFlags()) {
        return;
    }

    const EngravingItem* parent = item->ownershipParentItem();
    if (!parent) {
        return;
    }

    double spatium = item->spatium();
    double iconHeight = spatium * 3.0;

    RectF parentBbox = parent->ldata()->bbox();
    RectF iconBBox = RectF(parentBbox.x(), parentBbox.y(), iconHeight, iconHeight);

    iconBBox.moveCenter(parentBbox.center());

    // <icon><space><text>
    double space = spatium / 2.0;
    iconBBox.setX(parentBbox.x() - iconBBox.width() - space);

    ldata->setBbox(iconBBox);

    if ((item->leftParen() || item->rightParen()) && item->score()) {
        LayoutContext ctx(item->score());
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutSymbol(const Symbol* item, Symbol::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    LD_INDEPENDENT;

    double expectedMag = item->staff() ? item->staff()->staffMag(item->tick()) : ldata->mag();

    if (ldata->isValid() && RealIsEqual(ldata->mag(), expectedMag)) {
        return;
    }

    if (item->staff()) {
        ldata->setMag(expectedMag);
    }
    ldata->setBbox(item->scoreFont()
                   ? item->scoreFont()->bbox(item->sym(), item->magS() * item->symbolsSize())
                   : item->symBbox(item->sym()));
    double w = ldata->bbox().width();
    PointF p;
    if (item->align() == AlignV::BOTTOM) {
        p.setY(-ldata->bbox().height());
    } else if (item->align() == AlignV::VCENTER) {
        p.setY((-ldata->bbox().height()) * .5);
    } else if (item->align() == AlignV::BASELINE) {
        p.setY(-item->baseLine());
    }
    if (item->align() == AlignH::RIGHT) {
        p.setX(-w);
    } else if (item->align() == AlignH::HCENTER) {
        p.setX(-(w * .5));
    }
    ldata->setPos(p);

    // see BSymbol::add
    for (EngravingItem* e : item->leafs()) {
        switch (e->type()) {
        case ElementType::SYMBOL: {
            Symbol* s = item_cast<Symbol*>(e);
            layoutSymbol(s, s->mutldata(), ctx);
        } break;
        case ElementType::IMAGE: {
            Image* im = item_cast<Image*>(e);
            layoutImage(im, im->mutldata());
        } break;
        default:
            UNREACHABLE;
            break;
        }
    }

    if (item->leftParen() || item->rightParen()) {
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutFSymbol(const FSymbol* item, FSymbol::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;
    if (ldata->isValid()) {
        return;
    }

    ldata->setBbox(FontMetrics::boundingRect(item->font(), item->toString()));

    if ((item->leftParen() || item->rightParen()) && item->score()) {
        LayoutContext ctx(item->score());
        ParenthesisLayout::layoutParentheses(item, ctx);
    }
}

void TLayout::layoutSystemDivider(const SystemDivider* item, SystemDivider::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;
    if (ldata->isValid()) {
        return;
    }

    layoutSymbol(item, ldata, ctx);
}

void TLayout::layoutSystemText(const SystemText* item, SystemText::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    TextLayout::layoutBaseTextBase(item, ldata);

    if (item->autoplace() && item->ownershipParent()) {
        const Segment* s = toSegment(item->ownershipParent());
        const Measure* m = s->measure();
        LD_CONDITION(ldata->isSetPos());
        LD_CONDITION(m->ldata()->isSetPos());
        LD_CONDITION(s->ldata()->isSetPos());
    }

    Autoplace::autoplaceSegmentElement(item, ldata);
}

void TLayout::layoutTabDurationSymbol(const TabDurationSymbol* item, TabDurationSymbol::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    static constexpr Spatium TAB_RESTSYMBDISPL = 2.0_sp;

    if (!item->tab()) {
        ldata->setBbox(RectF());
        return;
    }
    double spatium    = item->spatium();
    double hbb, wbb, xbb, ybb;     // bbox sizes
    double xpos, ypos;           // position coords

    ldata->beamGrid = TabBeamGrid::NONE;
    ldata->beamLength = 0.0;
    ldata->beamLevel = 0;
    Chord* chord = item->ownershipParent() && item->ownershipParent()->isChord() ? toChord(item->ownershipParent()) : nullptr;
    // A grid replaces the individual duration signs. Only connect equal, undotted
    // values; otherwise retain the signs rather than lose their rhythm information.
    auto connects = [](const ChordRest* left, const ChordRest* right) {
        if (!left || !right || !left->isChord() || !right->isChord()) {
            return false;
        }
        const bool regularChords = !left->isGrace() && !right->isGrace()
                                   && !toChord(left)->noStem() && !toChord(right)->noStem();
        const bool sameContext = left->measure() == right->measure() && left->staffType() == right->staffType()
                                 && left->tuplet() == right->tuplet();
        const bool equalUndottedDurations = left->durationType() == right->durationType() && !left->dots() && !right->dots();
        const bool leftContinues = left->beamMode() == BeamMode::BEGIN || left->beamMode() == BeamMode::MID;
        const bool rightConnects = right->beamMode() == BeamMode::MID || right->beamMode() == BeamMode::END;
        return regularChords && sameContext && equalUndottedDurations && leftContinues && rightConnects;
    };
    const int beamLevel = chord ? static_cast<int>(chord->durationType().type())
                          - static_cast<int>(item->tab()->tabDurationFont().zeroBeamLevel) : 0;
    const bool joinsPrevious = beamLevel > 0 && (chord->beamMode() == BeamMode::MID || chord->beamMode() == BeamMode::END)
                               && connects(Navigation::prevChordRest(chord), chord);
    const bool joinsNext = beamLevel > 0 && (chord->beamMode() == BeamMode::BEGIN || chord->beamMode() == BeamMode::MID)
                           && connects(chord, Navigation::nextChordRest(chord));
// if no chord (shouldn't happens...) or not a special beam mode, layout regular symbol
    if (beamLevel < 1 || (!joinsPrevious && !joinsNext)) {
        FontMetrics fm(item->tab()->durationFont());
        hbb   = item->tab()->durationBoxH();
        wbb   = fm.width(item->text());
        xbb   = 0.0;
        xpos  = 0.0;
        ypos  = item->tab()->durationFontYOffset();
        ybb   = item->tab()->durationBoxY() - ypos;
        // with rests, move symbol down by half its displacement from staff
        if (item->ownershipParent() && item->ownershipParent()->isRest()) {
            ybb  += TAB_RESTSYMBDISPL.toAbsolute(spatium);
            ypos += TAB_RESTSYMBDISPL.toAbsolute(spatium);
        }
    }
// if on a chord with special beam mode, layout an 'English'-style duration grid
    else {
        const TablatureDurationFont& font = item->tab()->tabDurationFont();
        hbb   = font.gridStemHeight.toAbsolute(spatium);         // bbox height is stem height
        wbb   = font.gridStemWidth.toAbsolute(spatium);          // bbox width is stem width
        xbb   = -wbb * 0.5;                             // bbox is half at left and half at right of stem centre
        ybb   = -hbb;                                   // bbox top is at top of stem height
        xpos  = 0.75 * spatium;                        // conventional centring of stem on fret marks
        ypos  = item->tab()->durationGridYOffset();      // stem start is at bottom
        ldata->beamLevel = beamLevel;
        ldata->beamGrid = joinsPrevious ? TabBeamGrid::MEDIALFINAL : TabBeamGrid::INITIAL;
    }
// set this' mag from parent chord mag (include staff mag)
    double mag = chord != nullptr ? chord->mag() : 1.0;
    ldata->setMag(mag);
    mag = item->magS();         // local mag * score mag
// set magnified bbox and position
    ldata->setBbox(xbb * mag, ybb * mag, wbb * mag, hbb * mag);
    ldata->setPos(xpos * mag, ypos * mag);
}

void TLayout::layoutTabDurationSymbol2(const TabDurationSymbol* item, TabDurationSymbol::LayoutData* ldata)
{
    if (ldata->beamGrid != TabBeamGrid::MEDIALFINAL) {
        return;
    }
    const ChordRest* previous = Navigation::prevChordRest(toChord(item->ownershipParent()));
    if (!previous || !previous->tabDur()) {
        return;
    }
    // Horizontal spacing is now final. Drawing applies the symbol magnification again.
    const double length = previous->tabDur()->pagePos().x() - item->pagePos().x();
    ldata->beamLength = length / item->magS();
    RectF bbox = ldata->bbox();
    bbox.setLeft(std::min(bbox.left(), length));
    ldata->setBbox(bbox);
}

void TLayout::layoutTapping(Tapping* item, Tapping::LayoutData* ldata, LayoutContext& ctx)
{
    TappingLayout::layoutTapping(item, ldata, ctx);
}

void TLayout::layoutTappingHalfSlur(TappingHalfSlur* item)
{
    UNUSED(item)
}

void TLayout::layoutTempoText(const TempoText* item, TempoText::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    IF_ASSERT_FAILED(item->ownershipParent()) {
        return;
    }

    ldata->disconnectSnappedItems();

    TextLayout::layoutBaseTextBase(item, ldata);

    if (!item->autoplace()) {
        return;
    }

    // tempo text on first chordrest of measure should align over time sig if present, unless time sig is above staff
    Segment* s = item->segment();

    RehearsalMark* rehearsalMark = toRehearsalMark(s->findAnnotation(ElementType::REHEARSAL_MARK, item->track(), item->track()));
    RectF rehearsalMarkBbox = rehearsalMark ? rehearsalMark->ldata()->bbox().translated(rehearsalMark->pos()) : RectF();
    RectF thisBbox = ldata->bbox().translated(item->pos());

    if (s->rtick().isZero()) {
        Segment* p = item->segment()->prev(SegmentType::TimeSig);
        if (p && !p->allElementsInvisible()) {
            ldata->moveX(-(s->x() - p->x()));
            EngravingItem* e = p->element(item->staffIdx() * VOICES);
            if (e) {
                ldata->moveX(p->hasTimeSigAboveStaves() ? e->x() + e->width() + e->spatium() : e->x());
            }
        }
    }

    if (rehearsalMark) {
        const bool sameSide = item->placeAbove() == rehearsalMark->placeAbove();
        const bool collision
            = item->placeAbove() ? muse::RealIsEqualOrMore(rehearsalMarkBbox.bottom(), thisBbox.top()) : muse::RealIsEqualOrLess(
                  rehearsalMarkBbox.top(), thisBbox.bottom());

        if (sameSide && collision && item->getProperty(Pid::TEMPO_ALIGN_RIGHT_OF_REHEARSAL_MARK).toBool()) {
            double rightEdge = rehearsalMarkBbox.right();
            const double fontSizeScaleFactor = item->size() / 10.0;
            const double padding = 0.5 * item->spatium() * fontSizeScaleFactor;
            double curX = ldata->pos().x();
            ldata->setPosX(std::max(curX, rightEdge + padding));
        }
    }
    Autoplace::autoplaceSegmentElement(item, ldata);
}

Shape TLayout::recalculateTextLineBaseSegmentShape(const TextLineBaseSegment* item)
{
    LAYOUT_CALL_ITEM(item);
    const TextLineBaseSegment::LayoutData* ldata = item->ldata();
    Shape shape;
    if (!item->text()->empty()) {
        shape.add(item->text()->ldata()->bbox().translated(item->text()->pos()), item->text());
    }
    if (!item->endText()->empty()) {
        shape.add(item->endText()->ldata()->bbox().translated(item->endText()->pos()), item->endText());
    }
    double lw2 = 0.5 * item->absoluteFromSpatium(item->lineWidth());
    bool isDottedLine = item->textLineBase()->lineStyle() == LineType::DOTTED;
    if (item->twoLines()) {     // hairpins
        shape.add(TextLineBaseSegment::boundingBoxOfLine(ldata->points[0], ldata->points[1], lw2, isDottedLine), item);
        shape.add(TextLineBaseSegment::boundingBoxOfLine(ldata->points[2], ldata->points[3], lw2, isDottedLine), item);
    } else {
        for (int i = 0; i < ldata->npoints - 1; ++i) {
            shape.add(TextLineBaseSegment::boundingBoxOfLine(ldata->points[i], ldata->points[i + 1], lw2, isDottedLine), item,
                      !item->textLineBase()->lineVisible());
        }
    }
    return shape;
}

void TLayout::layoutText(const Text* item, Text::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    if (item->layoutParent() && item->layoutToParentWidth()) {
        LD_CONDITION(item->layoutParent()->ldata()->isSetBbox());
    }

    TextLayout::layoutBaseTextBase(item, ldata);
}

void TLayout::layoutTextLine(TextLine* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutTextLineSegment(TextLineSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    TextLineSegment::LayoutData* ldata = item->mutldata();
    layoutTextLineBaseSegment(item, ctx);

    if (item->textLine()->centerOnStaff()) {
        // Replaces the above/below position set by layoutTextLineBaseSegment
        const double staffHeight = item->staff() ? item->staff()->staffHeight(staffTickForSegment(item)) : 0.0;
        ldata->setPosY(0.5 * staffHeight + item->staffOffsetY());
    } else if (item->autoplaceApplies()) {
        Autoplace::autoplaceSpannerSegment(item, ldata);
    }
}

// Extends lines to fill the corner between them.
// Assumes that l1p2 == l2p1 is the intersection between the lines.
// If checkAngle is false, assumes that the lines are perpendicular,
// and some calculations are saved.
static inline void extendLines(const PointF& l1p1, PointF& l1p2, PointF& l2p1, const PointF& l2p2, double lineWidth, bool checkAngle)
{
    PointF l1UnitVector = (l1p2 - l1p1).normalized();
    PointF l2UnitVector = (l2p1 - l2p2).normalized();

    double addedLength = lineWidth * 0.5;

    if (checkAngle) {
        double angle = M_PI - acos(PointF::dotProduct(l1UnitVector, l2UnitVector));

        if (angle <= M_PI_2) {
            addedLength *= tan(0.5 * angle);
        }
    }

    l1p2 += l1UnitVector * addedLength;
    l2p1 += l2UnitVector * addedLength;
}

static PolygonF createArrow(bool start, bool filled, PointF& startPoint, PointF& endPoint, const TextLineBase* tl)
{
    double arrowWidth = 0.0;
    double arrowHeight = 0.0;
    if (filled) {
        arrowWidth = tl->absoluteFromSpatium(start ? tl->beginFilledArrowWidth() : tl->endFilledArrowWidth());
        arrowHeight = tl->absoluteFromSpatium(start ? tl->beginFilledArrowHeight() : tl->endFilledArrowHeight());
    } else {
        arrowWidth = tl->absoluteFromSpatium(start ? tl->beginLineArrowWidth() : tl->endLineArrowWidth());
        arrowHeight = tl->absoluteFromSpatium(start ? tl->beginLineArrowHeight() : tl->endLineArrowHeight());
    }

    PolygonF arrow;
    if (start) {
        arrow << PointF(0.0, -arrowHeight / 2) << PointF(-arrowWidth, 0.0) << PointF(0.0, arrowHeight / 2);  // left
    } else {
        arrow << PointF(0.0, -arrowHeight / 2) << PointF(arrowWidth, 0.0) << PointF(0.0, arrowHeight / 2);  // right
    }

    PointF arrowAdjust = PointF(arrowWidth, 0.0);
    arrowAdjust = (start ? 1.0 : -1.0) * arrowAdjust;
    arrow.translate(arrowAdjust);

    const double yDiff = endPoint.y() - startPoint.y();
    const double xDiff = endPoint.x() - startPoint.x();
    const double rotate = atan(yDiff / xDiff) + (endPoint.x() < startPoint.x() ? M_PI : 0.0);

    Transform t;
    t.rotateRadians(rotate);

    for (PointF& p : arrow) {
        p = t.map(p);
    }

    if (start) {
        arrow.translate(startPoint);
    } else {
        arrow.translate(endPoint);
    }

    const PointF lineVector = endPoint - startPoint;
    const PointF unitVector = lineVector.normalized();
    const double reduction = filled ? arrowWidth : tl->absoluteFromSpatium(tl->lineWidth()) / 2;
    if (start) {
        startPoint += reduction * unitVector;
    } else {
        endPoint -= reduction * unitVector;
    }

    return arrow;
}

void TLayout::layoutTextLineBase(TextLineBase* item, LayoutContext& ctx)
{
    layoutLine(item, ctx);
}

void TLayout::layoutTextLineBaseSegment(TextLineBaseSegment* item, LayoutContext& ctx)
{
    TextLineBaseSegment::LayoutData* ldata = item->mutldata();
    ldata->npoints = 0;
    const TextLineBase* tl = item->textLineBase();
    const double spatium = tl->spatium();
    const bool isSingleOrBegin = item->isSingleBeginType();
    const bool isSingleOrEnd = item->isSingleEndType();
    const bool isDottedLine = tl->lineStyle() == LineType::DOTTED;
    const double lineWidth = tl->absoluteFromSpatium(tl->lineWidth());

    if (item->spanner()->placeBelow()) {
        ldata->setPosY(item->staff() ? item->staff()->staffHeight(item->tick()) : 0.0);
    }

    // adjust Y pos to staffType offset
    ldata->moveY(item->staffOffsetY());

    if (!tl->diagonal()) {
        item->setUserYoffset2(0);
    }

    auto alignBaseLine = [lineWidth](Text* text, PointF& pp1, PointF& pp2) {
        PointF widthCorrection(0.0, lineWidth / 2);
        switch (text->align().vertical) {
        case AlignV::TOP:
            pp1 += widthCorrection;
            pp2 += widthCorrection;
            break;
        case AlignV::VCENTER:
            break;
        case AlignV::BOTTOM:
            pp1 -= widthCorrection;
            pp2 -= widthCorrection;
            break;
        case AlignV::BASELINE:
            pp1 -= widthCorrection;
            pp2 -= widthCorrection;
            break;
        }
    };

    if (isSingleOrBegin) {
        item->text()->setXmlText(tl->beginText());
        item->text()->setFamily(tl->beginFontFamily());
        item->text()->setSize(tl->beginFontSize());
        item->text()->setSymbolScale(tl->beginTextMusicalSymbolsScale());
        item->text()->setSymbolSize(tl->beginTextMusicSymbolsSize());
        item->text()->setOffset(tl->beginTextOffset() * item->mag());
        item->text()->setAlign(tl->beginTextAlign());
        item->text()->setPosition(tl->beginTextPosition());
        item->text()->setFontStyle(tl->beginFontStyle());
    } else {
        item->text()->setXmlText(tl->continueText());
        item->text()->setFamily(tl->continueFontFamily());
        item->text()->setSize(tl->continueFontSize());
        item->text()->setSymbolScale(tl->continueTextMusicalSymbolsScale());
        item->text()->setSymbolSize(tl->continueTextMusicSymbolsSize());
        item->text()->setOffset(tl->continueTextOffset() * item->mag());
        item->text()->setAlign(tl->continueTextAlign());
        item->text()->setPosition(tl->continueTextPosition());
        item->text()->setFontStyle(tl->continueFontStyle());
    }
    item->text()->setPlacement(PlacementV::ABOVE);
    item->text()->setTrack(item->track());
    item->text()->setColor(tl->lineColor());
    layoutText(item->text(), item->text()->mutldata());

    if (isSingleOrEnd) {
        item->endText()->setXmlText(tl->endText());
        item->endText()->setFamily(tl->endFontFamily());
        item->endText()->setSize(tl->endFontSize());
        item->endText()->setSymbolScale(tl->endTextMusicalSymbolsScale());
        item->endText()->setSymbolSize(tl->endTextMusicSymbolsSize());
        item->endText()->setOffset(tl->endTextOffset() * item->mag());
        item->endText()->setAlign(tl->endTextAlign());
        item->endText()->setPosition(tl->endTextPosition());
        item->endText()->setFontStyle(tl->endFontStyle());
        item->endText()->setPlacement(PlacementV::ABOVE);
        item->endText()->setTrack(item->track());
        item->endText()->setColor(tl->lineColor());
        layoutText(item->endText(), item->endText()->mutldata());
    } else {
        item->endText()->setXmlText(u"");
    }

    if (!item->textLineBase()->textSizeSpatiumDependent()) {
        item->text()->setSize(item->text()->size() * item->defaultSpatium() / item->spatium());
        item->endText()->setSize(item->endText()->size() * item->defaultSpatium() / item->spatium());
    }

    PointF defaultPos = tl->defaultPos();
    ldata->move(defaultPos);

    PointF pp1;
    PointF pp2(item->pos2());

    // line with no text or hooks - just use the basic rectangle for line
    if (item->text()->empty() && item->endText()->empty()
        && (!isSingleOrBegin || tl->beginHookType() == HookType::NONE)
        && (!isSingleOrEnd || tl->endHookType() == HookType::NONE)) {
        ldata->npoints = 2;
        ldata->points[0] = pp1;
        ldata->points[1] = pp2;
        ldata->lineLength = sqrt(PointF::dotProduct(pp2 - pp1, pp2 - pp1));

        item->setbbox(TextLineBaseSegment::boundingBoxOfLine(pp1, pp2, lineWidth / 2, isDottedLine));
        return;
    }

    double l1 = 0.0;
    double l2 = 0.0;
    const double gapBetweenTextAndLine = spatium * tl->gapBetweenTextAndLine().val();

    const bool alignBeginText = tl->beginTextPlace() == TextPlace::LEFT || tl->beginTextPlace() == TextPlace::AUTO;
    const bool alignContinueText = tl->continueTextPlace() == TextPlace::LEFT || tl->continueTextPlace() == TextPlace::AUTO;
    const bool alignEndText = tl->endTextPlace() == TextPlace::LEFT || tl->endTextPlace() == TextPlace::AUTO;
    const bool hasBeginText = !item->text()->empty() && isSingleOrBegin;
    const bool hasContinueText = !item->text()->empty() && !isSingleOrBegin;
    const bool hasEndText = !item->endText()->empty() && isSingleOrEnd;

    Shape shape;

    if (!item->text()->empty()) {
        if ((isSingleOrBegin && alignBeginText) || (!isSingleOrBegin && alignContinueText)) {
            l1 = gapBetweenTextAndLine;
            switch (item->text()->position()) {
            case AlignH::LEFT:
                l1 += item->text()->ldata()->bbox().width();
                break;
            case AlignH::HCENTER:
                l1 += item->text()->ldata()->bbox().width() / 2;
                break;
            default:
                break;
            }
        }
        shape.add(item->text()->ldata()->bbox().translated(item->text()->pos()), item);
    }
    // set end text position and extend bbox
    if (!item->endText()->empty()) {
        if (alignEndText) {
            l2 = gapBetweenTextAndLine;
            switch (item->endText()->position()) {
            case AlignH::RIGHT:
                l2 += item->endText()->ldata()->bbox().width();
                break;
            case AlignH::HCENTER:
                l2 += item->endText()->ldata()->bbox().width() / 2;
                break;
            default:
                break;
            }
        }
        const double endTextX = std::max(pp2.x(), shape.bbox().right() + l2); // prevent end text from overlapping begin text
        item->endText()->mutldata()->setPosX(endTextX);
        shape.add(item->endText()->ldata()->bbox().translated(item->endText()->pos()), item);
    }

    bool beginHookDrawnSeparately = false;
    bool endHookDrawnSeparately = false;

    if (tl->lineVisible() || !ctx.conf().isPrintingMode()) {
        pp1.rx() += l1;
        pp2.rx() -= l2;

        // Make sure baseline of text and line are properly aligned (accounting for line thickness)
        if ((hasBeginText && alignBeginText) || (hasContinueText && alignContinueText)) {
            alignBaseLine(item->text(), pp1, pp2);
        } else if (hasEndText && alignEndText) {
            alignBaseLine(item->endText(), pp1, pp2);
        }

        const double beginHookHeight = (tl->placeBelow() ? -1.0 : 1.0) * tl->beginHookHeight().val() * spatium;
        const double endHookHeight = (tl->placeBelow() ? -1.0 : 1.0) * tl->endHookHeight().val() * spatium;

        double beginHookWidth = 0.0;
        double endHookWidth = 0.0;

        if (tl->beginHookType() == HookType::HOOK_45) {
            beginHookWidth = std::fabs(beginHookHeight * .4);
            pp1.rx() += beginHookWidth;
        }

        if (tl->endHookType() == HookType::HOOK_45) {
            endHookWidth = std::fabs(endHookHeight * .4);
            pp2.rx() -= endHookWidth;
        }

        // don't draw backwards lines (or hooks) if text is longer than nominal line length
        if (!item->text()->empty() && pp1.x() > pp2.x() && !tl->diagonal()) {
            ldata->setShape(shape);
            return;
        }

        const bool beginArrow = isSingleOrBegin
                                && (tl->beginHookType() == HookType::ARROW_FILLED || tl->beginHookType() == HookType::ARROW);
        const bool endArrow = isSingleOrEnd && (tl->endHookType() == HookType::ARROW_FILLED || tl->endHookType() == HookType::ARROW);

        if (beginArrow) {
            const bool filled = tl->beginHookType() == HookType::ARROW_FILLED;
            ldata->beginArrow = createArrow(true, filled, pp1, pp2, tl);
            shape.add(ldata->beginArrow.boundingRect(), item);
        }
        if (endArrow) {
            const bool filled = tl->endHookType() == HookType::ARROW_FILLED;
            ldata->endArrow = createArrow(false, filled, pp1, pp2, tl);
            shape.add(ldata->endArrow.boundingRect(), item);
        }

        auto hasHook = [](HookType type) -> bool {
            switch (type) {
            case HookType::HOOK_45:
            case HookType::HOOK_90:
            case HookType::HOOK_90T:
                return true;
            case HookType::NONE:
            case HookType::ARROW:
            case HookType::ARROW_FILLED:
            case HookType::ROSETTE:
                return false;
            default:
                break;
            }
            return false;
        };

        const bool beginHook = isSingleOrBegin && hasHook(tl->beginHookType());
        const bool endHook = isSingleOrEnd && hasHook(tl->endHookType());

        if (beginHook) {
            // We use the term "endpoint" for the point that does not touch the main line.
            const PointF& beginHookEndpoint = ldata->points[ldata->npoints++]
                                                  = PointF(pp1.x() - beginHookWidth, pp1.y() + beginHookHeight);
            if (tl->beginHookType() == HookType::HOOK_90T) {
                // A T-hook needs to be drawn separately, so we add an extra point
                beginHookDrawnSeparately = true;
                ldata->points[ldata->npoints++] = PointF(pp1.x() - beginHookWidth, pp1.y() - beginHookHeight);
            } else if (tl->lineStyle() != LineType::SOLID) {
                // For non-solid lines, we also draw the hook separately,
                // so that we can distribute the dashes/dots for each linepiece individually
                beginHookDrawnSeparately = true;
                PointF& beginHookStartpoint = ldata->points[ldata->npoints++] = pp1;

                if (tl->lineStyle() == LineType::DASHED) {
                    // For dashes lines, we extend the lines somewhat,
                    // so that the corner between them gets filled
                    bool checkAngle = tl->beginHookType() == HookType::HOOK_45 || tl->diagonal();
                    extendLines(beginHookEndpoint, beginHookStartpoint, pp1, pp2, lineWidth, checkAngle);
                }
            }
        }

        ldata->points[ldata->npoints++] = pp1;
        PointF& pp22 = ldata->points[ldata->npoints++] = pp2; // Keep a reference so that we can modify later

        if (endHook) {
            const PointF endHookEndpoint = PointF(pp2.x() + endHookWidth, pp2.y() + endHookHeight);
            if (tl->endHookType() == HookType::HOOK_90T) {
                // A T-hook needs to be drawn separately, so we add an extra point
                endHookDrawnSeparately = true;
                ldata->points[ldata->npoints++] = PointF(pp2.x() + endHookWidth, pp2.y() - endHookHeight);
            } else if (tl->lineStyle() != LineType::SOLID) {
                // For non-solid lines, we also draw the hook separately,
                // so that we can distribute the dashes/dots for each linepiece individually
                endHookDrawnSeparately = true;
                PointF& endHookStartpoint = ldata->points[ldata->npoints++] = pp2;

                if (tl->lineStyle() == LineType::DASHED) {
                    // For dashes lines, we extend the lines somewhat,
                    // so that the corner between them gets filled
                    bool checkAngle = tl->endHookType() == HookType::HOOK_45 || tl->diagonal();
                    extendLines(pp1, pp22, endHookStartpoint, endHookEndpoint, lineWidth, checkAngle);
                }
            }

            ldata->points[ldata->npoints++] = endHookEndpoint;
        }

        ldata->lineLength = sqrt(PointF::dotProduct(pp22 - pp1, pp22 - pp1));
    }

    // Calculate shape of line
    {
        int start = 0;
        if (beginHookDrawnSeparately) {
            PointF& p1 = ldata->points[start++];
            PointF& p2 = ldata->points[start++];
            shape.add(TextLineBaseSegment::boundingBoxOfLine(p1, p2, lineWidth / 2, isDottedLine), item);
        }

        int end = ldata->npoints;
        if (endHookDrawnSeparately) {
            PointF& p1 = ldata->points[--end];
            PointF& p2 = ldata->points[--end];
            shape.add(TextLineBaseSegment::boundingBoxOfLine(p1, p2, lineWidth / 2, isDottedLine), item);
        }

        for (int i = start; i < end - 1; ++i) {
            shape.add(TextLineBaseSegment::boundingBoxOfLine(ldata->points[i], ldata->points[i + 1], lineWidth / 2,
                                                             isDottedLine), item, !tl->lineVisible());
        }
    }

    ldata->setShape(shape);
}

void TLayout::layoutTie(Tie* item, LayoutContext&)
{
    UNUSED(item);
}

namespace {
struct TimeSigLineLayout {
    std::vector<TimeSig::GlyphRun> runs;
    std::vector<std::pair<Parenthesis*, PointF> > parens;
    RectF bbox;
    RectF glyphBbox;
};

// Lay out a TimeSig numerator or denominator string containing internal '(' / ')' / '[' / ']' tokens
// via shared ParenthesisLayout::layoutInternalParenthesis (honoring Sid::parenthesisTimeSigUseSmuflSym
// and Sid::parenthesisTimeSigSmuflPadding without applying Sid::smallParens).
TimeSigLineLayout layoutTimeSigTokenizedLine(const TimeSig* item, const String& str, int section, TimeSigStyle tsStyle,
                                             const IEngravingFontPtr& font, const SizeF& mag, const LayoutContext& ctx)
{
    TimeSigLineLayout result;
    if (str.isEmpty()) {
        return result;
    }

    struct Token {
        bool isParen = false;
        SymIdList syms;
        Parenthesis* paren = nullptr;
    };

    const auto& internalItems = item->internalParentheses()->items();
    auto findInternalParen = [&](size_t charIdx) -> Parenthesis* {
        for (const InternalParenthesisSlot& slot : internalItems) {
            if (slot.section == section && slot.stringIndex == charIdx) {
                return slot.paren;
            }
        }
        return nullptr;
    };

    std::vector<Token> tokens;
    String chunk;
    auto flushChunk = [&]() {
        if (chunk.isEmpty()) {
            return;
        }
        SymIdList syms = timeSigSymIdsFromString(chunk, tsStyle);
        if (!syms.empty()) {
            tokens.push_back({ /*isParen*/ false, std::move(syms), nullptr });
        }
        chunk.clear();
    };

    for (size_t i = 0; i < str.size(); ++i) {
        const Char ch = str.at(i);
        if (ch == u'(' || ch == u')' || ch == u'[' || ch == u']') {
            flushChunk();
            if (Parenthesis* p = findInternalParen(i)) {
                tokens.push_back({ /*isParen*/ true, {}, p });
            }
        } else {
            chunk.append(ch);
        }
    }
    flushChunk();

    double lineTop = DBL_MAX;
    double lineBottom = -DBL_MAX;
    for (const Token& tok : tokens) {
        if (tok.isParen) {
            continue;
        }
        const RectF r = font->bbox(tok.syms, mag);
        if (r.isValid()) {
            lineTop = std::min(lineTop, r.top());
            lineBottom = std::max(lineBottom, r.bottom());
        }
    }
    if (lineTop >= lineBottom) {
        const SymId refSym = tsStyle == TimeSigStyle::LARGE ? SymId::timeSig4Large
                             : tsStyle == TimeSigStyle::NARROW ? SymId::timeSig4Narrow
                             : SymId::timeSig4;
        const RectF refRect = font->bbox(refSym, mag);
        lineTop = refRect.top();
        lineBottom = refRect.bottom();
    }

    const double parenMag = item->mag() * item->scale().height();
    const double parenIntrinsicMag = item->scale().height();
    for (const Token& tok : tokens) {
        if (tok.isParen && tok.paren) {
            ParenthesisLayout::layoutInternalParenthesis(tok.paren, lineTop, lineBottom, parenMag, parenIntrinsicMag, ctx);
        }
    }

    const double smuflInnerPad = ctx.conf().styleAbsolute(Sid::parenthesisTimeSigSmuflPadding) * item->mag() * item->scale().width();
    const double vectorInnerPad = ctx.conf().styleAbsolute(Sid::parenthesisInternalPadding) * item->mag() * item->scale().width();
    const double outerPad = 0.1 * item->spatium() * item->scale().width();

    auto tokenGap = [&](const Token& prev, const Token& cur) -> double {
        if (prev.isParen && !cur.isParen && prev.paren->direction() == DirectionH::LEFT) {
            return prev.paren->useSmuflSymbol() ? smuflInnerPad : vectorInnerPad;
        }
        if (!prev.isParen && cur.isParen && cur.paren->direction() == DirectionH::RIGHT) {
            return cur.paren->useSmuflSymbol() ? smuflInnerPad : vectorInnerPad;
        }
        return outerPad;
    };

    double cursorX = 0.0;
    for (size_t i = 0; i < tokens.size(); ++i) {
        const Token& tok = tokens[i];
        if (i > 0) {
            cursorX += tokenGap(tokens[i - 1], tok);
        }

        if (tok.isParen && tok.paren) {
            const RectF pBbox = tok.paren->ldata()->bbox();
            const double px = cursorX - pBbox.left();
            const double py = tok.paren->ldata()->pos().y();
            const PointF pPos(px, py);
            result.parens.emplace_back(tok.paren, pPos);
            const RectF placed = pBbox.translated(pPos);
            result.bbox = result.bbox.isValid() ? result.bbox.united(placed) : placed;
            cursorX += pBbox.width();
        } else {
            const RectF r = font->bbox(tok.syms, mag);
            const double rx = cursorX - r.left();
            result.runs.push_back({ tok.syms, PointF(rx, 0.0) });
            const RectF placed = r.translated(rx, 0.0);
            result.bbox = result.bbox.isValid() ? result.bbox.united(placed) : placed;
            result.glyphBbox = result.glyphBbox.isValid() ? result.glyphBbox.united(placed) : placed;
            cursorX += r.width();
        }
    }

    if (!result.glyphBbox.isValid() && result.bbox.isValid()) {
        result.glyphBbox = RectF(result.bbox.left(), lineTop, result.bbox.width(), lineBottom - lineTop);
    }

    return result;
}
} // namespace

void TLayout::layoutTimeSig(const TimeSig* item, TimeSig::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    ldata->setPos(0.0, 0.0);
    double spatium = item->spatium();

    ldata->setBbox(RectF());                    // prepare for an empty time signature
    ldata->glyphRuns.clear();
    const_cast<TimeSig*>(item)->internalParentheses()->resetLayoutData(/*skipDraw*/ true);

    ldata->pz = PointF();
    ldata->pn = PointF();

    const MStyle& style = item->style();
    TimeSigPlacement timeSigPlacement = style.styleV(Sid::timeSigPlacement).value<TimeSigPlacement>();
    if (timeSigPlacement == TimeSigPlacement::NORMAL) {
        const_cast<TimeSig*>(item)->setSystemFlag(false);
    } else {
        const_cast<TimeSig*>(item)->setSystemFlag(true);
    }

    double lineDist = 0.0;
    int numOfLines = 0;
    TimeSigType sigType = item->timeSigType();
    const Staff* staff = item->staff();
    const Segment* seg = item->segment();
    const Measure* meas = seg ? seg->measure() : nullptr;
    const Fraction tick = meas ? meas->tick() : item->tick();

    if (staff) {
        // if staff is without time sig, format as if no text at all
        const StaffType* stVisibility = staff->staffType(item->tick());
        if (!stVisibility->genTimesig()) {
            // reset position and box sizes to 0
            // LOGD("staff: no time sig");
            ldata->pn.rx() = 0.0;
            ldata->pz.rx() = 0.0;
            ldata->setBbox(RectF());
            // leave everything else as it is:
            // draw() will anyway skip any drawing if staff type has no time sigs
            return;
        }
        numOfLines  = staff->lines(tick);
        lineDist    = staff->lineDistance(tick);
    } else {
        // assume dimensions of a standard staff
        lineDist = 1.0;
        numOfLines = 5;
    }

    // if some symbol
    // compute vert. displacement to center in the staff height
    // determine middle staff position:

    double yoff = spatium * (numOfLines - 1) * .5 * lineDist;

    // C and Ccut are placed at the middle of the staff: use yoff directly
    IEngravingFontPtr font = ctx.engravingFont();
    ScaleF scale = item->scale();
    SizeF mag(item->magS() * scale);
    TimeSigStyle timeSigStyle = item->timeSigStyle();

    double numDist = item->numDist() * scale.height();

    Shape shape;
    RectF verticalAnchorBbox;
    if (sigType == TimeSigType::FOUR_FOUR) {
        ldata->pz = PointF(0.0, yoff);
        SymId sym = timeSigStyle == TimeSigStyle::LARGE ? SymId::timeSigCommonLarge
                    : timeSigStyle == TimeSigStyle::NARROW ? SymId::timeSigCommonNarrow
                    : SymId::timeSigCommon;
        RectF bbox = font->bbox(sym, mag);
        shape.add(bbox.translated(ldata->pz), item);
        ldata->ns.clear();
        ldata->ns.push_back(sym);
        ldata->ds.clear();
    } else if (sigType == TimeSigType::ALLA_BREVE) {
        ldata->pz = PointF(0.0, yoff);
        SymId sym = timeSigStyle == TimeSigStyle::LARGE ? SymId::timeSigCutCommonLarge
                    : timeSigStyle == TimeSigStyle::NARROW ? SymId::timeSigCutCommonNarrow
                    : SymId::timeSigCutCommon;
        RectF bbox = font->bbox(sym, mag);
        shape.add(bbox.translated(ldata->pz), item);
        ldata->ns.clear();
        ldata->ns.push_back(sym);
        ldata->ds.clear();
    } else if (sigType == TimeSigType::CUT_BACH) {
        ldata->pz = PointF(0.0, yoff);
        SymId sym = timeSigStyle == TimeSigStyle::LARGE ? SymId::timeSigCut2Large
                    : timeSigStyle == TimeSigStyle::NARROW ? SymId::timeSigCut2Narrow
                    : SymId::timeSigCut2;
        RectF bbox = font->bbox(sym, mag);
        shape.add(bbox.translated(ldata->pz), item);
        ldata->ns.clear();
        ldata->ns.push_back(sym);
        ldata->ds.clear();
    } else if (sigType == TimeSigType::CUT_TRIPLE) {
        ldata->pz = PointF(0.0, yoff);
        SymId sym = timeSigStyle == TimeSigStyle::LARGE ? SymId::timeSigCut3Large
                    : timeSigStyle == TimeSigStyle::NARROW ? SymId::timeSigCut3Narrow
                    : SymId::timeSigCut3;
        RectF bbox = font->bbox(sym, mag);
        shape.add(bbox.translated(ldata->pz), item);
        ldata->ns.clear();
        ldata->ns.push_back(sym);
        ldata->ds.clear();
    } else if (!item->internalParentheses()->empty()) {
        const String numStr = item->numeratorString().isEmpty()
                              ? String::number(item->sig().numerator())
                              : item->numeratorString();
        const String denStr = (item->numeratorString().isEmpty() && item->denominatorString().isEmpty())
                              ? String::number(item->sig().denominator())
                              : item->denominatorString();

        TimeSigLineLayout numLine = layoutTimeSigTokenizedLine(item, numStr, /*section*/ 0, timeSigStyle, font, mag, ctx);
        TimeSigLineLayout denLine = layoutTimeSigTokenizedLine(item, denStr, /*section*/ 1, timeSigStyle, font, mag, ctx);

        const RectF numRect = numLine.bbox.isValid() ? numLine.bbox : RectF();
        const RectF denRect = denLine.bbox.isValid() ? denLine.bbox : RectF();
        const RectF numGlyphRect = numLine.glyphBbox.isValid() ? numLine.glyphBbox : numRect;
        const RectF denGlyphRect = denLine.glyphBbox.isValid() ? denLine.glyphBbox : denRect;

        // Anchor numerator/denominator Y on un-extended glyph heights so internal parenthesis extensions never shift digits
        const double pzY = yoff - (denRect.width() < 0.01 ? 0.0 : 0.5 * (numGlyphRect.height() + numDist));
        const double pnY = yoff + 0.5 * (denGlyphRect.height() + numDist);

        if (numRect.width() >= denRect.width()) {
            ldata->pz = PointF(-numRect.left(), pzY);
            ldata->pn = PointF((numRect.width() - denRect.width()) * 0.5 - denRect.left(), pnY);
        } else {
            ldata->pz = PointF((denRect.width() - numRect.width()) * 0.5 - numRect.left(), pzY);
            ldata->pn = PointF(-denRect.left(), pnY);
        }

        if (numGlyphRect.isValid()) {
            verticalAnchorBbox = numGlyphRect.translated(ldata->pz);
        }
        if (denGlyphRect.isValid()) {
            const RectF denTranslated = denGlyphRect.translated(ldata->pn);
            verticalAnchorBbox = verticalAnchorBbox.isValid() ? verticalAnchorBbox.united(denTranslated) : denTranslated;
        }

        ldata->ns.clear();
        ldata->ds.clear();

        for (TimeSig::GlyphRun& run : numLine.runs) {
            run.pos += ldata->pz;
            ldata->glyphRuns.push_back(std::move(run));
        }
        for (TimeSig::GlyphRun& run : denLine.runs) {
            run.pos += ldata->pn;
            ldata->glyphRuns.push_back(std::move(run));
        }

        for (auto& [paren, localPos] : numLine.parens) {
            paren->mutldata()->setPos(localPos + ldata->pz);
        }
        for (auto& [paren, localPos] : denLine.parens) {
            paren->mutldata()->setPos(localPos + ldata->pn);
        }

        if (numRect.isValid()) {
            shape.add(numRect.translated(ldata->pz), item);
        }
        if (denRect.isValid()) {
            shape.add(denRect.translated(ldata->pn), item);
        }
    } else {
        if (item->numeratorString().isEmpty()) {
            ldata->ns = timeSigSymIdsFromString(item->numeratorString().isEmpty()
                                                ? String::number(item->sig().numerator())
                                                : item->numeratorString(),
                                                timeSigStyle);

            ldata->ds = timeSigSymIdsFromString(item->denominatorString().isEmpty()
                                                ? String::number(item->sig().denominator())
                                                : item->denominatorString(),
                                                timeSigStyle);
        } else {
            ldata->ns = timeSigSymIdsFromString(item->numeratorString(), timeSigStyle);
            ldata->ds = timeSigSymIdsFromString(item->denominatorString(), timeSigStyle);
        }

        RectF numRect = font->bbox(ldata->ns, mag);
        RectF denRect = font->bbox(ldata->ds, mag);

        double pzY = yoff - (denRect.width() < 0.01 ? 0.0 : 0.5 * (numRect.height() + numDist));
        double pnY = yoff + 0.5 * (denRect.height() + numDist);

        if (numRect.width() >= denRect.width()) {
            // numerator: one space above centre line, unless denomin. is empty (if so, directly centre in the middle)
            ldata->pz = PointF(0.0, pzY);
            // denominator: horiz: centred around centre of numerator | vert: one space below centre line
            ldata->pn = PointF((numRect.width() - denRect.width()) * .5, pnY);
        } else {
            // numerator: one space above centre line, unless denomin. is empty (if so, directly centre in the middle)
            ldata->pz = PointF((denRect.width() - numRect.width()) * .5, pzY);
            // denominator: horiz: centred around centre of numerator | vert: one space below centre line
            ldata->pn = PointF(0.0, pnY);
        }

        shape.add(numRect.translated(ldata->pz), item);       // translate bounding boxes to actual string positions
        shape.add(denRect.translated(ldata->pn), item);
    }

    ldata->setShape(shape);

    ldata->setPosX(-shape.bbox().left());

    const RectF anchorRect = verticalAnchorBbox.isValid() ? verticalAnchorBbox : ldata->bbox();
    if (item->isAboveStaves()) {
        if (staff && staff->hasSystemObjectsBelowBottomStaff()) {
            double staffHeight = spatium * (numOfLines - 1) * lineDist;
            ldata->setPosY(staffHeight - anchorRect.top());
        } else {
            ldata->setPosY(-anchorRect.bottom());
        }
    } else if (item->isAcrossStaves()) {
        double top = anchorRect.top();
        ldata->setPosY(-top);
    }

    ldata->moveY(item->yPos());
}

void TLayout::layoutTimeTickAnchor(TimeTickAnchor* item, LayoutContext&)
{
    TimeTickAnchor::LayoutData* ldata = item->mutldata();
    const StaffType* st = item->staffType();
    ldata->setPos(0.0, 0.0);
    double width = item->segment()->width();
    double height = item->staff()->staffHeight();
    if (st && st->lines() == 1) {
        // Special case for single line staves
        const double lineDist = st->lineDistance().val() * item->spatium();
        ldata->setPosY(-lineDist);
        height = lineDist * 2;
    }
    ldata->setBbox(0.0, 0.0, width, height);
}

void TLayout::layoutTremoloSingle(const TremoloSingleChord* item, TremoloSingleChord::LayoutData* ldata, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    TremoloLayout::layout(item, ldata, ctx);
}

void TLayout::layoutTremoloTwo(TremoloTwoChord* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    TremoloLayout::layout(item, ctx);
}

void TLayout::layoutTremoloBar(const TremoloBar* item, TremoloBar::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    LD_INDEPENDENT;

    double spatium = item->spatium();

    ldata->setPos(0.0, -spatium * 3.0);

    /* we place the tremolo bars starting slightly before the
     *  notehead, and end it slightly after, drawing above the
     *  note. The values specified in Guitar Pro are very large, too
     *  large for the scale used in Musescore. We used the
     *  timeFactor and pitchFactor below to reduce these values down
     *  consistently to values that make sense to draw with the
     *  Musescore scale. */

    double timeFactor  = item->userMag() / 1.0;
    double pitchFactor = -spatium * .02;

    PolygonF polygon;
    for (const PitchValue& v : item->points()) {
        polygon << PointF(v.time * timeFactor, v.pitch * pitchFactor);
    }
    ldata->polygon = polygon;

    const double w = item->absoluteFromSpatium(item->lineWidth());
    ldata->setBbox(ldata->polygon.boundingRect().adjusted(-w, -w, w, w));
}

void TLayout::layoutTrillSegment(TrillSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    TrillSegment::LayoutData* ldata = item->mutldata();
    Trill* trill = item->trill();
    EngravingItem* startItem = trill->startElement();
    Chord* startChord = startItem && startItem->isChord() ? toChord(startItem) : nullptr;
    if (startChord) {
        // Semi-hack: spanners don't have staffMove property, so we change
        // the staffIdx itself to follow cross-staff chords if needed
        item->setStaffIdx(startChord->vStaffIdx());
    }

    if (item->staff()) {
        ldata->setMag(item->staff()->staffMag(item->tick()));
    }
    if (item->spanner()->placeBelow()) {
        ldata->setPosY(item->staff() ? item->staff()->staffHeight(item->tick()) : 0.0);
    }
    const double yOff = item->staffOffsetY();
    ldata->moveY(yOff);

    PointF defaultPos = item->defaultPos();
    ldata->move(defaultPos);

    bool accidentalGoesBelow = trill->trillType() == TrillType::DOWNPRALL_LINE;
    Ornament* ornament = trill->ornament();
    if (ornament) {
        if (item->isSingleBeginType()) {
            TLayout::layoutOrnament(ornament, ornament->mutldata(), ctx);
        }
        trill->setAccidental(accidentalGoesBelow ? ornament->accidentalBelow() : ornament->accidentalAbove());
        trill->setCueNoteChord(ornament->cueNoteChord());
        ArticulationAnchor anchor = ornament->anchor();
        if (anchor == ArticulationAnchor::AUTO) {
            trill->setPlacement(trill->track() % 2 ? PlacementV::BELOW : PlacementV::ABOVE);
        } else {
            trill->setPlacement(anchor == ArticulationAnchor::TOP ? PlacementV::ABOVE : PlacementV::BELOW);
        }
        trill->setPropertyFlags(Pid::PLACEMENT, PropertyFlags::STYLED); // Ensures that the property isn't written (it is written by the ornamnent)
    }

    if (item->isSingleType() || item->isBeginType()) {
        switch (trill->trillType()) {
        case TrillType::TRILL_LINE:
            item->symbolLine(SymId::ornamentTrill, SymId::wiggleTrill);
            break;
        case TrillType::PRALLPRALL_LINE:
            item->symbolLine(SymId::wiggleTrill, SymId::wiggleTrill);
            break;
        case TrillType::UPPRALL_LINE:
            item->symbolLine(SymId::ornamentBottomLeftConcaveStroke,
                             SymId::ornamentZigZagLineNoRightEnd, SymId::ornamentZigZagLineWithRightEnd);
            break;
        case TrillType::DOWNPRALL_LINE:
            item->symbolLine(SymId::ornamentLeftVerticalStroke,
                             SymId::ornamentZigZagLineNoRightEnd, SymId::ornamentZigZagLineWithRightEnd);
            break;
        }
        Accidental* a = trill->accidental();
        if (a) {
            double vertMargin = 0.35 * item->spatium();
            RectF box = item->symBbox(item->symbols().front());
            double x = 0;
            double y = 0;
            x = 0.5 * (box.width() - a->width());
            double minVertDist = accidentalGoesBelow
                                 ? Shape(box).minVerticalDistance(a->shape())
                                 : a->shape().minVerticalDistance(Shape(box));
            y = (accidentalGoesBelow ? minVertDist + vertMargin : -minVertDist - vertMargin) + yOff;
            a->setPos(x, y);
            a->setOwnershipParent(item);
        }
    } else {
        switch (trill->trillType()) {
        case TrillType::TRILL_LINE:
        case TrillType::PRALLPRALL_LINE:
            item->symbolLine(SymId::wiggleTrill, SymId::wiggleTrill);
            break;
        case TrillType::UPPRALL_LINE:
        case TrillType::DOWNPRALL_LINE:
            item->symbolLine(SymId::ornamentZigZagLineNoRightEnd,
                             SymId::ornamentZigZagLineNoRightEnd, SymId::ornamentZigZagLineWithRightEnd);
            break;
        }
    }

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::fillTrillSegmentShape(const TrillSegment* item, TrillSegment::LayoutData* ldata, const LayoutConfiguration& conf)
{
    LAYOUT_CALL_ITEM(item);
    std::shared_ptr<const IEngravingFont> font = conf.engravingFont();
    Shape s = font->shape(item->symbols(), item->magS());
    Accidental* accidental = item->trill()->accidental();
    if (accidental && accidental->visible() && item->isSingleBeginType()) {
        s.add(accidental->shape().translate(accidental->pos()));
    }

    ldata->setShape(s);
}

void TLayout::layoutTripletFeel(const TripletFeel* item, TripletFeel::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    layoutSystemText(item, ldata);
}

void TLayout::layoutTrill(Trill* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(static_cast<SLine*>(item), ctx);
}

void TLayout::layoutTuplet(Tuplet* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    TupletLayout::layout(item, ctx);
}

void TLayout::fillTupletShape(const Tuplet* item, Tuplet::LayoutData* ldata)
{
    LAYOUT_CALL_ITEM(item);
    Shape s;
    if (item->hasBracket()) {
        auto tupletRect = [](const PointF& p1, const PointF& p2, double height, const Tuplet* item) {
            Shape shape;
            double xLength = p2.x() - p1.x();
            int nSteps = 2 * std::ceil(xLength / item->spatium());
            double xStep = xLength / nSteps;
            double yStep = (p2.y() - p1.y()) / nSteps;
            double rectHeight = (item->isUp() ? height : -height) - yStep;
            double xCur = p1.x();
            double yCur = p1.y() + yStep;
            for (int i = 0; i < nSteps; ++i) {
                shape.add(RectF(xCur, yCur, xStep, rectHeight).normalized(), item);
                xCur += xStep;
                yCur += yStep;
            }
            return shape;
        };

        double height = item->style().styleAbsolute(Sid::tupletBracketHookHeight);
        s.add(tupletRect(item->bracketL[0], item->bracketL[1], height, item));
        s.add(tupletRect(item->bracketL[1], item->bracketL[2], height, item));
        if (item->number()) {
            s.add(tupletRect(item->bracketR[0], item->bracketR[1], height, item));
            s.add(tupletRect(item->bracketR[1], item->bracketR[2], height, item));
        } else {
            s.add(tupletRect(item->bracketL[2], item->bracketL[3], height, item));
        }
    }
    if (item->number()) {
        s.add(item->number()->ldata()->bbox().translated(item->number()->pos()));
    }

    ldata->setShape(s);
}

void TLayout::layoutVibratoSegment(VibratoSegment* item, LayoutContext&)
{
    LAYOUT_CALL_ITEM(item);
    VibratoSegment::LayoutData* ldata = item->mutldata();
    if (item->staff()) {
        ldata->setMag(item->staff()->staffMag(item->tick()));
    }
    if (item->spanner()->placeBelow()) {
        ldata->setPosY(item->staff() ? item->staff()->staffHeight(item->tick()) : 0.0);
    }

    PointF defaultPos = item->defaultPos();
    ldata->move(defaultPos);

    ldata->moveY(item->staffOffsetY());

    switch (item->vibrato()->vibratoType()) {
    case VibratoType::GUITAR_VIBRATO:
        item->symbolLine(SymId::guitarVibratoStroke, SymId::guitarVibratoStroke);
        break;
    case VibratoType::GUITAR_VIBRATO_WIDE:
        item->symbolLine(SymId::guitarWideVibratoStroke, SymId::guitarWideVibratoStroke);
        break;
    case VibratoType::VIBRATO_SAWTOOTH:
        item->symbolLine(SymId::wiggleSawtooth, SymId::wiggleSawtooth);
        break;
    case VibratoType::VIBRATO_SAWTOOTH_WIDE:
        item->symbolLine(SymId::wiggleSawtoothWide, SymId::wiggleSawtoothWide);
        break;
    default:
        break;
    }

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutVibrato(Vibrato* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(static_cast<SLine*>(item), ctx);

    if (ctx.conf().isPaletteMode()) {
        return;
    }
    if (item->spannerSegments().empty()) {
        LOGD("Vibrato: no segments");
        return;
    }
}

void TLayout::layoutVolta(Volta* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    layoutLine(item, ctx);
}

void TLayout::layoutVoltaSegment(VoltaSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    VoltaSegment::LayoutData* ldata = item->mutldata();
    layoutTextLineBaseSegment(item, ctx);
    if (item->placeBelow()) {
        if (TextBase* beginText = item->text()) {
            PointF offset = beginText->offset();
            offset.setY(-offset.y() + beginText->ldata()->bbox().height());
            beginText->setOffset(offset);
        }
        if (TextBase* endText = item->endText()) {
            PointF offset = endText->offset();
            offset.setY(-offset.y() + endText->ldata()->bbox().height());
            endText->setOffset(offset);
        }
        // recalculate shape after moving texts
        Shape sh = recalculateTextLineBaseSegmentShape(item);
        ldata->setShape(sh);
    }
    Autoplace::autoplaceSpannerSegment(item, ldata);
}

void TLayout::layoutWhammyBarSegment(WhammyBarSegment* item, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    WhammyBarSegment::LayoutData* ldata = item->mutldata();
    layoutTextLineBaseSegment(item, ctx);

    Autoplace::autoplaceSpannerSegment(item, ldata);
}

using LayoutSystemTypes = rtti::TypeList<LyricsLine, Slur, HammerOnPullOff, TappingHalfSlur, Volta>;

class LayoutSystemVisitor : public rtti::Visitor<LayoutSystemVisitor>
{
public:
    template<typename T>
    static bool doVisit(Spanner* item, System* system, LayoutContext& ctx, SpannerSegment** segOut)
    {
        if (T::classof(item)) {
            *segOut = TLayout::layoutSystem(static_cast<T*>(item), system, ctx);
            return true;
        }
        return false;
    }
};

SpannerSegment* TLayout::layoutSystem(Spanner* item, System* system, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(item);
    SpannerSegment* seg = nullptr;
    bool found = LayoutSystemVisitor::visit(LayoutSystemTypes {}, item, system, ctx, &seg);
    if (!found) {
        SLine* line = dynamic_cast<SLine*>(item);
        if (line) {
            seg = layoutSystemSLine(line, system, ctx);
        } else {
            DO_ASSERT(found);
        }
    }
    return seg;
}

SpannerSegment* TLayout::getNextLayoutSystemSegment(Spanner* spanner, System* system,
                                                    std::function<SpannerSegment* ()> createSegment)
{
    // Prefer a segment which has already been added to the system
    SpannerSegment* seg = nullptr;
    SpannerSegment* detached = nullptr;
    for (SpannerSegment* ss : spanner->spannerSegments()) {
        if (ss->system() == system) {
            seg = ss;
            break;
        }
        if (!detached && !ss->system()) {
            detached = ss;
        }
    }
    if (!seg) {
        seg = detached;
    }

    if (!seg) {
        if ((seg = spanner->popUnusedSegment())) {
            spanner->reuse(seg);
        } else {
            seg = createSegment();
            assert(seg);
            spanner->add(seg);
        }
    }
    seg->moveToSystem(system);
    seg->setSpanner(spanner);
    seg->setTrack(spanner->track());
    seg->setVisible(spanner->visible());
    return seg;
}

// layout spannersegment for system
SpannerSegment* TLayout::layoutSystemSLine(SLine* line, System* system, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(line);
    Fraction stick = system->firstMeasure()->tick();
    Fraction etick = system->lastMeasure()->endTick();

    LineSegment* lineSegm = toLineSegment(TLayout::getNextLayoutSystemSegment(line, system, [line]() {
        return line->createLineSegment();
    }));

    SpannerSegmentType sst;
    if (line->tick() >= stick) {
        //
        // this is the first call to layoutSystem,
        // processing the first line segment
        //
        line->computeStartElement();
        line->computeEndElement();
        if (line->tick2() < etick) {
            sst = SpannerSegmentType::SINGLE;
        } else if (line->tick2() == etick) {
            if (line->isPedal() && toPedal(line)->connect45HookToNext()) {
                sst = SpannerSegmentType::BEGIN;
            } else {
                sst = SpannerSegmentType::SINGLE;
            }
        } else {
            sst = SpannerSegmentType::BEGIN;
        }
        if (line->hasVoiceAssignmentProperties()) {
            line->setPlacementBasedOnVoiceAssignment(ctx.conf().styleV(Sid::dynamicsHairpinVoiceBasedPlacement).value<DirectionV>());
        }
    } else if (line->tick() < stick
               && (line->tick2() > etick || (line->tick2() == etick && line->isPedal() && toPedal(line)->connect45HookToNext()))) {
        sst = SpannerSegmentType::MIDDLE;
    } else {
        //
        // this is the last call to layoutSystem
        // processing the last line segment
        //
        sst = SpannerSegmentType::END;
    }
    lineSegm->setSpannerSegmentType(sst);
    lineSegm->setPlacement(line->placement());

    switch (sst) {
    case SpannerSegmentType::SINGLE: {
        System* s;
        PointF p1 = line->linePos(Grip::START, &s);
        PointF p2 = line->linePos(Grip::END,   &s);
        double len = p2.x() - p1.x();
        lineSegm->setPos(p1);
        lineSegm->setPos2(PointF(len, p2.y() - p1.y()));
    }
    break;
    case SpannerSegmentType::BEGIN: {
        System* s;
        PointF p1 = line->linePos(Grip::START, &s);
        lineSegm->setPos(p1);
        double x2 = system->endingXForOpenEndedLines();
        const double rightInset = systemBreakRightParenInset(line, lineSegm, ctx);
        if (rightInset > 0.0) {
            x2 = std::max(p1.x(), x2 - rightInset);
        }
        lineSegm->setPos2(PointF(x2 - p1.x(), 0.0));
    }
    break;
    case SpannerSegmentType::MIDDLE: {
        double x1 = line->isVolta() ? voltaMidEndSegmentStartX(toVolta(line), system, ctx)
                    : system->firstNoteRestSegmentX(true);
        double x2 = system->endingXForOpenEndedLines();
        const double rightInset = systemBreakRightParenInset(line, lineSegm, ctx);
        if (rightInset > 0.0) {
            x2 = std::max(x1, x2 - rightInset);
        }
        System* s;
        PointF p1 = line->linePos(Grip::START, &s);
        lineSegm->setPos(PointF(x1, p1.y()));
        lineSegm->setPos2(PointF(x2 - x1, 0.0));
    }
    break;
    case SpannerSegmentType::END: {
        System* s;
        PointF p2 = line->linePos(Grip::END,   &s);
        double x1 = line->isVolta() ? voltaMidEndSegmentStartX(toVolta(line), system, ctx)
                    : system->firstNoteRestSegmentX(true);
        double len = p2.x() - x1;
        lineSegm->setPos(PointF(p2.x() - len, p2.y()));
        lineSegm->setPos2(PointF(len, 0.0));
    }
    break;
    }

    layoutLineSegment(lineSegm, ctx);

    return lineSegm;
}

double TLayout::voltaMidEndSegmentStartX(Volta* volta, System* system, LayoutContext& ctx)
{
    Measure* firstMeasure = system->firstMeasure();
    if (!firstMeasure) {
        return 0.0;
    }

    Segment* refSeg = firstMeasure->repeatStart()
                      ? firstMeasure->first(SegmentType::StartRepeatBarLine)
                      : ctx.conf().styleB(Sid::voltaAlignStartBeforeKeySig)
                      ? firstMeasure->first(SegmentType::KeySig)
                      : nullptr;

    if (!refSeg) {
        return system->firstNoteRestSegmentX(true);
    }

    if (refSeg->isStartRepeatBarLineType()) {
        return refSeg->x() + firstMeasure->x();
    }

    KeySig* keySig = toKeySig(refSeg->element(volta->track()));
    if (!keySig || keySig->ldata()->keySymbols.empty()) {
        return 0.0;
    }

    KeySym keySym = keySig->ldata()->keySymbols.front();
    double xCutout = ctx.engravingFont()->smuflAnchor(keySym.sym, SmuflAnchorId::cutOutNW, 1.0).x();
    return keySig->x() + keySym.xPos.val() + xCutout + refSeg->x() + firstMeasure->x();
}

SpannerSegment* TLayout::layoutSystem(LyricsLine* line, System* system, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(line);
    if (!line->isPartialLyricsLine() && !line->lyrics()) {
        return nullptr;
    }

    Fraction stick = system->firstMeasure()->tick();
    Fraction etick = system->lastMeasure()->endTick();

    LyricsLineSegment* lineSegm = toLyricsLineSegment(TLayout::getNextLayoutSystemSegment(line, system, [line]() {
        return line->createLineSegment();
    }));

    SpannerSegmentType sst;
    if (line->tick() >= stick) {
        TLayout::layoutLyricsLine(line);
        if (line->ticks().isZero() && line->isEndMelisma()) {
            return nullptr;
        }
        line->computeStartElement();
        line->computeEndElement();
        sst = line->tick2() <= etick ? SpannerSegmentType::SINGLE : SpannerSegmentType::BEGIN;
    } else if (line->tick() < stick && line->tick2() > etick) {
        sst = SpannerSegmentType::MIDDLE;
    } else {
        sst = SpannerSegmentType::END;
    }
    lineSegm->setSpannerSegmentType(sst);

    TLayout::layoutLyricsLineSegment(lineSegm, ctx);
    if (!line->isPartialLyricsLine() && !line->lyrics()) {
        // this line could have been removed in the process of laying out surrounding lyrics
        return nullptr;
    }

    return lineSegm;
}

SpannerSegment* TLayout::layoutSystem(Volta* line, System* system, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(line);
    return layoutSystemSLine(line, system, ctx);
}

SpannerSegment* TLayout::layoutSystem(Slur* line, System* system, LayoutContext& ctx)
{
    LAYOUT_CALL_ITEM(line);
    return SlurTieLayout::layoutSystem(line, system, ctx);
}
