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

set(MODULE_TEST palette_tests)

set(MODULE_TEST_SRC
    ${CMAKE_CURRENT_LIST_DIR}/environment.cpp
    ${CMAKE_CURRENT_LIST_DIR}/palettecelltranslation_tests.cpp
)

set(MODULE_TEST_LINK
    engraving
    palette
    # NOTE palette (PaletteCell -> PaletteWidget) uses EngravingItemPreviewPainter from notationscene
    notationscene
    # NOTE notationscene/palette dialogs use TopLevelDialog and RadioButtonGroupBox
    muse_uicomponents
    Qt::Widgets
)

include(SetupGTest)

# NOTE palettecreator.h includes ipaletteconfiguration.h relative to the palette module dir
target_include_directories(${MODULE_TEST} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/..)
