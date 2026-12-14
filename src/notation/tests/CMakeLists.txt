# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2025 MuseScore Limited and others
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

set(MODULE_TEST notation_tests)

set(MODULE_TEST_SRC
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.h
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/testutils.cpp
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/testutils.h

    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/selectinstrumentsscenariomock.h

    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationinteraction_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationpainting_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationundostack_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/controls/notationscenecontrolslot_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/controls/scenecontrols_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/elementpopuptypes_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/notationscenebase_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/notationscenepaint_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/notationviewbase_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/notationviewcontroller_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/notationsceneinputcontroller_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/viewtransform_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/viewtypes_tests.cpp

    ${CMAKE_CURRENT_LIST_DIR}/mocks/clipboardmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationcommandscontrollermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationconfigurationmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationinteractionmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationnoteinputmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationselectionmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationselectionrangemock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationscenemock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationviewconfigurationmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationviewmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationviewplaybackmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationviewstatemock.h
)

set(MODULE_TEST_LINK
    engraving
    notation
)

set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)

# internal headers include their public interfaces by bare name
target_include_directories(${MODULE_TEST} PRIVATE ${PROJECT_SOURCE_DIR}/src/notation)
