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

# Scripts
install(FILES
      TC1.1_CreateSimpleScore.js
      TC1.2_CreateSimpleScoreWithRandomInstruments.js
      TC2_CreateSimpleScoreByTemplate.js
      TC3_UsingNoteInputToolbar.js
      TC4_UsingPalettes.js
      TC5_UsingInstruments.js
      TC6_UsingPropertiesPanel_Note.js
      TC7_UsingExport.js
      TC8_EngravingText.js
      "TC9_BigScore(perfomance).js"
      "TC10_PlayToggle.js"
      TC11_MeasuresUndoRedo.js
      TC12_ScorePartsSaveReopen.js
      TC13_Tuplets.js
      TC14_GuitarTabCustomPart.js
      TC15_TransposeDefaultKey.js
      DESTINATION ${MUSE_APP_INSTALL_RESOURCES_LOCATION}/testflowscripts
      )

# Steps
install(FILES
      steps/NewScore.js
      steps/NoteInput.js
      steps/Palette.js
      steps/Score.js
      steps/Instruments.js
      steps/PropertiesPanel.js
      steps/Navigation.js
      steps/Home.js
      steps/Project.js
      steps/Commands.js
      steps/ScoreState.js
      steps/UndoRedo.js
      steps/ScoreContent.js
      steps/Parts.js
      steps/Tuplets.js
      DESTINATION ${MUSE_APP_INSTALL_RESOURCES_LOCATION}/testflowscripts/steps
      )

# Date
install(FILES
      data/Big_Score.mscz
      data/transpose-default-key.mscx
      DESTINATION ${MUSE_APP_INSTALL_RESOURCES_LOCATION}/testflowscripts/data
      )
