# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited and others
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

set(MODULE_TEST instrumentsscene_qml_tests)

set(MODULE_TEST_SRC
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/excerptnotationmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/instrumentsrepositorymock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/masternotationmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationelementsmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationinteractionmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationpartsmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationselectionmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationstylemock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/notationundostackmock.h
    ${PROJECT_SOURCE_DIR}/src/notation/tests/mocks/selectinstrumentsscenariomock.h
    ${PROJECT_SOURCE_DIR}/src/project/tests/mocks/projectsessionmock.h
    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp
    ${CMAKE_CURRENT_LIST_DIR}/layoutpaneltestutils.h
    ${CMAKE_CURRENT_LIST_DIR}/roottreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/parttreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sharedparttreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/stafftreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/staffcontroltreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/systemobjectslayertreeitem_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/layoutpaneltreemodel_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/layoutpanelcontextmenumodel_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/instrumentsonscorelistmodel_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/instrumentlistmodel_tests.cpp
)

set(MODULE_TEST_LINK
    engraving
    instrumentsscene
    instrumentsscene_qml
)

include(SetupGTest)
