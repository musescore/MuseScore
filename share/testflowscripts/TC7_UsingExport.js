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
var Project = require("steps/Project.js")
var Commands = require("steps/Commands.js")

var testCase = {
    name: "TC7: Using Export",
    description: "Let's check the functionality of the export",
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
        {name: "Turn on note input", func: function() {
            NoteInput.chooseDefaultMode()
            NoteInput.chooseNoteDuration(Commands.SET_DURATION_EIGHTH_COMMAND)
        }},
        {name: "Put notes", func: function() {
            NoteInput.putNote(Commands.ENTER_NOTE_C_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_D_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_E_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_F_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_G_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_A_COMMAND)
            NoteInput.putNote(Commands.ENTER_NOTE_B_COMMAND)
        }},
        {name: "Save", func: function() {
            api.testflow.saveProject("TC7_UsingExport.mscz")
        }},
        {name: "Export PDF: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export PDF: Setup and Export", skip: false, func: function() {
            Navigation.triggerControl("ExportDialog", "ExportOptions", "ExportType_All parts combined in one file")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export PDF: Check file", skip: false, func: function() {
            checkExportedFile("PDF")
        }},
        {name: "Export PNG: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export PNG: Setup and Export", skip: false, func: function() {
            selectExportType("PNG")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export PNG: Check file", skip: false, func: function() {
            checkExportedFile("PNG")
        }},
        {name: "Export SVG: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export SVG: Setup and Export", skip: false, func: function() {
            selectExportType("SVG")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export SVG: Check file", skip: false, func: function() {
            checkExportedFile("SVG")
        }},
        {name: "Export MusicXML: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export MusicXML: Setup and Export", skip: false, func: function() {
            selectExportType("MusicXML")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export MusicXML: Check file", skip: false, func: function() {
            checkExportedFile("MusicXML")
        }},
        {name: "Export MP3: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export MP3: Setup and Export", skip: false, func: function() {
            selectExportType("MP3")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export MP3: Check file", skip: false, func: function() {
            checkExportedFile("MP3")
        }},
        {name: "Export WAV: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export WAV: Setup and Export", skip: false, func: function() {
            selectExportType("WAV")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export WAV: Check file", skip: false, func: function() {
            checkExportedFile("WAV")
        }},
        {name: "Export OGG: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export OGG: Setup and Export", skip: false, func: function() {
            selectExportType("OGG")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export OGG: Check file", skip: false, func: function() {
            checkExportedFile("OGG")
        }},
        {name: "Export FLAC: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export FLAC: Setup and Export", skip: false, func: function() {
            selectExportType("FLAC")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export FLAC: Check file", skip: false, func: function() {
            checkExportedFile("FLAC")
        }},
        {name: "Export MIDI: Open Export Dialog", skip: false, func: function() {
            openExportDialog()
        }},
        {name: "Export MIDI: Setup and Export", skip: false, func: function() {
            selectExportType("MIDI")
            Navigation.triggerControl("ExportDialog", "ButtonBox", "Export")
        }},
        {name: "Export MIDI: Check file", skip: false, func: function() {
            checkExportedFile("MIDI")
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

// How long to wait for an export to finish, and how often to check it.
// Audio is rendered in the background, which can take long on a slow machine
const EXPORT_TIMEOUT_MSEC = 60000
const EXPORT_CHECK_MSEC = 100

//! NOTE Either the export dialog itself, or the progress dialog, which is shown while exporting audio
//! and has the default name for dialogs
function isExportDialogOpened()
{
    var sections = api.navigation.sections()
    for (var i = 0; i < sections.length; ++i) {
        var name = sections[i].name
        if (name === "ExportDialog" || name === "DialogView") {
            return true
        }
    }
    return false
}

//! NOTE Export is finished asynchronously, and the export dialog can't be opened again until then.
//! The file alone is not enough: audio is written in parts, while the progress dialog is still opened
function waitExportFinished(type, path)
{
    for (var t = 0; ; t += EXPORT_CHECK_MSEC) {
        var isOpened = isExportDialogOpened()
        if (!isOpened && api.testflow.fileSize(path) > 0) {
            return
        }

        if (t >= EXPORT_TIMEOUT_MSEC) {
            if (isOpened) {
                api.testflow.error(type + " export: not finished in " + EXPORT_TIMEOUT_MSEC + " ms, path: " + path)
            } else {
                api.testflow.error(type + " export: expected a non-empty file, but it is missing or empty, path: " + path)
            }
            return
        }

        api.testflow.sleep(EXPORT_CHECK_MSEC)
    }
}

function openExportDialog()
{
    api.testflow.showMainWindowOnFront()
    api.testflow.async(function() {
        api.dispatcher.dispatch(Commands.PROJECT_EXPORT_COMMAND)
    })
}

//! NOTE The name in the dropdown and the default file extension, see ExportDialogModel
const TYPES = {
    "PDF": {name: "PDF file", extension: ".pdf"},
    "PNG": {name: "PNG images", extension: ".png"},
    "SVG": {name: "SVG images", extension: ".svg"},
    "MusicXML": {name: "MusicXML", extension: ".mxl"},
    "MP3": {name: "MP3 audio", extension: ".mp3"},
    "WAV": {name: "WAV audio", extension: ".wav"},
    "OGG": {name: "OGG audio", extension: ".ogg"},
    "FLAC": {name: "FLAC audio", extension: ".flac"},
    "MIDI": {name: "MIDI file", extension: ".mid"}
}

function selectExportType(type)
{
    Navigation.triggerControl("ExportDialog", "ExportOptions", "ExportTypeDropdown")
    Navigation.triggerControlInPopup("Dropdown", TYPES[type].name)
    seeChanges()
}

var previousFilePath = ""

//! NOTE Only check the file, opening it in an external application is not needed (and breaks unattended runs)
function checkExportedFile(type)
{
    var filePath = api.testflow.selectedFilePath()
    var extension = TYPES[type].extension
    if (!filePath.endsWith(extension)) {
        api.testflow.error(type + " export: expected a " + extension + " file, actual path: " + filePath)
    }
    if (filePath === previousFilePath) {
        api.testflow.error(type + " export: expected a new file, but the path is the same as for the previous export: " + filePath)
    }
    previousFilePath = filePath

    waitExportFinished(type, filePath)
}
