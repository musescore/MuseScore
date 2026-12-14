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

var NewScore = require("steps/NewScore.js")
var NoteInput = require("steps/NoteInput.js")
var Navigation = require("steps/Navigation.js")
var Score = require("steps/Score.js")
var Instruments = require("steps/Instruments.js")
var Project = require("steps/Project.js")
var Commands = require("steps/Commands.js")
var ScoreContent = require("steps/ScoreContent.js")
var engraving = require("MuseApi.Engraving")

const PITCH_E5 = 76

const LYRICS_TYPED = ["la", "la", "la", "tra", "la", "la", "tra", "la", "la", "bum", "bim"]
//! NOTE The last lyric ("bim") is deleted and typed again as "bum"
const LYRICS_CHANGED = ["la", "la", "la", "tra", "la", "la", "tra", "la", "la", "bum", "bum"]

//! NOTE Space in lyrics. A typed space key is sometimes taken as text (all syllables end up in one lyric),
//! so the command behind the Space shortcut is sent instead
const NEXT_WORD_COMMAND = "command://notation/text-navigate/next-word" // Space
const NEXT_SYLLABLE_COMMAND = "command://notation/lyrics-navigate/next-syllable" // "-"
const ADD_MELISMA_COMMAND = "command://notation/editlyrics-add-melisma" // "_"

//! NOTE Same order as the engraving LyricsSyllabic enum
const SYLLABIC_NAMES = ["single", "begin", "end", "middle"]

function ticksValue(v)
{
    if (v === undefined || v === null) {
        return 0
    }
    return v.ticks !== undefined ? v.ticks : Number(v)
}

//! NOTE The lyrics of one verse (0 = verse 1) on the chords of a track, in order (chords without one are skipped)
function lyricsOnTrack(track, verse)
{
    var score = engraving.curScore
    var cursor = score.newCursor()
    cursor.track = track
    cursor.rewind(0)
    var result = []
    while (cursor.segment) {
        var el = cursor.element
        if (el && el.type === engraving.Element.CHORD) {
            for (var l = 0; l < el.lyrics.length; ++l) {
                var ly = el.lyrics[l]
                if (ly.verse === (verse || 0)) {
                    result.push(String(ly.plainText !== undefined ? ly.plainText : ly.text))
                }
            }
        }
        cursor.next()
    }
    return result
}

//! NOTE One verse as "note N: text syllabic [melisma]", N counted from 1 over the chords of the track
function verseLines(track, verse)
{
    var score = engraving.curScore
    var cursor = score.newCursor()
    cursor.track = track
    cursor.rewind(0)
    var result = []
    var n = 0
    while (cursor.segment) {
        var el = cursor.element
        if (el && el.type === engraving.Element.CHORD) {
            ++n
            for (var l = 0; l < el.lyrics.length; ++l) {
                var ly = el.lyrics[l]
                if (ly.verse !== verse) {
                    continue
                }
                var syl = SYLLABIC_NAMES[ly.syllabic] || ("syllabic " + ly.syllabic)
                var line = "note " + n + ": " + String(ly.plainText !== undefined ? ly.plainText : ly.text) + " " + syl
                if (ticksValue(ly.lyricTicks) > 0) {
                    line += " melisma " + ticksValue(ly.lyricTicks)
                }
                result.push(line)
            }
        }
        cursor.next()
    }
    return result
}

//! NOTE Every lyric on the first track as "note N vV: text", for diagnostics
function allLyrics()
{
    var cursor = engraving.curScore.newCursor()
    cursor.track = 0
    cursor.rewind(0)
    var result = []
    var n = 0
    while (cursor.segment) {
        var el = cursor.element
        if (el && el.type === engraving.Element.CHORD) {
            ++n
            for (var l = 0; l < el.lyrics.length; ++l) {
                var ly = el.lyrics[l]
                result.push("note " + n + " v" + (ly.verse + 1) + ": " + String(ly.plainText !== undefined ? ly.plainText : ly.text)
                            + " syl " + ly.syllabic + " ticks " + ticksValue(ly.lyricTicks))
            }
        }
        cursor.next()
    }
    return result.join(" | ")
}

function expectVerse(verse, expected, what)
{
    var actual = verseLines(0, verse)
    if (actual.join(" | ") !== expected.join(" | ")) {
        api.log.info("[testflow] all lyrics: [" + allLyrics() + "]")
        api.testflow.fatal(what + ": expected verse " + (verse + 1) + " [" + expected.join(" | ") + "], got ["
                           + actual.join(" | ") + "]")
    }
    api.log.info("[testflow] " + what + ": OK [" + actual.join(" | ") + "]")
}

//! NOTE Verse 2: a hyphenated word over notes 1-4, then "Ah" on note 5 with a melisma line (length in ticks)
const VERSE_2 = ["note 1: Hal begin", "note 2: le middle", "note 3: lu middle", "note 4: jah end", "note 5: Ah single melisma 480"]
const VERSE_3 = ["note 1: one single", "note 2: two single"]

function startLyricsOnFirstNote()
{
    Score.firstElement()
    if (!Score.findNote("Alt+Right", undefined, 9)) {
        api.testflow.fatal("First note is not found")
    }
    //! NOTE On a note that already has lyrics, Add lyrics starts a new verse below the last one
    startTextEdit("Ctrl+L")
}

function nextWord()
{
    api.dispatcher.dispatch(NEXT_WORD_COMMAND)
}

function command(cmd)
{
    api.dispatcher.dispatch(cmd)
    seeChangesFast()
}

function expectLyrics(expected, what)
{
    var actual = lyricsOnTrack(0, 0)
    //! NOTE Compare as JSON so that two lyrics "bum", "bum" don't match one lyric "bum bum"
    if (JSON.stringify(actual) !== JSON.stringify(expected)) {
        api.testflow.fatal(what + ": expected lyrics " + JSON.stringify(expected) + ", got " + JSON.stringify(actual))
    }
    api.log.info("[testflow] " + what + ": OK " + JSON.stringify(actual))
}

//! NOTE Text items (staff and system text) as "staff N: Name \"text\"", without ticks, sorted
function textItems()
{
    var lines = ScoreContent.contentLines(engraving.curScore)
    var result = []
    for (var i = 0; i < lines.length; ++i) {
        var m = lines[i].match(/^(staff \d+): (StaffText|SystemText) @\d+ (".*")$/)
        if (m) {
            result.push(m[1] + ": " + m[2] + " " + m[3])
        }
    }
    result.sort()
    return result
}

function expectTextItems(expected, what)
{
    var actual = textItems()
    var sortedExpected = expected.slice().sort()
    if (actual.join(" | ") !== sortedExpected.join(" | ")) {
        api.testflow.fatal(what + ": expected [" + sortedExpected.join(" | ") + "], got [" + actual.join(" | ") + "]")
    }
    api.log.info("[testflow] " + what + ": OK [" + actual.join(" | ") + "]")
}

const TEXT_FLUTE = "staff 0: StaffText \"This is Flute\""
const TEXT_OBOE = "staff 1: StaffText \"This is Oboe\""
const TEXT_SYSTEM = "staff 0: SystemText \"This is Flute and Oboe\""

//! NOTE The text edit starts asynchronously, the typed keys must come after it is started
function waitTextEdit()
{
    api.testflow.sleep(300)
}

function startTextEdit(shortcut)
{
    api.shortcuts.activate(shortcut)
    waitTextEdit()
}

var testCase = {
    name: "TC8: Engraving Text",
    description: "Let's check the functionality of the edit engraving text",
    steps: [
        {name: "Close score (if opened) and go to home to start", func: function() {
            Project.closeIfOpened()
            Navigation.triggerControl("TopTool", "MainToolBar", "Home")
        }},
        {name: "Open New Score Dialog", func: function() {
            NewScore.openNewScoreDialog()
        }},
        {name: "Create score with Flute", func: function() {
            NewScore.selectTab("instruments")
            NewScore.chooseInstrument("Woodwinds", "Flute")
            NewScore.done()
        }},
        {name: "Put notes", func: function() {
            NoteInput.chooseDefaultMode()
            NoteInput.putNote(Commands.ENTER_NOTE_A_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_B_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_C_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_D_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_E_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_F_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_E_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_D_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_C_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_B_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_A_COMMAND)
            NoteInput.turnoffDefaultMode()
        }},
        {name: "Add Lyrics", skip: false, func: function() {
            Score.focusIn()
            for (var i = 0; i < 11; ++i) {
                Score.prevChord()
            }
            seeChanges()

            startTextEdit("Ctrl+L")
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("tra")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("tra")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("la")
            nextWord()
            seeChangesFast()
            api.keyboard.text("bum")
            nextWord()
            seeChangesFast()
            api.keyboard.text("bim")

            api.shortcuts.activate("Esc")
            expectLyrics(LYRICS_TYPED, "lyrics after typing")
        }},
        {name: "Remove (change) Lyrics", skip: false, func: function() {
            //! NOTE Delete the selected lyric (outside of text editing it is a shortcut)
            api.shortcuts.activate("Backspace")
            seeChanges()

            startTextEdit("Ctrl+L")
            api.keyboard.text("bum")

            api.shortcuts.activate("Esc")
            expectLyrics(LYRICS_CHANGED, "lyrics after changing the last one")
        }},
        {name: "Add StaffText", skip: false, func: function() {

            //! NOTE Ending the text edit clears the selection, so start from the score beginning
            Score.firstElement()

            //! NOTE Find note E5
            if (!Score.findNote("Alt+Right", PITCH_E5, 99)) {
                api.testflow.fatal("Note E5 is not found")
            }

            //! NOTE Add StaffText
            startTextEdit("Ctrl+T")
            api.keyboard.text("This is Sparta")
            api.shortcuts.activate("Esc") // end edit
            expectTextItems(["staff 0: StaffText \"This is Sparta\""], "staff text added")
        }},
        {name: "Edit StaffText", skip: false, func: function() {

            api.keyboard.key("Return") // begin edit
            waitTextEdit()
            seeChanges()
            api.keyboard.key("End") // move cursor to end
            seeChanges()
            api.keyboard.repeatKey("Backspace", 6) // remove Sparta
            seeChanges()
            api.keyboard.text("Flute") // add Flute
            seeChanges()
            api.shortcuts.activate("Esc") // end edit
            expectTextItems([TEXT_FLUTE], "staff text edited")
        }},
        {name: "Add Oboe Instrument", func: function() {
            Instruments.openInstrumentsPanel()
            Instruments.openAddInstrumentsDialog()
        }},
        {name: "Select Oboe Instrument", func: function() {
            Instruments.chooseInstrument("Woodwinds", "Oboe")
            Instruments.doneAddInstruments()
        }},
        {name: "Add StaffText to Oboe", func: function() {
            //! NOTE Adding an instrument resets the selection, so start from the score beginning
            Score.firstElement()

            //! NOTE Find Note
            if (!Score.findNote("Alt+Right", undefined, 9)) {
                api.testflow.fatal("Current item should be Note")
            }

            api.shortcuts.activate("Alt+Down")
            seeChanges()

            startTextEdit("Ctrl+T")
            api.keyboard.text("This is Oboe")
            api.shortcuts.activate("Esc")
            expectTextItems([TEXT_FLUTE, TEXT_OBOE], "staff text on Oboe")
            expectLyrics(LYRICS_CHANGED, "Flute lyrics after adding Oboe")
        }},
        {name: "Add System Text", func: function() {
            Score.focusIn()
            api.shortcuts.activate("Ctrl+Home")
            //! NOTE Find first Note
            if (!Score.findNote("Alt+Right", undefined, 99)) {
                api.testflow.fatal("Note is not found")
            }
            for (var m = 0; m < 6; ++m) {
                api.shortcuts.activate("Ctrl+Right")
                seeChangesFast()
            }

            //! NOTE Add System Text
            startTextEdit("Ctrl+Shift+T")
            api.keyboard.text("This is Flute and Oboe")
            api.shortcuts.activate("Esc")
            expectTextItems([TEXT_FLUTE, TEXT_OBOE, TEXT_SYSTEM], "system text")
        }},
        {name: "Add verse 2 with a hyphenated word and a melisma", func: function() {
            startLyricsOnFirstNote() // verse 2
            api.keyboard.text("Hal")
            command(NEXT_SYLLABLE_COMMAND)
            api.keyboard.text("le")
            command(NEXT_SYLLABLE_COMMAND)
            api.keyboard.text("lu")
            command(NEXT_SYLLABLE_COMMAND)
            api.keyboard.text("jah")
            nextWord()
            seeChangesFast()
            api.keyboard.text("Ah")
            command(ADD_MELISMA_COMMAND)
            command(ADD_MELISMA_COMMAND)
            api.shortcuts.activate("Esc")
            seeChanges()
            expectVerse(1, VERSE_2, "verse 2")
            expectLyrics(LYRICS_CHANGED, "verse 1 after adding verse 2")
        }},
        {name: "Add verse 3", func: function() {
            startLyricsOnFirstNote() // verse 3
            api.keyboard.text("one")
            nextWord()
            seeChangesFast()
            api.keyboard.text("two")
            api.shortcuts.activate("Esc")
            seeChanges()
            expectVerse(2, VERSE_3, "verse 3")
            expectVerse(1, VERSE_2, "verse 2 after adding verse 3")
            expectLyrics(LYRICS_CHANGED, "verse 1 after adding verse 3")
        }},
        {name: "Hide/Show Flute", func: function() {
            Instruments.openInstrumentsPanel()
            Instruments.toggleVisibleInstrument("Flute")
            seeChangesLong()
            seeChangesLong()
            Instruments.toggleVisibleInstrument("Flute")
        }},
        {name: "Hide/Show Oboe", func: function() {
            Instruments.openInstrumentsPanel()
            Instruments.toggleVisibleInstrument("Oboe")
            seeChangesLong()
            seeChangesLong()
            Instruments.toggleVisibleInstrument("Oboe")
            //! NOTE Hiding and showing an instrument must not lose its text or lyrics
            expectTextItems([TEXT_FLUTE, TEXT_OBOE, TEXT_SYSTEM], "text after hide/show")
            expectLyrics(LYRICS_CHANGED, "lyrics after hide/show")
            expectVerse(1, VERSE_2, "verse 2 after hide/show")
            expectVerse(2, VERSE_3, "verse 3 after hide/show")
        }},
        {name: "Save", func: function() {
            api.testflow.saveProject("TC8_EngravingText.mscz")
        }},
    ]
};

function main()
{
    api.testflow.setInterval(1000)
    api.testflow.runTestCase(testCase)
}

function seeChanges()
{
    api.testflow.seeChanges()
}

function seeChangesLong()
{
    api.testflow.seeChanges(1000)
}

function seeChangesFast()
{
    api.testflow.seeChanges(200)
}

