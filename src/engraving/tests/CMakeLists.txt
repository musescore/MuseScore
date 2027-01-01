# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2021 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

set(MODULE_TEST engraving_tests)

set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp

    ${CMAKE_CURRENT_LIST_DIR}/msczfile_tests.cpp

    ${CMAKE_CURRENT_LIST_DIR}/utils/scorerw.cpp
    ${CMAKE_CURRENT_LIST_DIR}/utils/scorerw.h
    ${CMAKE_CURRENT_LIST_DIR}/utils/scorecomp.cpp
    ${CMAKE_CURRENT_LIST_DIR}/utils/scorecomp.h
    ${CMAKE_CURRENT_LIST_DIR}/utils/testutils.cpp
    ${CMAKE_CURRENT_LIST_DIR}/utils/testutils.h

    ${CMAKE_CURRENT_LIST_DIR}/barline_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/beam_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/box_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/boxline_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/breath_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/bsptree_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/capo_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/chordline_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/chordsymbol_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/clef_courtesy_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/clef_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/compat114_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/compat206_tests.cpp
    #${CMAKE_CURRENT_LIST_DIR}/concertpitch_tests.cpp doesn't compile and needs actualization
    ${CMAKE_CURRENT_LIST_DIR}/copypaste_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/copypastesymbollist_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/courtesy_changes_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/durationtype_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/dynamic_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/earlymusic_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/editerror_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/editpart_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/eid_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/element_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/exchangevoices_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/expression_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/hairpin_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/harpdiagram_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/hideemptystaves_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/implodeexplode_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/instrumentchange_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/jianpudurationline_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/jianpuoctavedot_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/join_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/keysig_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/layoutelements_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/links_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/measure_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/midi/midirenderer_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/midi/midirenderer_bend_tests.cpp
    #${CMAKE_CURRENT_LIST_DIR}/midimapping_tests.cpp doesn't compile and needs actualization
    ${CMAKE_CURRENT_LIST_DIR}/note_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/noteinput_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/noteinputmeasurerepeat_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/editmeasurerepeat_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/measurerepeatkeeptogether_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/oversizednoteheads_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/parent_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/parts_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/partialtie_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pitchwheelrender_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/readwriteundoreset_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/remove_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/repeat_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/rhythmicgrouping_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/selectionfilter_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/selectionrange_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sharedpart_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/slur_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/spanners_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/split_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/splitstaff_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/staffmove_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/stafftype_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/stavecentering_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/stavesharing_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sticking_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/styledproperties_rw_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/system_locks_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/system_dividers_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/tempotimeline_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/textbase_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/textstyle_tests.cpp
    #${CMAKE_CURRENT_LIST_DIR}/textedit_tests.cpp doesn't compile and needs actualization
    ${CMAKE_CURRENT_LIST_DIR}/timesig_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/tools_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/transpose_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/tab_transpose_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/tuplet_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/unrollrepeats_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/changevisibility_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/scoreutils_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/voiceswitching_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/fretbox_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/fretdiagram_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/engraving_xml_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/parentheses_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/lyrics_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/automation/utils/automationtestutils.h
    ${CMAKE_CURRENT_LIST_DIR}/page_locks_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/savehiddenparts_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/automation/automation_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/automation/automationrw_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/automation/editautomationpoints_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/automation/scoreautomationcontroller_tests.cpp

    ${CMAKE_CURRENT_LIST_DIR}/mocks/engravingconfigurationmock.h

    ${CMAKE_CURRENT_LIST_DIR}/lv_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/freeze_tests.cpp
)

if (MUE_BUILD_ENGRAVING_DEVTOOLS)
set(MODULE_TEST_SRC ${MODULE_TEST_SRC}
    ${CMAKE_CURRENT_LIST_DIR}/drawdata_tests.cpp
)
endif()

if(MUE_BUILD_ENGRAVING_PLAYBACK)
set(MODULE_TEST_SRC ${MODULE_TEST_SRC}
    ${CMAKE_CURRENT_LIST_DIR}/playback/playbackeventsrendering_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/playback/playbackmodel_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/playback/soundingpitchescache_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/playback/playbackcontext_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/playback/bendsrenderer_tests.cpp
)
endif()

set(MODULE_TEST_INCLUDE
    ${CMAKE_CURRENT_LIST_DIR}/..
)

set(MODULE_TEST_LINK
    engraving
)

set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)
