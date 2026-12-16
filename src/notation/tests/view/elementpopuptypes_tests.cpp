/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include <gtest/gtest.h>

#include <algorithm>

#include "notation/view/elementpopuptypes.h"

using namespace mu::notation;
using namespace mu::engraving;

TEST(Notation_ElementPopupTypesTests, ElementPopupType_ElementsWithOwnPopup)
{
    //! [THEN] The elements with their own popup have it
    EXPECT_EQ(elementPopupType(ElementType::HARP_DIAGRAM), ElementPopupType::HarpDiagram);
    EXPECT_EQ(elementPopupType(ElementType::CAPO), ElementPopupType::Capo);
    EXPECT_EQ(elementPopupType(ElementType::STRING_TUNINGS), ElementPopupType::StringTunings);
    EXPECT_EQ(elementPopupType(ElementType::SOUND_FLAG), ElementPopupType::SoundFlag);
    EXPECT_EQ(elementPopupType(ElementType::STAFF_VISIBILITY_INDICATOR), ElementPopupType::StaffVisibility);
    EXPECT_EQ(elementPopupType(ElementType::DYNAMIC), ElementPopupType::Dynamic);
    EXPECT_EQ(elementPopupType(ElementType::SHADOW_NOTE), ElementPopupType::ShadowNote);
    EXPECT_EQ(elementPopupType(ElementType::STAVE_SHARING_CHANGE), ElementPopupType::StaveSharingChange);
}

TEST(Notation_ElementPopupTypesTests, ElementPopupType_TextsHaveTheTextPopup)
{
    //! [THEN] All the kinds of text have the text style popup
    for (ElementType type : { ElementType::TEXT, ElementType::STAFF_TEXT, ElementType::SYSTEM_TEXT, ElementType::EXPRESSION,
                              ElementType::PLAYTECH_ANNOTATION, ElementType::REHEARSAL_MARK, ElementType::INSTRUMENT_CHANGE,
                              ElementType::FINGERING, ElementType::STICKING, ElementType::LYRICS, ElementType::FIGURED_BASS,
                              ElementType::TEMPO_TEXT, ElementType::PLAY_COUNT_TEXT }) {
        EXPECT_EQ(elementPopupType(type), ElementPopupType::Text);
    }
}

TEST(Notation_ElementPopupTypesTests, ElementPopupType_TiesHaveThePartialTiePopup)
{
    //! [THEN] The segments of a tie and a partial tie have the partial tie popup
    EXPECT_EQ(elementPopupType(ElementType::TIE_SEGMENT), ElementPopupType::PartialTie);
    EXPECT_EQ(elementPopupType(ElementType::PARTIAL_TIE_SEGMENT), ElementPopupType::PartialTie);
}

TEST(Notation_ElementPopupTypesTests, ElementPopupType_OtherElements_HaveNoPopup)
{
    //! [THEN] The other elements have no popup
    EXPECT_EQ(elementPopupType(ElementType::NOTE), ElementPopupType::Undefined);
    EXPECT_EQ(elementPopupType(ElementType::INVALID), ElementPopupType::Undefined);
}

TEST(Notation_ElementPopupTypesTests, NoElement_HasNoPopup)
{
    //! [THEN] Nothing is opened without an element
    EXPECT_FALSE(hasElementEditPopup(nullptr));
    EXPECT_FALSE(hasTextStylePopup(nullptr));
    EXPECT_FALSE(canOpenShadowNotePopup(nullptr));
}

TEST(Notation_ElementPopupTypesTests, FirstElementTypeOfPopup)
{
    //! [THEN] The popup gives the first element type that has it
    EXPECT_EQ(firstElementTypeOfPopup(ElementPopupType::HarpDiagram), ElementType::HARP_DIAGRAM);
    EXPECT_EQ(firstElementTypeOfPopup(ElementPopupType::PartialTie),
              std::min(ElementType::TIE_SEGMENT, ElementType::PARTIAL_TIE_SEGMENT));

    //! [THEN] No element type has the undefined popup
    EXPECT_EQ(firstElementTypeOfPopup(ElementPopupType::Undefined), ElementType::INVALID);
}
