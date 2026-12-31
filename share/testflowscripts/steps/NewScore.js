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

var Navigation = require("Navigation.js")

function selectTab(tab)
{
    switch (tab) {
    case "instruments":
        Navigation.triggerControl("NewScoreDialog", "ChooseTabPanel", "Choose instruments")
        break;
    case "templates":
        Navigation.triggerControl("NewScoreDialog", "ChooseTabPanel", "Create from template")
        break;
    default:
        api.testflow.error("instruments: unknown tab: " + tab)
    }
}

function selectFamily(family)
{
    // Navigation.goToControl("NewScoreDialog", "FamilyView", family)
    Navigation.triggerControl("NewScoreDialog", "FamilyView", family)
    //! NOTE The instruments list is rebuilt asynchronously, an instrument triggered meanwhile is added twice
    api.testflow.sleep(500)
}

function selectInstrument(instrument)
{
    // Navigation.goToControl("NewScoreDialog", "InstrumentsView", instrument)
    Navigation.triggerControl("NewScoreDialog", "InstrumentsView", instrument)
}

function activeControlIn(panel)
{
    var controls = api.navigation.controls("NewScoreDialog", panel)
    for (var i = 0; i < controls.length; ++i) {
        if (controls[i].active) {
            return controls[i]
        }
    }
    return null
}

//! NOTE The instruments panel also has the search field (above the instruments)
//! and dropdowns (in the row of an instrument, to the right of it)
function goToNearestInstrument(see_msec)
{
    if (api.navigation.activeControl() === "SearchInstruments") {
        api.navigation.down()
        api.testflow.seeChanges(see_msec)
    }

    var control = activeControlIn("InstrumentsView")
    while (control && control.index.column > 0) {
        api.navigation.left()
        api.testflow.seeChanges(see_msec)
        control = activeControlIn("InstrumentsView")
    }

    if (!control || control.name === "SearchInstruments") {
        api.testflow.error("new score error: not an instrument: " + api.navigation.activeControl())
    }
}

module.exports = {
    openNewScoreDialog: function()
    {
        api.testflow.async(function() {
            Navigation.triggerControl("RecentScores", "RecentScoresGrid", "New score")
        })
    },

    selectTab: selectTab,

    chooseTemplate: function(category, template)
    {
        Navigation.goToControl("NewScoreDialog", "Category", category)
        Navigation.goToControl("NewScoreDialog", "Template", template)
    },

    done: function()
    {
        Navigation.goToControl("NewScoreDialog", "BottomPanel", "Done")
        var button = activeControlIn("BottomPanel")
        if (!button || !button.enabled) {
            api.testflow.error("new score error: the Done button is disabled, no instruments or template are chosen")
        }
        Navigation.trigger()
    },

    selectFamily: selectFamily,
    selectInstrument: selectInstrument,

    chooseInstrument: function(family, instrument)
    {
        selectTab("instruments")
        selectFamily(family)
        selectInstrument(instrument)
        //Navigation.triggerControl("NewScoreDialog", "SelectPanel", "Select")
    },

    chooseRandomInstruments: function(count, see_msec)
    {
        see_msec = see_msec || 50

        selectTab("instruments")

        api.log.debug("chooseRandomInstruments count: " + count)
        for (var i = 0; i < count; i++) {

            api.log.debug("chooseRandomInstruments i: " + i)
            // Go to first family
            selectFamily("Woodwinds")

            // Choose family
            var familyCount = api.testflow.randomInt(0, 20);
            api.log.debug("chooseRandomInstruments familyCount: " + familyCount)
            for (var f = 0; f < familyCount; f++) {
                api.navigation.down()
                api.testflow.seeChanges(see_msec)
            }

            if (api.navigation.activeControl() === "genreBox") {
                api.navigation.down()
                api.testflow.seeChanges(see_msec)
            }

            api.navigation.trigger()

            api.context.setStepVal("family_" + i, api.navigation.activeControl())

            // Got to Instruments
            api.navigation.nextPanel()
            api.testflow.seeChanges(see_msec)

            // Choose instrument
            var instrCount = api.testflow.randomInt(0, 20);
            api.log.debug("chooseRandomInstruments instrCount: " + instrCount)
            for (var j = 0; j < instrCount; j++) {
                api.navigation.down()
                api.testflow.seeChanges(see_msec)
            }

            goToNearestInstrument(see_msec)

            api.navigation.trigger()

            //! NOTE The commands are executed asynchronously, without waiting
            //! the trigger would go to the family selected for the next instrument
            api.testflow.seeChanges(see_msec)

            api.context.setStepVal("instrument_" + i, api.navigation.activeControl())

            // Select
            // api.navigation.triggerControl("NewScoreDialog", "SelectPanel", "Select")
        }
    }
}


