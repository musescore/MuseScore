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

set(MODULE_TEST notationscene_qml_tests)

set(MODULE_TEST_SRC
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.h

    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationnoteinputmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationviewconfigurationmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationviewmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationviewplaybackmock.h

    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationviewplayback_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/qtconvert_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/editpercussionshortcutmodel_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/percussionutilities_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationcommandcontroller_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationautomation_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/notationautomationnavigation_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pianokeyboardcontroller_tests.cpp
)

set(MODULE_TEST_LINK
    Qt::Quick
    engraving
    muse::uicomponents_qml
    notationscene_qml
)

set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)
