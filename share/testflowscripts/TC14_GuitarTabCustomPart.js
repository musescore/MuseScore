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

var NewScore = require("steps/NewScore.js")
var Instruments = require("steps/Instruments.js")
var Navigation = require("steps/Navigation.js")
var ScoreContent = require("steps/ScoreContent.js")
var Parts = require("steps/Parts.js")
var Home = require("steps/Home.js")
var Project = require("steps/Project.js")
var Score = require("steps/Score.js")
var NoteInput = require("steps/NoteInput.js")
var Palette = require("steps/Palette.js")
var UndoRedo = require("steps/UndoRedo.js")
var Commands = require("steps/Commands.js")
var engraving = require("MuseApi.Engraving")

const FILE_NAME = "TC14_GuitarTabCustomPart.mscz"

const OPEN_PARTS_COMMAND = "command://notation/open-parts"
const ADD_CHORD_SYMBOL_COMMAND = "command://notation/add-chord-symbol"
const ADD_FRETBOARD_DIAGRAM_COMMAND = "command://notation/add-fretboard-diagram"
const INSERT_FRET_FRAME_COMMAND = "command://notation/insert-fretframe"
const DELETE_COMMAND = "command://notation/delete"

const GUITAR = "guitar-nylon"
const VOICE = "voice"
const PIANO = "piano"

//! NOTE The name of the guitar's standard staff in the Instruments panel (its tab staff is "[LINK] Tablature")
const GUITAR_STANDARD_STAFF_ROW = "Treble clef 8va bassa"

//! NOTE A whole 4/4 measure
const MEASURE_TICKS = 1920

function log(msg)
{
    api.log.info("[testflow] " + msg)
}

function expect(ok, msg)
{
    if (!ok) {
        api.testflow.fatal(msg)
    }
}

function expectEqual(expected, actual, what)
{
    expect(expected === actual, what + ": expected [" + expected + "], got [" + actual + "]")
    log(what + ": OK [" + actual + "]")
}

function waitForProject(timeoutMsec)
{
    for (var waited = 0; waited < timeoutMsec; waited += 100) {
        if (Project.isOpened() && engraving.curScore) {
            return true
        }
        api.testflow.sleep(100)
    }
    return false
}

//! NOTE The instruments of a score, top to bottom, e.g. "piano,guitar-nylon,voice"
function instrumentOrder(score)
{
    var ids = []
    for (var i = 0; i < score.parts.length; ++i) {
        ids.push(score.parts[i].instrumentId)
    }
    return ids.join(",")
}

//! NOTE Every staff of a score with its instrument, kind and visibility,
//! e.g. "voice shown, guitar-nylon HIDDEN, guitar-nylon tab shown"
function staffList(score)
{
    var staves = []
    for (var i = 0; i < score.staves.length; ++i) {
        var st = score.staves[i]
        //! NOTE A guitar part has its standard staff first, then the tab staff
        var isTab = st.part.hasTabStaff && st.part.hasPitchedStaff && i > 0
                    && score.staves[i - 1].part.instrumentId === st.part.instrumentId
        staves.push(st.part.instrumentId + (isTab ? " tab" : "") + (st.show ? " shown" : " HIDDEN"))
    }
    return staves.join(", ")
}

//! NOTE The first staff of an instrument in a score
function firstStaffOf(score, instrumentId)
{
    for (var i = 0; i < score.parts.length; ++i) {
        if (score.parts[i].instrumentId === instrumentId) {
            return Math.floor(score.parts[i].startTrack / 4)
        }
    }
    api.testflow.fatal("no " + instrumentId + " in the score")
    return -1
}

function guitarTrack()
{
    return firstStaffOf(engraving.curScore, GUITAR) * 4
}

//! NOTE The only part of the main score
function thePart()
{
    var parts = Parts.list()
    expect(parts.length === 1, "expected 1 part, got " + parts.length)
    return parts[0].score
}

function annotationAt(score, tick, type)
{
    for (var m = score.firstMeasure; m; m = m.nextMeasure) {
        for (var seg = m.firstSegment; seg; seg = seg.nextInMeasure) {
            if (seg.tick !== tick) {
                continue
            }
            var anns = seg.annotations
            for (var i = 0; i < anns.length; ++i) {
                if (anns[i].type === type) {
                    return anns[i]
                }
            }
        }
    }
    return null
}

//! NOTE Fretboard diagrams of a score with their chords, e.g. "C@0, G@1920"
function fretDiagrams(score)
{
    var found = []
    for (var m = score.firstMeasure; m; m = m.nextMeasure) {
        for (var seg = m.firstSegment; seg; seg = seg.nextInMeasure) {
            var anns = seg.annotations
            for (var i = 0; i < anns.length; ++i) {
                if (anns[i].type === engraving.Element.FRET_DIAGRAM) {
                    found.push(anns[i].harmonyPlainText + "@" + seg.tick)
                }
            }
        }
    }
    return found.join(", ")
}

function keyOf(score)
{
    var cursor = score.newCursor()
    cursor.track = 0
    cursor.rewind(0)
    return cursor.keySignature
}

function timeSigOf(score)
{
    var ts = score.firstMeasure ? score.firstMeasure.timesigActual : null
    return ts ? ts.numerator + "/" + ts.denominator : "?"
}

//! NOTE What this test changes in a score, as one line, so two states can be compared
function stateOf(score)
{
    return "instruments " + instrumentOrder(score) + "; staves " + staffList(score)
           + "; fretboard diagrams [" + fretDiagrams(score) + "]; key " + keyOf(score) + "; time " + timeSigOf(score)
}

//! NOTE The row of a named control in the Instruments panel
function rowOf(name)
{
    var controls = api.navigation.controls("NavigationLeftPanel", "LayoutPanelTree")
    for (var i = 0; i < controls.length; ++i) {
        if (controls[i].name === name) {
            return controls[i].index.row
        }
    }
    api.testflow.fatal("no row named '" + name + "' in the Instruments panel")
    return -1
}

//! NOTE Clicks the eye (visibility) button of a row in the Instruments panel.
//! Column 0 is the row's name, column 1 its eye button
function clickEye(name)
{
    api.navigation.goToControl("NavigationLeftPanel", "LayoutPanelTree", [rowOf(name), 1], 2000)
    api.navigation.trigger()
    api.testflow.sleep(1000)
}

//! NOTE The [row, column] positions used by more than one control in the Instruments panel
function duplicatePositions()
{
    var seen = {}
    var dups = []
    var controls = api.navigation.controls("NavigationLeftPanel", "LayoutPanelTree")
    for (var i = 0; i < controls.length; ++i) {
        var key = controls[i].index.row + "," + controls[i].index.column
        if (seen[key]) {
            dups.push(key)
        }
        seen[key] = true
    }
    return dups
}

//! NOTE The row of a name in the panel, or -1 (without failing)
function findRow(name)
{
    var controls = api.navigation.controls("NavigationLeftPanel", "LayoutPanelTree")
    for (var i = 0; i < controls.length; ++i) {
        if (controls[i].name === name) {
            return controls[i].index.row
        }
    }
    return -1
}

//! NOTE Clicks the expand button (column 2) of an instrument row, to show its staves.
//! The rows below are renumbered after that, and until it is done a click by row can land
//! on the wrong row (e.g. the eye of the next instrument), so wait for it
function expandInstrument(name, firstStaff, nextInstrument)
{
    api.navigation.goToControl("NavigationLeftPanel", "LayoutPanelTree", [rowOf(name), 2], 2000)
    api.navigation.trigger()
    for (var waited = 0; waited < 5000; waited += 100) {
        var staffRow = findRow(firstStaff)
        if (staffRow !== -1 && findRow(nextInstrument) > staffRow && duplicatePositions().length === 0) {
            //! NOTE A little extra time for the buttons to take their new rows
            api.testflow.sleep(500)
            return
        }
        api.testflow.sleep(100)
    }
    api.testflow.fatal("after expanding " + name + ", the Instruments panel rows did not settle (duplicate positions: "
                       + duplicatePositions().join(" ") + ")")
}

//! NOTE Adds one chord symbol: type it, then Esc
function addChordSymbol(tick, text)
{
    Score.focusIn()
    ScoreContent.selectAt(guitarTrack(), tick)
    api.dispatcher.dispatch(ADD_CHORD_SYMBOL_COMMAND)
    api.testflow.sleep(300)
    api.keyboard.text(text)
    api.shortcuts.activate("Esc")
    api.testflow.sleep(300)
}

//! NOTE A fretboard diagram is added to the selected chord symbol and shows that chord
function addFretDiagram(tick)
{
    Score.focusIn()
    var harmony = annotationAt(engraving.curScore, tick, engraving.Element.HARMONY)
    expect(harmony, "no chord symbol at tick " + tick + " to add a fretboard diagram to")
    engraving.curScore.selection.select(harmony)
    api.testflow.seeChanges()
    api.dispatcher.dispatch(ADD_FRETBOARD_DIAGRAM_COMMAND)
    api.testflow.sleep(500)
    api.shortcuts.activate("Esc")
    api.testflow.sleep(200)
}

function applyPaletteCell(palette, cell, tick)
{
    Score.focusIn()
    ScoreContent.selectAt(guitarTrack(), tick || 0)
    api.testflow.seeChanges()
    Palette.togglePalette(palette)
    api.testflow.seeChanges()
    expect(Navigation.hasControl("NavigationLeftPanel", "PalettesTree", cell), "no '" + cell + "' in the " + palette + " palette")
    api.navigation.goToControl("NavigationLeftPanel", "PalettesTree", cell, 2000)
    api.navigation.trigger()
    api.testflow.sleep(500)
    Palette.togglePalette(palette)
}

//! NOTE Actual length of the first `count` measures, as "3/4 3/4 3/8"
function measureLengths(score, count)
{
    var m = score.firstMeasure
    var out = []
    for (var i = 0; i < count && m; ++i) {
        out.push(m.timesigActual.numerator + "/" + m.timesigActual.denominator)
        m = m.nextMeasure
    }
    return out.join(" ")
}

//! NOTE The chord lines of a staff (pitches and lengths), without the staff's other content
function chordLines(score, staff)
{
    return ScoreContent.contentLines(score, staff).filter(function(l) { return l.indexOf("chord") !== -1 })
}

//! NOTE Every fretboard diagram of a score in full: chord, dots, markers and barres
function fretDiagramLines(score)
{
    var lines = []
    for (var m = score.firstMeasure; m; m = m.nextMeasure) {
        for (var seg = m.firstSegment; seg; seg = seg.nextInMeasure) {
            var anns = seg.annotations
            for (var i = 0; i < anns.length; ++i) {
                var fd = anns[i]
                if (fd.type === engraving.Element.FRET_DIAGRAM) {
                    lines.push("fretboard diagram @" + seg.tick + " staff " + fd.staffIdx + " " + fd.harmonyPlainText
                               + " strings " + fd.strings + " frets " + fd.frets + " offset " + fd.fretOffset
                               + " dots " + JSON.stringify(fd.dots()) + " markers " + JSON.stringify(fd.markers())
                               + " barres " + JSON.stringify(fd.barres()))
                }
            }
        }
    }
    return lines
}

//! NOTE The key at every measure and the string/fret of every note, one line of each per staff
function staffLines(score)
{
    var lines = []
    var cursor = score.newCursor()
    for (var s = 0; s < score.nstaves; ++s) {
        cursor.track = s * 4
        var keys = []
        for (var m = score.firstMeasure; m; m = m.nextMeasure) {
            cursor.rewindToTick(m.firstSegment.tick)
            keys.push(cursor.keySignature)
        }
        var frets = []
        cursor.rewind(0)
        while (cursor.segment) {
            var el = cursor.element
            if (el && el.type === engraving.Element.CHORD) {
                for (var n = 0; n < el.notes.length; ++n) {
                    frets.push(el.notes[n].string + "/" + el.notes[n].fret)
                }
            }
            cursor.next()
        }
        lines.push("staff " + s + " keys " + keys.join(" "), "staff " + s + " string/fret " + frets.join(" "))
    }
    return lines
}

//! NOTE Everything compared after reopening, for the score or the part
function savedLinesOf(score)
{
    return [stateOf(score), "measure lengths " + measureLengths(score, score.nmeasures)]
           .concat(ScoreContent.contentLines(score), staffLines(score), fretDiagramLines(score))
}

//! NOTE What the test expects at the end, before undo all
var finalScoreState = ""
var finalPartState = ""
var finalScoreLines = []
var finalPartLines = []

//! NOTE What was saved, to compare after reopening
var savedScore = []
var savedPart = []
var savedPartTitle = ""

//! NOTE The template's content, to compare with after undo all
var templateLines = []

var testCase = {
    name: "TC14: Guitar + Tablature with a custom part",
    description: "Start from the Guitar + Tablature template, add Voice and Piano, make a custom part with Voice and the guitar tab only, "
                 + "reorder instruments in the part and in the score, add notes, chord symbols, fretboard diagrams and a legend, "
                 + "change key and time signatures, delete and add a fretboard diagram, then undo all and redo all, save, close and reopen",
    steps: [
        {name: "Close score (if opened) and go to home to start", func: function() {
            Project.closeIfOpened()
            Home.goToHome()
        }},
        {name: "Open New Score Dialog", func: function() {
            NewScore.openNewScoreDialog()
        }},
        {name: "Choose the Guitar + Tablature template", func: function() {
            NewScore.selectTab("templates")
            //! NOTE Moving to a category or template only focuses it, so trigger both
            Navigation.triggerControl("NewScoreDialog", "Category", "Solo")
            api.testflow.sleep(500)
            Navigation.triggerControl("NewScoreDialog", "Template", "Guitar + Tablature")
            api.testflow.sleep(300)
        }},
        {name: "Create the score", func: function() {
            NewScore.done()
            expect(waitForProject(5000), "no score is opened")
            expectEqual(GUITAR + " shown, " + GUITAR + " tab shown", staffList(engraving.curScore), "template staves")
            templateLines = ScoreContent.contentLines(engraving.curScore)
        }},
        {name: "Add Voice and Piano", func: function() {
            Instruments.openAddInstrumentsDialog()
            Instruments.chooseInstrument("Vocals", "Voice")
            Instruments.chooseInstrument("Keyboards", "Piano")
            Instruments.doneAddInstruments()
            api.testflow.sleep(1000)
            //! NOTE New instruments go in score order
            expectEqual([PIANO, GUITAR, VOICE].join(","), instrumentOrder(engraving.curScore), "score instruments after adding")
        }},
        {name: "Create a new part and open it", func: function() {
            api.dispatcher.dispatch(OPEN_PARTS_COMMAND)
            Navigation.popupOpened("PartsControlPanel")
            Navigation.goToControlInPopup("PartsControlPanel", "CreateNewPartButton")
            api.navigation.trigger()
            api.testflow.sleep(500)
            Navigation.goToControlInPopup("ButtonBox", "Open selected")
            api.navigation.trigger()
            api.testflow.sleep(1500)
            //! NOTE A new part starts empty, and opens in its own tab
            expectEqual(1, Parts.list().length, "parts after creating one")
            expectEqual(0, engraving.curScore.nstaves, "staves in the new (current) part")
        }},
        {name: "Show Voice and Guitar in the part with their eye buttons", func: function() {
            Instruments.openInstrumentsPanel()
            //! NOTE A part lists only its own instruments until "Show other instruments" is pressed
            Navigation.triggerControl("NavigationLeftPanel", "LayoutPanelOtherInstruments", "ShowOtherInstruments")
            api.testflow.sleep(500)
            clickEye("Voice")
            clickEye("Guitar")
            expectEqual(GUITAR + " shown, " + GUITAR + " tab shown, " + VOICE + " shown", staffList(engraving.curScore), "part staves")
        }},
        {name: "Hide the guitar standard staff in the part", func: function() {
            expandInstrument("Guitar", GUITAR_STANDARD_STAFF_ROW, "Voice")
            clickEye(GUITAR_STANDARD_STAFF_ROW)
            expectEqual(GUITAR + " HIDDEN, " + GUITAR + " tab shown, " + VOICE + " shown", staffList(engraving.curScore),
                        "part staves after hiding the guitar standard staff")
        }},
        {name: "Move Voice up in the part", func: function() {
            Instruments.goToInstrument("Voice")
            api.navigation.trigger() // select the instrument
            //! NOTE Up is only enabled once the selection has reached the header
            api.testflow.sleep(500)
            Navigation.triggerControl("NavigationLeftPanel", "InstrumentsHeader", "Up")
            api.testflow.sleep(500)
            expectEqual(VOICE + " shown, " + GUITAR + " HIDDEN, " + GUITAR + " tab shown", staffList(engraving.curScore),
                        "part staves after moving Voice up")
            Parts.goToMainScore()
            //! NOTE The part's order doesn't change the score
            expectEqual([PIANO, GUITAR, VOICE].join(","), instrumentOrder(engraving.curScore), "score instruments after reordering the part")
        }},
        {name: "Move Guitar up in the score", func: function() {
            //! NOTE Guitar stays above Voice in the score, the opposite of the part,
            //! so the part check below fails if the score order is copied to the part
            Instruments.goToInstrument("Guitar")
            api.navigation.trigger() // select the instrument
            api.testflow.sleep(500)
            Navigation.triggerControl("NavigationLeftPanel", "InstrumentsHeader", "Up")
            api.testflow.sleep(500)
            expectEqual([GUITAR, PIANO, VOICE].join(","), instrumentOrder(engraving.curScore), "score instruments after moving Guitar up")
            //! NOTE The score's order doesn't change the part
            expectEqual(VOICE + " shown, " + GUITAR + " HIDDEN, " + GUITAR + " tab shown", staffList(thePart()),
                        "part staves after reordering the score")
        }},
        {name: "Put guitar notes: C E G C G B D G", func: function() {
            Score.focusIn()
            ScoreContent.selectAt(guitarTrack(), 0)
            NoteInput.chooseDefaultMode()
            NoteInput.chooseNoteDuration(Commands.SET_DURATION_QUARTER_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_C_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_E_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_G_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_C_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_G_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_B_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_D_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_G_COMMAND)
            NoteInput.turnoffDefaultMode()
            api.testflow.seeChanges()

            var staff = firstStaffOf(engraving.curScore, GUITAR)
            var standard = chordLines(engraving.curScore, staff)
            expectEqual(8, standard.length, "guitar notes")
            //! NOTE The tab staff is linked to the standard staff, so it has the same notes
            ScoreContent.expectSameLines(standard, chordLines(engraving.curScore, staff + 1), "tab staff notes")
        }},
        {name: "Add chord symbols C and G", func: function() {
            addChordSymbol(0, "C")
            addChordSymbol(MEASURE_TICKS, "G")
            var c = annotationAt(engraving.curScore, 0, engraving.Element.HARMONY)
            var g = annotationAt(engraving.curScore, MEASURE_TICKS, engraving.Element.HARMONY)
            expectEqual("C", c ? c.plainText : "none", "chord symbol at the first measure")
            expectEqual("G", g ? g.plainText : "none", "chord symbol at the second measure")
        }},
        {name: "Add fretboard diagrams to both chords", func: function() {
            addFretDiagram(0)
            addFretDiagram(MEASURE_TICKS)
            expectEqual("C@0, G@" + MEASURE_TICKS, fretDiagrams(engraving.curScore), "fretboard diagrams in the score")
            expectEqual("C@0, G@" + MEASURE_TICKS, fretDiagrams(thePart()), "fretboard diagrams in the part")
        }},
        {name: "Add a fretboard diagram legend", func: function() {
            ScoreContent.selectAt(guitarTrack(), 0)
            api.dispatcher.dispatch(INSERT_FRET_FRAME_COMMAND)
            api.testflow.sleep(500)
            var sel = engraving.curScore.selection.elements
            expect(sel.length > 0 && sel[0].type === engraving.Element.FBOX,
                   "after adding a legend, expected the legend (FBox) to be selected, got " + (sel.length ? sel[0].name : "nothing"))
            log("legend added: OK")
        }},
        {name: "Change the key signature to G major", func: function() {
            applyPaletteCell("Key signatures", "G major / E minor")
            expectEqual(1, keyOf(engraving.curScore), "key in the score (sharps)")
            expectEqual(1, keyOf(thePart()), "key in the part (sharps)")
        }},
        {name: "Change the time signature to 3/4", func: function() {
            applyPaletteCell("Time signatures", "3/4")
            expectEqual("3/4", timeSigOf(engraving.curScore), "time signature in the score")
            expectEqual("3/4", timeSigOf(thePart()), "time signature in the part")
        }},
        {name: "Change measure 3 to 3/8: the last note is split across the barline and tied", func: function() {
            var staff = firstStaffOf(engraving.curScore, GUITAR)
            var before = chordLines(engraving.curScore, staff)
            expectEqual(8, before.length, "guitar notes before")
            //! NOTE In 3/4 measure 3 starts at 2880 with D, G (quarters). In 3/8 it ends at 3600,
            //! so G (3360-3840) becomes an eighth tied over the barline to another eighth
            applyPaletteCell("Time signatures", "3/8", 2880)
            api.testflow.seeChanges()
            expectEqual("3/4 3/4 3/8 3/8", measureLengths(engraving.curScore, 4), "measures 1-4 in the score")
            expectEqual("3/4 3/4 3/8 3/8", measureLengths(thePart(), 4), "measures 1-4 in the part")
            var after = chordLines(engraving.curScore, staff)
            expectEqual(9, after.length, "guitar notes after")
            ScoreContent.expectSameLines(before.slice(0, 7), after.slice(0, 7), "first seven notes unchanged")
            var original = before[7].match(/@3360 len 480 notes (\d+)$/)
            expect(original, "expected the last note to be a quarter at 3360 before the change, got [" + before[7] + "]")
            var first = after[7].match(/@3360 len 240 notes (\d+)~$/)
            var second = after[8].match(/@3600 len 240 notes (\d+)$/)
            expect(first && second && first[1] === original[1] && second[1] === original[1],
                   "expected G (" + original[1] + ") split into two tied eighths at 3360 and 3600, got ["
                   + after[7] + "] [" + after[8] + "]")
            log("G split and tied over the barline: OK [" + after[7] + "] [" + after[8] + "]")
            ScoreContent.expectSameLines(after, chordLines(engraving.curScore, staff + 1), "tab staff notes")
        }},
        {name: "Delete the first fretboard diagram and add it again", func: function() {
            //! NOTE Read the positions again: the time signature change could move them
            var before = fretDiagrams(engraving.curScore)
            var fd = annotationAt(engraving.curScore, 0, engraving.Element.FRET_DIAGRAM)
            expect(fd, "no fretboard diagram at the start to delete")
            Score.focusIn()
            engraving.curScore.selection.select(fd)
            api.testflow.seeChanges()
            api.dispatcher.dispatch(DELETE_COMMAND)
            api.testflow.sleep(500)
            var afterDelete = fretDiagrams(engraving.curScore)
            expect(afterDelete.split(", ").length === 1 && afterDelete.indexOf("@0") === -1,
                   "after deleting the first fretboard diagram, got [" + afterDelete + "]")
            log("fretboard diagram deleted: OK [" + afterDelete + "]")
            addFretDiagram(0)
            expectEqual(before, fretDiagrams(engraving.curScore), "fretboard diagrams after adding it again")
            expectEqual(before, fretDiagrams(thePart()), "fretboard diagrams in the part after adding it again")
        }},
        {name: "Check the part matches the score", func: function() {
            var score = engraving.curScore
            var part = thePart()
            expectEqual(VOICE + " shown, " + GUITAR + " HIDDEN, " + GUITAR + " tab shown", staffList(part), "part staves")
            var voice = firstStaffOf(score, VOICE)
            var guitar = firstStaffOf(score, GUITAR)
            ScoreContent.expectSameLines(ScoreContent.contentLines(score, voice), ScoreContent.contentLines(part, 0), "part Voice staff")
            ScoreContent.expectSameLines(ScoreContent.contentLines(score, guitar), ScoreContent.contentLines(part, 1), "part guitar staff")
            ScoreContent.expectSameLines(ScoreContent.contentLines(score, guitar + 1), ScoreContent.contentLines(part, 2), "part guitar tab staff")

            finalScoreState = stateOf(score)
            finalPartState = stateOf(part)
            finalScoreLines = ScoreContent.contentLines(score)
            finalPartLines = ScoreContent.contentLines(part)
            log("score before undo all: " + finalScoreState)
            log("part before undo all: " + finalPartState)
        }},
        {name: "Undo all", func: function() {
            Parts.goToMainScore()
            //! NOTE The number of steps depends on how commands are grouped, so it is not checked
            UndoRedo.undoAll()
            api.testflow.seeChanges()
            expectEqual(0, Parts.list().length, "parts after undo all")
            expectEqual(GUITAR + " shown, " + GUITAR + " tab shown", staffList(engraving.curScore), "staves after undo all")
            expectEqual("", fretDiagrams(engraving.curScore), "fretboard diagrams after undo all")
            expectEqual(0, keyOf(engraving.curScore), "key after undo all")
            expectEqual("4/4", timeSigOf(engraving.curScore), "time signature after undo all")
            ScoreContent.expectSameLines(templateLines, ScoreContent.contentLines(engraving.curScore), "score content after undo all")
        }},
        {name: "Redo all", func: function() {
            UndoRedo.redoAll()
            api.testflow.seeChanges()
            expectEqual(finalScoreState, stateOf(engraving.curScore), "score after redo all")
            expectEqual(finalPartState, stateOf(thePart()), "part after redo all")
            ScoreContent.expectSameLines(finalScoreLines, ScoreContent.contentLines(engraving.curScore), "score content after redo all")
            ScoreContent.expectSameLines(finalPartLines, ScoreContent.contentLines(thePart()), "part content after redo all")
        }},
        {name: "Save", func: function() {
            savedScore = savedLinesOf(engraving.curScore)
            savedPart = savedLinesOf(thePart())
            savedPartTitle = Parts.list()[0].title
            api.testflow.saveProject(FILE_NAME)
            api.testflow.seeChanges()
        }},
        {name: "Close", func: function() {
            api.dispatcher.dispatch(Commands.PROJECT_CLOSE_COMMAND)
            api.testflow.seeChanges()
            //! NOTE If the score wasn't saved, a "save changes?" question would keep it open
            expect(!Project.isOpened(), "the score is still open after closing")
        }},
        {name: "Reopen from Recent scores", func: function() {
            Home.goToHome()
            api.testflow.seeChanges()
            Home.openLastProject()
            expect(waitForProject(10000), "the score did not reopen")
            api.testflow.seeChanges()
            Parts.goToMainScore()
        }},
        {name: "Check the reopened score and part", func: function() {
            ScoreContent.expectSameLines(savedScore, savedLinesOf(engraving.curScore), "after reopen, score")
            ScoreContent.expectSameLines(savedPart, savedLinesOf(thePart()), "after reopen, part")
            expectEqual(savedPartTitle, Parts.list()[0].title, "part name after reopen")
        }}
    ]
};

function main()
{
    api.testflow.setInterval(500)
    api.testflow.runTestCase(testCase)
}
