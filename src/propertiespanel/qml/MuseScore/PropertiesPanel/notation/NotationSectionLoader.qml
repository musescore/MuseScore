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
pragma ComponentBehavior: Bound   

import QtQuick

import Muse.Ui
import Muse.UiComponents
import MuseScore.PropertiesPanel

import "../common"
import "notes"
import "fermatas"
import "tempos"
import "barlines"
import "sectionbreaks"
import "markers"
import "jumps"
import "keysignatures"
import "accidentals"
import "arpeggios"
import "fretdiagrams"
import "spacers"
import "clefs"
import "lines"
import "stafftype"
import "frames"
import "articulations"
import "ornaments"
import "ambituses"
import "images"
import "chordsymbols"
import "brackets"
import "breaths"
import "timesignatures"
import "bends"
import "tremolobars"
import "mmrests"
import "tremolos"
import "measurerepeats"
import "tuplets"
import "instrumentname"
import "lyrics"
import "rests"
import "dynamics"
import "expressions"
import "stringtunings"
import "symbols"
import "playcounttext"
import "parentheses"

Loader {
    id: root

    property PropertiesPanelAbstractModel model: null

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 0

    readonly property string viewObjectName: root.item ? root.item.objectName : ""

    function forceFocusIn() {
        root.item.focusOnFirst()
    }

    QtObject {
        id: prv

        function componentByType(type) {
            switch (type) {
            case PropertiesPanelAbstractModel.TYPE_NOTE: return noteComp
            case PropertiesPanelAbstractModel.TYPE_BEAM: return noteComp
            case PropertiesPanelAbstractModel.TYPE_NOTEHEAD: return noteComp
            case PropertiesPanelAbstractModel.TYPE_STEM: return noteComp
            case PropertiesPanelAbstractModel.TYPE_HOOK: return noteComp
            case PropertiesPanelAbstractModel.TYPE_NOTEDOT: return noteComp
            case PropertiesPanelAbstractModel.TYPE_FERMATA: return fermataComp
            case PropertiesPanelAbstractModel.TYPE_BREATH_NOTATION: return breathComp
            case PropertiesPanelAbstractModel.TYPE_GLISSANDO: return glissandoComp
            case PropertiesPanelAbstractModel.TYPE_VIBRATO: return vibratoComp
            case PropertiesPanelAbstractModel.TYPE_BOXLINE: return boxLineComp
            case PropertiesPanelAbstractModel.TYPE_SLUR:
            case PropertiesPanelAbstractModel.TYPE_TIE:
            case PropertiesPanelAbstractModel.TYPE_LAISSEZ_VIB:
            case PropertiesPanelAbstractModel.TYPE_PARTIAL_TIE:
            case PropertiesPanelAbstractModel.TYPE_HAMMER_ON_PULL_OFF: return slurAndTieComp
            case PropertiesPanelAbstractModel.TYPE_TEMPO: return tempoComp
            case PropertiesPanelAbstractModel.TYPE_A_TEMPO: return aTempoComp
            case PropertiesPanelAbstractModel.TYPE_TEMPO_PRIMO: return tempoPrimoComp
            case PropertiesPanelAbstractModel.TYPE_BARLINE: return barlineComp
            case PropertiesPanelAbstractModel.TYPE_SECTIONBREAK: return sectionBreakComp
            case PropertiesPanelAbstractModel.TYPE_MARKER: return markerComp
            case PropertiesPanelAbstractModel.TYPE_JUMP: return jumpComp
            case PropertiesPanelAbstractModel.TYPE_KEYSIGNATURE: return keySignatureComp
            case PropertiesPanelAbstractModel.TYPE_ACCIDENTAL: return accidentalComp
            case PropertiesPanelAbstractModel.TYPE_FRET_DIAGRAM: return fretDiagramComp
            case PropertiesPanelAbstractModel.TYPE_SPACER: return spacerComp
            case PropertiesPanelAbstractModel.TYPE_CLEF: return clefComp
            case PropertiesPanelAbstractModel.TYPE_HAIRPIN:
            case PropertiesPanelAbstractModel.TYPE_CRESCENDO:
            case PropertiesPanelAbstractModel.TYPE_DIMINUENDO: return hairpinLineComp
            case PropertiesPanelAbstractModel.TYPE_PEDAL:
            case PropertiesPanelAbstractModel.TYPE_OTTAVA:
            case PropertiesPanelAbstractModel.TYPE_PALM_MUTE:
            case PropertiesPanelAbstractModel.TYPE_LET_RING:
            case PropertiesPanelAbstractModel.TYPE_VOLTA:
            case PropertiesPanelAbstractModel.TYPE_NOTELINE:
            case PropertiesPanelAbstractModel.TYPE_TEXT_LINE: return lineComp
            case PropertiesPanelAbstractModel.TYPE_GRADUAL_TEMPO_CHANGE: return gradualTempoChangeComp
            case PropertiesPanelAbstractModel.TYPE_STAFF_TYPE_CHANGES: return staffTypeComp
            case PropertiesPanelAbstractModel.TYPE_TEXT_FRAME: return textFrameComp
            case PropertiesPanelAbstractModel.TYPE_VERTICAL_FRAME: return verticalFrameComp
            case PropertiesPanelAbstractModel.TYPE_HORIZONTAL_FRAME: return horizontalFrameComp
            case PropertiesPanelAbstractModel.TYPE_FRET_FRAME: return fretFrameComp
            case PropertiesPanelAbstractModel.TYPE_ARTICULATION: return articulationComp
            case PropertiesPanelAbstractModel.TYPE_TAPPING: return articulationComp
            case PropertiesPanelAbstractModel.TYPE_ORNAMENT: return ornamentComp
            case PropertiesPanelAbstractModel.TYPE_AMBITUS: return ambitusComp
            case PropertiesPanelAbstractModel.TYPE_IMAGE: return imageComp
            case PropertiesPanelAbstractModel.TYPE_CHORD_SYMBOL: return chordSymbolComp
            case PropertiesPanelAbstractModel.TYPE_BRACKET: return bracketComp
            case PropertiesPanelAbstractModel.TYPE_TIME_SIGNATURE: return timeSignatureComp
            case PropertiesPanelAbstractModel.TYPE_MMREST: return mmRestComp
            case PropertiesPanelAbstractModel.TYPE_BEND: return bendComp
            case PropertiesPanelAbstractModel.TYPE_TREMOLOBAR: return tremoloBarComp
            case PropertiesPanelAbstractModel.TYPE_TREMOLO: return tremoloComp
            case PropertiesPanelAbstractModel.TYPE_MEASURE_REPEAT: return measureRepeatComp
            case PropertiesPanelAbstractModel.TYPE_TUPLET: return tupletComp
            case PropertiesPanelAbstractModel.TYPE_INSTRUMENT_NAME: return instrumentNameComp
            case PropertiesPanelAbstractModel.TYPE_LYRICS: return lyricsComp
            case PropertiesPanelAbstractModel.TYPE_LYRICS_LINE: return lyricsLineComp
            case PropertiesPanelAbstractModel.TYPE_PARTIAL_LYRICS_LINE: return lyricsLineComp
            case PropertiesPanelAbstractModel.TYPE_REST: return restComp
            case PropertiesPanelAbstractModel.TYPE_REST_BEAM: return restComp
            case PropertiesPanelAbstractModel.TYPE_DYNAMIC: return dynamicComp
            case PropertiesPanelAbstractModel.TYPE_EXPRESSION: return expressionComp
            case PropertiesPanelAbstractModel.TYPE_STRING_TUNINGS: return stringTuningsComp
            case PropertiesPanelAbstractModel.TYPE_SYMBOL: return symbolComp
            case PropertiesPanelAbstractModel.TYPE_PLAY_COUNT_TEXT: return playCountTextComp
            case PropertiesPanelAbstractModel.TYPE_ARPEGGIO_NOTATION: return arpeggioNotationComp
            case PropertiesPanelAbstractModel.TYPE_CHORD_BRACKET: return arpeggioComp
            case PropertiesPanelAbstractModel.TYPE_PARENTHESIS: return parenthesisComp
            }

            return null
        }
    }

    sourceComponent: root.model ? prv.componentByType(root.model.modelType) : null

    Component {
        id: noteComp
        NoteSettings { 
            model: root.model as NoteSettingsProxyModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: fermataComp
        FermataSettings { 
            model: root.model as FermataSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: breathComp
        BreathSettings {
            model: root.model as BreathSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: glissandoComp
        GlissandoSettings { 
            model: root.model as GlissandoSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: vibratoComp
        VibratoSettings { 
            model: root.model as VibratoSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: boxLineComp
        BoxLineSettings {
            model: root.model as BoxLineSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: slurAndTieComp
        SlurAndTieSettings { 
            model: root.model as SlurAndTieSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: tempoComp
        TempoSettings { 
            model: root.model as TempoSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: aTempoComp
        TempoRestorePreviousSettings {  
            model: root.model as TempoSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: tempoPrimoComp
        TempoRestorePreviousSettings {  
            model: root.model as TempoSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: barlineComp
        BarlineSettings { 
            model: root.model as BarlineSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: sectionBreakComp
        SectionBreakSettings { 
            model: root.model as SectionBreakSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: markerComp
        MarkerSettings { 
            model: root.model as MarkerSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: jumpComp
        JumpSettings { 
            model: root.model as JumpSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: keySignatureComp
        KeySignatureSettings { 
            model: root.model as KeySignatureSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: accidentalComp
        AccidentalSettings { 
            model: root.model as AccidentalSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: fretDiagramComp
        FretDiagramSettings { 
            model: root.model as FretDiagramSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: spacerComp
        SpacerSettings { 
            model: root.model as SpacerSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: clefComp
        ClefSettings { 
            model: root.model as ClefSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: lineComp
        LineSettings { 
            model: root.model as TextLineSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: hairpinLineComp
        HairpinLineSettings { 
            model: root.model as HairpinLineSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: gradualTempoChangeComp
        GradualTempoChangeSettings {    
            model: root.model as GradualTempoChangeSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: staffTypeComp
        StaffTypeSettings { 
            model: root.model as StaffTypeSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: textFrameComp
        TextFrameSettings { 
            model: root.model as TextFrameSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: verticalFrameComp
        VerticalFrameSettings { 
            model: root.model as VerticalFrameSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: horizontalFrameComp
        HorizontalFrameSettings { 
            model: root.model as HorizontalFrameSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: fretFrameComp
        FretFrameSettings { 
            model: root.model as FretFrameSettingsProxyModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: articulationComp
        ArticulationSettings {  
            model: root.model as ArticulationSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: ornamentComp
        OrnamentSettings {  
            model: root.model as OrnamentSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: ambitusComp
        AmbitusSettings { 
            model: root.model as AmbitusSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: imageComp
        ImageSettings { 
            model: root.model as ImageSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: chordSymbolComp
        ChordSymbolSettings { 
            model: root.model as ChordSymbolSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: bracketComp
        BracketSettings {   
            model: root.model as BracketSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: timeSignatureComp
        TimeSignatureSettings { 
            model: root.model as TimeSignatureSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: mmRestComp
        MMRestSettings { 
            model: root.model as MMRestSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: bendComp
        BendSettings { 
            model: root.model as BendSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: tremoloBarComp
        TremoloBarSettings { 
            model: root.model as TremoloBarSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: tremoloComp
        TremoloSettings { 
            model: root.model as TremoloSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: measureRepeatComp
        MeasureRepeatSettings { 
            model: root.model as MeasureRepeatSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: tupletComp
        TupletSettings { 
            model: root.model as TupletSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: instrumentNameComp
        InstrumentNameSettings { 
            model: root.model as InstrumentNameSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: lyricsComp
        LyricsSettings { 
            model: root.model as LyricsSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: lyricsLineComp
        LyricsLineSettings {
            model: root.model as LyricsLineSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: restComp
        RestSettings { 
            model: root.model as RestSettingsProxyModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: dynamicComp
        DynamicsSettings { 
            model: root.model as DynamicsSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: expressionComp
        ExpressionSettings { 
            model: root.model as ExpressionSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: stringTuningsComp
        StringTuningsSettings { 
            model: root.model as StringTuningsSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: symbolComp
        SymbolSettings {    
            model: root.model as SymbolSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: playCountTextComp
        PlayCountSettings { 
            model: root.model as PlayCountTextSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: arpeggioNotationComp
        ArpeggioSettings {
            model: root.model as ArpeggioSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: arpeggioComp
        ChordBracketSettings {
            model: root.model as ChordBracketSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }

    Component {
        id: parenthesisComp
        ParenthesisSettings {
            model: root.model as ParenthesisSettingsModel
            navigationPanel: root.navigationPanel
            navigationRowStart: root.navigationRowStart
        }
    }
}
