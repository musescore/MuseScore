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

muse_create_module(notation)

target_sources(notation PRIVATE
    notationmodule.cpp
    notationmodule.h

    inotation_fwd.h
    inotation.h
    imasternotation.h
    iexcerptnotation.h
    inotationpainting.h
    inotationsolomutestate.h
    inotationnoteinput.h
    inotationselection.h
    inotationselectionfilter.h
    inotationselectionrange.h
    inotationautomation.h
    iclipboard.h
    inotationinteraction.h
    inotationstyle.h
    inotationundostack.h
    inotationaccessibility.h
    inotationmidiinput.h
    inotationconfiguration.h
    inotationcontextconfiguration.h
    notationerrors.h
    inotationplayback.h
    inotationelements.h
    inotationparts.h
    iinstrumentsrepository.h
    inotationcommandscontroller.h
    iselectinstrumentscenario.h

    notationcommands.h
    notationcommandsenums.h
    notationtypes.h
    types/automationlane.h
    types/editinputtypes.h
    types/instrumentstypes.h
    types/mimedata.h
    types/loopboundaries.h
    types/movedirection.h
    types/noteinputtypes.h
    types/propertystyletypes.h
    types/scorecreateoptions.h
    types/staffparttypes.h
    types/stringtunings.h
    types/tempo.h
    types/viewmode.h
    types/zoomtype.h

    view/controls/continuouspanel.cpp
    view/controls/continuouspanel.h
    view/controls/icontinuouspanelcontrol.h
    view/controls/iloopmarkercontrol.h
    view/controls/inotationscenecontrol.h
    view/controls/iplaybackcursorcontrol.h
    view/controls/loopmarker.cpp
    view/controls/loopmarker.h
    view/controls/notationruler.cpp
    view/controls/notationruler.h
    view/controls/notationscenecontrolslot.h
    view/controls/noteinputcursor.cpp
    view/controls/noteinputcursor.h
    view/controls/pendingtupletmarker.cpp
    view/controls/pendingtupletmarker.h
    view/controls/playbackcursor.cpp
    view/controls/playbackcursor.h
    view/elementpopuptypes.cpp
    view/elementpopuptypes.h
    view/inotationscene.h
    view/inotationsceneinputcontroller.h
    view/inotationview.h
    view/inotationviewconfiguration.h
    view/inotationviewcontroller.h
    view/inotationviewinputcontroller.h
    view/inotationviewplayback.h
    view/inotationviewstate.h
    view/inotationscenecommandcontroller.h
    view/inotationscenecontroller.h
    view/notationscenebase.cpp
    view/notationscenebase.h
    view/notationviewbase.cpp
    view/notationviewbase.h
    view/outgoingdrag.h
    view/viewcursor.h
    view/viewtransform.cpp
    view/viewtransform.h
    view/viewtypes.h

    view/internal/notationscenecommandcontroller.cpp
    view/internal/notationscenecommandcontroller.h
    view/internal/notationscenecontroller.cpp
    view/internal/notationscenecontroller.h
    view/internal/notationviewcontroller.cpp
    view/internal/notationviewcontroller.h
    view/internal/notationviewinputcontroller.cpp
    view/internal/notationviewinputcontroller.h
    view/internal/notationsceneinputcontroller.cpp
    view/internal/notationsceneinputcontroller.h

    internal/editerrorscontroller.cpp
    internal/editerrorscontroller.h
    internal/excerptnotation.cpp
    internal/excerptnotation.h
    internal/igetscore.h
    internal/instrumentsrepository.cpp
    internal/instrumentsrepository.h
    internal/masternotation.cpp
    internal/masternotation.h
    internal/mscnotationwriter.cpp
    internal/mscnotationwriter.h
    internal/notation.cpp
    internal/notation.h
    internal/notationaccessibility.cpp
    internal/notationconfiguration.cpp
    internal/notationconfiguration.h
    internal/notationcontextconfiguration.cpp
    internal/notationcontextconfiguration.h
    internal/notationautomation.cpp
    internal/notationautomation.h
    internal/notationelements.cpp
    internal/notationelements.h
    internal/notationinteraction.cpp
    internal/notationinteraction.h
    internal/notationmidiinput.cpp
    internal/notationmidiinput.h
    internal/notationnoteinput.cpp
    internal/notationnoteinput.h
    internal/notationpainting.cpp
    internal/notationpainting.h
    internal/notationparts.cpp
    internal/notationparts.h
    internal/notationselection.cpp
    internal/notationselection.h
    internal/notationselectionfilter.cpp
    internal/notationselectionfilter.h
    internal/notationselectionrange.cpp
    internal/notationselectionrange.h
    internal/notationsolomutestate.cpp
    internal/notationsolomutestate.h
    internal/notationstyle.cpp
    internal/notationstyle.h
    internal/notationundostack.cpp
    internal/notationundostack.h
    internal/notationviewstate.cpp
    internal/notationviewstate.h
    internal/previewmeasure.cpp
    internal/previewmeasure.h
    internal/positionswriter.cpp
    internal/positionswriter.h
    internal/scorecallbacks.cpp
    internal/scorecallbacks.h
    internal/searchcommandsparser.cpp
    internal/searchcommandsparser.h
    internal/notationcommandcontroller.cpp
    internal/notationcommandcontroller.h
    internal/notationcommandsregister.cpp
    internal/notationcommandsregister.h
    internal/notationcommandsstate.cpp
    internal/notationcommandsstate.h

    utilities/offsetutilities.h
    utilities/scorerangeutilities.cpp
    utilities/scorerangeutilities.h
)

if(MUE_BUILD_ENGRAVING_PLAYBACK)
    target_sources(notation PRIVATE
        internal/notationplayback.cpp
        internal/notationplayback.h
    )
    target_compile_definitions(notation PRIVATE MUE_BUILD_ENGRAVING_PLAYBACK)
else()
    target_sources(notation PRIVATE
        internal/notationplaybackstub.cpp
        internal/notationplaybackstub.h
    )
endif()

if(NOT OS_IS_WASM AND MUSE_QT_SUPPORT)
    target_sources(notation PRIVATE
        internal/engravingfontscontroller.cpp
        internal/engravingfontscontroller.h
    )
    target_compile_definitions(notation PRIVATE MUE_BUILD_ENGRAVING_FONTSCONTROLLER)
endif()

target_link_libraries(notation PRIVATE
    muse::draw
    engraving
)

if (CC_IS_GCC)
    # False positive of GCC 14 inside std::vector.
    # Check whether it is still needed when the compiler is updated
    set_source_files_properties(
        internal/notationinteraction.cpp
        PROPERTIES COMPILE_OPTIONS -Wno-stringop-overflow
    )
endif()

if(MUE_BUILD_NOTATION_TESTS)
    add_subdirectory(tests)
endif()
