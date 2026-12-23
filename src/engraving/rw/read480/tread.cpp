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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "tread.h"

#include "iengravingconfiguration.h" // IWYU pragma: keep

#include "../../types/typesconv.h"
#include "../../types/symnames.h"
#include "../../infrastructure/rtti.h"
#include "../../infrastructure/htmlparser.h"

#include "../../compat/midi/event.h"

#include "../../dom/accidental.h"
#include "../../dom/actionicon.h"
#include "../../dom/ambitus.h"
#include "../../dom/arpeggio.h"
#include "../../dom/articulation.h"
#include "../../dom/bagpembell.h"
#include "../../dom/barline.h"
#include "../../dom/beam.h"
#include "../../dom/bend.h"
#include "../../dom/box.h"
#include "../../dom/boxline.h"
#include "../../dom/bracket.h"
#include "../../dom/breath.h"
#include "../../dom/capo.h"
#include "../../dom/chord.h"
#include "../../dom/chordbracket.h"
#include "../../dom/chordline.h"
#include "../../dom/chordlist.h"
#include "../../dom/clef.h"
#include "../../dom/drumset.h"
#include "../../dom/dynamic.h"
#include "../../dom/excerpt.h"
#include "../../dom/expression.h"
#include "../../dom/factory.h"
#include "../../dom/fermata.h"
#include "../../dom/figuredbass.h"
#include "../../dom/fingering.h"
#include "../../dom/fret.h"
#include "../../dom/glissando.h"
#include "../../dom/gradualtempochange.h"
#include "../../dom/groups.h"
#include "../../dom/guitarbend.h"
#include "../../dom/hairpin.h"
#include "../../dom/hammeronpulloff.h"
#include "../../dom/harmonicmark.h"
#include "../../dom/harmony.h"
#include "../../dom/harppedaldiagram.h"
#include "../../dom/hook.h"
#include "../../dom/image.h"
#include "../../dom/instrchange.h"
#include "../../dom/instrument.h"
#include "../../dom/jump.h"
#include "../../dom/keysig.h"
#include "../../dom/laissezvib.h"
#include "../../dom/layoutbreak.h"
#include "../../dom/ledgerline.h"
#include "../../dom/letring.h"
#include "../../dom/line.h"
#include "../../dom/linkedobjects.h"
#include "../../dom/lyrics.h"
#include "../../dom/marker.h"
#include "../../dom/masterscore.h"
#include "../../dom/measure.h"
#include "../../dom/measurenumber.h"
#include "../../dom/measurerepeat.h"
#include "../../dom/mmrest.h"
#include "../../dom/mmrestrange.h"
#include "../../dom/mscore.h"
#include "../../dom/note.h"
#include "../../dom/notedot.h"
#include "../../dom/noteline.h"
#include "../../dom/ornament.h"
#include "../../dom/ottava.h"
#include "../../dom/page.h"
#include "../../dom/palmmute.h"
#include "../../dom/parenthesis.h"
#include "../../dom/part.h"
#include "../../dom/partialtie.h"
#include "../../dom/pedal.h"
#include "../../dom/playcounttext.h"
#include "../../dom/playtechannotation.h"
#include "../../dom/rasgueado.h"
#include "../../dom/rehearsalmark.h"
#include "../../dom/rest.h"
#include "../../dom/score.h"
#include "../../dom/segment.h"
#include "../../dom/sharedpart.h"
#include "../../dom/slur.h"
#include "../../dom/slurtie.h"
#include "../../dom/soundflag.h"
#include "../../dom/spacer.h"
#include "../../dom/spanner.h"
#include "../../dom/staff.h"
#include "../../dom/staffstate.h"
#include "../../dom/stafftext.h"
#include "../../dom/stafftextbase.h"
#include "../../dom/stafftype.h"
#include "../../dom/stafftypechange.h"
#include "../../dom/stavesharinglabel.h"
#include "../../dom/stem.h"
#include "../../dom/stemslash.h"
#include "../../dom/sticking.h"
#include "../../dom/stringtunings.h"
#include "../../dom/system.h"
#include "../../dom/systemdivider.h"
#include "../../dom/systemtext.h"
#include "../../dom/tapping.h"
#include "../../dom/tempotext.h"
#include "../../dom/text.h"
#include "../../dom/textline.h"
#include "../../dom/textlinebase.h"
#include "../../dom/tie.h"
#include "../../dom/timesig.h"
#include "../../dom/tremolobar.h"
#include "../../dom/tremolosinglechord.h"
#include "../../dom/tremolotwochord.h"
#include "../../dom/trill.h"
#include "../../dom/tuplet.h"
#include "../../dom/vibrato.h"
#include "../../dom/volta.h"
#include "../../dom/whammybar.h"

#include "../../editing/editstaffbrackets.h"

#include "../xmlreader.h"
#include "../read206/read206.h"
#include "../compat/compatutils.h"
#include "../compat/tremolocompat.h"
#include "readcontext.h"

#include "log.h"

using namespace muse::draw;
using namespace mu::engraving;
using namespace mu::engraving::read480;

void TRead::readItem(EngravingItem* item, XmlReader& xml, ReadContext& ctx)
{
    switch (item->type()) {
    case ElementType::ACCIDENTAL: read(item_cast<Accidental*>(item), xml, ctx);
        break;
    case ElementType::ACTION_ICON: read(item_cast<ActionIcon*>(item), xml, ctx);
        break;
    case ElementType::AMBITUS: read(item_cast<Ambitus*>(item), xml, ctx);
        break;
    case ElementType::ARPEGGIO: read(item_cast<Arpeggio*>(item), xml, ctx);
        break;
    case ElementType::CHORD_BRACKET: read(item_cast<ChordBracket*>(item), xml, ctx);
        break;
    case ElementType::ARTICULATION: read(item_cast<Articulation*>(item), xml, ctx);
        break;
    case ElementType::TAPPING: read(item_cast<Tapping*>(item), xml, ctx);
        break;
    case ElementType::BAGPIPE_EMBELLISHMENT: read(item_cast<BagpipeEmbellishment*>(item), xml, ctx);
        break;
    case ElementType::BAR_LINE: read(item_cast<BarLine*>(item), xml, ctx);
        break;
    case ElementType::BEAM: read(item_cast<Beam*>(item), xml, ctx);
        break;
    case ElementType::BEND: read(item_cast<Bend*>(item), xml, ctx);
        break;
    case ElementType::HBOX: read(item_cast<HBox*>(item), xml, ctx);
        break;
    case ElementType::VBOX: read(item_cast<VBox*>(item), xml, ctx);
        break;
    case ElementType::FBOX: read(item_cast<FBox*>(item), xml, ctx);
        break;
    case ElementType::TBOX: read(item_cast<TBox*>(item), xml, ctx);
        break;
    case ElementType::BOXLINE: read(item_cast<BoxLine*>(item), xml, ctx);
        break;
    case ElementType::BRACKET: read(item_cast<Bracket*>(item), xml, ctx);
        break;
    case ElementType::BREATH: read(item_cast<Breath*>(item), xml, ctx);
        break;
    case ElementType::CHORD: read(item_cast<Chord*>(item), xml, ctx);
        break;
    case ElementType::CHORDLINE: read(item_cast<ChordLine*>(item), xml, ctx);
        break;
    case ElementType::CLEF: read(item_cast<Clef*>(item), xml, ctx);
        break;
    case ElementType::CAPO: read(item_cast<Capo*>(item), xml, ctx);
        break;
    case ElementType::DYNAMIC: read(item_cast<Dynamic*>(item), xml, ctx);
        break;
    case ElementType::EXPRESSION: read(item_cast<Expression*>(item), xml, ctx);
        break;
    case ElementType::FERMATA: read(item_cast<Fermata*>(item), xml, ctx);
        break;
    case ElementType::FIGURED_BASS: read(item_cast<FiguredBass*>(item), xml, ctx);
        break;
    case ElementType::FINGERING: read(item_cast<Fingering*>(item), xml, ctx);
        break;
    case ElementType::FRET_DIAGRAM: read(item_cast<FretDiagram*>(item), xml, ctx);
        break;
    case ElementType::GLISSANDO: read(item_cast<Glissando*>(item), xml, ctx);
        break;
    case ElementType::GRADUAL_TEMPO_CHANGE: read(item_cast<GradualTempoChange*>(item), xml, ctx);
        break;
    case ElementType::GUITAR_BEND: read(item_cast<GuitarBend*>(item), xml, ctx);
        break;
    case ElementType::HAIRPIN: read(item_cast<Hairpin*>(item), xml, ctx);
        break;
    case ElementType::HAMMER_ON_PULL_OFF: read(item_cast<HammerOnPullOff*>(item), xml, ctx);
        break;
    case ElementType::HARMONY: read(item_cast<Harmony*>(item), xml, ctx);
        break;
    case ElementType::HARMONIC_MARK: read(item_cast<HarmonicMark*>(item), xml, ctx);
        break;
    case ElementType::HARP_DIAGRAM: read(item_cast<HarpPedalDiagram*>(item), xml, ctx);
        break;
    case ElementType::HOOK: read(item_cast<Hook*>(item), xml, ctx);
        break;
    case ElementType::IMAGE: read(item_cast<Image*>(item), xml, ctx);
        break;
    case ElementType::INSTRUMENT_CHANGE: read(item_cast<InstrumentChange*>(item), xml, ctx);
        break;
    case ElementType::JUMP: read(item_cast<Jump*>(item), xml, ctx);
        break;
    case ElementType::KEYSIG: read(item_cast<KeySig*>(item), xml, ctx);
        break;
    case ElementType::LAISSEZ_VIB: read(item_cast<LaissezVib*>(item), xml, ctx);
        break;
    case ElementType::LAYOUT_BREAK: read(item_cast<LayoutBreak*>(item), xml, ctx);
        break;
    case ElementType::LEDGER_LINE: read(item_cast<LedgerLine*>(item), xml, ctx);
        break;
    case ElementType::LET_RING: read(item_cast<LetRing*>(item), xml, ctx);
        break;
    case ElementType::LYRICS: read(item_cast<Lyrics*>(item), xml, ctx);
        break;
    case ElementType::LYRICSLINE: read(item_cast<LyricsLine*>(item), xml, ctx);
        break;
    case ElementType::MARKER: read(item_cast<Marker*>(item), xml, ctx);
        break;
    case ElementType::MEASURE_NUMBER: read(item_cast<MeasureNumber*>(item), xml, ctx);
        break;
    case ElementType::MEASURE_REPEAT: read(item_cast<MeasureRepeat*>(item), xml, ctx);
        break;
    case ElementType::MMREST: read(item_cast<MMRest*>(item), xml, ctx);
        break;
    case ElementType::MMREST_RANGE: read(item_cast<MMRestRange*>(item), xml, ctx);
        break;
    case ElementType::NOTE: read(item_cast<Note*>(item), xml, ctx);
        break;
    case ElementType::NOTEDOT: read(item_cast<NoteDot*>(item), xml, ctx);
        break;
    case ElementType::NOTEHEAD: read(item_cast<NoteHead*>(item), xml, ctx);
        break;
    case ElementType::NOTELINE: read(item_cast<NoteLine*>(item), xml, ctx);
        break;
    case ElementType::PAGE: read(item_cast<Page*>(item), xml, ctx);
        break;
    case ElementType::PALM_MUTE: read(item_cast<PalmMute*>(item), xml, ctx);
        break;
    case ElementType::PARENTHESIS: read(item_cast<Parenthesis*>(item), xml, ctx);
        break;
    case ElementType::PARTIAL_LYRICSLINE: read(item_cast<PartialLyricsLine*>(item), xml, ctx);
        break;
    case ElementType::PARTIAL_TIE: read(item_cast<PartialTie*>(item), xml, ctx);
        break;
    case ElementType::PEDAL: read(item_cast<Pedal*>(item), xml, ctx);
        break;
    case ElementType::PICK_SCRAPE: read(toTextLineBase(item), xml, ctx);
        break;
    case ElementType::PLAY_COUNT_TEXT: read(item_cast<PlayCountText*>(item), xml, ctx);
        break;
    case ElementType::PLAYTECH_ANNOTATION: read(item_cast<PlayTechAnnotation*>(item), xml, ctx);
        break;
    case ElementType::RASGUEADO: read(item_cast<Rasgueado*>(item), xml, ctx);
        break;
    case ElementType::REHEARSAL_MARK: read(item_cast<RehearsalMark*>(item), xml, ctx);
        break;
    case ElementType::REST: read(item_cast<Rest*>(item), xml, ctx);
        break;
    case ElementType::ORNAMENT: read(item_cast<Ornament*>(item), xml, ctx);
        break;
    case ElementType::OTTAVA: read(item_cast<Ottava*>(item), xml, ctx);
        break;
    case ElementType::SEGMENT: read(item_cast<Segment*>(item), xml, ctx);
        break;
    case ElementType::SLUR: read(item_cast<Slur*>(item), xml, ctx);
        break;
    case ElementType::SPACER: read(item_cast<Spacer*>(item), xml, ctx);
        break;
    case ElementType::STAFF_STATE: read(item_cast<StaffState*>(item), xml, ctx);
        break;
    case ElementType::STAFF_TEXT: read(item_cast<StaffText*>(item), xml, ctx);
        break;
    case ElementType::STAVE_SHARING_LABEL: read(item_cast<StaveSharingLabel*>(item), xml, ctx);
        break;
    case ElementType::STAFFTYPE_CHANGE: read(item_cast<StaffTypeChange*>(item), xml, ctx);
        break;
    case ElementType::STEM: read(item_cast<Stem*>(item), xml, ctx);
        break;
    case ElementType::STEM_SLASH: read(item_cast<StemSlash*>(item), xml, ctx);
        break;
    case ElementType::STICKING: read(item_cast<Sticking*>(item), xml, ctx);
        break;
    case ElementType::STRING_TUNINGS: read(item_cast<StringTunings*>(item), xml, ctx);
        break;
    case ElementType::SYMBOL: read(item_cast<Symbol*>(item), xml, ctx);
        break;
    case ElementType::SOUND_FLAG: read(item_cast<SoundFlag*>(item), xml, ctx);
        break;
    case ElementType::FSYMBOL: read(item_cast<FSymbol*>(item), xml, ctx);
        break;
    case ElementType::SYSTEM: read(item_cast<System*>(item), xml, ctx);
        break;
    case ElementType::SYSTEM_DIVIDER: read(item_cast<SystemDivider*>(item), xml, ctx);
        break;
    case ElementType::SYSTEM_TEXT: read(item_cast<SystemText*>(item), xml, ctx);
        break;
    case ElementType::TEMPO_TEXT: read(item_cast<TempoText*>(item), xml, ctx);
        break;
    case ElementType::TEXT: read(item_cast<Text*>(item), xml, ctx);
        break;
    case ElementType::TEXTLINE: read(item_cast<TextLine*>(item), xml, ctx);
        break;
    case ElementType::TIE: read(item_cast<Tie*>(item), xml, ctx);
        break;
    case ElementType::TIMESIG: read(item_cast<TimeSig*>(item), xml, ctx);
        break;
    case ElementType::TREMOLO_SINGLECHORD: read(item_cast<TremoloSingleChord*>(item), xml, ctx);
        break;
    case ElementType::TREMOLO_TWOCHORD: read(item_cast<TremoloTwoChord*>(item), xml, ctx);
        break;
    case ElementType::TREMOLOBAR: read(item_cast<TremoloBar*>(item), xml, ctx);
        break;
    case ElementType::TRILL: read(item_cast<Trill*>(item), xml, ctx);
        break;
    case ElementType::TUPLET: read(item_cast<Tuplet*>(item), xml, ctx);
        break;
    case ElementType::VIBRATO: read(item_cast<Vibrato*>(item), xml, ctx);
        break;
    case ElementType::VOLTA: read(item_cast<Volta*>(item), xml, ctx);
        break;
    case ElementType::WHAMMY_BAR: read(item_cast<WhammyBar*>(item), xml, ctx);
        break;
    default:
        UNREACHABLE;
        LOGE() << "Not implemented read for type: " << item->typeName();
        break;
    }
}

PropertyValue TRead::readPropertyValue(Pid id, XmlReader& e, ReadContext& ctx)
{
    switch (propertyType(id)) {
    case P_TYPE::BOOL:
        return PropertyValue(bool(e.readInt()));
    case P_TYPE::INT:
    case P_TYPE::SIZE_T:
        return PropertyValue(e.readInt());
    case P_TYPE::REAL:
        return PropertyValue(e.readDouble());
    case P_TYPE::SPATIUM: return PropertyValue(Spatium(e.readDouble()));
    case P_TYPE::ABSOLUTE: return PropertyValue(Spatium(e.readDouble())); //! NOTE type mm, but stored in xml as spatium
    case P_TYPE::TEMPO:
        return PropertyValue(e.readDouble());
    case P_TYPE::FRACTION:
        return PropertyValue::fromValue(e.readFraction());

    case P_TYPE::SYMID:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), SymId::noSym));
    case P_TYPE::COLOR:
        return PropertyValue::fromValue(e.readColor());
    case P_TYPE::ORNAMENT_STYLE:
        return PropertyValue::fromValue(TConv::fromXml(e.readAsciiText(), OrnamentStyle::DEFAULT));
    case P_TYPE::ORNAMENT_INTERVAL:
        return PropertyValue(TConv::fromXml(e.readText(), DEFAULT_ORNAMENT_INTERVAL));
    case P_TYPE::ORNAMENT_SHOW_ACCIDENTAL:
        return OrnamentShowAccidental(e.readInt());
    case P_TYPE::POINT:
        return PropertyValue::fromValue(e.readPoint());
    case P_TYPE::SCALE:
        return PropertyValue::fromValue(e.readScale());
    case P_TYPE::SIZE:
        return PropertyValue::fromValue(e.readSize());
    case P_TYPE::STRING:
        return PropertyValue(e.readText());

    case P_TYPE::ALIGN:
        return PropertyValue(TConv::fromXml(e.readText(), Align()));
    case P_TYPE::ALIGN_H:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), AlignH::HCENTER));
    case P_TYPE::PLACEMENT_V:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), PlacementV::ABOVE));
    case P_TYPE::PLACEMENT_H:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), PlacementH::LEFT));
    case P_TYPE::TEXT_PLACE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), TextPlace::AUTO));
    case P_TYPE::DIRECTION_V:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), DirectionV::AUTO));
    case P_TYPE::DIRECTION_H:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), DirectionH::AUTO));
    case P_TYPE::ORIENTATION:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), Orientation::VERTICAL));

    case P_TYPE::LAYOUTBREAK_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), LayoutBreakType::NOBREAK));
    case P_TYPE::VELO_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), VeloType::OFFSET_VAL));
    case P_TYPE::GLISS_STYLE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), GlissandoStyle::CHROMATIC));
    case P_TYPE::GLISS_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), GlissandoType::STRAIGHT));
    case P_TYPE::BARLINE_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), BarLineType::NORMAL));

    case P_TYPE::NOTEHEAD_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), NoteHeadType::HEAD_AUTO));
    case P_TYPE::NOTEHEAD_SCHEME:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), NoteHeadScheme::HEAD_AUTO));
    case P_TYPE::NOTEHEAD_GROUP:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), NoteHeadGroup::HEAD_NORMAL));

    case P_TYPE::CLEF_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), ClefType::G));
    case P_TYPE::CLEF_TO_BARLINE_POS:
        return ClefToBarlinePosition(e.readInt());

    case P_TYPE::DYNAMIC_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), DynamicType::OTHER));

    case P_TYPE::LINE_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), LineType::SOLID));
    case P_TYPE::HOOK_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), HookType::NONE));

    case P_TYPE::KEY_MODE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), KeyMode::NONE));
    case P_TYPE::KEY:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), Key::C));

    case P_TYPE::JIANPU_NUMBERING:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), JianpuNumbering::FOLLOW_SCORE_KEY));

    case P_TYPE::TEXT_STYLE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), TextStyleType::DEFAULT));
    case P_TYPE::SLUR_STYLE_TYPE:
        return SlurStyleType(e.readInt());

    case P_TYPE::CHANGE_METHOD:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), ChangeMethod::NORMAL));

    case P_TYPE::BEAM_MODE:
        return PropertyValue(int(0));
    case P_TYPE::GROUPS: {
        Groups g;
        TRead::read(&g, e, ctx);
        return PropertyValue::fromValue(g.nodes());
    }
    case P_TYPE::DURATION_TYPE_WITH_DOTS:
    case P_TYPE::INT_VEC:
        return PropertyValue(TConv::fromXml(String(e.readText()), std::vector<int>()));

    case P_TYPE::PLAYTECH_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), PlayingTechniqueType::Natural));
    case P_TYPE::TEMPOCHANGE_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), GradualTempoChangeType::Undefined));
    case P_TYPE::TIE_PLACEMENT:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), TiePlacement::AUTO));
    case P_TYPE::VOICE_ASSIGNMENT:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), VoiceAssignment::ALL_VOICE_IN_INSTRUMENT));
    case P_TYPE::AUTO_ON_OFF:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), AutoOnOff::AUTO));
    case P_TYPE::PARTIAL_SPANNER_DIRECTION:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), PartialSpannerDirection::OUTGOING));
    case P_TYPE::PARENTHESES_MODE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), ParenthesesMode::NONE));
    case P_TYPE::PARENTHESIS_STYLE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), ParenthesisStyle::PARENTHESIS));
    case P_TYPE::AUTO_CUSTOM_HIDE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), AutoCustomHide::AUTO));
    case P_TYPE::MARKER_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), MarkerType::USER));
    case P_TYPE::FERMATA_TYPE:
        return PropertyValue(TConv::fromXml(e.readAsciiText(), FermataType::Undefined));
    default:
        ASSERT_X("unhandled PID type");
        break;
    }
    return PropertyValue();
}

bool TRead::readProperty(EngravingItem* item, const AsciiStringView& tag, XmlReader& xml, ReadContext& ctx, Pid pid)
{
    if (tag == propertyName(pid)) {
        readProperty(item, xml, ctx, pid);
        return true;
    }
    return false;
}

void TRead::readProperty(EngravingItem* item, XmlReader& xml, ReadContext& ctx, Pid pid)
{
    double spatium = ctx.score() ? ctx.spatium() : item->spatium();
    PropertyValue v = readPropertyValue(pid, xml, ctx);
    switch (propertyType(pid)) {
    case P_TYPE::ABSOLUTE: //! NOTE type mm, but stored in xml as spatium
        v = v.value<Spatium>().toAbsolute(spatium);
        break;
    case P_TYPE::POINT:
        if (item->offsetIsSpatiumDependent()) {
            v = v.value<PointF>() * spatium;
        } else {
            v = v.value<PointF>() * DPMM;
        }
        break;
    default:
        break;
    }

    // Pre-4.4 compatibility: these items now use DIRECTION property
    if (pid == Pid::PLACEMENT && item->hasVoiceAssignmentProperties()) {
        pid = Pid::DIRECTION;
        v = v.value<PlacementV>() == PlacementV::ABOVE ? PropertyValue(DirectionV::UP) : PropertyValue(DirectionV::DOWN);
    }

    if (pid == Pid::OFFSET && ctx.mscVersion() < 480) {
        compat::CompatUtils::migrateOffset480(item, v);
    }

    if (!ctx.shouldSkipProperty(pid)) {
        item->setProperty(pid, v);
        if (item->isStyled(pid)) {
            item->setPropertyFlags(pid, PropertyFlags::UNSTYLED);
        }
    }
}

bool TRead::readStyledProperty(EngravingItem* item, const AsciiStringView& tag, XmlReader& xml, ReadContext& ctx)
{
    for (const StyledProperty& spp : *item->styledProperties()) {
        if (readProperty(item, tag, xml, ctx, spp.pid)) {
            return true;
        }
    }
    return false;
}

bool TRead::readItemProperties(EngravingItem* item, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "eid") {
        readItemEID(item, e, ctx);
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::SIZE_SPATIUM_DEPENDENT)) {
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::OFFSET)) {
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::MIN_DISTANCE)) {
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::AUTOPLACE)) {
    } else if (tag == "track") {
        item->setTrack(e.readInt() + ctx.trackOffset());
    } else if (tag == "color") {
        item->setColor(e.readColor());
    } else if (tag == "visible") {
        item->setVisible(e.readInt());
    } else if (tag == "linkedTo") {
        readItemLink(item, e, ctx);
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::POSITION_LINKED_TO_MASTER)) {
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::APPEARANCE_LINKED_TO_MASTER)) {
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::EXCLUDE_FROM_OTHER_PARTS)) {
    } else if (tag == "voice") {
        item->setVoice(e.readInt());
    } else if (tag == "tag") {
        e.skipCurrentElement();
    } else if (TRead::readProperty(item, tag, e, ctx, Pid::PLACEMENT)) {
    } else if (tag == "z") {
        item->setZ(e.readInt());
    } else if (tag == propertyName(Pid::HAS_PARENTHESES)) {
        // Construct parentheses directly without pushing undo commands during XML read / clipboard paste;
        // subsequent <Parenthesis> child elements cleanly replace these placeholders in EngravingItem::add().
        const ParenthesesMode mode = readPropertyValue(Pid::HAS_PARENTHESES, e, ctx).value<ParenthesesMode>();
        if (!ctx.shouldSkipProperty(Pid::HAS_PARENTHESES)) {
            if (item->isNote() && !ctx.pasteMode()) {
                item->setProperty(Pid::HAS_PARENTHESES, mode);
            } else {
                auto ensureDirectParen = [item, &ctx](DirectionH dir) {
                    Parenthesis* existing = (dir == DirectionH::LEFT) ? item->leftParen() : item->rightParen();
                    if (existing) {
                        return;
                    }
                    Parenthesis* p = Factory::createParenthesis(item);
                    p->setDirection(dir);
                    p->setTrack(ctx.track());
                    p->setVisible(item->visible());
                    item->add(p);
                };
                if (mode & ParenthesesMode::LEFT) {
                    ensureDirectParen(DirectionH::LEFT);
                }
                if (mode & ParenthesesMode::RIGHT) {
                    ensureDirectParen(DirectionH::RIGHT);
                }
            }
        }
    } else if (tag == "Parenthesis") {
        Parenthesis* p = Factory::createParenthesis(item);
        TRead::read(p, e, ctx);
        p->setTrack(ctx.track());
        item->add(p);
    } else if (tag == "ParenGroup") {
        readParenGroup(item, e, ctx);
    } else if (tag == "InternalParenthesis") {
        const int idx = e.intAttribute("idx", -1);
        InternalParenthesisList* internalParens = item->internalParentheses();
        while (e.readNextStartElement()) {
            const AsciiStringView childTag(e.name());
            if (childTag == "Parenthesis" && idx >= 0 && internalParens) {
                Parenthesis* loaded = Factory::createParenthesis(item->score()->dummy());
                TRead::read(loaded, e, ctx);
                internalParens->setSerializedOverride(static_cast<size_t>(idx), loaded);
            } else {
                e.unknown();
            }
        }
    } else {
        return false;
    }
    return true;
}

static Spanner* tryCreateSpanner(const AsciiStringView& tag, ReadContext& ctx, bool requireNoteAnchor)
{
    ElementType type = TConv::fromXml(tag, ElementType::INVALID, /*silent*/ true);
    if (type == ElementType::INVALID) {
        return nullptr;
    }

    EngravingItem* item = Factory::createItem(type, ctx.dummy());
    if (!item || !item->isSpanner()) {
        delete item;
        return nullptr;
    }

    Spanner* spanner = toSpanner(item);
    if ((spanner->anchor() == Spanner::Anchor::NOTE) != requireNoteAnchor) {
        delete item;
        return nullptr;
    }

    return spanner;
}

// Unlike segment-anchored spanners, which are placed by tick, these are always written with
// their start and end elements (see TWrite::writeProperties(const Spanner*, ...))
static bool isMissingStartOrEndElement(const Spanner* spanner)
{
    if (spanner->anchor() == Spanner::Anchor::SEGMENT || spanner->isGuitarBendHold()) {
        return false;
    }
    return !spanner->startElement() || !spanner->endElement();
}

static void discardSpannerEID(Spanner* spanner)
{
    EIDRegister* eidRegister = spanner->masterScore()->eidRegister();
    for (const EngravingObject* item : spanner->spannerSegments()) {
        if (item->eid().isValid()) {
            eidRegister->removeItem(item);
        }
    }
    for (const Parenthesis* paren : { spanner->leftParen(), spanner->rightParen() }) {
        if (paren && paren->eid().isValid()) {
            eidRegister->removeItem(paren);
        }
    }
    if (spanner->eid().isValid()) {
        eidRegister->removeItem(spanner);
    }
}

void TRead::readScoreSpanners(Score* score, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (Spanner* spanner = tryCreateSpanner(tag, ctx, /*requireNoteAnchor*/ false)) {
            TRead::readItem(spanner, e, ctx);
            if (isMissingStartOrEndElement(spanner)) {
                LOGW() << "Discarding " << spanner->typeName() << ": start or end element not found";
                discardSpannerEID(spanner);
                delete spanner;
                continue;
            }
            if (ctx.pasteMode()) {
                score->undoAddElement(spanner);
            } else {
                score->addSpanner(spanner);
            }
        } else {
            e.unknown();
        }
    }
}

void TRead::readItemEID(EngravingObject* item, XmlReader& xml, ReadContext& ctx)
{
    AsciiStringView s = xml.readAsciiText();
    EID eid = EID::fromStdString(s);
    IF_ASSERT_FAILED(eid.isValid()) {
        return;
    }

    if (ctx.pasteMode()) {
        // On pasting we must create new EIDs for the elements, as the serialized EID is the EID of the item which was copied
        // This could still be in use elsewhere in the score
        EID realEid = item->assignNewEID();
        ctx.registerPastedEID(eid, realEid);
        return;
    }

    item->setEID(eid);
}

void TRead::readItemLink(EngravingItem* item, XmlReader& xml, ReadContext& ctx)
{
    AsciiStringView s = xml.readAsciiText();
    EID eid = EID::fromStdString(s);
    DO_ASSERT(eid.isValid());
    EIDRegister* eidRegister = ctx.score()->masterScore()->eidRegister();
    EngravingObject* mainElement = eidRegister->itemFromEID(eid);
    IF_ASSERT_FAILED(mainElement) {
        LOGE() << "Link failed: Main linked element not found for " << item->typeName() << " at " << ctx.tick().toString();
        return;
    }
    IF_ASSERT_FAILED(mainElement->type() == item->type()) {
        LOGE() << "Link failed: Main element type (" << mainElement->typeName() << ") does not match linked item type (" <<
            item->typeName() << ") at " << ctx.tick().toString();
        return;
    }

    item->linkTo(mainElement);
}

void TRead::read(TextBase* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(toTextBase(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(TempoText* t, XmlReader& e, ReadContext& ctx)
{
    /// This property was written in the wrong order from 4.6.0-4.6.2
    /// It was written before the text style and was reset on initialising the text style
    std::optional<double> symbolSize;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (readProperty(t, tag, e, ctx, Pid::PLAY)) {
        } else if (tag == "tempo") {
            t->setTempo(TConv::fromXml(e.readAsciiText(), Constants::DEFAULT_TEMPO));
        } else if (tag == "followText") {
            t->setFollowText(e.readInt());
        } else if (tag == "type") {
            auto type = e.readAsciiText();
            if (type == "aTempo") {
                t->setTempoTextType(TempoTextType::A_TEMPO);
            } else if (type == "tempoPrimo") {
                t->setTempoTextType(TempoTextType::TEMPO_PRIMO);
            } else if (type == "normal") {
                t->setTempoTextType(TempoTextType::NORMAL);
            } else {
                e.unknown();
            }
        } else if (tag == "musicSymbolSize") {
            symbolSize = e.readDouble();
        } else if (!readProperties(toTextBase(t), e, ctx)) {
            e.unknown();
        }
    }
    // check sanity
    if (t->xmlText().isEmpty()) {
        t->setXmlText(String(u"<sym>metNoteQuarterUp</sym> = %1").arg(int(lrint(t->tempo().toBPM().val))));
        t->setVisible(false);
    }

    if (symbolSize.has_value()) {
        t->setProperty(Pid::MUSIC_SYMBOL_SIZE, symbolSize.value());
        if (t->isStyled(Pid::MUSIC_SYMBOL_SIZE)) {
            t->setPropertyFlags(Pid::MUSIC_SYMBOL_SIZE, PropertyFlags::UNSTYLED);
        }
    }
}

void TRead::read(StaffText* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (tag == "SoundFlag") {
            SoundFlag* flag = Factory::createSoundFlag(t);
            read(flag, xml, ctx);
            t->setSoundFlag(flag);
        } else if (!readProperties(static_cast<StaffTextBase*>(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(StaveSharingLabel* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(static_cast<StaffTextBase*>(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(StaffTextBase* t, XmlReader& xml, ReadContext& ctx)
{
    t->clear();

    /// This property was written in the wrong order from 4.6.0-4.6.2
    /// It was written before the text style and was reset on initialising the text style
    std::optional<double> symbolSize;

    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (tag == "musicSymbolSize") {
            symbolSize = xml.readDouble();
        } else if (!readProperties(t, xml, ctx)) {
            xml.unknown();
        }
    }

    if (symbolSize.has_value()) {
        t->setProperty(Pid::MUSIC_SYMBOL_SIZE, symbolSize.value());
        if (t->isStyled(Pid::MUSIC_SYMBOL_SIZE)) {
            t->setPropertyFlags(Pid::MUSIC_SYMBOL_SIZE, PropertyFlags::UNSTYLED);
        }
    }
}

bool TRead::readProperties(StaffTextBase* t, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "MidiAction") {
        int channel = e.intAttribute("channel", 0);
        String name = e.attribute("name");
        bool found = false;
        size_t n = t->channelActions().size();
        for (size_t i = 0; i < n; ++i) {
            ChannelActions* a = &t->channelActions()[i];
            if (a->channel == channel) {
                a->midiActionNames.append(name);
                found = true;
                break;
            }
        }
        if (!found) {
            ChannelActions a;
            a.channel = channel;
            a.midiActionNames.append(name);
            t->channelActions().push_back(a);
        }
        e.readNext();
    } else if (tag == "channelSwitch" || tag == "articulationChange") {
        voice_idx_t voice = static_cast<voice_idx_t>(e.intAttribute("voice", -1));
        if (voice < VOICES) {
            t->setChannelName(voice, e.attribute("name"));
        } else if (voice == muse::nidx) {
            // no voice applies channel to all voices for
            // compatibility
            for (voice_idx_t i = 0; i < VOICES; ++i) {
                t->setChannelName(i, e.attribute("name"));
            }
        }
        e.readNext();
    } else if (tag == "aeolus") {
        int group = e.intAttribute("group", -1);
        if (group >= 0 && group < 4) {
            t->setAeolusStop(group, e.readInt());
        } else {
            e.readNext();
        }
        t->setSetAeolusStops(true);
    } else if (tag == "swing") {
        DurationType swingUnit = TConv::fromXml(e.asciiAttribute("unit"), DurationType::V_INVALID);
        int unit = 0;
        if (swingUnit == DurationType::V_EIGHTH) {
            unit = Constants::DIVISION / 2;
        } else if (swingUnit == DurationType::V_16TH) {
            unit = Constants::DIVISION / 4;
        } else if (swingUnit == DurationType::V_ZERO) {
            unit = 0;
        }
        int ratio = e.intAttribute("ratio", 60);
        t->setSwing(true);
        t->setSwingParameters(unit, ratio);
        e.readNext();
    } else if (tag == "capo") {
        int fretId = e.intAttribute("fretId", 0);
        t->setCapo(fretId);
        e.readNext();
    } else if (!readProperties(toTextBase(t), e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(Dynamic* d, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag = e.name();
        if (tag == "subtype") {
            d->setDynamicType(e.readText());
        } else if (tag == "velocity") {
            d->setVelocity(e.readInt());
        } else if (tag == "veloChange") {
            d->setChangeInVelocity(e.readInt());
        } else if (tag == "veloChangeSpeed") {
            d->setVelChangeSpeed(TConv::fromXml(e.readAsciiText(), DynamicSpeed::NORMAL));
        } else if (tag == "play") {
            d->setPlayDynamic(e.readBool());
        } else if (ctx.mscVersion() < 470 && tag == "dynamicsSize") {
            readProperty(d, e, ctx, Pid::MUSICAL_SYMBOLS_SCALE);
        } else if (readProperty(d, tag, e, ctx, Pid::AVOID_BARLINES)) {
        } else if (readProperty(d, tag, e, ctx, Pid::CENTER_ON_NOTEHEAD)) {
        } else if (readProperty(d, tag, e, ctx, Pid::ANCHOR_TO_END_OF_PREVIOUS)) {
        } else if (!readProperties(toTextBase(d), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Expression* expr, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag = xml.name();
        if (tag == "snapToDynamics") {
            readProperty(expr, xml, ctx, Pid::SNAP_TO_DYNAMICS);
        } else if (!readProperties(toTextBase(expr), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(FretDiagram* d, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (tag == "fretDiagram") {
            while (e.readNextStartElement()) {
                const AsciiStringView tag2(e.name());

                if (tag2 == "string") {
                    int no = e.intAttribute("no");
                    while (e.readNextStartElement()) {
                        const AsciiStringView t(e.name());
                        if (t == "dot") {
                            int fret = e.intAttribute("fret", 0);
                            FretDotType dtype = FretItem::nameToDotType(e.readText());
                            d->setDot(no, fret, true, dtype);
                        } else if (t == "marker") {
                            FretMarkerType mtype = FretItem::nameToMarkerType(e.readText());
                            d->setMarker(no, mtype);
                        } else if (t == "fingering") {
                            e.readText();
                            /*setFingering(no, e.readInt()); NOTE:JT todo */
                        } else {
                            e.unknown();
                        }
                    }
                } else if (tag2 == "barre") {
                    int start = e.intAttribute("start", -1);
                    int end = e.intAttribute("end", -1);
                    int fret = e.readInt();

                    d->setBarre(start, end, fret);
                } else if (!readItemProperties(d, e, ctx)) {
                    e.unknown();
                }
            }
        } else if (tag == "showNut") {
            TRead::readProperty(d, e, ctx, Pid::FRET_NUT);
        } else if (tag == "orientation") {
            TRead::readProperty(d, e, ctx, Pid::ORIENTATION);
        } else if (tag == "strings") {
            TRead::readProperty(d, e, ctx, Pid::FRET_STRINGS);
        } else if (tag == "frets") {
            TRead::readProperty(d, e, ctx, Pid::FRET_FRETS);
        } else if (tag == "fretOffset") {
            TRead::readProperty(d, e, ctx, Pid::FRET_OFFSET);
        } else if (tag == "mag") {
            TRead::readProperty(d, e, ctx, Pid::MAG);
        } else if (tag == "Harmony") {
            Harmony* h = new Harmony(d->score()->dummy());
            read(h, e, ctx);
            if (h->chords().empty()) {
                // Invalid harmony
                delete h;
            } else {
                d->add(h);
            }
        } else if (readProperty(d, tag, e, ctx, Pid::FRET_SHOW_FINGERINGS)) {
        } else if (readProperty(d, tag, e, ctx, Pid::FRET_FINGERING)) {
        } else if (TRead::readProperty(d, tag, e, ctx, Pid::EXCLUDE_VERTICAL_ALIGN)) {
        } else if (!readItemProperties(d, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(TremoloBar* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        auto tag = e.name();
        if (tag == "point") {
            PitchValue pv;
            pv.time    = e.intAttribute("time");
            pv.pitch   = e.intAttribute("pitch");
            pv.vibrato = e.intAttribute("vibrato");
            b->points().push_back(pv);
            e.readNext();
        } else if (tag == "mag") {
            b->setUserMag(e.readDouble(0.1, 10.0));
        } else if (TRead::readStyledProperty(b, tag, e, ctx)) {
        } else if (tag == "play") {
            b->setPlay(e.readInt());
        } else if (TRead::readProperty(b, tag, e, ctx, Pid::LINE_WIDTH)) {
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Sticking* s, XmlReader& xml, ReadContext& ctx)
{
    read(toTextBase(s), xml, ctx);
}

void TRead::read(SystemText* t, XmlReader& xml, ReadContext& ctx)
{
    read(static_cast<StaffTextBase*>(t), xml, ctx);
}

void TRead::read(PlayCountText* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (TRead::readProperty(t, tag, xml, ctx, Pid::PLAY_COUNT_TEXT_SETTING)) {
        } else if (TRead::readProperty(t, tag, xml, ctx, Pid::PLAY_COUNT_TEXT)) {
        } else if (!readProperties(toTextBase(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(PlayTechAnnotation* a, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (TRead::readProperty(a, tag, xml, ctx, Pid::PLAY_TECH_TYPE)) {
        } else if (TRead::readProperty(a, tag, xml, ctx, Pid::PLAY)) {
        } else if (!readProperties(toStaffTextBase(a), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(RehearsalMark* m, XmlReader& xml, ReadContext& ctx)
{
    read(toTextBase(m), xml, ctx);
}

void TRead::read(Instrument* item, XmlReader& e, ReadContext& ctx, Part* part)
{
    bool customDrumset = false;
    bool readSingleNoteDynamics = false;

    item->clearChannels();         // remove default channel
    item->setId(e.attribute("id"));
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "singleNoteDynamics") {
            item->setSingleNoteDynamics(e.readBool());
            readSingleNoteDynamics = true;
        } else if (!readProperties(item, e, ctx, part, &customDrumset)) {
            e.unknown();
        }
    }

    item->updateInstrumentId();

    if (item->channel().empty()) { // for backward compatibility
        InstrChannel* fallbackChannel = new InstrChannel;
        fallbackChannel->setName(String::fromUtf8(InstrChannel::DEFAULT_NAME));
        fallbackChannel->setProgram(item->recognizeMidiProgram());
        item->appendChannel(fallbackChannel);
    } else if (item->channel(0)->program() == -1) {
        item->channel(0)->setProgram(item->recognizeMidiProgram());
    }

    if (!readSingleNoteDynamics) {
        item->setSingleNoteDynamicsFromTemplate();
    }
}

bool TRead::readProperties(Instrument* item, XmlReader& e, ReadContext& ctx, Part* part, bool* customDrumset)
{
    PartAudioSettingsCompat partAudioSetting;
    InstrumentTrackId trackId;
    if (part && part->score()) {
        trackId = { part->score()->parts().size() + 1, item->id() };//part is not assigned to score, _id field is not correct
    }
    partAudioSetting.instrumentId = trackId;

    const AsciiStringView tag(e.name());
    if (tag == "soundId") {
        item->setSoundId(e.readText());
    } else if (tag == "longName") {
        item->setLongName(readLegacyStaffName(e)); // Old implementation
    } else if (tag == "shortName") {
        item->setShortName(readLegacyStaffName(e)); // Old implementation
    } else if (tag == "InstrumentLabel") {
        readInstrumentLabel(item->instrumentLabel(), e); // New implementation
    } else if (tag == "trackName") {
        item->setTrackName(e.readText());
    } else if (tag == "minPitchA") {
        item->setMinPitchA(e.readInt());
    } else if (tag == "minPitchP") {
        item->setMinPitchP(e.readInt());
    } else if (tag == "maxPitchA") {
        item->setMaxPitchA(e.readInt());
    } else if (tag == "maxPitchP") {
        item->setMaxPitchP(e.readInt());
    } else if (tag == "transposeChromatic") {
        Interval transpose = item->transpose();
        transpose.chromatic = e.readInt();
        item->setTranspose(transpose);
    } else if (tag == "transposeDiatonic") {
        Interval transpose = item->transpose();
        transpose.diatonic = e.readInt();
        item->setTranspose(transpose);
    } else if (tag == "instrumentId") {
        item->setMusicXmlId(e.readText());
    } else if (tag == "useDrumset") {
        item->setUseDrumset(e.readInt());
        if (item->useDrumset()) {
            item->setDrumset(new Drumset(*smDrumset));
        }
    } else if (tag == "Drum") {
        // if we see one of this tags, a custom drumset will be created
        if (!item->drumset()) {
            item->setDrumset(new Drumset(*smDrumset));
        }
        if (!(*customDrumset)) {
            const_cast<Drumset*>(item->drumset())->clear();
            *customDrumset = true;
        }
        const_cast<Drumset*>(item->drumset())->loadDrum(e);
    } else if (tag == "percussionPanelColumns") {
        // if we see one of these tags, a custom drumset will be created
        if (!item->drumset()) {
            item->setDrumset(new Drumset(*smDrumset));
        }
        if (!(*customDrumset)) {
            const_cast<Drumset*>(item->drumset())->clear();
            *customDrumset = true;
        }
        item->drumset()->setPercussionPanelColumns(e.readInt());
    }
    // support tag "Tablature" for a while for compatibility with existent 2.0 scores
    else if (tag == "Tablature" || tag == "StringData") {
        StringData sd;
        read(&sd, e);
        item->setStringData(sd);
    } else if (tag == "MidiAction") {
        NamedEventList a;
        read(&a, e);
        item->addMidiAction(a);
    } else if (tag == "Articulation") {
        MidiArticulation a;
        read(&a, e);
        item->addMidiArticulation(a);
    } else if (tag == "Channel" || tag == "channel") {
        InstrChannel* a = new InstrChannel;
        read(a, e, ctx, part, trackId);
        item->appendChannel(a);
    } else if (tag == "clef") {           // sets both transposing and concert clef
        int idx = e.intAttribute("staff", 1) - 1;
        ClefType ct = TConv::fromXml(e.readAsciiText(), ClefType::G);
        item->setClefType(idx, ClefTypeList(ct, ct));
    } else if (tag == "concertClef") {
        int idx = e.intAttribute("staff", 1) - 1;
        item->setClefType(idx, ClefTypeList(TConv::fromXml(e.readAsciiText(), ClefType::G), item->clefType(idx).transposingClef));
    } else if (tag == "transposingClef") {
        int idx = e.intAttribute("staff", 1) - 1;
        item->setClefType(idx, ClefTypeList(item->clefType(idx).concertClef, TConv::fromXml(e.readAsciiText(), ClefType::G)));
    } else if (tag == "glissandoStyle") {
        item->setGlissandoStyle(TConv::fromXml(e.readAsciiText(), GlissandoStyle::CHROMATIC));
    } else {
        return false;
    }

    return true;
}

void TRead::read(InstrChannel* item, XmlReader& e, ReadContext& ctx, Part* part, const InstrumentTrackId& instrId)
{
    item->setNotifyAboutChangedEnabled(false);

    // synti = 0;
    item->setName(e.attribute("name"));
    if (item->name() == "") {
        item->setName(String::fromUtf8(InstrChannel::DEFAULT_NAME));
    }

    int midiPort = -1;
    int midiChannel = -1;
    PartAudioSettingsCompat partAudioSetting;
    partAudioSetting.instrumentId = instrId;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "program") {
            item->setProgram(e.intAttribute("value", -1));
            if (item->program() == -1) {
                item->setProgram(e.readInt());
            } else {
                e.readNext();
            }
        } else if (tag == "controller") {
            int value = e.intAttribute("value", 0);
            int ctrl  = e.intAttribute("ctrl", 0);
            switch (ctrl) {
            case CTRL_HBANK:
                item->setBank((value << 7) + (item->bank() & 0x7f));
                item->setUserBankController(true);
                break;
            case CTRL_LBANK:
                item->setBank((item->bank() & ~0x7f) + (value & 0x7f));
                item->setUserBankController(true);
                break;
            case CTRL_VOLUME:
                item->setVolume(value);
                break;
            case CTRL_PANPOT:
                item->setPan(value);
                break;
            case CTRL_CHORUS_SEND:
                item->setChorus(value);
                break;
            case CTRL_REVERB_SEND:
                item->setReverb(value);
                break;
            default:
            {
                Event ev(ME_CONTROLLER);
                ev.setOntime(-1);
                ev.setChannel(0);
                ev.setDataA(ctrl);
                ev.setDataB(value);
                item->addToInit(ev);
            }
            break;
            }
            e.readNext();
        } else if (tag == "Articulation") {
            MidiArticulation a;
            read(&a, e);
            item->articulation.push_back(a);
        } else if (tag == "MidiAction") {
            NamedEventList a;
            read(&a, e);
            item->midiActions.push_back(a);
        } else if (tag == "synti") {
            item->setSynti(e.readText());
        } else if (tag == "color") {
            item->setColor(e.readInt());
        } else if (tag == "mute") {
            partAudioSetting.mute = e.readInt();
        } else if (tag == "solo") {
            partAudioSetting.solo = e.readInt();
        } else if (tag == "midiPort") {
            midiPort = e.readInt();
        } else if (tag == "midiChannel") {
            midiChannel = e.readInt();
        } else {
            e.unknown();
        }
    }

    item->setMustUpdateInit(true);

    ctx.addPartAudioSettingCompat(partAudioSetting);

    item->setNotifyAboutChangedEnabled(true);

    if ((midiPort != -1 || midiChannel != -1) && part && part->score()->isMaster()) {
        part->masterScore()->addMidiMapping(item, part, midiPort, midiChannel);
    }
}

void TRead::read(MidiArticulation* item, XmlReader& e)
{
    item->name = e.attribute("name");
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "velocity") {
            String text(e.readText());
            if (text.endsWith(u"%")) {
                text = text.left(text.size() - 1);
            }
            item->velocity = text.toInt();
        } else if (tag == "gateTime") {
            String text(e.readText());
            if (text.endsWith(u"%")) {
                text = text.left(text.size() - 1);
            }
            item->gateTime = text.toInt();
        } else if (tag == "descr") {
            item->descr = e.readText();
        } else {
            e.unknown();
        }
    }
}

void TRead::read(NamedEventList* item, XmlReader& e)
{
    item->name = e.attribute("name");
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "program") {
            MidiCoreEvent ev(ME_CONTROLLER, 0, CTRL_PROGRAM, e.intAttribute("value", 0));
            item->events.push_back(ev);
            e.skipCurrentElement();
        } else if (tag == "controller") {
            MidiCoreEvent ev;
            ev.setType(ME_CONTROLLER);
            ev.setDataA(e.intAttribute("ctrl", 0));
            ev.setDataB(e.intAttribute("value", 0));
            item->events.push_back(ev);
            e.skipCurrentElement();
        } else if (tag == "descr") {
            item->descr = e.readText();
        } else {
            e.unknown();
        }
    }
}

void TRead::read(InstrumentChange* c, XmlReader& e, ReadContext& ctx)
{
    Instrument inst;
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "Instrument") {
            read(&inst, e, ctx, c->part());
        } else if (tag == "init") {
            c->setInit(e.readBool());
        } else if (!readProperties(toTextBase(c), e, ctx)) {
            e.unknown();
        }
    }

    c->setInstrument(inst);
}

void TRead::read(KeyList* item, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (e.name() == "key") {
            Key k;
            int tick = e.intAttribute("tick", 0);
            if (e.hasAttribute("custom")) {
                k = Key::C;              // ke.setCustomType(e.intAttribute("custom"));
            } else {
                k = Key(e.intAttribute("idx"));
            }
            KeySigEvent ke;
            ke.setConcertKey(k);
            (*item)[ctx.fileDivision(tick)] = ke;
            e.readNext();
        } else {
            e.unknown();
        }
    }
}

void TRead::read(KeySig* s, XmlReader& e, ReadContext& ctx)
{
    KeySigEvent sig;
    int subtype = 0;
    Part* p = s->part();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "CustDef") {
            CustDef cd;
            while (e.readNextStartElement()) {
                const AsciiStringView t(e.name());
                if (t == "sym") {
                    AsciiStringView val(e.readAsciiText());
                    bool valid;
                    SymId id = SymId(val.toInt(&valid));
                    if (!valid) {
                        id = SymNames::symIdByName(val);
                    }
                    cd.sym = id;
                } else if (t == "def") {
                    cd.degree = e.intAttribute("degree", 0);
                    cd.octAlt = e.intAttribute("octAlt", 0);
                    cd.xAlt = Spatium(e.doubleAttribute("xAlt", 0.0));
                    e.readNext();
                } else if (t == "pos") { // for older files
                    Spatium prevx = 0_sp;
                    Spatium accidentalGap = ctx.score()->style().styleS(Sid::keysigAccidentalDistance);
                    double _spatium = s->spatium();
                    // count default x position
                    for (CustDef& cd2 : sig.customKeyDefs()) {
                        prevx += Spatium::fromAbsolute(s->symWidth(cd2.sym), _spatium) + accidentalGap + cd2.xAlt;
                    }
                    bool flat = std::string(SymNames::nameForSymId(cd.sym).ascii()).find("Flat") != std::string::npos;
                    // if x not there, use default step
                    cd.xAlt = Spatium(e.doubleAttribute("x", prevx.val())) - prevx;
                    // if y not there, use middle line
                    int line = static_cast<int>(e.doubleAttribute("y", 2) * 2);
                    cd.degree = (3 - line) % 7;
                    cd.degree += (cd.degree < 0) ? 7 : 0;
                    line += flat ? -1 : 1; // top point in treble for # is -1 (gis), and for b is 1 (es)
                    cd.octAlt = static_cast<int>((line - (line >= 0 ? 0 : 6)) / 7);
                    e.readNext();
                } else {
                    e.unknown();
                }
            }
            sig.customKeyDefs().push_back(cd);
        } else if (TRead::readProperty(s, tag, e, ctx, Pid::SHOW_COURTESY)) {
        } else if (tag == "concertKey") {
            sig.setConcertKey(Key(e.readInt()));
        } else if (tag == "actualKey") {
            sig.setKey(Key(e.readInt()));
        } else if (tag == "custom") {
            e.readInt();
            sig.setCustom(true);
        } else if (tag == "mode") {
            sig.setMode(TConv::fromXml(e.readAsciiText(), KeyMode::UNKNOWN));
        } else if (tag == "jianpuNumbering") {
            sig.setJianpuNumbering(TConv::fromXml(e.readAsciiText(), JianpuNumbering::FOLLOW_SCORE_KEY));
        } else if (tag == "jianpuTonicKey") {
            sig.setJianpuTonicKey(TConv::fromXml(e.readAsciiText(), Key::C));
        } else if (tag == "jianpuTonicMode") {
            sig.setJianpuTonicMode(TConv::fromXml(e.readAsciiText(), KeyMode::MAJOR));
        } else if (tag == "subtype") {
            subtype = e.readInt();
        } else if (tag == "forInstrumentChange") {
            sig.setForInstrumentChange(e.readBool());
        } else if (TRead::readProperty(s, tag, e, ctx, Pid::IS_COURTESY)) {
        } else if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
    // for backward compatibility
    if (!sig.isValid()) {
        sig.initFromSubtype(subtype);
    }
    if (sig.custom() && sig.customKeyDefs().empty()) {
        sig.setMode(KeyMode::NONE);
    }
    // if there are more than 6 accidentals in transposing key, it cannot be PreferSharpFlat::AUTO
    if (p && !s->concertPitch() && (sig.key() > 6 || sig.key() < -6)
        && p->preferSharpFlat() == PreferSharpFlat::AUTO && !p->instrument(s->tick())->transpose().isZero()) {
        p->setPreferSharpFlat(PreferSharpFlat::NONE);
    }

    s->setKeySigEvent(sig);
}

void TRead::read(LaissezVib* lv, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (TRead::readProperty(lv, tag, xml, ctx, Pid::TIE_PLACEMENT)) {
        } else if (TRead::readProperty(lv, tag, xml, ctx, Pid::MIN_LENGTH)) {
        } else if (!readProperties(toSlurTie(lv), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(StaffState* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            s->setStaffStateType(StaffStateType(e.readInt()));
        } else if (tag == "Instrument") {
            Instrument i;
            read(&i, e, ctx, nullptr);
            s->setInstrument(std::move(i));
        } else if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(FiguredBass* b, XmlReader& e, ReadContext& ctx)
{
    String normalizedText;
    int idx = 0;
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "ticks") {
            b->setTicks(e.readFraction());
        } else if (tag == "onNote") {
            b->setOnNote(e.readInt() != 0l);
        } else if (tag == "FiguredBassItem") {
            FiguredBassItem* pItem = b->createItem(idx++);
            pItem->setTrack(b->track());
            pItem->setOwnershipParent(b);
            TRead::read(pItem, e, ctx);
            b->appendItem(pItem);
            // add item normalized text
            if (!normalizedText.isEmpty()) {
                normalizedText.append('\n');
            }
            normalizedText.append(pItem->normalizedText());
        }
//            else if (tag == "style")
//                  setStyledPropertyListIdx(e.readElementText());
        else if (!readProperties(toTextBase(b), e, ctx)) {
            e.unknown();
        }
    }
    // if items could be parsed set normalized text
    if (b->items().size() > 0) {
        b->setXmlText(normalizedText);          // this is the text to show while editing
    }
}

void TRead::read(FiguredBassItem* i, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (tag == "brackets") {
            i->setParenth1((FiguredBassItem::Parenthesis)e.intAttribute("b0"));
            i->setParenth2((FiguredBassItem::Parenthesis)e.intAttribute("b1"));
            i->setParenth3((FiguredBassItem::Parenthesis)e.intAttribute("b2"));
            i->setParenth4((FiguredBassItem::Parenthesis)e.intAttribute("b3"));
            i->setParenth5((FiguredBassItem::Parenthesis)e.intAttribute("b4"));
            e.readNext();
        } else if (tag == "prefix") {
            i->setPrefix((FiguredBassItem::Modifier)(e.readInt()));
        } else if (tag == "digit") {
            i->setDigit(e.readInt());
        } else if (tag == "suffix") {
            i->setSuffix((FiguredBassItem::Modifier)(e.readInt()));
        } else if (tag == "continuationLine") {
            i->setContLine((FiguredBassItem::ContLine)(e.readInt()));
        } else if (!readItemProperties(i, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Excerpt* item, XmlReader& e, ReadContext&)
{
    const std::vector<Part*>& pl = item->masterScore()->parts();
    std::vector<Part*> parts;
    while (e.readNextStartElement()) {
        const AsciiStringView tag = e.name();
        if (tag == "name" || tag == "title") {
            item->setName(e.readText().trimmed(), /*saveAndNotify=*/ false);
        } else if (tag == "part") {
            size_t partIdx = static_cast<size_t>(e.readInt());
            if (partIdx >= pl.size()) {
                LOGD("Excerpt::read: bad part index");
            } else {
                parts.push_back(pl.at(partIdx));
            }
        }
    }
    item->setParts(parts);
}

void TRead::read(Fermata* f, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(f, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Fermata* f, XmlReader& xml, ReadContext& ctx)
{
    const AsciiStringView tag(xml.name());

    if (readProperty(f, tag, xml, ctx, Pid::FERMATA_TYPE)) {
    } else if (tag == "play") {
        f->setPlay(xml.readBool());
    } else if (tag == "timeStretch") {
        f->setTimeStretch(xml.readDouble());
    } else if (tag == "offset") {
        readItemProperties(f, xml, ctx);
    } else if (readItemProperties(f, xml, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(Image* img, XmlReader& e, ReadContext& ctx)
{
    bool loaded = false;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "autoScale") {
            TRead::readProperty(img, e, ctx, Pid::AUTOSCALE);
        } else if (tag == "size") {
            TRead::readProperty(img, e, ctx, Pid::SIZE);
        } else if (tag == "lockAspectRatio") {
            TRead::readProperty(img, e, ctx, Pid::LOCK_ASPECT_RATIO);
        } else if (tag == "sizeIsSpatium") {
            // setting this using the property Pid::SIZE_IS_SPATIUM breaks, because the
            // property setter attempts to maintain a constant size. If we're reading, we
            // don't want to do that, because the stored size will be in:
            //    absolute if size isn't spatium
            //    sp if size is spatium
            img->setSizeIsSpatium(e.readBool());
        } else if (tag == "path") {
            loaded = img->loadFromStore(e.readText().toStdString());
        } else if (tag == "linkPath") {
            if (img->configuration()->allowReadingImagesFromOutsideMscz() && !loaded) {
                loaded = img->loadFromFile(e.readText());
            } else {
                e.skipCurrentElement();
            }
        } else if (!TRead::readProperties(img, e, ctx)) {
            e.unknown();
        }
    }

    compat::CompatUtils::convertPre470ImageSize(img);
}

void TRead::read(Tuplet* t, XmlReader& e, ReadContext& ctx)
{
    Text* number = nullptr;
    Fraction ratio;
    TDuration baseLen;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (TRead::readStyledProperty(t, tag, e, ctx)) {
        } else if (tag == "bold") { //important that these properties are read after number is created
            bool val = e.readInt();
            if (number) {
                number->setBold(val);
            }
            if (t->isStyled(Pid::FONT_STYLE)) {
                t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
            }
        } else if (tag == "italic") {
            bool val = e.readInt();
            if (number) {
                number->setItalic(val);
            }
            if (t->isStyled(Pid::FONT_STYLE)) {
                t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
            }
        } else if (tag == "underline") {
            bool val = e.readInt();
            if (number) {
                number->setUnderline(val);
            }
            if (t->isStyled(Pid::FONT_STYLE)) {
                t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
            }
        } else if (tag == "strike") {
            bool val = e.readInt();
            if (number) {
                number->setStrike(val);
            }
            if (t->isStyled(Pid::FONT_STYLE)) {
                t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
            }
        } else if (tag == "normalNotes") {
            ratio.setDenominator(e.readInt());
        } else if (tag == "actualNotes") {
            ratio.setNumerator(e.readInt());
        } else if (tag == "p1") {
            t->setUserPoint1(e.readPoint() * t->style().spatium());
        } else if (tag == "p2") {
            t->setUserPoint2(e.readPoint() * t->style().spatium());
        } else if (tag == "baseNote") {
            baseLen = TDuration(TConv::fromXml(e.readAsciiText(), DurationType::V_INVALID));
        } else if (tag == "baseDots") {
            baseLen.setDots(e.readInt());
        } else if (tag == "Number") {
            number = Factory::createText(t, TextStyleType::TUPLET);
            number->setComposition(true);
            Tuplet::resetNumberProperty(number);
            TRead::read(number, e, ctx);
            number->setVisible(t->visible());         //?? override saved property
            number->setColor(t->color());
            number->setTrack(t->track());
            // move property flags from _number back to tuplet
            for (auto p : { Pid::FONT_FACE, Pid::FONT_SIZE, Pid::FONT_STYLE, Pid::ALIGN, Pid::POSITION }) {
                t->setPropertyFlags(p, number->propertyFlags(p));
            }
        } else if (!readItemProperties(t, e, ctx)) {
            e.unknown();
        }
    }

    t->setNumber(number);
    t->setBaseLen(baseLen);
    t->setRatio(ratio);

    Fraction f =  t->baseLen().fraction() * t->ratio().denominator();
    t->setTicks(f.reduced());
}

void TRead::read(Beam* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "StemDirection") {
            TRead::readProperty(b, e, ctx, Pid::STEM_DIRECTION);
        } else if (TRead::readStyledProperty(b, tag, e, ctx)) {
        } else if (tag == "growLeft") {
            b->setGrowLeft(e.readDouble());
        } else if (tag == "growRight") {
            b->setGrowRight(e.readDouble());
        } else if (tag == "Fragment") {
            BeamFragment* f = new BeamFragment;
            int idx = b->directionIdx();
            b->setUserModified(true);
            double _spatium = b->spatium();
            while (e.readNextStartElement()) {
                const AsciiStringView tag1(e.name());
                if (tag1 == "y1") {
                    f->py1[idx] = e.readDouble() * _spatium;
                } else if (tag1 == "y2") {
                    f->py2[idx] = e.readDouble() * _spatium;
                } else {
                    e.unknown();
                }
            }
            b->addBeamFragment(f);
        } else if (tag == "l1" || tag == "l2") {      // ignore
            e.skipCurrentElement();
        } else if (readProperty(b, tag, e, ctx, Pid::BEAM_CROSS_STAFF_MOVE)) {
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Ambitus* a, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(a, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Ambitus* a, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "head") {
        TRead::readProperty(a, e, ctx, Pid::HEAD_GROUP);
    } else if (tag == "headType") {
        TRead::readProperty(a, e, ctx, Pid::HEAD_TYPE);
    } else if (tag == "mirror") {
        TRead::readProperty(a, e, ctx, Pid::MIRROR_HEAD);
    } else if (tag == "hasLine") {
        a->setHasLine(e.readInt());
    } else if (tag == "lineWidth") {
        TRead::readProperty(a, e, ctx, Pid::LINE_WIDTH);
    } else if (tag == "topPitch") {
        a->setTopPitch(e.readInt(), false);
    } else if (tag == "bottomPitch") {
        a->setBottomPitch(e.readInt(), false);
    } else if (tag == "topTpc") {
        a->setTopTpc(e.readInt(), false);
    } else if (tag == "bottomTpc") {
        a->setBottomTpc(e.readInt(), false);
    } else if (tag == "topAccidental") {
        while (e.readNextStartElement()) {
            if (e.name() == "Accidental") {
                TRead::read(a->topAccidental(), e, ctx);
            } else {
                e.skipCurrentElement();
            }
        }
    } else if (tag == "bottomAccidental") {
        while (e.readNextStartElement()) {
            if (e.name() == "Accidental") {
                TRead::read(a->bottomAccidental(), e, ctx);
            } else {
                e.skipCurrentElement();
            }
        }
    } else if (readItemProperties(a, e, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(Accidental* a, XmlReader& e, ReadContext& ctx)
{
    int legacyBracket = 0;
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "bracket") {
            legacyBracket = e.readInt();
        } else if (tag == "subtype") {
            a->setSubtype(e.readAsciiText());
        } else if (tag == "role") {
            a->setRole(TConv::fromXml(e.readAsciiText(), AccidentalRole::AUTO));
        } else if (tag == "small") {
            a->setSmall(e.readInt());
        } else if (readProperty(a, tag, e, ctx, Pid::ACCIDENTAL_STACKING_ORDER_OFFSET)) {
        } else if (readItemProperties(a, e, ctx)) {
        } else {
            e.unknown();
        }
    }

    // Legacy read-compat: convert <bracket>1/2 (PARENTHESIS/BRACKET) to universal parentheses; ignore BRACE (3)
    if ((legacyBracket == 1 || legacyBracket == 2) && !a->leftParen() && !a->rightParen()) {
        const ParenthesisStyle style = (legacyBracket == 2) ? ParenthesisStyle::BRACKET : ParenthesisStyle::PARENTHESIS;
        const ParenthesisStyle styledDefault = ctx.style().styleV(Sid::parenthesisStyleAccidentals).value<ParenthesisStyle>();
        auto configureParen = [a, style, styledDefault](Parenthesis* p, DirectionH dir) {
            p->setDirection(dir);
            p->setTrack(a->track());
            p->setParenthesisStyle(style);
            if (style != styledDefault) {
                p->setPropertyFlags(Pid::PARENTHESIS_STYLE, PropertyFlags::UNSTYLED);
            }
        };

        if (a->ownershipParent() && a->ownershipParent()->isNote()) {
            Measure* owner = a->findMeasure();
            Parenthesis* leftParen = Factory::createParenthesis(owner ? static_cast<DummyParentOr<EngravingItem> >(owner) : ctx.dummy());
            Parenthesis* rightParen = Factory::createParenthesis(owner ? static_cast<DummyParentOr<EngravingItem> >(owner) : ctx.dummy());
            configureParen(leftParen, DirectionH::LEFT);
            configureParen(rightParen, DirectionH::RIGHT);
            ctx.addPendingParenGroup(owner, leftParen, rightParen, {}, { a });
        } else {
            Parenthesis* leftParen = Factory::createParenthesis(a);
            Parenthesis* rightParen = Factory::createParenthesis(a);
            configureParen(leftParen, DirectionH::LEFT);
            configureParen(rightParen, DirectionH::RIGHT);
            a->add(leftParen);
            a->add(rightParen);
            leftParen->styleChanged();
            rightParen->styleChanged();
        }
    }
}

void TRead::read(Marker* m, XmlReader& e, ReadContext& ctx)
{
    /// This property was written in the wrong order from 4.6.0-4.6.2
    /// It was written before the text style and was reset on initialising the text style
    std::optional<double> symbolSize;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "label") {
            AsciiStringView s(e.readAsciiText());
            m->setLabel(String::fromAscii(s.ascii()));
        } else if (readProperty(m, tag, e, ctx, Pid::MARKER_TYPE)) {
        } else if (readProperty(m, tag, e, ctx, Pid::MARKER_CENTER_ON_SYMBOL)) {
        } else if (tag == "musicSymbolSize") {
            symbolSize = e.readDouble();
        } else if (!readProperties(toTextBase(m), e, ctx)) {
            e.unknown();
        }
    }

    if (symbolSize.has_value()) {
        m->setProperty(Pid::MUSIC_SYMBOL_SIZE, symbolSize.value());
        if (m->isStyled(Pid::MUSIC_SYMBOL_SIZE)) {
            m->setPropertyFlags(Pid::MUSIC_SYMBOL_SIZE, PropertyFlags::UNSTYLED);
        }
    }
}

void TRead::read(Jump* j, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "jumpTo") {
            j->setJumpTo(e.readText());
        } else if (tag == "playUntil") {
            j->setPlayUntil(e.readText());
        } else if (tag == "continueAt") {
            j->setContinueAt(e.readText());
        } else if (tag == "playRepeats") {
            j->setPlayRepeats(e.readBool());
        } else if (!readProperties(toTextBase(j), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(MeasureNumber* n, XmlReader& xml, ReadContext& ctx)
{
    read(static_cast<MeasureNumberBase*>(n), xml, ctx);
}

void TRead::read(MeasureNumberBase* b, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(b, xml, ctx)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(MeasureNumberBase* n, XmlReader& xml, ReadContext& ctx)
{
    if (TRead::readProperty(n, xml.name(), xml, ctx, Pid::HPLACEMENT)) {
        return true;
    } else {
        return readProperties(toTextBase(n), xml, ctx);
    }
}

void TRead::read(MMRestRange* r, XmlReader& xml, ReadContext& ctx)
{
    read(static_cast<MeasureNumberBase*>(r), xml, ctx);
}

void TRead::read(SystemDivider* d, XmlReader& e, ReadContext& ctx)
{
    SystemDividerType type = e.attribute("type") == "left" ? SystemDividerType::LEFT : SystemDividerType::RIGHT;
    d->setDividerType(type);
    TRead::read(static_cast<Symbol*>(d), e, ctx);
}

void TRead::read(ActionIcon* i, XmlReader& e, ReadContext&)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "action") {
            i->setActionType(TConv::fromXml(e.readAsciiText(), ActionIconType::UNDEFINED));
        } else {
            e.unknown();
        }
    }
}

void TRead::read(Arpeggio* a, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            a->setArpeggioType(TConv::fromXml(e.readAsciiText(), ArpeggioType::NORMAL));
        } else if (!readProperties(a, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Arpeggio* a, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "userLen1") {
        a->setUserLen1(e.readDouble() * a->spatium());
    } else if (tag == "userLen2") {
        a->setUserLen2(e.readDouble() * a->spatium());
    } else if (tag == "span") {
        a->setSpan(e.readInt());
    } else if (tag == "play") {
        a->setPlayArpeggio(e.readBool());
    } else if (tag == "timeStretch") {
        a->setStretch(e.readDouble());
    } else if (!readItemProperties(a, e, ctx)) {
        return false;
    }

    return true;
}

void TRead::read(ChordBracket* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (readProperty(b, tag, e, ctx, Pid::BRACKET_HOOK_LEN)) {
        } else if (readProperty(b, tag, e, ctx, Pid::BRACKET_HOOK_POS)) {
        } else if (readProperty(b, tag, e, ctx, Pid::BRACKET_RIGHT_SIDE)) {
        } else if (!readProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Ornament* o, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(o, xml, ctx)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(Ornament* o, XmlReader& xml, ReadContext& ctx)
{
    const AsciiStringView tag(xml.name());
    if (readProperty(o, tag, xml, ctx, Pid::INTERVAL_ABOVE)) {
    } else if (readProperty(o, tag, xml, ctx, Pid::INTERVAL_BELOW)) {
    } else if (readProperty(o, tag, xml, ctx, Pid::ORNAMENT_SHOW_ACCIDENTAL)) {
    } else if (readProperty(o, tag, xml, ctx, Pid::ORNAMENT_SHOW_CUE_NOTE)) {
    } else if (readProperty(o, tag, xml, ctx, Pid::START_ON_UPPER_NOTE)) {
    } else if (readProperties(toArticulation(o), xml, ctx)) {
    } else if (tag == "Accidental") {
        Accidental* accidental = Factory::createAccidental(o);
        TRead::read(accidental, xml, ctx);
        accidental->setTrack(ctx.track());
        accidental->placement() == PlacementV::ABOVE ? o->setAccidentalAbove(accidental) : o->setAccidentalBelow(accidental);
    } else if (tag == "Chord") {
        Chord* chord = Factory::createChord(ctx.score()->dummy());
        TRead::read(chord, xml, ctx);
        chord->setTrack(ctx.track());
        chord->setIsTrillCueNote(true);
        o->setCueNoteChord(chord);
        o->setNoteAbove(chord->notes().front());
        for (Note* note : chord->notes()) {
            compat::CompatUtils::doMigrateNoteParens(note);
        }
    } else {
        return false;
    }
    return true;
}

void TRead::read(Articulation* a, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(a, xml, ctx)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(Articulation* a, XmlReader& xml, ReadContext& ctx)
{
    const AsciiStringView tag(xml.name());

    if (tag == "subtype") {
        AsciiStringView s = xml.readAsciiText();
        ArticulationTextType textType = TConv::fromXml(s, ArticulationTextType::NO_TEXT);
        if (textType != ArticulationTextType::NO_TEXT) {
            a->setTextType(textType);
        } else {
            a->setSymId(SymNames::symIdByName(s));
        }
    } else if (tag == "channel") {
        a->setChannelName(xml.attribute("name"));
        xml.readNext();
    } else if (tag == "anchor") {
        TRead::readProperty(a, tag, xml, ctx, Pid::ARTICULATION_ANCHOR);
    } else if (tag == "direction") {
        TRead::readProperty(a, xml, ctx, Pid::DIRECTION);
    } else if (tag == "ornamentStyle") {
        TRead::readProperty(a, xml, ctx, Pid::ORNAMENT_STYLE);
    } else if (tag == "play") {
        a->setPlayArticulation(xml.readBool());
    } else if (tag == "offset") {
        readItemProperties(a, xml, ctx);
    } else if (readItemProperties(a, xml, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(Tapping* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        AsciiStringView tag = xml.name();
        if (tag == "hand") {
            t->setHand(TConv::fromXml(xml.readAsciiText(), TappingHand::INVALID));
        } else if (tag == TConv::toXml(ElementType::TAPPING_HALF_SLUR)) {
            TappingHalfSlur* tappingHalfSlur = new TappingHalfSlur(t);
            read(tappingHalfSlur, xml, ctx);
            if (tappingHalfSlur->isHalfSlurAbove()) {
                t->setHalfSlurAbove(tappingHalfSlur);
            } else {
                t->setHalfSlurBelow(tappingHalfSlur);
            }
        } else if (!readProperties(toArticulation(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(TappingHalfSlur* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (xml.name() == "isHalfSlurAbove") {
            t->setIsHalfSlurAbove(xml.readBool());
        } else if (!readProperties(toSlur(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(BagpipeEmbellishment* b, XmlReader& e, ReadContext&)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            b->setEmbelType(TConv::fromXml(e.readAsciiText(), EmbellishmentType(0)));
        } else {
            e.unknown();
        }
    }
}

void TRead::read(BarLine* b, XmlReader& e, ReadContext& ctx)
{
    // initialize span properties with staff values
    b->resetProperty(Pid::BARLINE_SPAN);
    b->resetProperty(Pid::BARLINE_SPAN_FROM);
    b->resetProperty(Pid::BARLINE_SPAN_TO);

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            b->setBarLineType(TConv::fromXml(e.readAsciiText(), BarLineType::NORMAL));
        } else if (tag == "span") {
            b->setSpanStaff(e.readBool());
        } else if (tag == "spanFromOffset") {
            b->setSpanFrom(e.readInt());
        } else if (tag == "spanToOffset") {
            b->setSpanTo(e.readInt());
        } else if (tag == "Articulation") {
            Articulation* a = Factory::createArticulation(b->score()->dummy());
            TRead::read(a, e, ctx);
            b->add(a);
        } else if (tag == "Symbol") {
            Symbol* s = Factory::createSymbol(b);
            s->setTrack(b->track());
            TRead::read(s, e, ctx);
            b->add(s);
        } else if (tag == "Image") {
            if (MScore::noImages) {
                e.skipCurrentElement();
            } else {
                Image* image = Factory::createImage(b);
                image->setTrack(b->track());
                TRead::read(image, e, ctx);
                b->add(image);
            }
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Bend* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (TRead::readStyledProperty(b, tag, e, ctx)) {
        } else if (tag == "point") {
            PitchValue pv;
            pv.time    = e.intAttribute("time");
            pv.pitch   = e.intAttribute("pitch");
            pv.vibrato = e.intAttribute("vibrato");
            b->addPoint(pv);
            e.readNext();
        } else if (tag == "play") {
            b->setPlayBend(e.readBool());
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Box* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(HBox* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(HBox* b, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (readProperty(b, tag, e, ctx, Pid::CREATE_SYSTEM_HEADER)) {
    } else if (readProperties(static_cast<Box*>(b), e, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(VBox* b, XmlReader& xml, ReadContext& ctx)
{
    TRead::read(static_cast<Box*>(b), xml, ctx);
}

void TRead::read(FBox* b, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_TEXT_SCALE)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_DIAGRAM_SCALE)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_COLUMN_GAP)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_ROW_GAP)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_CHORDS_PER_ROW)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::FRET_FRAME_H_ALIGN)) {
        } else if (TRead::readProperties(static_cast<Box*>(b), xml, ctx)) {
        } else {
            xml.unknown();
        }
    }
}

void TRead::read(TBox* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "Text") {
            TRead::read(b->text(), e, ctx);
        } else if (TRead::readProperties(static_cast<Box*>(b), e, ctx)) {
        } else {
            e.unknown();
        }
    }
}

bool TRead::readBoxProperties(Box* b, XmlReader& e, ReadContext& ctx)
{
    if (b->isHBox()) {
        return readProperties(dynamic_cast<HBox*>(b), e, ctx);
    }
    return readProperties(b, e, ctx);
}

bool TRead::readProperties(Box* b, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "height") {
        b->setBoxHeight(Spatium(e.readDouble()));
    } else if (tag == "width") {
        b->setBoxWidth(Spatium(e.readDouble()));
    } else if (tag == "topGap") {
        b->setTopGap(Spatium(e.readDouble()));
        b->setPropertyFlags(Pid::TOP_GAP, PropertyFlags::UNSTYLED);
    } else if (tag == "bottomGap") {
        b->setBottomGap(Spatium(e.readDouble()));
        b->setPropertyFlags(Pid::BOTTOM_GAP, PropertyFlags::UNSTYLED);
    } else if (tag == "leftMargin") {
        b->setLeftMargin(e.readDouble());
    } else if (tag == "rightMargin") {
        b->setRightMargin(e.readDouble());
    } else if (tag == "topMargin") {
        b->setTopMargin(e.readDouble());
    } else if (tag == "bottomMargin") {
        b->setBottomMargin(e.readDouble());
    } else if (tag == "boxAutoSize") {
        b->setAutoSizeEnabled(e.readBool());
    } else if (tag == "Text") {
        Text* t;
        if (b->isTBox()) {
            t = toTBox(b)->text();
            TRead::read(t, e, ctx);
        } else {
            t = Factory::createText(b);
            TRead::read(t, e, ctx);
            if (t->empty()) {
                LOGD("read empty text");
            } else {
                b->add(t);
            }
        }
    } else if (tag == "Symbol") {
        Symbol* s = new Symbol(b);
        TRead::read(s, e, ctx);
        b->add(s);
    } else if (tag == "Image") {
        if (MScore::noImages) {
            e.skipCurrentElement();
        } else {
            Image* image = new Image(b);
            image->setTrack(ctx.track());
            TRead::read(image, e, ctx);
            b->add(image);
        }
    } else if (tag == "FretDiagram") {
        FretDiagram* f = Factory::createFretDiagram(b->score()->dummy());
        TRead::read(f, e, ctx);
        //! TODO Looks like a bug.
        //! The FretDiagram parent must be Segment
        //! there is a method: `Segment* segment() const { return toSegment(parent()); }`,
        //! but when we add it to Box, the parent will be rewritten.
        b->add(f);
    } else if (tag == "HBox") {
        // m_parent is used here (rather than system()) because explicit parent isn't set for this object
        // until it is fully read. m_parent is nonetheless valid and using it here matches MU3 behavior.
        // If we do not set the parent of this new box correctly, it will cause a crash on read()
        // because it needs access to the system it is being added to. (c.r. issue #14643)
        if (b->parent() && b->parent()->isSystem()) {
            HBox* hb = new HBox(b->score());
            TRead::read(hb, e, ctx);
            //! TODO Looks like a bug.
            //! The HBox parent must be System
            //! there is a method: `System* system() const { return (System*)parent(); }`,
            //! but when we add it to Box, the parent will be rewritten.
            b->add(hb);
        }
    } else if (tag == "VBox") {
        if (b->parent() && b->parent()->isSystem()) {
            VBox* vb = new VBox(b->score());
            TRead::read(vb, e, ctx);
            //! TODO Looks like a bug.
            //! The VBox parent must be System
            //! there is a method: `System* system() const { return (System*)parent(); }`,
            //! but when we add it to Box, the parent will be rewritten.
            b->add(vb);
        }
    } else if (TRead::readProperty(b, tag, e, ctx, Pid::PADDING_TO_NOTATION_ABOVE)) {
    } else if (TRead::readProperty(b, tag, e, ctx, Pid::PADDING_TO_NOTATION_BELOW)) {
    } else if (TRead::readProperties(static_cast<MeasureBase*>(b), e, ctx)) {
    } else {
        return false;
    }
    return true;
}

bool TRead::readProperties(MeasureBase* b, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "LayoutBreak") {
        LayoutBreak* lb = Factory::createLayoutBreak(b);
        TRead::read(lb, e, ctx);
        lb->setTrack(0);
        bool doAdd = true;
        switch (lb->layoutBreakType()) {
        case LayoutBreakType::LINE:
            if (b->lineBreak()) {
                doAdd = false;
            }
            break;
        case LayoutBreakType::PAGE:
            if (b->pageBreak()) {
                doAdd = false;
            }
            break;
        case LayoutBreakType::SECTION:
            if (b->sectionBreak()) {
                doAdd = false;
            }
            break;
        case LayoutBreakType::NOBREAK:
            if (b->noBreak()) {
                doAdd = false;
            }
            break;
        }
        if (doAdd) {
            b->add(lb);
            b->cleanupLayoutBreaks(false);
        }
    } else if (tag == "StaffTypeChange") {
        StaffTypeChange* stc = Factory::createStaffTypeChange(b);
        stc->setTrack(ctx.track());
        TRead::read(stc, e, ctx);
        b->add(stc);
    } else if (readItemProperties(b, e, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(BoxLine* b, XmlReader& e, ReadContext& ctx)
{
    b->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (readProperty(b, tag, e, ctx, Pid::BOXLINE_HEIGHT)) {
        } else if (readProperty(b, tag, e, ctx, Pid::CENTER_ON_STAFF)) {
        } else if (!readProperties(static_cast<SLine*>(b), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Bracket* b, XmlReader& e, ReadContext& ctx)
{
    BracketItem* bi = Factory::createBracketItem(b->score()->dummy());
    bi->setBracketType(TConv::fromXml(e.asciiAttribute("type"), BracketType::NORMAL));

    while (e.readNextStartElement()) {
        if (e.name() == "level") {
            bi->setColumn(e.readInt());
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }

    b->setBracketItem(bi);
}

void TRead::read(Breath* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "symbol") {
            b->setSymId(SymNames::symIdByName(e.readAsciiText()));
        } else if (tag == "pause") {
            b->setPause(e.readDouble());
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(BSymbol* sym, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag = e.name();

    if (readItemProperties(sym, e, ctx)) {
        return true;
    } else if (tag == "systemFlag") {
        sym->setSystemFlag(e.readInt());
    } else if (tag == "Symbol") {
        Symbol* s = Factory::createSymbol(sym);
        TRead::read(s, e, ctx);
        sym->add(s);
    } else if (tag == "FSymbol") {
        FSymbol* s = Factory::createFSymbol(sym);
        TRead::read(s, e, ctx);
        sym->add(s);
    } else if (tag == "Image") {
        if (MScore::noImages) {
            e.skipCurrentElement();
        } else {
            Image* image = new Image(sym);
            TRead::read(image, e, ctx);
            sym->add(image);
        }
    } else {
        return false;
    }
    return true;
}

void TRead::read(Symbol* sym, XmlReader& e, ReadContext& ctx)
{
    SymId symId = SymId::noSym;
    String fontName;
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "name") {
            String val(e.readText());
            symId = SymNames::symIdByName(val);
            if (val != "noSym" && symId == SymId::noSym) {
                // if symbol name not found, fall back to user names
                // TODO: does it make sense? user names are probably localized
                symId = SymNames::symIdByUserName(val);
                if (symId == SymId::noSym) {
                    LOGD("unknown symbol <%s>, falling back to no symbol", muPrintable(val));
                    // set a default symbol, or layout() will crash
                    symId = SymId::noSym;
                }
            }
            sym->setSym(symId);
        } else if (tag == "font") {
            readProperty(sym, e, ctx, Pid::SCORE_FONT);
        } else if (readProperty(sym, tag, e, ctx, Pid::SCORE_FONT)) {
        } else if (readProperty(sym, tag, e, ctx, Pid::SYMBOLS_SIZE)) {
        } else if (readProperty(sym, tag, e, ctx, Pid::SYMBOL_ANGLE)) {
        } else if (tag == "Symbol") {
            Symbol* s = new Symbol(sym);
            TRead::read(s, e, ctx);
            sym->add(s);
        } else if (tag == "Image") {
            if (MScore::noImages) {
                e.skipCurrentElement();
            } else {
                Image* image = new Image(sym);
                TRead::read(image, e, ctx);
                sym->add(image);
            }
        } else if (!TRead::readProperties(static_cast<BSymbol*>(sym), e, ctx)) {
            e.unknown();
        }
    }

    sym->setPos(PointF());
}

void TRead::read(SoundFlag* item, XmlReader& xml, ReadContext&)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (tag == "play") {
            item->setPlay(xml.readBool());
        } else if (tag == "presets") {
            item->setSoundPresets(xml.readText().split(u","));
        } else if (tag == "playingTechnique") {
            item->setPlayingTechnique(xml.readText());
        } else if (tag == "applyToAllStaves") {
            item->setApplyToAllStaves(xml.readBool());
        } else {
            xml.unknown();
        }
    }
}

void TRead::read(FSymbol* sym, XmlReader& e, ReadContext& ctx)
{
    Font font = sym->font();
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "font") {
            font.setFamily(e.readText(), Font::Type::Unknown);
        } else if (tag == "fontsize") {
            font.setPointSizeF(e.readDouble());
        } else if (tag == "code") {
            sym->setCode(e.readInt());
        } else if (!TRead::readProperties(static_cast<BSymbol*>(sym), e, ctx)) {
            e.unknown();
        }
    }

    sym->setPos(PointF());
    sym->setFont(font);
}

void TRead::read(Chord* ch, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (TRead::readProperties(ch, e, ctx)) {
        } else {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Chord* ch, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "Note") {
        Note* note = Factory::createNote(ch);
        // the note needs to know the properties of the track it belongs to
        note->setTrack(ch->track());
        TRead::read(note, e, ctx);
        ch->add(note);
    } else if (TRead::readProperties(toChordRest(ch), e, ctx)) {
    } else if (tag == "Stem") {
        Stem* s = Factory::createStem(ch);
        TRead::read(s, e, ctx);
        ch->add(s);
    } else if (tag == "Hook") {
        Hook* hook = new Hook(ch);
        TRead::read(hook, e, ctx);
        ch->setHook(hook);
        ch->add(hook);
    } else if (tag == "appoggiatura") {
        ch->setNoteType(NoteType::APPOGGIATURA);
        e.readNext();
    } else if (tag == "acciaccatura") {
        ch->setNoteType(NoteType::ACCIACCATURA);
        e.readNext();
    } else if (tag == "grace4") {
        ch->setNoteType(NoteType::GRACE4);
        e.readNext();
    } else if (tag == "grace16") {
        ch->setNoteType(NoteType::GRACE16);
        e.readNext();
    } else if (tag == "grace32") {
        ch->setNoteType(NoteType::GRACE32);
        e.readNext();
    } else if (tag == "grace8after") {
        ch->setNoteType(NoteType::GRACE8_AFTER);
        e.readNext();
    } else if (tag == "grace16after") {
        ch->setNoteType(NoteType::GRACE16_AFTER);
        e.readNext();
    } else if (tag == "grace32after") {
        ch->setNoteType(NoteType::GRACE32_AFTER);
        e.readNext();
    } else if (tag == "StemSlash") {
        StemSlash* ss = Factory::createStemSlash(ch);
        TRead::read(ss, e, ctx);
        ch->add(ss);
    } else if (TRead::readProperty(ch, tag, e, ctx, Pid::STEM_DIRECTION)) {
    } else if (tag == "noStem") {
        ch->setNoStem(e.readInt());
    } else if (tag == "showStemSlash") {
        ch->setShowStemSlash(e.readBool());
    } else if (tag == "Arpeggio") {
        Arpeggio* arpeggio = Factory::createArpeggio(ch);
        arpeggio->setTrack(ch->track());
        TRead::read(arpeggio, e, ctx);
        ch->setArpeggio(arpeggio);
    } else if (tag == "ChordBracket") {
        ChordBracket* bracket = Factory::createChordBracket(ch);
        bracket->setTrack(ch->track());
        TRead::read(bracket, e, ctx);
        ch->add(bracket);
    } else if (tag == "Tremolo") { // compat
        compat::TremoloCompat tcompat { ch };
        TRead::read(&tcompat, e, ctx);
        if (tcompat.two) {
            tcompat.two->setOwnershipParent(ch);
            tcompat.two->setDurationType(ch->durationType());
            ch->setTremoloTwoChord(tcompat.two, false);
        } else if (tcompat.single) {
            tcompat.single->setOwnershipParent(ch);
            tcompat.single->setDurationType(ch->durationType());
            ch->setTremoloSingleChord(tcompat.single);
        } else {
            UNREACHABLE;
        }
    } else if (tag == "TremoloSingleChord") {
        TremoloSingleChord* trem = Factory::createTremoloSingleChord(ch);
        trem->setTrack(ch->track());
        TRead::read(trem, e, ctx);
        trem->setDurationType(ch->durationType());
        ch->setTremoloSingleChord(trem);
    } else if (tag == "TremoloTwoChord") {
        TremoloTwoChord* trem = Factory::createTremoloTwoChord(ch);
        trem->setTrack(ch->track());
        TRead::read(trem, e, ctx);
        trem->setDurationType(ch->durationType());
        ch->setTremoloTwoChord(trem, false);
    } else if (tag == "ChordLine") {
        ChordLine* cl = Factory::createChordLine(ch);
        TRead::read(cl, e, ctx);
        ch->add(cl);
    } else if (tag == "combineVoice") {
        readProperty(ch, tag, e, ctx, Pid::COMBINE_VOICE);
    } else if (tag == "NoteParenGroup") {
        readNoteParenGroup(ch, e, ctx);
    } else {
        return false;
    }

    if (!ch->visible()) {
        // By convention, the chord can't be set to invisible (only its elements can).
        // If it was written and read as invisible that was an error so we fix it here.
        ch->setVisible(true);
    }

    return true;
}

bool TRead::readProperties(ChordRest* ch, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "durationType") {
        ch->setDurationType(TConv::fromXml(e.readAsciiText(), DurationType::V_QUARTER));
        if (ch->actualDurationType().type() != DurationType::V_MEASURE) {
            ch->setTicks(ch->actualDurationType().fraction());
        }
    } else if (tag == "BeamMode") {
        ch->setBeamMode(TConv::fromXml(e.readAsciiText(), BeamMode::AUTO));
    } else if (tag == "Articulation") {
        Articulation* atr = Factory::createArticulation(ch);
        atr->setTrack(ch->track());
        TRead::read(atr, e, ctx);
        ch->add(atr);
    } else if (tag == "Ornament") {
        Ornament* ornament = Factory::createOrnament(ch);
        ornament->setTrack(ch->track());
        TRead::read(ornament, e, ctx);
        ch->add(ornament);
    } else if (tag == "Tapping") {
        Tapping* tapping = Factory::createTapping(ch);
        tapping->setTrack(ch->track());
        TRead::read(tapping, e, ctx);
        ch->add(tapping);
    } else if (tag == "small") {
        ch->setSmall(e.readInt());
    } else if (tag == "duration") {
        ch->setTicks(e.readFraction());
    } else if (tag == "dots") {
        ch->setDots(e.readInt());
    } else if (tag == "staffMove") {
        ch->setStaffMove(e.readInt());
        ch->checkStaffMoveValidity();
    } else if (tag == "Lyrics") {
        Lyrics* lyr = Factory::createLyrics(ch);
        lyr->setTrack(ctx.track());
        TRead::read(lyr, e, ctx);
        ch->add(lyr);
    } else if (tag == "pos") {
        PointF pt = e.readPoint();
        ch->setOffset(pt * ch->spatium());
    } else if (!readItemProperties(ch, e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(ChordLine* l, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "Path") {
            compat::CompatUtils::readChordLinePath(l, e);
        } else if (tag == "subtype") {
            l->setChordLineType(TConv::fromXml(e.readAsciiText(), ChordLineType::NOTYPE));
        } else if (tag == "straight") {
            l->setStraight(e.readInt());
        } else if (tag == "wavy") {
            l->setWavy(e.readInt());
        } else if (tag == "lengthX" || tag == "lengthY") { // obsolete
            e.skipCurrentElement();
        } else if (readProperty(l, tag, e, ctx, Pid::BEZIER_OFFSET1)) {
        } else if (readProperty(l, tag, e, ctx, Pid::BEZIER_OFFSET2)) {
        } else if (readProperty(l, tag, e, ctx, Pid::BEZIER_OFFSET3)) {
        } else if (readProperty(l, tag, e, ctx, Pid::BEZIER_OFFSET4)) {
        } else if (tag == "play") {
            l->setPlayChordLine(e.readBool());
        } else if (!readItemProperties(l, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Clef* c, XmlReader& e, ReadContext& ctx, bool* isHeader)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "concertClefType") {
            c->setConcertClef(TConv::fromXml(e.readAsciiText(), ClefType::G));
        } else if (tag == "transposingClefType") {
            c->setTransposingClef(TConv::fromXml(e.readAsciiText(), ClefType::G));
        } else if (tag == "showCourtesyClef") {
            c->setShowCourtesy(e.readInt());
        } else if (tag == "forInstrumentChange") {
            c->setForInstrumentChange(e.readBool());
        } else if (tag == "clefToBarlinePos") {
            c->setClefToBarlinePosition(ClefToBarlinePosition(e.readInt()));
        } else if (tag == "isHeader") {
            const bool header = e.readBool();
            if (isHeader) {
                *isHeader = header;
            }
        } else if (!readItemProperties(c, e, ctx)) {
            e.unknown();
        }
    }

    if (c->clefType() == ClefType::INVALID) {
        c->setClefType(ClefType::G);
    }
}

void TRead::read(Capo* c, XmlReader& xml, ReadContext& ctx)
{
    CapoParams params = c->params();

    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (tag == "active") {
            params.active = xml.readBool();
        } else if (tag == "fretPosition") {
            params.fretPosition = xml.readInt();
        } else if (tag == "string") {
            string_idx_t idx = static_cast<string_idx_t>(xml.intAttribute("no"));

            while (xml.readNextStartElement()) {
                const AsciiStringView stringTag(xml.name());

                if (stringTag == "apply") {
                    bool apply = xml.readBool();
                    if (!apply) {
                        params.ignoredStrings.insert(idx);
                    }
                } else {
                    xml.unknown();
                }
            }
        } else if (tag == "generateText") {
            c->setProperty(Pid::CAPO_GENERATE_TEXT, xml.readBool());
        } else if (TRead::readProperty(c, tag, xml, ctx, Pid::CAPO_TRANSPOSE_MODE)) {
            continue;
        } else if (!readProperties(static_cast<StaffTextBase*>(c), xml, ctx)) {
            xml.unknown();
        }
    }
    params.transposeMode = c->params().transposeMode;

    c->setParams(params);
}

bool TRead::readProperties(Clef* c, XmlReader& xml, ReadContext& ctx)
{
    return readItemProperties(c, xml, ctx);
}

void TRead::read(Fingering* f, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(toTextBase(f), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Glissando* g, XmlReader& e, ReadContext& ctx)
{
    g->eraseSpannerSegments();

    staff_idx_t staffIdx = track2staff(ctx.track());
    Staff* staff = ctx.score()->staff(staffIdx);
    if (staff) {
        String instrId = staff->part()->instrumentId(g->tick());
        g->setIsHarpGliss(instrId == "harp");
    }
    g->resetProperty(Pid::GLISS_STYLE);

    while (e.readNextStartElement()) {
        const AsciiStringView tag = e.name();
        if (tag == "text") {
            TRead::readProperty(g, e, ctx, Pid::GLISS_TEXT);
        } else if (tag == "isHarpGliss" && ctx.pasteMode()) {
            g->setIsHarpGliss(e.readBool());
            g->resetProperty(Pid::GLISS_STYLE);
        } else if (tag == "easeInSpin") {
            g->setEaseIn(e.readInt());
        } else if (tag == "easeOutSpin") {
            g->setEaseOut(e.readInt());
        } else if (tag == "glissandoShift") {
            g->setGlissandoShift(e.readBool());
        } else if (!TRead::readProperties(static_cast<SLine*>(g), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(GradualTempoChange* c, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (TRead::readProperty(c, tag, xml, ctx, Pid::TEMPO_CHANGE_TYPE)) {
            continue;
        }

        if (TRead::readProperty(c, tag, xml, ctx, Pid::TEMPO_EASING_METHOD)) {
            continue;
        }

        if (TRead::readProperty(c, tag, xml, ctx, Pid::TEMPO_CHANGE_FACTOR)) {
            continue;
        }

        if (TRead::readProperty(c, tag, xml, ctx, Pid::SNAP_AFTER)) {
            continue;
        }

        if (!readProperties(toTextLineBase(c), xml, ctx)) {
            xml.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(c);
    }
}

void TRead::read(Groups* g, XmlReader& e, ReadContext&)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "Node") {
            GroupNode n;
            n.pos    = e.intAttribute("pos");
            n.action = e.intAttribute("action");
            g->addNode(n);
            e.skipCurrentElement();
        } else {
            e.unknown();
        }
    }
}

void TRead::read(GuitarBend* g, XmlReader& e, ReadContext& ctx)
{
    g->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag = e.name();
        if (tag == "guitarBendType") {
            g->setBendType(TConv::fromXml(e.readAsciiText(), GuitarBendType::BEND));
        } else if (tag == "GuitarBendHold") {
            GuitarBendHold* hold = new GuitarBendHold(g);
            TRead::read(hold, e, ctx);
            g->setHoldLine(hold);
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::DIRECTION)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::BEND_SHOW_HOLD_LINE)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::BEND_START_TIME_FACTOR)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::BEND_TARGET_TIME_FACTOR)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::BEND_END_TIME_FACTOR)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::GUITAR_DIVE_TAB_POS)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::GUITAR_BEND_AMOUNT)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::VIBRATO_LINE_TYPE)) {
        } else if (TRead::readProperty(g, tag, e, ctx, Pid::GUITAR_DIVE_IS_SLACK)) {
        } else if (!TRead::readProperties(static_cast<SLine*>(g), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(GuitarBendHold* h, XmlReader& xml, ReadContext& ctx)
{
    h->eraseSpannerSegments();

    while (xml.readNextStartElement()) {
        if (!TRead::readProperties(static_cast<SLine*>(h), xml, ctx)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(GuitarBendSegment* g, const AsciiStringView& tag, XmlReader& xml, ReadContext& ctx)
{
    if (tag == "bendVertexOffset") {
        g->setVertexPointOff(xml.readPoint() * g->style().spatium());
    } else if (tag == "GuitarBendText") {
        GuitarBendText* bendText = new GuitarBendText(g);
        read(toTextBase(bendText), xml, ctx);
        g->setBendText(bendText);
    } else {
        return false;
    }

    return true;
}

void TRead::read(Hairpin* h, XmlReader& e, ReadContext& ctx)
{
    h->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            h->setHairpinType(HairpinType(e.readInt()));
        } else if (tag == "hairpinCircledTip") {
            h->setHairpinCircledTip(e.readInt());
        } else if (tag == "veloChange") {
            h->setVeloChange(e.readInt());
        } else if (tag == "singleNoteDynamics") {
            h->setSingleNoteDynamics(e.readBool());
        } else if (tag == "veloChangeMethod") {
            h->setVeloChangeMethod(TConv::fromXml(e.readAsciiText(), ChangeMethod::NORMAL));
        } else if (readProperty(h, tag, e, ctx, Pid::VOICE_ASSIGNMENT)) {
        } else if (readProperty(h, tag, e, ctx, Pid::DIRECTION)) {
        } else if (readProperty(h, tag, e, ctx, Pid::CENTER_BETWEEN_STAVES)) {
        } else if (readProperty(h, tag, e, ctx, Pid::SNAP_BEFORE)) {
        } else if (readProperty(h, tag, e, ctx, Pid::SNAP_AFTER)) {
        } else if (!readProperties(toTextLineBase(h), e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(h);
    }
    h->styleChanged();
}

void TRead::read(HammerOnPullOff* h, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(toSlur(h), xml, ctx)) {
            xml.unknown();
        }
    }
}

static void readHarmonyInfo(HarmonyInfo* info, XmlReader& e)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "bass") {
            info->setBassTpc(e.readInt());
        } else if (tag == "extension") {
            info->setId(e.readInt());
        } else if (tag == "name") {
            info->setTextName(e.readText());
        } else if (tag == "root") {
            info->setRootTpc(e.readInt());
        } else {
            e.unknown();
        }
    }
}

void TRead::read(Harmony* h, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "bassCase") {
            h->setBassCase(TConv::fromXml(e.readAsciiText(), NoteCaseType::AUTO));
        } else if (tag == "rootCase") {
            h->setRootCase(TConv::fromXml(e.readAsciiText(), NoteCaseType::AUTO));
        } else if (tag == "harmonyInfo") {
            HarmonyInfo* info = new HarmonyInfo(ctx.score());
            readHarmonyInfo(info, e);
            h->addChord(info);
        } else if (tag == "degree") {
            int degreeValue = 0;
            int degreeAlter = 0;
            String degreeType;
            while (e.readNextStartElement()) {
                const AsciiStringView t(e.name());
                if (t == "degree-value") {
                    degreeValue = e.readInt();
                } else if (t == "degree-alter") {
                    degreeAlter = e.readInt();
                } else if (t == "degree-type") {
                    degreeType = e.readText();
                } else {
                    e.unknown();
                }
            }
            if (degreeValue <= 0 || degreeValue > 13
                || degreeAlter < -2 || degreeAlter > 2
                || (degreeType != "add" && degreeType != "alter" && degreeType != "subtract")) {
                LOGD("incorrect degree: degreeValue=%d degreeAlter=%d degreeType=%s",
                     degreeValue, degreeAlter, muPrintable(degreeType));
            } else {
                if (degreeType == "add") {
                    h->addDegree(HDegree(degreeValue, degreeAlter, HDegreeType::ADD));
                } else if (degreeType == "alter") {
                    h->addDegree(HDegree(degreeValue, degreeAlter, HDegreeType::ALTER));
                } else if (degreeType == "subtract") {
                    h->addDegree(HDegree(degreeValue, degreeAlter, HDegreeType::SUBTRACT));
                }
            }
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::POS_ABOVE)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_TYPE)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::PLAY)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_VOICE_LITERAL)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_VOICING)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_DURATION)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_BASS_SCALE)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::HARMONY_DO_NOT_STACK_MODIFIERS)) {
        } else if (TRead::readProperty(h, tag, e, ctx, Pid::EXCLUDE_VERTICAL_ALIGN)) {
        } else if (!readProperties(toTextBase(h), e, ctx)) {
            e.unknown();
        }
    }

    h->afterRead();
}

void TRead::read(HarmonicMark* h, XmlReader& xml, ReadContext& ctx)
{
    TRead::read(toTextLineBase(h), xml, ctx);
}

void TRead::read(HarpPedalDiagram* h, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag = xml.name();
        if (tag == "isDiagram") {
            h->setIsDiagram(xml.readBool());
        } else if (tag == "pedalState") {
            while (xml.readNextStartElement()) {
                const AsciiStringView stringTag = xml.name();
                if (stringTag == "string") {
                    HarpStringType str = HarpStringType(xml.intAttribute("name"));
                    PedalPosition pos = PedalPosition(xml.readInt());
                    h->setPedal(str, pos);
                } else {
                    xml.unknown();
                }
            }
            h->setPlayableTpcs();
        } else if (!readProperties(h, xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(Hook* h, XmlReader& xml, ReadContext& ctx)
{
    TRead::read(static_cast<Symbol*>(h), xml, ctx);
}

void TRead::read(LayoutBreak* b, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            TRead::readProperty(b, e, ctx, Pid::LAYOUT_BREAK);
        } else if (tag == "pause") {
            TRead::readProperty(b, e, ctx, Pid::PAUSE);
        } else if (tag == "startWithLongNames") {
            TRead::readProperty(b, e, ctx, Pid::START_WITH_LONG_NAMES);
        } else if (tag == "startWithMeasureOne") {
            TRead::readProperty(b, e, ctx, Pid::START_WITH_MEASURE_ONE);
        } else if (tag == "firstSystemIndentation") {
            TRead::readProperty(b, e, ctx, Pid::FIRST_SYSTEM_INDENTATION);
        } else if (tag == "showCourtesySig") {
            TRead::readProperty(b, e, ctx, Pid::SHOW_COURTESY);
        } else if (!readItemProperties(b, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(LedgerLine* l, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(l, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(LedgerLine* l, XmlReader& e, ReadContext&)
{
    const AsciiStringView tag(e.name());

    if (tag == "lineWidth") {
        //! NOTE Probably need to be removed, because it is calculated in Layout
        LedgerLine::LayoutData* ldata = l->mutldata();
        ldata->lineWidth = (e.readDouble() * l->spatium());
    } else if (tag == "lineLen") {
        l->setLen(e.readDouble() * l->spatium());
    } else if (tag == "vertical") {
        l->setVertical(e.readInt());
    } else {
        return false;
    }
    return true;
}

void TRead::read(LetRing* r, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(toTextLineBase(r), e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(r);
    }
}

void TRead::read(Location* l, XmlReader& e, ReadContext&)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (tag == "staves") {
            l->setStaff(e.readInt());
        } else if (tag == "voices") {
            l->setVoice(e.readInt());
        } else if (tag == "measures") {
            l->setMeasure(e.readInt());
        } else if (tag == "fractions") {
            l->setFrac(e.readFraction());
        } else if (tag == "grace") {
            l->setGraceIndex(e.readInt());
        } else if (tag == "notes") {
            l->setNote(e.readInt());
        } else if (tag == "timeTick") {
            l->setIsTimeTick(e.readBool());
        } else {
            e.unknown();
        }
    }
}

void TRead::read(Lyrics* l, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!TRead::readProperties(l, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(LyricsLine* l, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(static_cast<SLine*>(l), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(LineSegment* l, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(l, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(LineSegment* l, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "subtype") {
        l->setSpannerSegmentType(SpannerSegmentType(e.readInt()));
    } else if (tag == "off2") {
        l->setUserOff2(e.readPoint() * l->style().spatium());
    } else if (l->isGuitarBendSegment() && readProperties(static_cast<GuitarBendSegment*>(l), tag, e, ctx)) {
    } else if (!readItemProperties(l, e, ctx)) {
        return false;
    }
    return true;
}

bool TRead::readProperties(Lyrics* l, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "no") {
        l->setVerse(e.readInt());
        if (l->isEven()) {
            l->initTextStyleType(TextStyleType::LYRICS_EVEN);
        }
    } else if (tag == "syllabic") {
        l->setSyllabic(TConv::fromXml(e.readAsciiText(), LyricsSyllabic::SINGLE));
    } else if (tag == "ticks_f") {
        l->setTicks(e.readFraction());
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::PLACEMENT)) {
    } else if (tag == "LyricsLine") {
        LyricsLine* ll = Factory::createLyricsLine(l);
        TRead::read(ll, e, ctx);
        ll->setTick(ctx.tick());
        l->setSeparator(ll);
        ctx.score()->addUnmanagedSpanner(ll);
    } else if (!readProperties(toTextBase(l), e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(MeasureRepeat* r, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            r->setNumMeasures(e.readInt());
        } else if (TRead::readProperty(r, tag, e, ctx, Pid::MEASURE_REPEAT_NUMBER_OFFSET)) {
        } else if (!readProperties(toRest(r), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(MMRest* r, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "Symbol") {
            Symbol* s = new Symbol(r);
            s->setTrack(r->track());
            TRead::read(s, e, ctx);
            r->add(s);
        } else if (tag == "Image") {
            if (MScore::noImages) {
                e.skipCurrentElement();
            } else {
                Image* image = new Image(r);
                image->setTrack(r->track());
                TRead::read(image, e, ctx);
                r->add(image);
            }
        } else if (tag == "NoteDot") {
            NoteDot* dot = Factory::createNoteDot(r);
            TRead::read(dot, e, ctx);
            r->add(dot);
        } else if (tag == "mmRestNumberPos") {
            // Old property, deprecated in 4.5
            r->setNumberOffset(Spatium(e.readDouble()) - ctx.style().styleS(Sid::mmRestNumberPos));
        } else if (TRead::readProperty(r, tag, e, ctx, Pid::MMREST_NUMBER_OFFSET)) {
        } else if (TRead::readStyledProperty(r, tag, e, ctx)) {
        } else if (readProperties(r, e, ctx)) {
        } else {
            e.unknown();
        }
    }
}

bool TRead::readProperties(MMRest* r, XmlReader& xml, ReadContext& ctx)
{
    const AsciiStringView tag(xml.name());
    if (tag == "mmRestNumberVisible") {
        r->setProperty(Pid::MMREST_NUMBER_VISIBLE, xml.readBool());
    } else if (TRead::readProperties(toRest(r), xml, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(Note* n, XmlReader& e, ReadContext& ctx)
{
    n->setTpc1(Tpc::TPC_INVALID);
    n->setTpc2(Tpc::TPC_INVALID);

    while (e.readNextStartElement()) {
        if (TRead::readProperties(n, e, ctx)) {
        } else {
            e.unknown();
        }
    }

    n->setupAfterRead(ctx.tick(), ctx.pasteMode());
}

bool TRead::readProperties(Note* n, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "pitch") {
        n->setPitch(clampPitch(e.readInt()), false);
    } else if (TRead::readProperty(n, tag, e, ctx, Pid::CENT_OFFSET)) {
    } else if (tag == "tpc") {
        int tpc = e.readInt();
        n->setTpc1(tpc);
        n->setTpc2(tpc);
    } else if (tag == "track") {          // for performance
        n->setTrack(e.readInt());
    } else if (tag == "Accidental") {
        Accidental* a = Factory::createAccidental(n);
        a->setTrack(n->track());
        TRead::read(a, e, ctx);
        n->add(a);
    } else if (tag == "tpc2") {
        n->setTpc2(e.readInt());
    } else if (tag == "small") {
        n->setSmall(e.readInt());
    } else if (tag == "mirror") {
        TRead::readProperty(n, e, ctx, Pid::MIRROR_HEAD);
    } else if (tag == "dotPosition") {
        TRead::readProperty(n, e, ctx, Pid::DOT_POSITION);
    } else if (tag == "fixed") {
        n->setFixed(e.readBool());
    } else if (tag == "fixedLine") {
        n->setFixedLine(e.readInt());
    } else if (tag == "headScheme") {
        TRead::readProperty(n, e, ctx, Pid::HEAD_SCHEME);
    } else if (tag == "head") {
        TRead::readProperty(n, e, ctx, Pid::HEAD_GROUP);
    } else if (tag == "velocity") {
        n->setUserVelocity(e.readInt());
    } else if (tag == "play") {
        n->setPlay(e.readInt());
    } else if (tag == "tuning") {
        n->setTuning(e.readDouble());
    } else if (tag == "fret") {
        n->setFret(e.readInt());
    } else if (tag == "string") {
        n->setString(e.readInt());
    } else if (tag == "ghost") {
        n->setGhost(e.readInt());
    } else if (tag == "dead") {
        const bool dead = e.readInt();
        n->setDeadNote(dead);
        if (dead && n->staff() && !n->staff()->isDrumStaff(ctx.tick())) {
            n->setHeadGroup(NoteHeadGroup::HEAD_CROSS);
        }
    } else if (tag == "headType") {
        TRead::readProperty(n, e, ctx, Pid::HEAD_TYPE);
    } else if (tag == "veloType") {
        TRead::readProperty(n, e, ctx, Pid::VELO_TYPE);
    } else if (tag == "line") {
        n->setLine(e.readInt());
    } else if (tag == "Fingering") {
        Fingering* f = Factory::createFingering(n);
        f->setTrack(n->track());
        TRead::read(f, e, ctx);
        n->add(f);
    } else if (tag == "Text") {
        Text* t = Factory::createText(n);
        t->setTrack(n->track());
        TRead::read(t, e, ctx);
        n->add(t);
    } else if (tag == "Symbol") {
        Symbol* s = new Symbol(n);
        s->setTrack(n->track());
        TRead::read(s, e, ctx);
        n->add(s);
    } else if (tag == "Image") {
        if (MScore::noImages) {
            e.skipCurrentElement();
        } else {
            Image* image = new Image(n);
            image->setTrack(n->track());
            TRead::read(image, e, ctx);
            n->add(image);
        }
    } else if (tag == "Bend") {
        Bend* b = Factory::createBend(n);
        b->setTrack(n->track());
        TRead::read(b, e, ctx);
        n->add(b);
    } else if (tag == "NoteDot") {
        NoteDot* dot = Factory::createNoteDot(n);
        TRead::read(dot, e, ctx);
        n->add(dot);
    } else if (tag == "Events") {
        NoteEventList playEvents;
        while (e.readNextStartElement()) {
            const AsciiStringView t(e.name());
            if (t == "Event") {
                NoteEvent ne;
                TRead::read(&ne, e, ctx);
                playEvents.push_back(ne);
            } else {
                e.unknown();
            }
        }
        n->setPlayEvents(playEvents);
        if (n->chord()) {
            n->chord()->setPlayEventType(PlayEventType::User);
        }
    } else if (tag == "offset") {
        readItemProperties(n, e, ctx);
    } else if (tag == "ChordLine" && n->chord()) {
        ChordLine* cl = Factory::createChordLine(n->chord());
        TRead::read(cl, e, ctx);
        cl->setNote(n);
        n->chord()->add(cl);
    } else if (tag == "LaissezVib") {
        LaissezVib* lv = Factory::createLaissezVib(n);
        TRead::read(lv, e, ctx);
        n->add(lv);
    } else if (tag == "PartialTie") {
        PartialTie* pt = Factory::createPartialTie(n);
        TRead::read(pt, e, ctx);
        if (pt->isOutgoing()) {
            pt->setStartNote(n);
        } else {
            pt->setEndNote(n);
        }
        n->add(pt);
    } else if (tag == "overrideBendVisibilityRules") {
        n->setOverrideBendVisibilityRules(e.readBool());
    } else if (TRead::readProperty(n, tag, e, ctx, Pid::HIDE_GENERATED_PARENTHESES)) {
    } else if (readItemProperties(n, e, ctx)) {
    } else if (Spanner* spanner = tryCreateSpanner(tag, ctx, /*requireNoteAnchor*/ true)) {
        TRead::readItem(spanner, e, ctx);
    } else {
        return false;
    }
    return true;
}

void TRead::read(NoteEvent* item, XmlReader& e, ReadContext&)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "pitch") {
            item->setPitch(e.readInt());
        } else if (tag == "ontime") {
            item->setOntime(e.readInt());
        } else if (tag == "len") {
            item->setLen(e.readInt());
        } else {
            e.unknown();
        }
    }
}

void TRead::read(NoteDot* d, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readItemProperties(d, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(NoteHead* h, XmlReader& xml, ReadContext& ctx)
{
    read(static_cast<Symbol*>(h), xml, ctx);
}

void TRead::read(NoteLine* nl, XmlReader& xml, ReadContext& ctx)
{
    TRead::read(toTextLineBase(nl), xml, ctx);
}

void TRead::read(Ottava* o, XmlReader& e, ReadContext& ctx)
{
    o->eraseSpannerSegments();
    while (e.readNextStartElement()) {
        readProperties(o, e, ctx);
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(o);
    }
    if (o->ottavaType() != OttavaType::OTTAVA_8VA || o->numbersOnly() != o->propertyDefault(Pid::NUMBERS_ONLY).toBool()) {
        o->styleChanged();
    }
}

bool TRead::readProperties(Ottava* o, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "subtype") {
        String s = e.readText();
        bool ok;
        int idx = s.toInt(&ok);
        if (!ok) {
            o->setOttavaType(OttavaType::OTTAVA_8VA);
            for (OttavaDefault d : ottavaDefault) {
                if (s == d.name) {
                    o->setOttavaType(d.type);
                    break;
                }
            }
        } else {
            o->setOttavaType(OttavaType(idx));
        }
    } else if (!readProperties(toTextLineBase(o), e, ctx)) {
        e.unknown();
        return false;
    }
    return true;
}

void TRead::read(Page* p, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (e.name() == "System") {
            System* system = Factory::createSystem(p->score());
            p->score()->systems().push_back(system);
            read(system, e, ctx);
        } else {
            e.unknown();
        }
    }
}

void TRead::read(PalmMute* p, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(toTextLineBase(p), e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(p);
    }
}

void TRead::read(Parenthesis* p, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (TRead::readProperty(p, tag, xml, ctx, Pid::HORIZONTAL_DIRECTION)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_TOP_EXTENSION)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_BOTTOM_EXTENSION)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::BRACKET_HOOK_POS)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_SYNC_PAIR)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_SPAN_STAFF)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_SPAN_STAVES_ABOVE)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARENTHESIS_SPAN_STAVES_BELOW)) {
        } else if (tag == "paletteMode") {
            p->setPaletteMode(TConv::fromXml(xml.readAsciiText(), ParenthesesMode::NONE));
        } else if (tag == "paletteTargetType") {
            p->setPaletteTargetType(TConv::fromXml(xml.readAsciiText(), ElementType::INVALID));
        } else if (tag == "partner") {
            p->setPartnerEid(EID::fromStdString(xml.readAsciiText()));
        } else if (TRead::readStyledProperty(p, tag, xml, ctx)) {
        } else if (!readItemProperties(p, xml, ctx)) {
            xml.unknown();
        }
    }

    if (p->partnerEid().isValid()) {
        if (!p->eid().isValid()) {
            p->assignNewEID();
        }
        ctx.addPendingPartnerParen(p->eid());
    }
}

void TRead::read(Part* p, XmlReader& e, ReadContext& ctx)
{
    p->setId(e.intAttribute("id", 0));

    while (e.readNextStartElement()) {
        if (!readProperties(p, e, ctx)) {
            e.unknown();
        }
    }
}

static void readStaveSharingState(SharedPart* p, XmlReader& e)
{
    const Fraction tick = Fraction::fromString(e.attribute("tick"));
    StaveSharingState state;
    SharedTrackMap trackMap;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "isReset") {
            state.setIsReset(e.readBool());
        } else if (tag == "trackMap") {
            const int originTrack = e.intAttribute("origin", -1);
            const int sharedTrack = e.intAttribute("shared", -1);
            if (originTrack != -1 && sharedTrack != -1) {
                trackMap.insert({ static_cast<track_idx_t>(originTrack), static_cast<track_idx_t>(sharedTrack) });
            }
            e.skipCurrentElement();
        } else {
            e.unknown();
        }
    }

    state.setUserTrackMap(trackMap);
    p->setStaveSharingStateAtTick(state, tick);
}

void TRead::read(SharedPart* p, XmlReader& e, ReadContext& ctx)
{
    p->setId(e.intAttribute("id", 0));

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "sharedPartEnabled") {
            p->setProperty(Pid::SHARED_PART_ENABLED, e.readBool());
        } else if (tag == "StaveSharingState") {
            readStaveSharingState(p, e);
        } else if (!readProperties(p, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(PartialLyricsLine* p, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (tag == "isEndMelisma") {
            p->setIsEndMelisma(xml.readBool());
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::VERSE)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::CENTER_BETWEEN_STAVES)) {
        } else if (!readProperties(static_cast<SLine*>(p), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(PartialTie* p, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());
        if (TRead::readProperty(p, tag, xml, ctx, Pid::TIE_PLACEMENT)) {
        } else if (TRead::readProperty(p, tag, xml, ctx, Pid::PARTIAL_SPANNER_DIRECTION)) {
        } else if (!readProperties(toSlurTie(p), xml, ctx)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(Part* p, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "id") {
        p->setId(e.readInt());
    } else if (tag == "eid") {
        readItemEID(p, e, ctx);
    } else if (tag == "sharedPart") {
        AsciiStringView s = e.readAsciiText();
        EID eid = EID::fromStdString(s);
        DO_ASSERT(eid.isValid());
        EIDRegister* eidRegister = ctx.score()->masterScore()->eidRegister();
        EngravingObject* obj = eidRegister->itemFromEID(eid);
        DO_ASSERT(obj && obj->isSharedPart());
        SharedPart* sharedPart = toSharedPart(obj);
        sharedPart->addOriginPart(p);
    } else if (tag == "Staff") {
        Staff* staff = Factory::createStaff(p);
        p->score()->appendStaff(staff);
        TRead::read(staff, e, ctx);
    } else if (tag == "Instrument") {
        Instrument* instr = new Instrument;
        read(instr, e, ctx, p);
        p->setInstrument(instr, Fraction(-1, 1));
    } else if (tag == "name") {
        p->instrument()->setLongName(e.readText());
    } else if (tag == "color") {
        e.skipCurrentElement(); // Unused
    } else if (tag == "shortName") {
        p->instrument()->setShortName(e.readText());
    } else if (tag == "show") {
        p->setShow(e.readInt());
    } else if (tag == "soloist") {
        p->setSoloist(e.readInt());
    } else if (tag == "hideWhenEmpty") {
        p->setHideWhenEmpty(TConv::fromXml(e.readAsciiText(), AutoOnOff::AUTO));
    } else if (tag == "hideStavesWhenIndividuallyEmpty") {
        p->setHideStavesWhenIndividuallyEmpty(e.readBool());
    } else if (tag == "preferSharpFlat") {
        String val = e.readText();
        if (val == "sharps") {
            p->setPreferSharpFlat(PreferSharpFlat::SHARPS);
        } else if (val == "flats") {
            p->setPreferSharpFlat(PreferSharpFlat::FLATS);
        } else if (val == "none") {
            p->setPreferSharpFlat(PreferSharpFlat::NONE);
        } else {
            p->setPreferSharpFlat(PreferSharpFlat::AUTO);
        }
    } else {
        return false;
    }
    return true;
}

void TRead::read(Pedal* p, XmlReader& e, ReadContext& ctx)
{
    bool beginTextTag = false;
    bool continueTextTag = false;
    bool endTextTag = false;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        beginTextTag = beginTextTag || tag == "beginText";
        continueTextTag = continueTextTag || tag == "continueText";
        endTextTag = endTextTag || tag == "endText";

        if (TRead::readProperty(p, tag, e, ctx, Pid::LINE_VISIBLE)) {
            p->resetProperty(Pid::END_TEXT);
        } else if (TRead::readProperty(p, tag, e, ctx, Pid::BEGIN_HOOK_TYPE)) {
            if (p->beginHookType() != HookType::NONE) {
                p->setBeginText(String());
                p->setContinueText(String());
            }
        } else if (!readProperties(toTextLineBase(p), e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(p);

        if (p->endText() == Pedal::STAR_SYMBOL) {
            p->setEndHookType(HookType::ROSETTE);
        }
    }
}

void TRead::read(Rasgueado* r, XmlReader& xml, ReadContext& ctx)
{
    TRead::read(toTextLineBase(r), xml, ctx);
}

void TRead::read(Rest* r, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "NoteDot") {
            NoteDot* dot = Factory::createNoteDot(r);
            TRead::read(dot, e, ctx);
            r->add(dot);
        } else if (TRead::readStyledProperty(r, tag, e, ctx)) {
        } else if (TRead::readProperty(r, tag, e, ctx, Pid::ALIGN_WITH_OTHER_RESTS)) {
        } else if (TRead::readProperties(r, e, ctx)) {
        } else {
            e.unknown();
        }
    }
}

void TRead::read(Segment* s, XmlReader& e, ReadContext& ctx)
{
    UNUSED(ctx);
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (tag == "subtype") {
            e.skipCurrentElement();
        } else if (tag == "leadingSpace") {
            s->setExtraLeadingSpace(Spatium(e.readDouble()));
        } else {
            e.unknown();
        }
    }
}

void TRead::read(SLine* l, XmlReader& e, ReadContext& ctx)
{
    l->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        if (!readProperties(l, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(SLine* l, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (tag == "Segment") {
        LineSegment* ls = l->createLineSegment();
        ls->setTrack(l->track());     // needed in read to get the right staff mag
        l->add(ls);
        TRead::read(ls, e, ctx);
        ls->setVisible(l->visible());
    } else if (TRead::readStyledProperty(l, tag, e, ctx)) {
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::DIAGONAL)) {
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::LINE_WIDTH)) {
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::LINE_STYLE)) {
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::DASH_LINE_LEN)) {
    } else if (TRead::readProperty(l, tag, e, ctx, Pid::DASH_GAP_LEN)) {
    } else if (tag == "lineColor" || tag == "color") {
        l->setLineColor(e.readColor());
    } else if (!readProperties(toSpanner(l), e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(Slur* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Slur* s, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (TRead::readProperty(s, tag, e, ctx, Pid::PARTIAL_SPANNER_DIRECTION)) {
        return true;
    }

    return readProperties(toSlurTie(s), e, ctx);
}

void TRead::read(SlurTie* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(SlurTie* s, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (TRead::readProperty(s, tag, e, ctx, Pid::SLUR_DIRECTION)) {
    } else if (TRead::readProperty(s, tag, e, ctx, Pid::MASK_SLURTIE_SIGNATURES)) {
    } else if (TRead::readProperty(s, tag, e, ctx, Pid::MASK_SLURTIE_MEASURE_NUMBERS)) {
    } else if (tag == "lineType") {
        s->setStyleType(static_cast<SlurStyleType>(e.readInt()));
    } else if (tag == "SlurSegment" || tag == "TieSegment" || tag == "LaissezVibSegment" || tag == "PartialTieSegment"
               || tag == "HammerOnPullOffSegment" || tag == "TappingHalfSlurSegment") {
        const int idx = e.intAttribute("no", 0);
        const int n = int(s->spannerSegments().size());
        for (int i = n; i < idx; ++i) {
            s->add(s->newSlurTieSegment());
        }
        SlurTieSegment* sts = s->newSlurTieSegment();
        s->add(sts);
        TRead::read(sts, e, ctx);
    } else if (!readProperties(toSpanner(s), e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(SlurTieSegment* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (readProperty(s, tag, e, ctx, Pid::BEZIER_OFFSET1)) {
        } else if (readProperty(s, tag, e, ctx, Pid::BEZIER_OFFSET2)) {
        } else if (readProperty(s, tag, e, ctx, Pid::BEZIER_OFFSET3)) {
        } else if (readProperty(s, tag, e, ctx, Pid::BEZIER_OFFSET4)) {
        } else if (tag == "HammerOnPullOffText") {
            DO_ASSERT(s->isHammerOnPullOffSegment());
            readHopoText(toHammerOnPullOffSegment(s), e, ctx, e.intAttribute("idx"));
        } else if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::readHopoText(HammerOnPullOffSegment* hopoSeg, XmlReader& xml, ReadContext& ctx, int idx)
{
    int hopoTextCount = static_cast<int>(hopoSeg->hopoText().size());
    for (int i = hopoTextCount; i < idx; ++i) {
        hopoSeg->addHopoText(new HammerOnPullOffText(hopoSeg));
    }

    HammerOnPullOffText* hopoText = new HammerOnPullOffText(hopoSeg);
    while (xml.readNextStartElement()) {
        if (!readProperties(toTextBase(hopoText), xml, ctx)) {
            xml.unknown();
        }
    }

    hopoSeg->addHopoText(hopoText);
}

String TRead::lineBreakFromTag(const String& str)
{
    // Raw newlines appearing next to tags (<font size="10> or <sym>...) get eaten by XML readers.
    String s = str;
    return s.replace(u"<br/>", u"\n");
}

void TRead::readNoteParenGroup(Chord* ch, XmlReader& e, ReadContext& ctx)
{
    // Legacy read-compat: migrate <NoteParenGroup> directly into a Measure-owned ParenthesisGroup
    Measure* owner = ch ? ch->findMeasure() : nullptr;
    Parenthesis* leftParen = nullptr;
    Parenthesis* rightParen = nullptr;
    std::vector<EID> noteEIDs;
    while (e.readNextStartElement()) {
        const AsciiStringView t(e.name());

        if (t == "Parenthesis") {
            Parenthesis* paren = Factory::createParenthesis(owner ? static_cast<DummyParentOr<EngravingItem> >(owner) : ctx.dummy());
            TRead::read(paren, e, ctx);
            paren->setTrack(ctx.track());

            if (paren->direction() == DirectionH::LEFT) {
                delete leftParen;
                leftParen = paren;
            } else {
                delete rightParen;
                rightParen = paren;
            }
        } else if (t == "Notes") {
            while (e.readNextStartElement()) {
                const AsciiStringView noteTag(e.name());
                if (noteTag == "NoteEID") {
                    AsciiStringView s = e.readAsciiText();
                    EID eid = EID::fromStdString(s);
                    IF_ASSERT_FAILED(eid.isValid()) {
                        continue;
                    }
                    noteEIDs.push_back(eid);
                } else {
                    e.unknown();
                }
            }
        } else {
            e.unknown();
        }
    }

    if (noteEIDs.empty()) {
        delete leftParen;
        delete rightParen;
        return;
    }

    ctx.addPendingParenGroup(owner, leftParen, rightParen, std::move(noteEIDs));
}

void TRead::readParenGroup(EngravingItem* owner, XmlReader& e, ReadContext& ctx)
{
    Parenthesis* leftParen = nullptr;
    Parenthesis* rightParen = nullptr;
    std::vector<EID> elementEIDs;

    while (e.readNextStartElement()) {
        const AsciiStringView t(e.name());

        if (t == "Parenthesis") {
            Parenthesis* paren = Factory::createParenthesis(owner ? static_cast<DummyParentOr<EngravingItem> >(owner) : ctx.dummy());
            TRead::read(paren, e, ctx);
            paren->setTrack(paren->spanStaff() ? trackZeroVoice(ctx.track()) : ctx.track());

            if (paren->direction() == DirectionH::LEFT) {
                delete leftParen;
                leftParen = paren;
            } else {
                delete rightParen;
                rightParen = paren;
            }
        } else if (t == "Elements") {
            while (e.readNextStartElement()) {
                const AsciiStringView elemTag(e.name());
                if (elemTag == "ElementEID") {
                    AsciiStringView s = e.readAsciiText();
                    EID eid = EID::fromStdString(s);
                    IF_ASSERT_FAILED(eid.isValid()) {
                        continue;
                    }
                    elementEIDs.push_back(eid);
                } else {
                    e.unknown();
                }
            }
        } else {
            e.unknown();
        }
    }

    // Defer Measure-owned and clipboard groups so cross-staff EIDs can resolve after all staves are read
    if (!owner || owner->isMeasure()) {
        if (elementEIDs.empty()) {
            delete leftParen;
            delete rightParen;
            return;
        }
        ctx.addPendingParenGroup(owner, leftParen, rightParen, std::move(elementEIDs));
        return;
    }

    if (elementEIDs.empty() || !owner->parenthesisGroups()) {
        delete leftParen;
        delete rightParen;
        return;
    }

    std::vector<EngravingItem*> elements;
    elements.reserve(elementEIDs.size());
    EIDRegister* eidRegister = ctx.score()->masterScore()->eidRegister();
    for (EID eid : elementEIDs) {
        if (ctx.pasteMode()) {
            eid = ctx.resolvePastedEID(eid);
        }
        EngravingObject* obj = eidRegister->itemFromEID(eid);
        if (!obj || !obj->isEngravingItem()) {
            LOGW() << "ParenGroup ElementEID not found or not an EngravingItem: " << eid.toStdString();
            continue;
        }
        EngravingItem* el = toEngravingItem(obj);
        if (!owner->findParenthesisGroupForItem(el)) {
            elements.push_back(el);
        }
    }

    if (elements.empty()) {
        delete leftParen;
        delete rightParen;
        return;
    }

    if (!leftParen && !rightParen) {
        leftParen = Factory::createParenthesis(owner);
        leftParen->setTrack(ctx.track());
        rightParen = Factory::createParenthesis(owner);
        rightParen->setDirection(DirectionH::RIGHT);
        rightParen->setTrack(ctx.track());
    }

    owner->addParenthesisGroup(new ParenthesisGroup(leftParen, rightParen, std::move(elements)));
}

bool TRead::readProperties(Spanner* s, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "play") {
        s->setPlaySpanner(e.readBool());
        return true;
    } else if (tag == "track2") {
        track_idx_t track2 = e.readInt();
        s->setTrack2(track2 + ctx.trackOffset());
    } else if (tag == "startTick") {
        Fraction startTick = e.readFraction() + ctx.tickOffset();
        s->setTick(startTick);
    } else if (tag == "ticks") {
        Fraction ticks = e.readFraction();
        s->setTicks(ticks);
    } else if (tag == "startElement") {
        EIDRegister* eidRegister = ctx.score()->masterScore()->eidRegister();
        EID startElEID = EID::fromStdString(e.readAsciiText());
        IF_ASSERT_FAILED(startElEID.isValid()) {
            return false;
        }
        if (ctx.pasteMode()) {
            startElEID = ctx.resolvePastedEID(startElEID);
        }
        if (s->anchor() == Spanner::Anchor::NOTE && !(s->isPartialTie() || s->isLaissezVib())) {
            // Store spanner and EIDs to be connected at the end of file reading
            ctx.addNoteAnchoredSpannerStartEl(s, startElEID);
            return true;
        }

        EngravingItem* startEl = toEngravingItem(eidRegister->itemFromEID(startElEID));
        IF_ASSERT_FAILED(startEl) {
            return true;
        }
        s->setStartElement(startEl);
        s->setTick(startEl->tick());
        s->setTrack(startEl->track());
    } else if (tag == "endElement") {
        EIDRegister* eidRegister = ctx.score()->masterScore()->eidRegister();
        EID endElEID = EID::fromStdString(e.readAsciiText());
        IF_ASSERT_FAILED(endElEID.isValid()) {
            return false;
        }
        if (ctx.pasteMode()) {
            endElEID = ctx.resolvePastedEID(endElEID);
        }
        if (s->anchor() == Spanner::Anchor::NOTE && !(s->isPartialTie() || s->isLaissezVib())) {
            // Store spanner and EIDs to be connected at the end of file reading
            ctx.addNoteAnchoredSpannerEndEl(s, endElEID);
            return true;
        }

        EngravingItem* endEl = toEngravingItem(eidRegister->itemFromEID(endElEID));
        IF_ASSERT_FAILED(endEl) {
            return true;
        }
        s->setEndElement(endEl);
        if (s->anchor() == Spanner::Anchor::MEASURE) {
            s->setTick2(s->endMeasure()->endTick());
        } else {
            s->setTick2(endEl->tick());
            s->setTrack2(endEl->track());
        }
    } else if (!readItemProperties(s, e, ctx)) {
        return false;
    }
    return true;
}

void TRead::read(Spacer* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            s->setSpacerType(SpacerType(e.readInt()));
        } else if (tag == "space") {
            s->setGap(Spatium(e.readDouble()));
        } else if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(StaffType* t, XmlReader& e, ReadContext& ctx)
{
    t->setScore(ctx.score());
    t->setGroup(TConv::fromXml(e.asciiAttribute("group"), StaffGroup::STANDARD));

    if (t->group() == StaffGroup::TAB) {
        t->setGenKeysig(false);
    }

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "name") {
            t->setType(TConv::fromXml(e.readAsciiText(), StaffTypes::STANDARD));
        } else if (tag == "StaffLabel") {
            StaffLabel& staffLabel = t->staffLabel();
            readStaffLabel(staffLabel, e);
        } else if (tag == "lines") {
            t->setLines(e.readInt());
        } else if (tag == "lineDistance") {
            t->setLineDistance(Spatium(e.readDouble()));
        } else if (tag == "yoffset") {
            t->setYoffset(Spatium(e.readDouble()));
        } else if (tag == "mag") {
            t->setUserMag(e.readDouble());
        } else if (tag == "small") {
            t->setSmall(e.readBool());
        } else if (tag == "stepOffset") {
            t->setStepOffset(e.readInt());
        } else if (tag == "clef") {
            t->setGenClef(e.readInt());
        } else if (tag == "stemless") {
            bool val = e.readInt() != 0;
            t->setStemless(val);
            t->setShowBackTied(!val);        // for compatibility with 2.0.2 scores where this prop
        }                                 // was lacking and controlled by "slashStyle" instead
        else if (tag == "barlines") {
            t->setShowBarlines(e.readInt());
        } else if (tag == "timesig") {
            t->setGenTimesig(e.readInt());
        } else if (tag == "noteheadScheme") {
            t->setNoteHeadScheme(TConv::fromXml(e.readAsciiText(), NoteHeadScheme::HEAD_NORMAL));
        } else if (tag == "instrumentLabelVisibility") {
            t->setInstrumentLabelVisibility(TConv::fromXml(e.readAsciiText(), InstrumentLabelVisibility::AUTO));
        } else if (tag == "keysig") {
            t->setGenKeysig(e.readInt());
        } else if (tag == "ledgerlines") {
            t->setShowLedgerLines(e.readInt());
        } else if (tag == "invisible") {
            t->setInvisible(e.readInt());
        } else if (tag == "color") {
            t->setColor(e.readColor());
        } else if (tag == "durations") {
            t->setGenDurations(e.readBool());
        } else if (tag == "durationFontName") {
            t->setDurationFontName(e.readText());
        } else if (tag == "durationFontSize") {
            t->setDurationFontSize(e.readDouble());
        } else if (tag == "durationFontY") {
            t->setDurationFontUserY(e.readDouble());
        } else if (tag == "fretPresetIdx") {
            t->setFretPresetIdx(e.readInt());
        } else if (tag == "fretFontSize") {
            t->setFretFontSize(e.readDouble());
        } else if (tag == "fretFontY") {
            t->setFretFontUserY(e.readDouble());
        } else if (tag == "fretUseTextStyle") {
            t->setFretUseTextStyle(e.readBool());
        } else if (tag == "fretTextStyle") {
            t->setFretTextStyle(TextStyleType(TConv::fromXml(e.readAsciiText(), TextStyleType::TAB_FRET_NUMBER)));
        } else if (tag == "jianpuTextStyle") {
            t->setJianpuTextStyle(TextStyleType(TConv::fromXml(e.readAsciiText(), TextStyleType::JIANPU_NUMBER)));
        } else if (tag == "symbolRepeat") {
            t->setSymbolRepeat((TablatureSymbolRepeat)e.readInt());
        } else if (tag == "linesThrough") {
            t->setLinesThrough(e.readBool());
        } else if (tag == "minimStyle") {
            t->setMinimStyle((TablatureMinimStyle)e.readInt());
        } else if (tag == "onLines") {
            t->setOnLines(e.readBool());
        } else if (tag == "showRests") {
            t->setShowRests(e.readBool());
        } else if (tag == "stemsDown") {
            t->setStemsDown(e.readBool());
        } else if (tag == "stemsThrough") {
            t->setStemsThrough(e.readBool());
        } else if (tag == "upsideDown") {
            t->setUpsideDown(e.readBool());
        } else if (tag == "showTabFingering") {
            t->setShowTabFingering(e.readBool());
        } else if (tag == "useNumbers") {
            t->setUseNumbers(e.readBool());
        } else if (tag == "showBackTied") {           // must be after reading "slashStyle"/"stemless" prop, as in older
            t->setShowBackTied(e.readBool());            // scores, this prop was lacking and controlled by "slashStyle"
        } else {
            e.unknown();
        }
    }
}

void TRead::read(StaffTypeChange* c, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "StaffType") {
            StaffType* st = new StaffType();
            TRead::read(st, e, ctx);
            // Measure::add() will replace this with a pointer to a copy in the staff
            c->setStaffType(st, true);
        } else if (!readItemProperties(c, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Staff* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Staff* s, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    if (tag == "StaffType") {
        StaffType st;
        TRead::read(&st, e, ctx);
        s->setStaffType(Fraction(0, 1), st);
    } else if (tag == "defaultClef") {           // sets both default transposing and concert clef
        ClefType ct = TConv::fromXml(e.readAsciiText(), ClefType::G);
        s->setDefaultClefType(ClefTypeList(ct, ct));
    } else if (tag == "defaultConcertClef") {
        s->setDefaultClefType(ClefTypeList(TConv::fromXml(e.readAsciiText(), ClefType::G), s->defaultClefType().transposingClef));
    } else if (tag == "defaultTransposingClef") {
        s->setDefaultClefType(ClefTypeList(s->defaultClefType().concertClef, TConv::fromXml(e.readAsciiText(), ClefType::G)));
    } else if (tag == "invisible") {
        s->staffType(Fraction(0, 1))->setInvisible(e.readInt());              // same as: setInvisible(Fraction(0,1)), e.readInt())
    } else if (tag == "hideWhenEmpty") {
        s->setHideWhenEmpty(TConv::fromXml(e.readAsciiText(), AutoOnOff::AUTO));
    } else if (tag == "cutaway") {
        s->setCutaway(e.readInt());
    } else if (tag == "showIfSystemEmpty") {
        s->setShowIfEntireSystemEmpty(e.readInt());
    } else if (tag == "hideSystemBarLine") {
        s->setHideSystemBarLine(e.readInt());
    } else if (tag == "mergeMatchingRests") {
        s->setMergeMatchingRests(TConv::fromXml(e.readAsciiText(), AutoOnOff::AUTO));
    } else if (tag == "isStaffVisible") {
        s->setVisible(e.readBool());
    } else if (tag == "keylist") {
        TRead::read(&s->keyList(), e, ctx);
    } else if (tag == "bracket") { // LEGACY
        Color color = Color::fromString(e.attribute("color"));
        int col = e.intAttribute("col", -1);
        if (col == -1) {
            col = static_cast<int>(ctx.score()->brackets(s->idx()).size());
        }
        EditStaffBrackets::setBracketType(ctx.score(), s->idx(), col, BracketType(e.intAttribute("type", -1)));
        EditStaffBrackets::setBracketSpan(ctx.score(), s->idx(), col, e.intAttribute("span", 0));
        EditStaffBrackets::setBracketVisible(ctx.score(), s->idx(), col, static_cast<bool>(e.intAttribute("visible", 1)));
        BracketItem* bi = ctx.score()->brackets(s->idx()).at(col);
        if (color.isValid()) {
            bi->setColor(color);
        }
        e.readNext();
    } else if (tag == "BracketItem") {
        BracketItem* b = Factory::createBracketItem(s);
        b->setStartStaffIdx(s->idx());
        read(b, e, ctx);
        EditStaffBrackets::insertBracket(ctx.score(), s->idx(), b);
    } else if (tag == "barLineSpan") {
        const int barLineSpan = e.readInt();
        if (barLineSpan < 0) {
            LOGW() << "barLineSpan is negative: " << barLineSpan;
            s->setBarLineSpan(false);
        } else if (barLineSpan > 1) {
            LOGW() << "barLineSpan is > 1: " << barLineSpan;
            s->setBarLineSpan(true);
        } else {
            s->setBarLineSpan(static_cast<bool>(barLineSpan));
        }
    } else if (tag == "barLineSpanFrom") {
        s->setBarLineFrom(e.readInt());
    } else if (tag == "barLineSpanTo") {
        s->setBarLineTo(e.readInt());
    } else if (tag == "distOffset") {
        s->setUserDist(Spatium(e.readDouble()));
    } else if (tag == "mag") {
        /*_userMag =*/
        e.readDouble(0.1, 10.0);
    } else if (tag == "eid") {
        readItemEID(s, e, ctx);
    } else if (tag == "linkedTo") {
        readItemLink(s, e, ctx);
    } else if (tag == "color") {
        s->staffType(Fraction(0, 1))->setColor(e.readColor());
    } else if (tag == "transposeDiatonic") {
        ctx.setTransposeDiatonic(static_cast<int8_t>(e.readInt()));
    } else if (tag == "transposeChromatic") {
        ctx.setTransposeChromatic(static_cast<int8_t>(e.readInt()));
    } else if (tag == "playbackVoice1") {
        s->setPlaybackVoice(0, e.readInt());
    } else if (tag == "playbackVoice2") {
        s->setPlaybackVoice(1, e.readInt());
    } else if (tag == "playbackVoice3") {
        s->setPlaybackVoice(2, e.readInt());
    } else if (tag == "playbackVoice4") {
        s->setPlaybackVoice(3, e.readInt());
    } else if (TRead::readProperty(s, tag, e, ctx, Pid::SHOW_MEASURE_NUMBERS)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(BracketItem* b, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView& tag = xml.name();
        if (tag == "type") {
            b->setBracketType(TConv::fromXml(xml.readAsciiText(), BracketType::NORMAL));
        } else if (readProperty(b, tag, xml, ctx, Pid::BRACKET_SPAN)) {
        } else if (tag == "level") {
            b->setColumn(xml.readInt());
        } else if (readProperty(b, tag, xml, ctx, Pid::VISIBLE)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::GROUP_BRACKET_SHOW_TEXT)) {
        } else if (readProperty(b, tag, xml, ctx, Pid::GROUP_BRACKET_SHOW_BRACKET)) {
        } else if (tag == "StaffLabel") {
            StaffLabel& label = b->label();
            readStaffLabel(label, xml);
        } else {
            xml.unknown();
        }
    }
}

String TRead::readLegacyStaffName(XmlReader& xml)
{
    String name = lineBreakFromTag(xml.readXml());
    if (name.startsWith(u"<html>")) {
        // compatibility to old html implementation:
        name = HtmlParser::parse(name);
    }
    return name;
}

void TRead::readStaffLabel(StaffLabel& item, XmlReader& xml)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(item, xml)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(StaffLabel& item, XmlReader& xml)
{
    AsciiStringView tag = xml.name();

    if (tag == "longName") {
        item.setLongName(lineBreakFromTag(xml.readXml()));
    } else if (tag == "shortName") {
        item.setShortName(lineBreakFromTag(xml.readXml()));
    } else {
        return false;
    }

    return true;
}

void TRead::readInstrumentLabel(InstrumentLabel& item, XmlReader& xml)
{
    while (xml.readNextStartElement()) {
        if (!readProperties(item, xml)) {
            xml.unknown();
        }
    }
}

bool TRead::readProperties(InstrumentLabel& item, XmlReader& xml)
{
    AsciiStringView tag = xml.name();

    if (readProperties(static_cast<StaffLabel&>(item), xml)) {
    } else if (tag == "transposition") {
        item.setTransposition(lineBreakFromTag(xml.readXml()));
    } else if (tag == "showTranspositionLong") {
        item.setShowTranspositionLong(xml.readBool());
    } else if (tag == "showTranspositionShort") {
        item.setShowTranspositionShort(xml.readBool());
    } else if (tag == "number") {
        item.setNumber(xml.readInt());
    } else if (tag == "showNumberLong") {
        item.setShowNumberLong(xml.readBool());
    } else if (tag == "showNumberShort") {
        item.setShowNumberShort(xml.readBool());
    } else if (tag == "useCustomName") {
        item.setUseCustomName(xml.readBool());
    } else if (tag == "customNameLong") {
        item.setCustomNameLong(lineBreakFromTag(xml.readXml()));
    } else if (tag == "customNameShort") {
        item.setCustomNameShort(lineBreakFromTag(xml.readXml()));
    } else if (tag == "allowGroupName") {
        item.setAllowGroupName(xml.readBool());
    } else if (tag == "customNameLongGroup") {
        item.setCustomNameLongGroup(lineBreakFromTag(xml.readXml()));
    } else if (tag == "customNameShortGroup") {
        item.setCustomNameShortGroup(lineBreakFromTag(xml.readXml()));
    } else if (tag == "useCustomGroupName") {
        item.setUseCustomGroupName(xml.readBool());
    } else if (tag == "customNameLongIndividual") {
        item.setCustomNameLongIndividual(lineBreakFromTag(xml.readXml()));
    } else if (tag == "customNameShortIndividual") {
        item.setCustomNameShortIndividual(lineBreakFromTag(xml.readXml()));
    } else if (tag == "useCustomIndividualName") {
        item.setUseCustomIndividualName(xml.readBool());
    } else {
        return false;
    }

    return true;
}

void TRead::read(Stem* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!TRead::readProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

bool TRead::readProperties(Stem* s, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());

    if (TRead::readProperty(s, tag, e, ctx, Pid::USER_LEN)) {
    } else if (TRead::readStyledProperty(s, tag, e, ctx)) {
    } else if (readItemProperties(s, e, ctx)) {
    } else {
        return false;
    }
    return true;
}

void TRead::read(StemSlash* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(StringData* item, XmlReader& e)
{
    item->stringList().clear();
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "frets") {
            item->setFrets(e.readInt());
        } else if (tag == "string") {
            instrString strg;
            strg.open  = e.intAttribute("open", 0);
            strg.useFlat = e.intAttribute("useFlat", 0);
            strg.pitch = e.readInt();
            item->stringList().push_back(strg);
        } else {
            e.unknown();
        }
    }
    if (item->isFiveStringBanjo()) {
        item->configBanjo5thString();
    }
}

void TRead::read(StringTunings* s, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        const AsciiStringView tag(xml.name());

        if (tag == "preset") {
            s->setPreset(xml.readText());
        } else if (tag == "StringData") {
            StringData sd;
            read(&sd, xml);
            s->setStringData(sd);
        } else if (tag == "visibleStrings") {
            s->setVisibleStrings(TConv::fromXml(xml.readText(), std::vector<string_idx_t>()));
        } else if (!readProperties(static_cast<StaffTextBase*>(s), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(System* s, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "SystemDivider") {
            SystemDivider* sd = new SystemDivider(s);
            TRead::read(sd, e, ctx);
            s->add(sd);
        } else {
            e.unknown();
        }
    }
}

void TRead::read(Text* t, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "style") {
            TextStyleType s = TConv::fromXml(e.readAsciiText(), TextStyleType::DEFAULT);
            if (TextStyleType::TUPLET == s) {  // ugly hack for compatibility
                continue;
            }
            t->initTextStyleType(s);
        } else if (!readProperties(toTextBase(t), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(TextLine* l, XmlReader& e, ReadContext& ctx)
{
    bool system =  e.intAttribute("system", 0) == 1;
    l->setSystemFlag(system);
    l->initStyle();
    l->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (readProperty(l, tag, e, ctx, Pid::CENTER_ON_STAFF)) {
        } else if (!readProperties(toTextLineBase(l), e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(l);
    }
}

void TRead::read(TextLineBase* b, XmlReader& e, ReadContext& ctx)
{
    b->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        if (!readProperties(b, e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(b);
    }
}

void TRead::read(Tie* t, XmlReader& xml, ReadContext& ctx)
{
    while (xml.readNextStartElement()) {
        AsciiStringView tag = xml.name();
        if (TRead::readProperty(t, tag, xml, ctx, Pid::TIE_PLACEMENT)) {
        } else if (!readProperties(toSlurTie(t), xml, ctx)) {
            xml.unknown();
        }
    }
}

void TRead::read(TimeSig* s, XmlReader& e, ReadContext& ctx)
{
    int n=0, z1=0, z2=0, z3=0, z4=0;
    bool old = false;

    TimeSigType timeSigType = TimeSigType::NORMAL;
    Fraction sig;
    Fraction stretch(1, 1);
    String numeratorString;
    String denominatorString;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());

        if (tag == "den") {
            old = true;
            n = e.readInt();
        } else if (tag == "nom1") {
            old = true;
            z1 = e.readInt();
        } else if (tag == "nom2") {
            old = true;
            z2 = e.readInt();
        } else if (tag == "nom3") {
            old = true;
            z3 = e.readInt();
        } else if (tag == "nom4") {
            old = true;
            z4 = e.readInt();
        } else if (tag == "subtype") {
            timeSigType = TimeSigType(e.readInt());
        } else if (tag == "showCourtesySig") {
            s->setShowCourtesySig(e.readInt());
        } else if (tag == "sigN") {
            sig.setNumerator(e.readInt());
        } else if (tag == "sigD") {
            sig.setDenominator(e.readInt());
        } else if (tag == "stretchN") {
            stretch.setNumerator(e.readInt());
        } else if (tag == "stretchD") {
            stretch.setDenominator(e.readInt());
        } else if (tag == "textN") {
            numeratorString = e.readText();
        } else if (tag == "textD") {
            denominatorString = e.readText();
        } else if (tag == "Groups") {
            Groups groups;
            TRead::read(&groups, e, ctx);
            s->setGroups(groups);
        } else if (tag == "isCourtesy") {
            s->setIsCourtesy(e.readBool());
        } else if (TRead::readStyledProperty(s, tag, e, ctx)) {
        } else if (!readItemProperties(s, e, ctx)) {
            e.unknown();
        }
    }
    if (old) {
        sig.set(z1 + z2 + z3 + z4, n);
    }
    stretch.reduce();

    s->setSig(sig, timeSigType);
    s->setStretch(stretch);
    s->setNumeratorString(numeratorString);
    s->setDenominatorString(denominatorString);
}

void TRead::read(TremoloTwoChord* t, XmlReader& xml, ReadContext& ctx)
{
    compat::TremoloCompat tc { parentOrDummy(t->chord(), ctx.dummy()) };
    tc.two = t;
    read(&tc, xml, ctx);
}

void TRead::read(TremoloSingleChord* t, XmlReader& xml, ReadContext& ctx)
{
    compat::TremoloCompat tc { parentOrDummy(t->chord(), ctx.dummy()) };
    tc.single = t;
    read(&tc, xml, ctx);
}

void TRead::read(compat::TremoloCompat* tc, XmlReader& e, ReadContext& ctx)
{
    auto item = [](compat::TremoloCompat* tc) -> EngravingItem* {
        if (tc->two) {
            return tc->two;
        }
        return tc->single;
    };

    const Chord* chord = tc->parent.as<Chord>();
    const track_idx_t track = chord ? chord->track() : 0;

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            TremoloType type = TConv::fromXml(e.readAsciiText(), TremoloType::INVALID_TREMOLO);
            if (isTremoloTwoChord(type)) {
                if (!tc->two) {
                    tc->two = Factory::createTremoloTwoChord(tc->parent);
                    tc->two->setTrack(track);
                }
                tc->two->setTremoloType(type);
            } else {
                if (!tc->single) {
                    tc->single = Factory::createTremoloSingleChord(tc->parent);
                    tc->single->setTrack(track);
                }
                tc->single->setTremoloType(type);
            }
        }
        // Style needs special handling other than readStyledProperty()
        // to avoid calling customStyleApplicable() in setProperty(),
        // which cannot be called now because durationType() isn't defined yet.
        else if (tag == "strokeStyle") {
            if (tc->two) {
                tc->two->setTremoloStyle(TremoloStyle(e.readInt()));
                tc->two->setPropertyFlags(Pid::TREMOLO_STYLE, PropertyFlags::UNSTYLED);
            } else {
                UNREACHABLE;
                e.skipCurrentElement();
            }
        } else if (tag == "Fragment") {
            if (tc->two) {
                BeamFragment f = BeamFragment();
                int idx = tc->two->directionIdx();
                tc->two->setUserModified(true);
                double _spatium = tc->two->spatium();
                while (e.readNextStartElement()) {
                    const AsciiStringView tag1(e.name());
                    if (tag1 == "y1") {
                        f.py1[idx] = e.readDouble() * _spatium;
                    } else if (tag1 == "y2") {
                        f.py2[idx] = e.readDouble() * _spatium;
                    } else {
                        e.unknown();
                    }
                }
                tc->two->setBeamFragment(f);
            } else {
                UNREACHABLE;
                e.skipCurrentElement();
            }
        } else if (tag == "play") {
            if (tc->two) {
                tc->two->setPlayTremolo(e.readBool());
            } else if (tc->single) {
                tc->single->setPlayTremolo(e.readBool());
            } else {
                UNREACHABLE;
            }
        } else if (tag == "l1" || tag == "l2") { // ignore: test-mode layout output
            e.skipCurrentElement();
        } else if (TRead::readStyledProperty(item(tc), tag, e, ctx)) {
        } else if (!readItemProperties(item(tc), e, ctx)) {
            e.unknown();
        }
    }
}

static constexpr std::array<Pid, 18> TextBasePropertyId { {
    Pid::TEXT_STYLE,
    Pid::FONT_FACE,
    Pid::FONT_SIZE,
    Pid::TEXT_LINE_SPACING,
    Pid::FONT_STYLE,
    Pid::COLOR,
    Pid::FRAME_TYPE,
    Pid::FRAME_WIDTH,
    Pid::FRAME_PADDING,
    Pid::FRAME_ROUND,
    Pid::FRAME_FG_COLOR,
    Pid::FRAME_BG_COLOR,
    Pid::ALIGN,
    Pid::POSITION,
} };

bool TRead::readTextProperties(TextBase* t, XmlReader& xml, ReadContext& ctx)
{
    if (t->isStaffTextBase()) {
        return readProperties(dynamic_cast<StaffTextBase*>(t), xml, ctx);
    }
    return readProperties(t, xml, ctx);
}

bool TRead::readProperties(TextBase* t, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    for (Pid i : TextBasePropertyId) {
        if (TRead::readProperty(t, tag, e, ctx, i)) {
            if (ctx.mscVersion() >= 470 || tag != "align" || t->isMarker() || t->isJump() || t->isHarmony()) {
                return true;
            }

            t->setPosition(t->align().horizontal);
            if (t->position() != t->propertyDefault(Pid::POSITION).value<AlignH>()) {
                t->setPropertyFlags(Pid::POSITION, PropertyFlags::UNSTYLED);
            }
            return true;
        }
    }

    if (tag == "text") {
        String str = lineBreakFromTag(e.readXml());
        t->setXmlText(str);
        t->checkCustomFormatting(str);
    } else if (tag == "bold") {
        bool val = e.readInt();
        if (val) {
            t->setFontStyle(t->fontStyle() + FontStyle::Bold);
        } else {
            t->setFontStyle(t->fontStyle() - FontStyle::Bold);
        }
        if (t->isStyled(Pid::FONT_STYLE)) {
            t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
        }
    } else if (tag == "italic") {
        bool val = e.readInt();
        if (val) {
            t->setFontStyle(t->fontStyle() + FontStyle::Italic);
        } else {
            t->setFontStyle(t->fontStyle() - FontStyle::Italic);
        }
        if (t->isStyled(Pid::FONT_STYLE)) {
            t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
        }
    } else if (tag == "underline") {
        bool val = e.readInt();
        if (val) {
            t->setFontStyle(t->fontStyle() + FontStyle::Underline);
        } else {
            t->setFontStyle(t->fontStyle() - FontStyle::Underline);
        }
        if (t->isStyled(Pid::FONT_STYLE)) {
            t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
        }
    } else if (tag == "strike") {
        bool val = e.readInt();
        if (val) {
            t->setFontStyle(t->fontStyle() + FontStyle::Strike);
        } else {
            t->setFontStyle(t->fontStyle() - FontStyle::Strike);
        }
        if (t->isStyled(Pid::FONT_STYLE)) {
            t->setPropertyFlags(Pid::FONT_STYLE, PropertyFlags::UNSTYLED);
        }
    } else if (TRead::readProperty(t, tag, e, ctx, Pid::TEXT_LINKED_TO_MASTER)) {
    } else if (readProperty(t, tag, e, ctx, Pid::VOICE_ASSIGNMENT)) {
    } else if (readProperty(t, tag, e, ctx, Pid::DIRECTION)) {
    } else if (readProperty(t, tag, e, ctx, Pid::CENTER_BETWEEN_STAVES)) {
    } else if (readProperty(t, tag, e, ctx, Pid::MUSIC_SYMBOL_SIZE)) {
    } else if (readProperty(t, tag, e, ctx, Pid::MUSICAL_SYMBOLS_SCALE)) {
    } else if (!readItemProperties(t, e, ctx)) {
        return false;
    }
    return true;
}

bool TRead::readProperties(TextLineBase* b, XmlReader& e, ReadContext& ctx)
{
    const AsciiStringView tag(e.name());
    for (Pid i : TextLineBase::textLineBasePropertyIds()) {
        if (TRead::readProperty(b, tag, e, ctx, i)) {
            return true;
        }
    }
    return readProperties(static_cast<SLine*>(b), e, ctx);
}

void TRead::read(Trill* t, XmlReader& e, ReadContext& ctx)
{
    t->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            t->setTrillType(TConv::fromXml(e.readAsciiText(), TrillType::TRILL_LINE));
        } else if (tag == "Ornament") {
            Ornament* ornament = t->ornament();
            if (!ornament) {
                ornament = Factory::createOrnament(toChordRest(t->ownershipParent()));
                t->setOrnament(ornament);
            }
            ornament->setSymId(Ornament::fromTrillType(t->trillType()));
            TRead::read(ornament, e, ctx);
            ornament->setTrack(t->track());
        } else if (tag == "Accidental") {
            Accidental* accidental = Factory::createAccidental(t);
            TRead::read(accidental, e, ctx);
            t->setAccidental(accidental);
            if (t->ornament()) {
                t->ornament()->setTrillOldCompatAccidental(accidental);
            }
        } else if (tag == "ornamentStyle") {
            readProperty(t, e, ctx, Pid::ORNAMENT_STYLE);
        } else if (!readProperties(static_cast<SLine*>(t), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Vibrato* v, XmlReader& e, ReadContext& ctx)
{
    v->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "subtype") {
            v->setVibratoType(TConv::fromXml(e.readAsciiText(), VibratoType::GUITAR_VIBRATO));
        } else if (!readProperties(static_cast<SLine*>(v), e, ctx)) {
            e.unknown();
        }
    }
}

void TRead::read(Volta* v, XmlReader& e, ReadContext& ctx)
{
    v->eraseSpannerSegments();

    while (e.readNextStartElement()) {
        const AsciiStringView tag(e.name());
        if (tag == "endings") {
            v->setEndings(TConv::fromXml(e.readText(), std::vector<int>()));
        } else if (!readProperties(v, e, ctx)) {
            e.unknown();
        }
    }
    if (ctx.mscVersion() < 470) {
        compat::CompatUtils::setTextLineTextPositionFromAlign(v);
    }
}

bool TRead::readProperties(Volta* v, XmlReader& e, ReadContext& ctx)
{
    if (!readProperties(toTextLineBase(v), e, ctx)) {
        return false;
    }

    return true;
}

void TRead::readPageLocks(Score* score, XmlReader& e)
{
    while (e.readNextStartElement()) {
        if (e.name() == "pageLock") {
            readPageLock(score, e);
        } else {
            e.unknown();
        }
    }
}

void TRead::readSystemLocks(Score* score, XmlReader& e)
{
    while (e.readNextStartElement()) {
        if (e.name() == "systemLock") {
            readSystemLock(score, e);
        } else {
            e.unknown();
        }
    }
}

void TRead::readPageLock(Score* score, XmlReader& e)
{
    MeasureBase* startMeas = nullptr;
    MeasureBase* endMeas = nullptr;
    EIDRegister* eidRegister = score->masterScore()->eidRegister();

    while (e.readNextStartElement()) {
        AsciiStringView tag(e.name());
        if (tag == "startMeasure") {
            EID startMeasId = EID::fromStdString(e.readAsciiText());
            startMeas = toMeasureBase(eidRegister->itemFromEID(startMeasId));
        } else if (tag == "endMeasure") {
            EID endMeasId = EID::fromStdString(e.readAsciiText());
            endMeas = toMeasureBase(eidRegister->itemFromEID(endMeasId));
        } else {
            e.unknown();
        }
    }

    IF_ASSERT_FAILED(startMeas && endMeas) {
        return;
    }

    score->addPageLock(new RangeLock(startMeas, endMeas));
}

void TRead::readSystemLock(Score* score, XmlReader& e)
{
    MeasureBase* startMeas = nullptr;
    MeasureBase* endMeas = nullptr;
    EIDRegister* eidRegister = score->masterScore()->eidRegister();

    while (e.readNextStartElement()) {
        AsciiStringView tag(e.name());
        if (tag == "startMeasure") {
            EID startMeasId = EID::fromStdString(e.readAsciiText());
            startMeas = toMeasureBase(eidRegister->itemFromEID(startMeasId));
        } else if (tag == "endMeasure") {
            EID endMeasId = EID::fromStdString(e.readAsciiText());
            endMeas = toMeasureBase(eidRegister->itemFromEID(endMeasId));
        } else {
            e.unknown();
        }
    }

    IF_ASSERT_FAILED(startMeas && endMeas) {
        return;
    }

    score->addSystemLock(new RangeLock(startMeas, endMeas));
}

void TRead::readSystemDividers(Score* score, XmlReader& e, ReadContext& ctx)
{
    while (e.readNextStartElement()) {
        if (e.name() == "system") {
            size_t systemIdx = e.intAttribute("idx");
            while (e.readNextStartElement()) {
                if (e.name() == "SystemDivider") {
                    SystemDivider* divider = new SystemDivider(score->dummy());
                    read(divider, e, ctx);
                    score->addSystemDivider(systemIdx, divider);
                } else {
                    e.unknown();
                }
            }
        } else {
            e.unknown();
        }
    }
}
