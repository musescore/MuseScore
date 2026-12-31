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

//! NOTE Covers C064 (concert pitch on/off), C065 (note entry in both pitch modes),
//! C066 (key changes with transposing instruments), C067 (respelling), C068 (transposing a selection),
//! C069 (copy and paste between instruments), C072 (concert pitch in parts), adding an instrument (C012) and removing it
//! from the Testflow Coverage sheet.
//! Each note is described as pitch/tpc1/tpc2: sounding pitch, concert spelling, written spelling.
//! tpc: 14 = C, +1 = a fifth up (15 = G, 16 = D ... 20 = F♯, 21 = C♯), -1 = a fifth down (13 = F, 12 = B♭ ...)

var NewScore = require("steps/NewScore.js")
var Navigation = require("steps/Navigation.js")
var ScoreContent = require("steps/ScoreContent.js")
var Home = require("steps/Home.js")
var Project = require("steps/Project.js")
var Score = require("steps/Score.js")
var NoteInput = require("steps/NoteInput.js")
var UndoRedo = require("steps/UndoRedo.js")
var Commands = require("steps/Commands.js")
var Palette = require("steps/Palette.js")
var Parts = require("steps/Parts.js")
var Instruments = require("steps/Instruments.js")
var engraving = require("MuseApi.Engraving")

const FILE_NAME = "TC15_TransposingInstruments.mscz"

const TOGGLE_CONCERT_PITCH = "command://notation/toggle-concert-pitch"
const RESPELL_SHARPS = "command://notation/respell-pitches/sharps"
const RESPELL_FLATS = "command://notation/respell-pitches/flats"
const ENHARMONIC_CURRENT = "command://notation/enharmonic-spell/current"
const ENHARMONIC_BOTH = "command://notation/enharmonic-spell/both"
const ADD_NEXT_CHORD = "command://notation/add-to-selection/next-chord"
const TOGGLE_MMREST = "command://notation/toggle-mmrest"
const COPY = "command://notation/copy"
const PASTE = "command://notation/paste"
const TRANSPOSE_UP = "command://notation/transpose-semitone/up"
const UNDO = "command://notation/undo"
const REDO = "command://notation/redo"

//! NOTE Copy and paste: Piano's measure 2 (concert G A B♭ C) is pasted into measure 3 (concert E♭ major) of another staff
const COPY_START = 1920
const COPY_END = 3840
const PASTE_TICK = 3840
const PIANO_M2 = "79/15/15 81/17/17 82/12/12 84/14/14"

const INSTRUMENTS = [
    { family: "Keyboards", name: "Piano" },
    { family: "Brass", name: "Trumpet in B♭" },
    { family: "Brass", name: "Horn in F" },
    { family: "Woodwinds", name: "Alto Saxophone" },
    { family: "Woodwinds", name: "Piccolo" } // listed under a longer name, matched by its start
]

//! NOTE The phrase typed on every instrument: C D E F(+up) G A B(+down) C in quarters.
//! Letters follow the key signature on screen, so on a transposing staff in written pitch
//! the same letters give different notes than in concert pitch.
const WRITTEN_ENTRY = {
    "Piano": "72/14/14 74/16/16 76/18/18 78/20/20 79/15/15 81/17/17 82/12/12 84/14/14",
    // written D major: C→C♯, F♯ raised → G, B lowered → B♭
    "Trumpet": "71/19/21 72/14/16 74/16/18 77/13/15 77/13/15 79/15/17 80/10/12 83/19/21",
    // written G major: F♯ raised → G
    "Horn": "65/13/14 67/15/16 69/17/18 72/14/15 72/14/15 74/16/17 75/11/12 77/13/14"
}
const CONCERT_ENTRY = {
    // typed in concert C major, written A major
    "Alto": "72/14/17 74/16/19 76/18/21 78/20/23 79/15/18 81/17/20 82/12/15 84/14/17",
    // sounds an octave above what is shown, in both pitch modes; same spelling either way
    "Piccolo": "84/14/14 86/16/16 88/18/18 90/20/20 91/15/15 93/17/17 94/12/12 96/14/14"
}

//! NOTE Key (sharps > 0, flats < 0) at measures 1, 3 and 4, after E♭ major at m3 and B major at m4 (concert)
const KEY_TICKS = [0, 3840, 5760]
const CONCERT_KEYS = "0 -3 5"
const WRITTEN_KEYS = {
    "Piano": "0 -3 5",
    "Trumpet": "2 -1 -5", // D, F, D♭ (not C♯ with 7 sharps)
    "Horn": "1 -2 6",     // G, B♭, F♯
    "Alto": "3 0 -4",     // A, C, A♭ (not G♯)
    "Piccolo": "0 -3 5"
}
const START_WRITTEN_KEYS = { "Piano": "0 0 0", "Trumpet": "2 2 2", "Horn": "1 1 1", "Alto": "3 3 3", "Piccolo": "0 0 0" }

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
    return Project.isOpened() && engraving.curScore !== null
}

function concertPitchOf(score)
{
    return score.style.value("concertPitch") === true
}

function part(name)
{
    var parts = engraving.curScore.parts
    for (var i = 0; i < parts.length; ++i) {
        if (parts[i].partName.indexOf(name) !== -1) {
            return parts[i]
        }
    }
    api.testflow.fatal("no instrument named like " + name)
    return null
}

function keysOf(p)
{
    var cursor = engraving.curScore.newCursor()
    cursor.track = p.startTrack
    return KEY_TICKS.map(function(t) {
        cursor.rewindToTick(t)
        return cursor.keySignature
    }).join(" ")
}

function chordsOf(p)
{
    var cursor = engraving.curScore.newCursor()
    cursor.track = p.startTrack
    cursor.rewind(0)
    var out = []
    while (cursor.segment) {
        var el = cursor.element
        if (el && el.type === engraving.Element.CHORD) {
            out.push(el.notes[0])
        }
        cursor.next()
    }
    return out
}

//! NOTE "pitch/tpc1/tpc2 ..." of the part's notes
function notesOf(p)
{
    return chordsOf(p).map(function(n) { return n.pitch + "/" + n.tpc1 + "/" + n.tpc2 }).join(" ")
}

//! NOTE Every note shows its concert spelling in concert pitch and its written spelling otherwise
function expectShownSpelling(p, concert)
{
    var notes = chordsOf(p)
    for (var i = 0; i < notes.length; ++i) {
        var want = concert ? notes[i].tpc1 : notes[i].tpc2
        expect(notes[i].tpc === want, p.partName + " note " + (i + 1) + " shows tpc " + notes[i].tpc + ", expected "
               + (concert ? "concert " : "written ") + want)
    }
}

function expectConcertPitch(on)
{
    expectEqual(on, concertPitchOf(engraving.curScore), "concert pitch")
    var names = ["Piano", "Trumpet", "Horn", "Alto", "Piccolo"]
    for (var i = 0; i < names.length; ++i) {
        expectShownSpelling(part(names[i]), on)
    }
}

function toggleConcertPitch()
{
    api.dispatcher.dispatch(TOGGLE_CONCERT_PITCH)
    api.testflow.seeChanges()
}

function putPhrase(p)
{
    Score.focusIn()
    ScoreContent.selectAt(p.startTrack, 0)
    NoteInput.chooseDefaultMode()
    NoteInput.chooseNoteDuration(Commands.SET_DURATION_QUARTER_COMMAND)
    var letters = [Commands.ENTER_NOTE_C_COMMAND, Commands.ENTER_NOTE_D_COMMAND, Commands.ENTER_NOTE_E_COMMAND,
                   Commands.ENTER_NOTE_F_COMMAND, Commands.ENTER_NOTE_G_COMMAND, Commands.ENTER_NOTE_A_COMMAND,
                   Commands.ENTER_NOTE_B_COMMAND, Commands.ENTER_NOTE_C_COMMAND]
    for (var i = 0; i < letters.length; ++i) {
        NoteInput.putNote(letters[i])
        //! NOTE Score.pitchUp/pitchDown (the Up/Down shortcuts with the score focused, as in TC6), not
        //! the pitch commands: their ids were renamed on main (pitch-up -> change-pitch/up)
        if (i === 3) {
            Score.pitchUp(1)
        }
        if (i === 6) {
            Score.pitchDown(1)
        }
        api.testflow.sleep(50)
    }
    NoteInput.turnoffDefaultMode()
    api.testflow.seeChanges()
}

function selectRange(track, startTick, endTick)
{
    Score.focusIn()
    ScoreContent.selectAt(track, startTick)
    for (var i = 0; i < 16; ++i) {
        var sel = engraving.curScore.selection
        if (sel.isRange && sel.endSegment && sel.endSegment.tick >= endTick) {
            return
        }
        api.dispatcher.dispatch(ADD_NEXT_CHORD)
        api.testflow.sleep(100)
    }
    api.testflow.fatal("could not select ticks " + startTick + "-" + endTick)
}

function applyKey(tick, cell)
{
    Score.focusIn()
    ScoreContent.selectAt(part("Piano").startTrack, tick)
    api.testflow.seeChanges()
    Palette.togglePalette("Key signatures")
    api.testflow.seeChanges()
    expect(Navigation.hasControl("NavigationLeftPanel", "PalettesTree", cell), "no '" + cell + "' in the Key signatures palette")
    api.navigation.goToControl("NavigationLeftPanel", "PalettesTree", cell, 2000)
    api.navigation.trigger()
    api.testflow.sleep(500)
    Palette.togglePalette("Key signatures")
}

function expectKeys(concert)
{
    var names = ["Piano", "Trumpet", "Horn", "Alto", "Piccolo"]
    for (var i = 0; i < names.length; ++i) {
        expectEqual(concert ? CONCERT_KEYS : WRITTEN_KEYS[names[i]], keysOf(part(names[i])),
                    names[i] + " keys at m1, m3, m4 (" + (concert ? "concert" : "written") + ")")
    }
}

//! NOTE Everything the test changes, to compare after undo all and redo all
function stateLines()
{
    var lines = ["concert pitch " + concertPitchOf(engraving.curScore), "instruments " + engraving.curScore.parts.length]
    var names = ["Piano", "Trumpet", "Horn", "Alto", "Piccolo"]
    for (var i = 0; i < names.length; ++i) {
        var p = part(names[i])
        lines.push(names[i] + " keys " + keysOf(p) + " notes " + notesOf(p))
    }
    return lines
}

//! NOTE Everything compared after reopening: the content of the score, then the key and
//! every note of each staff (the Piano has two)
function savedLinesOf(score)
{
    var lines = ["concert pitch " + concertPitchOf(score), "instruments " + instrumentNames()]
                .concat(ScoreContent.contentLines(score))
    for (var s = 0; s < score.nstaves; ++s) {
        var staff = { startTrack: s * 4 }
        lines.push("staff " + s + " keys " + keysOf(staff), "staff " + s + " notes " + notesOf(staff))
    }
    return lines
}

function instrumentNames()
{
    var names = []
    var parts = engraving.curScore.parts
    for (var i = 0; i < parts.length; ++i) {
        names.push(parts[i].partName)
    }
    return names.join(", ")
}

var startLines = []
var beforeAddLines = []
var beforeAddNames = ""
var finalLines = []
var savedLines = []
var piccoloNotes = ""

//! NOTE "pitch/tpc1/tpc2 ..." of the part's notes from the `from`-th one (0-based)
function notesFrom(p, from)
{
    return notesOf(p).split(" ").slice(from).join(" ")
}

function copyPianoMeasure2()
{
    selectRange(part("Piano").startTrack, COPY_START, COPY_END)
    expectEqual(PIANO_M2, notesFrom(part("Piano"), 4), "Piano measure 2 selected for copying")
    api.dispatcher.dispatch(COPY)
    api.testflow.seeChanges()
}

function pasteAt(p)
{
    Score.focusIn()
    ScoreContent.selectAt(p.startTrack, PASTE_TICK)
    api.dispatcher.dispatch(PASTE)
    api.testflow.seeChanges()
}

var testCase = {
    name: "TC15: Transposing instruments",
    description: "Concert pitch, note entry in both pitch modes, key changes, respelling, copy and paste, transposing a selection, "
                 + "adding and removing an instrument, concert pitch in parts, save, close and reopen",
    steps: [
        {name: "Close score (if opened) and go to home to start", func: function() {
            Project.closeIfOpened()
            Home.goToHome()
        }},
        {name: "Open New Score Dialog", func: function() {
            NewScore.openNewScoreDialog()
            NewScore.selectTab("instruments")
            api.testflow.sleep(500)
        }},
        {name: "Choose Piano, Trumpet in B♭, Horn in F, Alto Saxophone, Piccolo", func: function() {
            for (var i = 0; i < INSTRUMENTS.length; ++i) {
                var w = INSTRUMENTS[i]
                NewScore.selectFamily(w.family)
                var name = api.navigation.controls("NewScoreDialog", "InstrumentsView").map(function(c) { return c.name })
                    .filter(function(n) { return n === w.name || n.indexOf(w.name + " ") === 0 })[0]
                expect(name, "no " + w.name + " in " + w.family)
                NewScore.selectInstrument(name)
                api.testflow.sleep(500)
            }
        }},
        {name: "Create the score: written keys D, G, A for Trumpet, Horn, Alto", func: function() {
            NewScore.done()
            if (!waitForProject(5000)) {
                api.testflow.fatal("no score is opened")
            }
            expectEqual(5, engraving.curScore.parts.length, "instruments")
            expectEqual(false, concertPitchOf(engraving.curScore), "concert pitch at the start")
            var names = ["Piano", "Trumpet", "Horn", "Alto", "Piccolo"]
            for (var i = 0; i < names.length; ++i) {
                expectEqual(START_WRITTEN_KEYS[names[i]], keysOf(part(names[i])), names[i] + " written key")
            }
            startLines = stateLines()
        }},
        {name: "Enter notes in written pitch on Piano, Trumpet, Horn", func: function() {
            var names = ["Piano", "Trumpet", "Horn"]
            for (var i = 0; i < names.length; ++i) {
                putPhrase(part(names[i]))
                expectEqual(WRITTEN_ENTRY[names[i]], notesOf(part(names[i])), names[i] + " notes entered in written pitch")
            }
            expectConcertPitch(false)
        }},
        {name: "Turn concert pitch on: all keys C, pitches unchanged, concert spellings shown", func: function() {
            toggleConcertPitch()
            expectConcertPitch(true)
            var names = ["Piano", "Trumpet", "Horn"]
            for (var i = 0; i < names.length; ++i) {
                expectEqual("0 0 0", keysOf(part(names[i])), names[i] + " key in concert pitch")
                expectEqual(WRITTEN_ENTRY[names[i]], notesOf(part(names[i])), names[i] + " notes unchanged")
            }
        }},
        {name: "Enter notes in concert pitch on Alto Saxophone and Piccolo", func: function() {
            putPhrase(part("Alto"))
            expectEqual(CONCERT_ENTRY["Alto"], notesOf(part("Alto")), "Alto notes entered in concert pitch")
            putPhrase(part("Piccolo"))
            expectEqual(CONCERT_ENTRY["Piccolo"], notesOf(part("Piccolo")), "Piccolo notes entered in concert pitch")
            piccoloNotes = notesOf(part("Piccolo"))
            var picc = chordsOf(part("Piccolo"))
            expectEqual(8, picc.length, "Piccolo notes")
            for (var i = 0; i < picc.length; ++i) {
                expect(picc[i].tpc1 === picc[i].tpc2, "Piccolo note " + (i + 1) + " is spelled differently in written pitch")
            }
            expectConcertPitch(true)
        }},
        {name: "Turn concert pitch off: written keys and spellings back, nothing moved", func: function() {
            toggleConcertPitch()
            expectConcertPitch(false)
            expectEqual("3 3 3", keysOf(part("Alto")), "Alto written key")
            expectEqual(CONCERT_ENTRY["Alto"], notesOf(part("Alto")), "Alto notes unchanged")
            expectEqual(piccoloNotes, notesOf(part("Piccolo")), "Piccolo notes unchanged (no octave jump)")
            expectEqual(WRITTEN_ENTRY["Trumpet"], notesOf(part("Trumpet")), "Trumpet notes unchanged")
        }},
        {name: "Key changes in concert pitch: E♭ major at measure 3, B major at measure 4", func: function() {
            toggleConcertPitch()
            applyKey(3840, "E♭ major / C minor")
            applyKey(5760, "B major / G♯ minor")
            expectKeys(true)
        }},
        {name: "Each staff shows its own written key", func: function() {
            toggleConcertPitch()
            expectKeys(false)
            expectConcertPitch(false)
        }},
        {name: "Respell the Trumpet's first notes with flats, then with sharps", func: function() {
            var t = part("Trumpet")
            selectRange(t.startTrack, 0, 1440)
            api.dispatcher.dispatch(RESPELL_FLATS)
            api.testflow.seeChanges()
            var n = chordsOf(t)
            expectEqual("71/7/9", n[0].pitch + "/" + n[0].tpc1 + "/" + n[0].tpc2, "C♯ written respelled to D♭ (concert C♭)")
            expectEqual("72/14/16 74/16/18", notesOf(t).split(" ").slice(1, 3).join(" "), "naturals not respelled")
            selectRange(t.startTrack, 0, 1440)
            api.dispatcher.dispatch(RESPELL_SHARPS)
            api.testflow.seeChanges()
            expectEqual(WRITTEN_ENTRY["Trumpet"], notesOf(t), "Trumpet back to sharps")
        }},
        {name: "Change enharmonic spelling: current pitch mode only, then both", func: function() {
            var t = part("Trumpet")
            Score.focusIn()
            ScoreContent.selectAt(t.startTrack, 1440)
            var before = chordsOf(t)[3]
            var b = { pitch: before.pitch, tpc1: before.tpc1, tpc2: before.tpc2 }
            api.dispatcher.dispatch(ENHARMONIC_CURRENT)
            api.testflow.seeChanges()
            var cur = chordsOf(t)[3]
            expectEqual(b.pitch, cur.pitch, "pitch after enharmonic (current)")
            expectEqual(b.tpc1, cur.tpc1, "concert spelling kept (current mode only)")
            expect(cur.tpc2 !== b.tpc2, "written spelling did not change (current mode only)")
            log("enharmonic (current): " + b.tpc2 + " -> " + cur.tpc2)
            var c = { tpc1: cur.tpc1, tpc2: cur.tpc2 }
            ScoreContent.selectAt(t.startTrack, 1440)
            api.dispatcher.dispatch(ENHARMONIC_BOTH)
            api.testflow.seeChanges()
            var both = chordsOf(t)[3]
            expectEqual(b.pitch, both.pitch, "pitch after enharmonic (both)")
            expect(both.tpc1 !== c.tpc1 && both.tpc2 !== c.tpc2, "enharmonic (both) did not change both spellings: "
                   + c.tpc1 + "/" + c.tpc2 + " -> " + both.tpc1 + "/" + both.tpc2)
            expectEqual(2, both.tpc2 - both.tpc1, "written spelling a major second above concert again")
            expectShownSpelling(t, false)
        }},
        {name: "Copy Piano notes into the Trumpet (written pitch): same sound, written a tone higher", func: function() {
            copyPianoMeasure2()
            pasteAt(part("Trumpet"))
            //! NOTE Concert G A B♭ C, written A B C D
            expectEqual("79/15/17 81/17/19 82/12/14 84/14/16", notesFrom(part("Trumpet"), 8), "notes pasted into the Trumpet")
            expectShownSpelling(part("Trumpet"), false)
        }},
        {name: "Copy Piano notes into the Horn (concert pitch): same sound, written a fifth higher", func: function() {
            toggleConcertPitch()
            copyPianoMeasure2()
            pasteAt(part("Horn"))
            //! NOTE Concert G A B♭ C, written D E F G
            expectEqual("79/15/16 81/17/18 82/12/13 84/14/15", notesFrom(part("Horn"), 8), "notes pasted into the Horn")
            expectShownSpelling(part("Horn"), true)
            toggleConcertPitch()
            expectShownSpelling(part("Horn"), false)
        }},
        {name: "Transpose Piano measure 1 up a semitone: only the Piano changes key", func: function() {
            var others = ["Trumpet", "Horn", "Alto", "Piccolo"].map(function(n) { return n + " " + keysOf(part(n)) + " " + notesOf(part(n)) })
            selectRange(part("Piano").startTrack, 0, 1920)
            api.dispatcher.dispatch(TRANSPOSE_UP)
            api.testflow.seeChanges()
            //! NOTE C D E F♯ become C♯ D♯ E♯ G in C♯ major (not D♭; G, not a double sharp F𝄪), measure 2 keeps its notes
            expectEqual("73/21/21 75/23/23 77/25/25 79/15/15", notesFrom(part("Piano"), 0).split(" ").slice(0, 4).join(" "),
                        "Piano measure 1 transposed")
            expectEqual(PIANO_M2, notesFrom(part("Piano"), 4).split(" ").slice(0, 4).join(" "), "Piano measure 2 not moved")
            expectEqual("7 -3 5", keysOf(part("Piano")), "Piano keys at m1, m3, m4")
            var after = ["Trumpet", "Horn", "Alto", "Piccolo"].map(function(n) { return n + " " + keysOf(part(n)) + " " + notesOf(part(n)) })
            ScoreContent.expectSameLines(others, after, "other instruments not changed")
        }},
        {name: "Add a Tenor Saxophone: it gets the score's keys, written a tone higher", func: function() {
            beforeAddLines = stateLines()
            beforeAddNames = instrumentNames()
            Instruments.openAddInstrumentsDialog()
            Instruments.chooseInstrument("Woodwinds", "Tenor Saxophone")
            Instruments.doneAddInstruments()
            api.testflow.sleep(1000)
            expectEqual(6, engraving.curScore.parts.length, "instruments")
            expectEqual("2 -1 -5", keysOf(part("Tenor")), "Tenor Saxophone written keys at m1, m3, m4")
            toggleConcertPitch()
            expectEqual("0 -3 5", keysOf(part("Tenor")), "Tenor Saxophone keys in concert pitch")
            toggleConcertPitch()
            Score.focusIn()
        }},
        {name: "Remove the Tenor Saxophone: the other instruments are not changed, undo and redo work", func: function() {
            var withTenorLines = stateLines()
            var withTenorNames = instrumentNames()
            Instruments.openInstrumentsPanel()
            Instruments.removeInstrument("Tenor Saxophone")
            api.testflow.seeChanges()
            expectEqual(beforeAddNames, instrumentNames(), "instruments after removing")
            expectEqual(5, engraving.curScore.parts.length, "instruments")
            ScoreContent.expectSameLines(beforeAddLines, stateLines(), "after removing the Tenor Saxophone")

            api.dispatcher.dispatch(UNDO)
            api.testflow.seeChanges()
            expectEqual(withTenorNames, instrumentNames(), "instruments after undo")
            expectEqual("2 -1 -5", keysOf(part("Tenor")), "Tenor Saxophone written keys after undo")
            ScoreContent.expectSameLines(withTenorLines, stateLines(), "after undoing the removal")

            api.dispatcher.dispatch(REDO)
            api.testflow.seeChanges()
            expectEqual(beforeAddNames, instrumentNames(), "instruments after redo")
            ScoreContent.expectSameLines(beforeAddLines, stateLines(), "after redoing the removal")
            Score.focusIn()
        }},
        {name: "Concert pitch in a part is separate from the score", func: function() {
            finalLines = stateLines()
            Parts.openAll()
            var parts = Parts.list()
            var idx = -1
            for (var i = 0; i < parts.length; ++i) {
                expectEqual(false, concertPitchOf(parts[i].score), "part " + parts[i].title + " concert pitch")
                if (parts[i].title.indexOf("Trumpet") !== -1) {
                    idx = i
                }
            }
            expect(idx >= 0, "no Trumpet part")
            Navigation.triggerControl("NotationView", "NotationViewTabs", "NotationTab" + (idx + 1))
            api.testflow.sleep(500)
            //! NOTE Key changes inside a multimeasure rest keep the written key when concert pitch is turned on
            //! in a part, and turning multimeasure rests off afterwards doesn't fix them:
            //! https://github.com/musescore/MuseScore/issues/33823 . Until it's fixed, turn multimeasure rests
            //! off before turning concert pitch on. Once fixed, remove the two TOGGLE_MMREST steps.
            expectEqual(true, engraving.curScore.style.value("createMultiMeasureRests") === true, "part has multimeasure rests")
            api.dispatcher.dispatch(TOGGLE_MMREST)
            api.testflow.seeChanges()
            expectEqual(false, engraving.curScore.style.value("createMultiMeasureRests") === true, "part multimeasure rests off")
            toggleConcertPitch()
            expectEqual(true, concertPitchOf(engraving.curScore), "Trumpet part concert pitch after toggling in the part")
            var tp = engraving.curScore.parts[0]
            expectEqual("0 -3 5", keysOf(tp), "Trumpet part keys at m1, m3, m4 in concert pitch")
            expectShownSpelling(tp, true)
            Parts.goToMainScore()
            expectEqual(false, concertPitchOf(engraving.curScore), "main score concert pitch (not changed by the part)")
            parts = Parts.list()
            for (var j = 0; j < parts.length; ++j) {
                expectEqual(j === idx, concertPitchOf(parts[j].score), "part " + parts[j].title + " concert pitch")
            }
            Navigation.triggerControl("NotationView", "NotationViewTabs", "NotationTab" + (idx + 1))
            api.testflow.sleep(500)
            toggleConcertPitch()
            expectEqual(false, concertPitchOf(engraving.curScore), "Trumpet part concert pitch toggled back")
            expectEqual("2 -1 -5", keysOf(engraving.curScore.parts[0]), "Trumpet part written keys back")
            api.dispatcher.dispatch(TOGGLE_MMREST)
            api.testflow.seeChanges()
            Parts.goToMainScore()
        }},
        {name: "Undo all", func: function() {
            UndoRedo.undoAll()
            ScoreContent.expectSameLines(startLines, stateLines(), "after undo all")
        }},
        {name: "Redo all", func: function() {
            UndoRedo.redoAll()
            ScoreContent.expectSameLines(finalLines, stateLines(), "after redo all")
        }},
        {name: "Save", func: function() {
            savedLines = savedLinesOf(engraving.curScore)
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
        {name: "Check the reopened score: written keys, pitches and spellings", func: function() {
            ScoreContent.expectSameLines(savedLines, savedLinesOf(engraving.curScore), "after reopen")
            expectConcertPitch(false)
        }}
    ]
}

function main()
{
    api.testflow.setInterval(500)
    api.testflow.runTestCase(testCase)
}
