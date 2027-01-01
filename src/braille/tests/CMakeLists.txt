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

set(MODULE_TEST braille_tests)

set(MODULE_TEST_SRC
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.h
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorecomp.cpp
    ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorecomp.h

    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp
    ${CMAKE_CURRENT_LIST_DIR}/braille_tests.cpp
)

set(MODULE_TEST_LINK
    braille
    engraving
    muse::accessibility
    )

set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)

# Configuration tests also exercise the module-internal configuration header.
target_include_directories(${MODULE_TEST} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/..)

# Let liblouis find MuseScore's own tables (e.g. ascii-to-unicode.dis) and its
# bundled ones (e.g. unicode.dis) without relying on an installed app data folder
# or on LOUIS_TABLEPATH being set on the developer's machine.
get_property(_liblouis_tables GLOBAL PROPERTY liblouis_TABLES)
list(GET _liblouis_tables 0 _liblouis_first_table)
get_filename_component(_liblouis_tables_dir "${_liblouis_first_table}" DIRECTORY)
target_compile_definitions(${MODULE_TEST} PRIVATE
    BRAILLE_TEST_TABLE_PATH="${CMAKE_CURRENT_LIST_DIR}/../tables,${_liblouis_tables_dir}"
)
