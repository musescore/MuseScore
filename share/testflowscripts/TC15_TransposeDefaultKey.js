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

var engraving = require("MuseApi.Engraving")

const CONCERT_KEY = -4 // A-flat major
const WRITTEN_KEY = -2 // B-flat major for a B-flat clarinet
const NOTE_PITCH = 68

function firstChordCursor(score)
{
    var cursor = score.newCursor()
    cursor.rewind(0)
    return cursor
}

var testCase = {
    name: "TC15: Transpose default key",
    description: "Accepting the default target key leaves an A-flat score unchanged in written pitch view",
    steps: [
        {name: "Open the A-flat score", func: function() {
            if (!api.testflow.openProject("transpose-default-key.mscx")) {
                api.testflow.fatal("Could not open the A-flat test score")
            }
        }},
        {name: "Open Transpose with no selection", func: function() {
            var score = engraving.curScore
            if (!score || score.keysig !== CONCERT_KEY) {
                api.testflow.fatal("Expected the score's concert key to be A-flat major")
                return
            }

            var cursor = firstChordCursor(score)
            if (cursor.keySignature !== WRITTEN_KEY || cursor.element.notes[0].pitch !== NOTE_PITCH) {
                api.testflow.fatal("Expected a B-flat clarinet part in written pitch with a sounding A-flat note")
                return
            }

            if (!score.selection.clear()) {
                api.testflow.fatal("Could not clear the selection before opening Transpose")
                return
            }
            api.dispatcher.dispatch("command://notation/open-transpose")
        }},
        {name: "Accept the default target key", func: function() {
            if (!engraving.curScore.selection.isRange) {
                api.testflow.fatal("Opening Transpose should select the score")
                return
            }
            api.keyboard.key("Return")
        }},
        {name: "Check the key and pitch are unchanged", func: function() {
            var score = engraving.curScore
            if (score.selection.isRange || score.selection.elements.length !== 0) {
                api.testflow.fatal("Accepting Transpose should clear the automatic selection")
                return
            }

            var cursor = firstChordCursor(score)
            var notePitch = cursor.element.notes[0].pitch
            if (score.keysig !== CONCERT_KEY || cursor.keySignature !== WRITTEN_KEY || notePitch !== NOTE_PITCH) {
                api.testflow.fatal("The default target key changed the score: concert key " + score.keysig
                                   + ", written key " + cursor.keySignature + ", note pitch " + notePitch)
            }
        }}
    ]
}

function main()
{
    api.testflow.setInterval(300)
    api.testflow.runTestCase(testCase)
}
