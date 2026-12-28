# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2024 MuseScore Limited and others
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

set(MODULE_TEST playback_test)

set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playbackcommandscontrollermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playbackconfigurationmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playbackcontrollermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playbackstatemock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playbackmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/playermock.h
    ${CMAKE_CURRENT_LIST_DIR}/playbackcommandsstate_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/playbackcontroller_tests.cpp

    # NOTE The playback module uses this utility, but it lives in notationscene,
    # and linking the whole notationscene would drag the UI stack into the tests
    ${CMAKE_CURRENT_LIST_DIR}/../../notationscene/utilities/percussionutilities.cpp
)

set(MODULE_TEST_INCLUDE
    ${CMAKE_CURRENT_LIST_DIR}/..
)

set(MODULE_TEST_LINK
    playback
    notation
    engraving
)

set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)

