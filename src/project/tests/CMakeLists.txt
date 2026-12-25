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

set(MODULE_TEST project_test)

set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/mocks/convertfiletoscorescenariomock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/convertfiletoscoreservicemock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/downloadfileservicemock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/exportprojectscenariomock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/mscmetareadermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationprojectmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/projectconfigurationmock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/recentfilescontrollermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationreadermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/notationreadersregistermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/openprojectscenariomock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/projectautosavermock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/projectcreatormock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/projectmigratormock.h
    ${CMAKE_CURRENT_LIST_DIR}/mocks/saveprojectscenariomock.h

    ${CMAKE_CURRENT_LIST_DIR}/utils/promisetest.h
    ${CMAKE_CURRENT_LIST_DIR}/utils/testutils.h
    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp

    ${CMAKE_CURRENT_LIST_DIR}/mscmetareadertests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/convertfiletoscoreservice_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/convertfiletoscorescenario_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/deletecloudscorescenario_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/downloadfileservice_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/exportprojectscenariotests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/openprojectscenariotests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/saveprojectscenariotests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/closeprojectscenariotests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/templatesrepositorytest.cpp
    ${CMAKE_CURRENT_LIST_DIR}/recentfilescontroller_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/projectmigratortests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/instrumentnamestranslatortests.cpp
)

set(MODULE_TEST_INCLUDE
    ${CMAKE_CURRENT_LIST_DIR}/..
)

set(MODULE_TEST_DATA_ROOT "${CMAKE_CURRENT_LIST_DIR}/data")

set(MODULE_TEST_LINK
    project
    engraving
    Qt::Qml
)

include(SetupGTest)

