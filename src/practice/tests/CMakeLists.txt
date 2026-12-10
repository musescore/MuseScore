# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Copyright (C) 2026 MuseScore Limited and others

set(MODULE_TEST practice_tests)
set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/practicetiming_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/practiceclock_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/practicematcher_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/accompanimentscheduler_tests.cpp
    ${CMAKE_CURRENT_LIST_DIR}/practicepartlist_tests.cpp
    ${PROJECT_SOURCE_DIR}/src/appshell/qml/MuseScore/AppShell/practicepartlist.cpp
    ${PROJECT_SOURCE_DIR}/src/notationscene/utilities/percussionutilities.cpp
)
if(MUE_BUILD_ENGRAVING_PLAYBACK)
    list(APPEND MODULE_TEST_SRC ${PROJECT_SOURCE_DIR}/src/notation/internal/notationplaybackstub.cpp)
endif()
set(MODULE_TEST_LINK practice)
set(MODULE_TEST_DATA_ROOT ${CMAKE_CURRENT_LIST_DIR})

include(SetupGTest)
