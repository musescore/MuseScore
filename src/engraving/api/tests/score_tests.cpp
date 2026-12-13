/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <gtest/gtest.h>

#include <QJSEngine>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fret.h"
#include "engraving/dom/harmony.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/note.h"
#include "engraving/dom/scoreorder.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/types/types.h"
#include "engraving/tests/utils/scorerw.h"

#include "engraving/api/v1/score.h"
#include "engraving/api/v1/part.h"
#include "engraving/api/v1/elements.h"
#include "engraving/api/v1/instrument.h"
#include "engraving/api/v1/apistructs.h"

using namespace mu::engraving;

static const muse::io::path_t SCORE_DATA_DIR("score_data/");

class Engraving_ApiScoreTests : public ::testing::Test
{
public:
};

//---------------------------------------------------------
//   testReplaceInstrumentAtDomLevel
//   Test that ChangePart correctly replaces the instrument
//   This tests the underlying mechanism used by the Plugin API
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentAtDomLevel)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    // Create a part with a default instrument
    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    ASSERT_EQ(score->parts().size(), 1);
    ASSERT_NE(part, nullptr);

    // Set initial instrument
    Instrument initialInstrument;
    initialInstrument.setId(u"test.initial");
    initialInstrument.setTrackName(u"Initial Instrument");
    part->setInstrument(initialInstrument);

    // Verify initial instrument
    EXPECT_EQ(part->instrumentId(), u"test.initial");

    // [WHEN] We replace the instrument using ChangePart
    Instrument newInstrument;
    newInstrument.setId(u"test.replaced");
    newInstrument.setTrackName(u"Replaced Instrument");

    score->startCmd(TranslatableString::untranslatable("Replace instrument test"));
    score->undo(new ChangePart(part, new Instrument(newInstrument)));
    score->endCmd();

    // [THEN] The part's instrument should be changed
    EXPECT_EQ(part->instrumentId(), u"test.replaced");
    EXPECT_EQ(part->instrument()->trackName(), u"Replaced Instrument");

    delete score;
}

//---------------------------------------------------------
//   testReplaceInstrumentUndo
//   Test that instrument replacement can be undone
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentUndo)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    // Set initial instrument
    Instrument initialInstrument;
    initialInstrument.setId(u"test.original");
    initialInstrument.setTrackName(u"Original Instrument");
    part->setInstrument(initialInstrument);

    EXPECT_EQ(part->instrumentId(), u"test.original");

    // [WHEN] We replace the instrument
    Instrument newInstrument;
    newInstrument.setId(u"test.new");
    newInstrument.setTrackName(u"New Instrument");

    score->startCmd(TranslatableString::untranslatable("Replace instrument test"));
    score->undo(new ChangePart(part, new Instrument(newInstrument)));
    score->endCmd();

    // Verify it changed
    EXPECT_EQ(part->instrumentId(), u"test.new");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The instrument should be back to original
    EXPECT_EQ(part->instrumentId(), u"test.original");

    delete score;
}

//---------------------------------------------------------
//   testReplaceInstrumentRedo
//   Test that instrument replacement can be redone after undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentRedo)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    // Set initial instrument
    Instrument initialInstrument;
    initialInstrument.setId(u"test.initial");
    part->setInstrument(initialInstrument);

    // Replace the instrument
    Instrument newInstrument;
    newInstrument.setId(u"test.replaced");

    score->startCmd(TranslatableString::untranslatable("Replace instrument test"));
    score->undo(new ChangePart(part, new Instrument(newInstrument)));
    score->endCmd();

    EXPECT_EQ(part->instrumentId(), u"test.replaced");

    // Undo
    score->undoRedo(true, nullptr);
    EXPECT_EQ(part->instrumentId(), u"test.initial");

    // [WHEN] We redo
    score->undoRedo(false, nullptr);

    // [THEN] The instrument should be replaced again
    EXPECT_EQ(part->instrumentId(), u"test.replaced");

    delete score;
}

//---------------------------------------------------------
//   testReplaceInstrumentApi
//   Test the Plugin API Score::replaceInstrument() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentApi)
{
    // [GIVEN] A score with a part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    // Set initial instrument
    Instrument initialInstrument;
    initialInstrument.setId(u"test.flute");
    initialInstrument.setTrackName(u"Flute");
    domPart->setInstrument(initialInstrument);

    EXPECT_EQ(domPart->instrumentId(), u"test.flute");

    // Create API wrappers
    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We call replaceInstrument through the API with a valid instrument
    apiScore.replaceInstrument(apiPart, "violin");

    // [THEN] The instrument should be changed to violin
    EXPECT_EQ(domPart->instrumentId(), u"violin");

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testReplaceInstrumentApiNullPart
//   Test that the API handles null part gracefully
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentApiNullPart)
{
    // [GIVEN] A score
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    apiv1::Score apiScore(domScore);

    // [WHEN/THEN] Calling with null part should not crash
    apiScore.replaceInstrument(nullptr, "violin");

    delete domScore;
}

//---------------------------------------------------------
//   testReplaceInstrumentApiInvalidInstrument
//   Test that the API handles invalid instrument ID gracefully
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentApiInvalidInstrument)
{
    // [GIVEN] A score with a part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    // Set initial instrument
    Instrument initialInstrument;
    initialInstrument.setId(u"test.initial");
    domPart->setInstrument(initialInstrument);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] Calling with invalid instrument ID
    apiScore.replaceInstrument(apiPart, "nonexistent.instrument.xyz");

    // [THEN] Instrument should remain unchanged
    EXPECT_EQ(domPart->instrumentId(), u"test.initial");

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testReplaceInstrumentApiTransposition
//   Test that replacing a transposing instrument updates
//   the written key signature and note spelling
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceInstrumentApiTransposition)
{
    // [GIVEN] A score with a B-flat clarinet
    MasterScore* domScore = ScoreRW::readScore(SCORE_DATA_DIR + "replace-instrument-transposing.mscx");
    ASSERT_TRUE(domScore);

    Part* domPart = domScore->parts().front();
    Staff* domStaff = domPart->staff(0);
    ASSERT_NE(domStaff->key(Fraction(0, 1)), domStaff->concertKey(Fraction(0, 1)));

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We replace it with a non-transposing instrument through the API
    apiScore.replaceInstrument(apiPart, "flute");

    // [THEN] The written key equals the concert key
    EXPECT_EQ(domStaff->key(Fraction(0, 1)), domStaff->concertKey(Fraction(0, 1)));

    // [THEN] Notes are written as they sound
    for (Segment* s = domScore->firstSegment(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
        EngravingItem* e = s->element(0);
        if (e && e->isChord()) {
            for (const Note* n : toChord(e)->notes()) {
                EXPECT_EQ(n->tpc2(), n->tpc1());
            }
        }
    }

    delete apiPart;
    delete domScore;
}

TEST_F(Engraving_ApiScoreTests, replaceInstrumentApiPartWithoutStaves)
{
    // [GIVEN] A transposing part left without staves, as removeStaves() can leave it
    const InstrumentTemplate* clarinetTempl = searchTemplate(u"bb-clarinet");
    if (!clarinetTempl) {
        GTEST_SKIP() << "Instrument templates not loaded";
    }

    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    Part* domPart = new Part(domScore);
    domPart->setInstrument(Instrument::fromTemplate(clarinetTempl));
    domScore->appendPart(domPart);
    ASSERT_EQ(domPart->nstaves(), 0);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We replace it with a non-transposing instrument through the API
    apiScore.replaceInstrument(apiPart, "flute");

    // [THEN] The instrument is replaced
    EXPECT_EQ(domPart->instrument()->id(), u"flute");

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testSetPartVisible
//   Test setting part visibility and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setPartVisible)
{
    // [GIVEN] A score with a visible part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));
    EXPECT_TRUE(part->show());

    // [WHEN] We hide the part
    score->startCmd(TranslatableString::untranslatable("Set part visible test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setPartVisible(tx, score, part, false);
    score->endCmd();

    // [THEN] The part should be hidden
    EXPECT_FALSE(part->show());

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The part should be visible again
    EXPECT_TRUE(part->show());

    delete score;
}

//---------------------------------------------------------
//   testSetStaffVisible
//   Test setting staff visibility and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setStaffVisible)
{
    // [GIVEN] A score with a visible staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);
    EXPECT_TRUE(staff->visible());

    // [WHEN] We hide the staff
    score->startCmd(TranslatableString::untranslatable("Set staff visible test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setStaffVisible(tx, score, staff, false);
    score->endCmd();

    // [THEN] The staff should be hidden
    EXPECT_FALSE(staff->visible());

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The staff should be visible again
    EXPECT_TRUE(staff->visible());

    delete score;
}

//---------------------------------------------------------
//   testSetPartSharpFlat
//   Test setting sharp/flat preference and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setPartSharpFlat)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    // [WHEN] We set sharps preference
    score->startCmd(TranslatableString::untranslatable("Set sharp flat test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setPartSharpFlat(tx, score, part, PreferSharpFlat::SHARPS);
    score->endCmd();

    // [THEN] The property should be changed
    EXPECT_EQ(part->getProperty(Pid::PREFER_SHARP_FLAT).toInt(), int(PreferSharpFlat::SHARPS));

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The property should be back to default
    EXPECT_NE(part->getProperty(Pid::PREFER_SHARP_FLAT).toInt(), int(PreferSharpFlat::SHARPS));

    delete score;
}

//---------------------------------------------------------
//   testSetInstrumentName
//   Test setting instrument long name and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setInstrumentName)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    Instrument initialInstrument;
    initialInstrument.setLongName(u"Original Name");
    part->setInstrument(initialInstrument);
    EXPECT_EQ(part->instrument()->longName(), u"Original Name");

    // [WHEN] We set a new instrument name
    score->startCmd(TranslatableString::untranslatable("Set instrument name test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setInstrumentName(tx, score, part, Fraction(0, 1), u"New Name");
    score->endCmd();

    // [THEN] The name should be changed
    EXPECT_EQ(part->instrument()->longName(), u"New Name");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The name should be back to original
    EXPECT_EQ(part->instrument()->longName(), u"Original Name");

    delete score;
}

//---------------------------------------------------------
//   testSetInstrumentAbbreviature
//   Test setting instrument short name and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setInstrumentAbbreviature)
{
    // [GIVEN] A score with a part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    Instrument initialInstrument;
    initialInstrument.setShortName(u"Orig.");
    part->setInstrument(initialInstrument);
    EXPECT_EQ(part->instrument()->shortName(), u"Orig.");

    // [WHEN] We set a new abbreviature
    score->startCmd(TranslatableString::untranslatable("Set instrument abbreviature test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setInstrumentAbbreviature(tx, score, part, Fraction(0, 1), u"New.");
    score->endCmd();

    // [THEN] The abbreviature should be changed
    EXPECT_EQ(part->instrument()->shortName(), u"New.");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The abbreviature should be back to original
    EXPECT_EQ(part->instrument()->shortName(), u"Orig.");

    delete score;
}

//---------------------------------------------------------
//   testSetStaffType
//   Test setting staff type and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setStaffType)
{
    // [GIVEN] A score with a standard staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_EQ(staff->staffType(Fraction(0, 1))->type(), StaffTypes::STANDARD);

    // [WHEN] We change to percussion staff type
    score->startCmd(TranslatableString::untranslatable("Set staff type test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setStaffType(tx, score, staff, StaffTypes::PERC_DEFAULT);
    score->endCmd();

    // [THEN] The staff type should be changed
    EXPECT_EQ(staff->staffType(Fraction(0, 1))->type(), StaffTypes::PERC_DEFAULT);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The staff type should be back to standard
    EXPECT_EQ(staff->staffType(Fraction(0, 1))->type(), StaffTypes::STANDARD);

    delete score;
}

//---------------------------------------------------------
//   testSetPartVisibleApi
//   Test the Plugin API Score::setPartVisible() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setPartVisibleApi)
{
    // [GIVEN] A score with a visible part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    EXPECT_TRUE(domPart->show());

    // [WHEN] We hide the part via API
    apiScore.setPartVisible(apiPart, false);

    // [THEN] The part should be hidden
    EXPECT_FALSE(domPart->show());

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testSetInstrumentNameApi
//   Test the Plugin API Score::setInstrumentName() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setInstrumentNameApi)
{
    // [GIVEN] A score with a part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    Instrument instr;
    instr.setLongName(u"Piano");
    domPart->setInstrument(instr);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We set a new instrument name via API
    apiv1::Fraction tick(Fraction(0, 1));
    apiScore.setInstrumentName(apiPart, &tick, "Grand Piano");

    // [THEN] The long name should be changed
    EXPECT_EQ(domPart->instrument()->longName(), u"Grand Piano");

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testSetStaffTypeApi
//   Test the Plugin API Score::setStaffType() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setStaffTypeApi)
{
    // [GIVEN] A score with a standard staff
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    Staff* domStaff = Factory::createStaff(domPart);
    domScore->appendStaff(domStaff);

    apiv1::Score apiScore(domScore);
    apiv1::Staff* apiStaff = new apiv1::Staff(domStaff, true);

    EXPECT_EQ(domStaff->staffType(Fraction(0, 1))->type(), StaffTypes::STANDARD);

    // [WHEN] We change to percussion type via API
    apiScore.setStaffType(apiStaff, int(StaffTypes::PERC_DEFAULT));

    // [THEN] The staff type should be changed
    EXPECT_EQ(domStaff->staffType(Fraction(0, 1))->type(), StaffTypes::PERC_DEFAULT);

    delete apiStaff;
    delete domScore;
}

//---------------------------------------------------------
//   testRemoveParts
//   Test removing parts and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, removeParts)
{
    // [GIVEN] A score with two parts
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part1 = new Part(score);
    score->appendPart(part1);
    score->appendStaff(Factory::createStaff(part1));

    Part* part2 = new Part(score);
    score->appendPart(part2);
    score->appendStaff(Factory::createStaff(part2));

    ASSERT_EQ(score->parts().size(), 2);

    // [WHEN] We remove the first part
    score->startCmd(TranslatableString::untranslatable("Remove parts test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::removeParts(tx, score, { part1 });
    score->endCmd();

    // [THEN] Only one part should remain
    EXPECT_EQ(score->parts().size(), 1);
    EXPECT_EQ(score->parts().front(), part2);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Both parts should be back
    EXPECT_EQ(score->parts().size(), 2);

    delete score;
}

//---------------------------------------------------------
//   testRemoveStaves
//   Test removing staves and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, removeStaves)
{
    // [GIVEN] A score with a part containing two staves
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff1 = Factory::createStaff(part);
    score->appendStaff(staff1);
    Staff* staff2 = Factory::createStaff(part);
    score->appendStaff(staff2);

    ASSERT_EQ(score->nstaves(), 2);

    // [WHEN] We remove the second staff
    score->startCmd(TranslatableString::untranslatable("Remove staves test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::removeStaves(tx, score, { staff2 });
    score->endCmd();

    // [THEN] Only one staff should remain
    EXPECT_EQ(score->nstaves(), 1);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Both staves should be back
    EXPECT_EQ(score->nstaves(), 2);

    delete score;
}

//---------------------------------------------------------
//   testMoveParts
//   Test moving parts and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, moveParts)
{
    // [GIVEN] A score with three parts
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part1 = new Part(score);
    score->appendPart(part1);
    score->appendStaff(Factory::createStaff(part1));

    Part* part2 = new Part(score);
    score->appendPart(part2);
    score->appendStaff(Factory::createStaff(part2));

    Part* part3 = new Part(score);
    score->appendPart(part3);
    score->appendStaff(Factory::createStaff(part3));

    ASSERT_EQ(score->parts().size(), 3);
    EXPECT_EQ(score->parts()[0], part1);
    EXPECT_EQ(score->parts()[1], part2);
    EXPECT_EQ(score->parts()[2], part3);

    // [WHEN] We move part3 before part1
    score->startCmd(TranslatableString::untranslatable("Move parts test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::moveParts(tx, score, { part3 }, part1, false);
    score->endCmd();

    // [THEN] The order should be part3, part1, part2
    EXPECT_EQ(score->staves()[0]->part(), part3);
    EXPECT_EQ(score->staves()[1]->part(), part1);
    EXPECT_EQ(score->staves()[2]->part(), part2);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The order should be back to original
    EXPECT_EQ(score->staves()[0]->part(), part1);
    EXPECT_EQ(score->staves()[1]->part(), part2);
    EXPECT_EQ(score->staves()[2]->part(), part3);

    delete score;
}

//---------------------------------------------------------
//   testMoveStaves
//   Test moving staves within a part and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, moveStaves)
{
    // [GIVEN] A score with a part containing two staves
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff1 = Factory::createStaff(part);
    score->appendStaff(staff1);
    Staff* staff2 = Factory::createStaff(part);
    score->appendStaff(staff2);

    ASSERT_EQ(score->nstaves(), 2);
    EXPECT_EQ(score->staves()[0], staff1);
    EXPECT_EQ(score->staves()[1], staff2);

    // [WHEN] We move staff2 before staff1
    score->startCmd(TranslatableString::untranslatable("Move staves test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::moveStaves(tx, score, { staff2 }, staff1, false);
    score->endCmd();

    // [THEN] The order should be staff2, staff1
    EXPECT_EQ(score->staves()[0], staff2);
    EXPECT_EQ(score->staves()[1], staff1);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The order should be back to original
    EXPECT_EQ(score->staves()[0], staff1);
    EXPECT_EQ(score->staves()[1], staff2);

    delete score;
}

//---------------------------------------------------------
//   testRemovePartsApi
//   Test the Plugin API Score::removeParts() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, removePartsApi)
{
    // [GIVEN] A score with two parts
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart1 = new Part(domScore);
    domScore->appendPart(domPart1);
    domScore->appendStaff(Factory::createStaff(domPart1));

    Part* domPart2 = new Part(domScore);
    domScore->appendPart(domPart2);
    domScore->appendStaff(Factory::createStaff(domPart2));

    ASSERT_EQ(domScore->parts().size(), 2);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart1 = new apiv1::Part(domPart1, true);

    // [WHEN] We remove the first part via API
    apiScore.removeParts({ apiPart1 });

    // [THEN] Only one part should remain
    EXPECT_EQ(domScore->parts().size(), 1);
    EXPECT_EQ(domScore->parts().front(), domPart2);

    delete apiPart1;
    delete domScore;
}

//---------------------------------------------------------
//   testMovePartsApi
//   Test the Plugin API Score::moveParts() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, movePartsApi)
{
    // [GIVEN] A score with two parts
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart1 = new Part(domScore);
    domScore->appendPart(domPart1);
    domScore->appendStaff(Factory::createStaff(domPart1));

    Part* domPart2 = new Part(domScore);
    domScore->appendPart(domPart2);
    domScore->appendStaff(Factory::createStaff(domPart2));

    ASSERT_EQ(domScore->parts().size(), 2);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart1 = new apiv1::Part(domPart1, true);
    apiv1::Part* apiPart2 = new apiv1::Part(domPart2, true);

    // [WHEN] We move part2 before part1 (insertMode = 0 = BEFORE)
    apiScore.moveParts({ apiPart2 }, apiPart1, 0);

    // [THEN] The order should be part2, part1
    EXPECT_EQ(domScore->staves()[0]->part(), domPart2);
    EXPECT_EQ(domScore->staves()[1]->part(), domPart1);

    delete apiPart1;
    delete apiPart2;
    delete domScore;
}

//---------------------------------------------------------
//   testStaffVisiblePid
//   Test setting staff visibility via Pid and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffVisiblePid)
{
    // [GIVEN] A score with a visible staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_TRUE(staff->visible());
    EXPECT_EQ(staff->getProperty(Pid::VISIBLE).toBool(), true);

    // [WHEN] We hide the staff via Pid
    score->startCmd(TranslatableString::untranslatable("Staff visible pid test"));
    staff->undoChangeProperty(Pid::VISIBLE, false);
    score->endCmd();

    // [THEN] The staff should be hidden
    EXPECT_FALSE(staff->visible());
    EXPECT_EQ(staff->getProperty(Pid::VISIBLE).toBool(), false);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The staff should be visible again
    EXPECT_TRUE(staff->visible());

    delete score;
}

//---------------------------------------------------------
//   testStaffCutawayPid
//   Test setting staff cutaway via Pid and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffCutawayPid)
{
    // [GIVEN] A score with a staff (cutaway off by default)
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_FALSE(staff->cutaway());

    // [WHEN] We enable cutaway via Pid
    score->startCmd(TranslatableString::untranslatable("Staff cutaway pid test"));
    staff->undoChangeProperty(Pid::STAFF_CUTAWAY, true);
    score->endCmd();

    // [THEN] Cutaway should be enabled
    EXPECT_TRUE(staff->cutaway());

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Cutaway should be off again
    EXPECT_FALSE(staff->cutaway());

    delete score;
}

//---------------------------------------------------------
//   testStaffHideSystemBarLinePid
//   Test setting hideSystemBarLine via Pid and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffHideSystemBarLinePid)
{
    // [GIVEN] A score with a staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_FALSE(staff->hideSystemBarLine());

    // [WHEN] We hide the system barline via Pid
    score->startCmd(TranslatableString::untranslatable("Hide system barline pid test"));
    staff->undoChangeProperty(Pid::STAFF_HIDE_SYSTEM_BARLINE, true);
    score->endCmd();

    // [THEN] hideSystemBarLine should be true
    EXPECT_TRUE(staff->hideSystemBarLine());

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Should be back to false
    EXPECT_FALSE(staff->hideSystemBarLine());

    delete score;
}

//---------------------------------------------------------
//   testStaffMergeMatchingRestsPid
//   Test setting mergeMatchingRests via Pid and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffMergeMatchingRestsPid)
{
    // [GIVEN] A score with a staff (mergeMatchingRests defaults to AUTO)
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_EQ(staff->mergeMatchingRests(), AutoOnOff::AUTO);

    // [WHEN] We set mergeMatchingRests to ON via Pid
    score->startCmd(TranslatableString::untranslatable("Merge matching rests pid test"));
    staff->undoChangeProperty(Pid::STAFF_MERGE_MATCHING_RESTS, int(AutoOnOff::ON));
    score->endCmd();

    // [THEN] mergeMatchingRests should be ON
    EXPECT_EQ(staff->mergeMatchingRests(), AutoOnOff::ON);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Should be back to AUTO
    EXPECT_EQ(staff->mergeMatchingRests(), AutoOnOff::AUTO);

    delete score;
}

//---------------------------------------------------------
//   testStaffReflectTranspositionPid
//   Test setting reflectTranspositionInLinkedTab via Pid and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffReflectTranspositionPid)
{
    // [GIVEN] A score with a staff (reflectTransposition defaults to true)
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    EXPECT_TRUE(staff->reflectTranspositionInLinkedTab());

    // [WHEN] We disable reflectTransposition via Pid
    score->startCmd(TranslatableString::untranslatable("Reflect transposition pid test"));
    staff->undoChangeProperty(Pid::STAFF_REFLECT_TRANSPOSITION, false);
    score->endCmd();

    // [THEN] reflectTransposition should be false
    EXPECT_FALSE(staff->reflectTranspositionInLinkedTab());

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Should be back to true
    EXPECT_TRUE(staff->reflectTranspositionInLinkedTab());

    delete score;
}

//---------------------------------------------------------
//   testStaffPropertiesApi
//   Test setting staff properties via Plugin API wrapper
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, staffPropertiesApi)
{
    // [GIVEN] A score with a staff
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    Staff* domStaff = Factory::createStaff(domPart);
    domScore->appendStaff(domStaff);

    // Wrap in API objects
    apiv1::Staff apiStaff(domStaff, true);

    // [THEN] Default values should match
    EXPECT_EQ(apiStaff.property("visible").toBool(), true);
    EXPECT_EQ(apiStaff.property("cutaway").toBool(), false);
    EXPECT_EQ(apiStaff.property("hideSystemBarLine").toBool(), false);
    EXPECT_EQ(apiStaff.property("mergeMatchingRests").toInt(), int(AutoOnOff::AUTO));
    EXPECT_EQ(apiStaff.property("reflectTranspositionInLinkedTab").toBool(), true);

    // [WHEN] We set properties via the API wrapper
    domScore->startCmd(TranslatableString::untranslatable("Staff properties api test"));
    apiStaff.setProperty("visible", false);
    apiStaff.setProperty("cutaway", true);
    apiStaff.setProperty("hideSystemBarLine", true);
    apiStaff.setProperty("mergeMatchingRests", int(AutoOnOff::ON));
    apiStaff.setProperty("reflectTranspositionInLinkedTab", false);
    domScore->endCmd();

    // [THEN] Properties should be updated
    EXPECT_EQ(domStaff->visible(), false);
    EXPECT_EQ(domStaff->cutaway(), true);
    EXPECT_EQ(domStaff->hideSystemBarLine(), true);
    EXPECT_EQ(domStaff->mergeMatchingRests(), AutoOnOff::ON);
    EXPECT_EQ(domStaff->reflectTranspositionInLinkedTab(), false);

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] All should be back to defaults
    EXPECT_EQ(domStaff->visible(), true);
    EXPECT_EQ(domStaff->cutaway(), false);
    EXPECT_EQ(domStaff->hideSystemBarLine(), false);
    EXPECT_EQ(domStaff->mergeMatchingRests(), AutoOnOff::AUTO);
    EXPECT_EQ(domStaff->reflectTranspositionInLinkedTab(), true);

    delete domScore;
}

//---------------------------------------------------------
//   testAppendStaff
//   Test appending a new staff to a part and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, appendStaff)
{
    // [GIVEN] A score with a part containing one staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    ASSERT_EQ(part->nstaves(), 1);

    // [WHEN] We append a new staff
    score->startCmd(TranslatableString::untranslatable("Append staff test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    Staff* newStaff = EditPart::appendStaff(tx, score, part);
    score->endCmd();

    // [THEN] The part should have 2 staves
    ASSERT_NE(newStaff, nullptr);
    EXPECT_EQ(part->nstaves(), 2);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The part should have 1 staff again
    EXPECT_EQ(part->nstaves(), 1);

    delete score;
}

//---------------------------------------------------------
//   testAppendLinkedStaff
//   Test appending a linked staff and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, appendLinkedStaff)
{
    // [GIVEN] A score with a part containing one staff
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* sourceStaff = Factory::createStaff(part);
    score->appendStaff(sourceStaff);

    ASSERT_EQ(part->nstaves(), 1);

    // [WHEN] We append a linked staff
    score->startCmd(TranslatableString::untranslatable("Append linked staff test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    Staff* linkedStaff = EditPart::appendLinkedStaff(tx, score, sourceStaff, part);
    score->endCmd();

    // [THEN] The part should have 2 staves
    ASSERT_NE(linkedStaff, nullptr);
    EXPECT_EQ(part->nstaves(), 2);

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The part should have 1 staff again
    EXPECT_EQ(part->nstaves(), 1);

    delete score;
}

//---------------------------------------------------------
//   testAppendStaffApi
//   Test the Plugin API Score::appendStaff() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, appendStaffApi)
{
    // [GIVEN] A score with a part containing one staff
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    ASSERT_EQ(domPart->nstaves(), 1);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We append a staff via API
    apiv1::Staff* apiStaff = apiScore.appendStaff(apiPart);

    // [THEN] The part should have 2 staves
    EXPECT_NE(apiStaff, nullptr);
    EXPECT_EQ(domPart->nstaves(), 2);

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testAppendLinkedStaffApi
//   Test the Plugin API Score::appendLinkedStaff() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, appendLinkedStaffApi)
{
    // [GIVEN] A score with a part containing one staff
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    Staff* domStaff = Factory::createStaff(domPart);
    domScore->appendStaff(domStaff);

    ASSERT_EQ(domPart->nstaves(), 1);

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);
    apiv1::Staff* apiSourceStaff = new apiv1::Staff(domStaff, true);

    // [WHEN] We append a linked staff via API
    apiv1::Staff* apiLinkedStaff = apiScore.appendLinkedStaff(apiSourceStaff, apiPart);

    // [THEN] The part should have 2 staves
    EXPECT_NE(apiLinkedStaff, nullptr);
    EXPECT_EQ(domPart->nstaves(), 2);

    delete apiSourceStaff;
    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testSetVoiceVisibleOnMainScore
//   Test that setVoiceVisible returns false on main score
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setVoiceVisibleOnMainScore)
{
    // [GIVEN] A main score (not an excerpt)
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    Staff* staff = Factory::createStaff(part);
    score->appendStaff(staff);

    // [WHEN] We try to set voice visible on the main score
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    bool result = EditPart::setVoiceVisible(tx, score, staff, 0, false);

    // [THEN] It should return false (only works on excerpts)
    EXPECT_FALSE(result);

    delete score;
}

//---------------------------------------------------------
//   testSetVoiceVisibleApi
//   Test the Plugin API Score::setVoiceVisible() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setVoiceVisibleApi)
{
    // [GIVEN] A main score (not an excerpt)
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    Staff* domStaff = Factory::createStaff(domPart);
    domScore->appendStaff(domStaff);

    apiv1::Score apiScore(domScore);
    apiv1::Staff* apiStaff = new apiv1::Staff(domStaff, true);

    // [WHEN] We try to set voice visible via API on main score
    bool result = apiScore.setVoiceVisible(apiStaff, 0, false);

    // [THEN] It should return false
    EXPECT_FALSE(result);

    delete apiStaff;
    delete domScore;
}

//---------------------------------------------------------
//   testReplaceDrumset
//   Test replacing a drumset and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceDrumset)
{
    // [GIVEN] A score with a percussion part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    // Set up a percussion instrument with a drumset
    Instrument percInstrument;
    percInstrument.setId(u"drumset");
    Drumset ds;
    ds.drum(36).name = u"Bass Drum";
    ds.drum(36).notehead = NoteHeadGroup::HEAD_NORMAL;
    ds.drum(36).line = 7;
    ds.drum(36).voice = 0;
    ds.drum(36).stemDirection = DirectionV::DOWN;
    percInstrument.setDrumset(&ds);
    part->setInstrument(percInstrument);

    EXPECT_EQ(part->instrument()->drumset()->name(36), u"Bass Drum");

    // [WHEN] We replace the drumset with modified values
    Drumset newDs(ds);
    newDs.drum(36).name = u"Kick Drum";

    score->startCmd(TranslatableString::untranslatable("Replace drumset test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::replaceDrumset(tx, score, part, Fraction(0, 1), newDs);
    score->endCmd();

    // [THEN] The drumset should have the new name
    EXPECT_EQ(part->instrument()->drumset()->name(36), u"Kick Drum");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The drumset should be back to original
    EXPECT_EQ(part->instrument()->drumset()->name(36), u"Bass Drum");

    delete score;
}

//---------------------------------------------------------
//   testReplaceDrumsetApi
//   Test the Plugin API replaceDrumset workflow
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replaceDrumsetApi)
{
    // [GIVEN] A score with a percussion part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    // Set up a percussion instrument with a drumset
    Instrument percInstrument;
    percInstrument.setId(u"drumset");
    Drumset ds;
    ds.drum(36).name = u"Bass Drum";
    ds.drum(36).notehead = NoteHeadGroup::HEAD_NORMAL;
    ds.drum(36).line = 7;
    ds.drum(36).voice = 0;
    ds.drum(36).stemDirection = DirectionV::DOWN;
    percInstrument.setDrumset(&ds);
    domPart->setInstrument(percInstrument);

    EXPECT_EQ(domPart->instrument()->drumset()->name(36), u"Bass Drum");

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We clone the drumset via API, modify it, and replace
    apiv1::Instrument apiInstr(domPart->instrument(), domPart);
    apiv1::Drumset* cloned = apiInstr.cloneDrumset();
    ASSERT_NE(cloned, nullptr);

    cloned->setName(36, "Kick Drum");
    apiv1::Fraction tick(Fraction(0, 1));

    apiScore.replaceDrumset(apiPart, &tick, cloned);

    // [THEN] The drumset should have the new name
    EXPECT_EQ(domPart->instrument()->drumset()->name(36), u"Kick Drum");

    delete cloned;
    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testInsertPart
//   Test inserting a part at a given index and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, insertPart)
{
    // [GIVEN] A score with one part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part1 = new Part(score);
    score->appendPart(part1);
    score->appendStaff(Factory::createStaff(part1));

    Instrument instr1;
    instr1.setId(u"test.first");
    part1->setInstrument(instr1);

    ASSERT_EQ(score->parts().size(), 1);

    // Load instrument templates so searchTemplate works
    const InstrumentTemplate* violinTempl = searchTemplate(u"violin");
    if (!violinTempl) {
        GTEST_SKIP() << "Instrument templates not loaded";
    }

    // [WHEN] We insert a part at index 0
    score->startCmd(TranslatableString::untranslatable("Insert part test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::insertPart(tx, score, violinTempl, 0);
    score->endCmd();

    // [THEN] Two parts should exist, the new one at index 0
    EXPECT_EQ(score->parts().size(), 2);
    EXPECT_EQ(score->parts()[0]->instrumentId(), u"violin");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Should be back to one part
    EXPECT_EQ(score->parts().size(), 1);

    delete score;
}

//---------------------------------------------------------
//   testReplacePart
//   Test replacing a part and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replacePart)
{
    // [GIVEN] A score with one part
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    Instrument instr;
    instr.setId(u"test.original");
    part->setInstrument(instr);

    ASSERT_EQ(score->parts().size(), 1);

    const InstrumentTemplate* violinTempl = searchTemplate(u"violin");
    if (!violinTempl) {
        GTEST_SKIP() << "Instrument templates not loaded";
    }

    // [WHEN] We replace the part
    score->startCmd(TranslatableString::untranslatable("Replace part test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::replacePart(tx, score, part, violinTempl);
    score->endCmd();

    // [THEN] The part should be replaced with violin
    EXPECT_EQ(score->parts().size(), 1);
    EXPECT_EQ(score->parts()[0]->instrumentId(), u"violin");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] Should be back to the original part
    EXPECT_EQ(score->parts().size(), 1);
    EXPECT_EQ(score->parts()[0]->instrumentId(), u"test.original");

    delete score;
}

//---------------------------------------------------------
//   testInsertPartApi
//   Test the Plugin API Score::insertPart() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, insertPartApi)
{
    // [GIVEN] A score with one part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    ASSERT_EQ(domScore->parts().size(), 1);

    const InstrumentTemplate* violinTempl = searchTemplate(u"violin");
    if (!violinTempl) {
        GTEST_SKIP() << "Instrument templates not loaded";
    }

    apiv1::Score apiScore(domScore);

    // [WHEN] We insert a part via API
    apiScore.insertPart("violin", 0);

    // [THEN] Two parts should exist
    EXPECT_EQ(domScore->parts().size(), 2);
    EXPECT_EQ(domScore->parts()[0]->instrumentId(), u"violin");

    delete domScore;
}

//---------------------------------------------------------
//   testReplacePartApi
//   Test the Plugin API Score::replacePart() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, replacePartApi)
{
    // [GIVEN] A score with one part
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    Instrument instr;
    instr.setId(u"test.original");
    domPart->setInstrument(instr);

    ASSERT_EQ(domScore->parts().size(), 1);

    const InstrumentTemplate* violinTempl = searchTemplate(u"violin");
    if (!violinTempl) {
        GTEST_SKIP() << "Instrument templates not loaded";
    }

    apiv1::Score apiScore(domScore);
    apiv1::Part* apiPart = new apiv1::Part(domPart, true);

    // [WHEN] We replace the part via API
    apiScore.replacePart(apiPart, "violin");

    // [THEN] The part should be replaced
    EXPECT_EQ(domScore->parts().size(), 1);
    EXPECT_EQ(domScore->parts()[0]->instrumentId(), u"violin");

    delete apiPart;
    delete domScore;
}

//---------------------------------------------------------
//   testSetScoreOrder
//   Test setting the score order and undo
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setScoreOrder)
{
    // [GIVEN] A score
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

    Part* part = new Part(score);
    score->appendPart(part);
    score->appendStaff(Factory::createStaff(part));

    // Create a custom score order
    ScoreOrder testOrder;
    testOrder.id = u"test-order";
    testOrder.name = TranslatableString::untranslatable("Test Order");

    String originalOrderId = score->scoreOrder().id;

    // [WHEN] We set the score order
    score->startCmd(TranslatableString::untranslatable("Set score order test"));
    Transaction& tx = score->transactionManager()->currentOrDummyTransaction();
    EditPart::setScoreOrder(tx, score, testOrder);
    score->endCmd();

    // [THEN] The score order should be changed
    EXPECT_EQ(score->scoreOrder().id, u"test-order");

    // [WHEN] We undo
    score->undoRedo(true, nullptr);

    // [THEN] The score order should be back to original
    EXPECT_EQ(score->scoreOrder().id, originalOrderId);

    delete score;
}

//---------------------------------------------------------
//   testSetScoreOrderApi
//   Test the Plugin API Score::setScoreOrder() method
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, setScoreOrderApi)
{
    // [GIVEN] A score and an orchestral order available
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);

    Part* domPart = new Part(domScore);
    domScore->appendPart(domPart);
    domScore->appendStaff(Factory::createStaff(domPart));

    // Add a test order to the global list for API lookup
    ScoreOrder testOrder;
    testOrder.id = u"test-api-order";
    testOrder.name = TranslatableString::untranslatable("Test API Order");
    instrumentOrders.push_back(testOrder);

    apiv1::Score apiScore(domScore);

    // [WHEN] We set the score order via API
    apiScore.setScoreOrder("test-api-order");

    // [THEN] The score order should be changed
    EXPECT_EQ(domScore->scoreOrder().id, u"test-api-order");

    // Clean up the added test order
    instrumentOrders.pop_back();

    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramHarmonyAtDomLevel
//   Confirm the DOM-level building block: a FretDiagram with
//   setHarmony() exposes the chord text via harmonyPlainText().
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramHarmonyAtDomLevel)
{
    // [GIVEN] A score and a FretDiagram with no harmony
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* fd = Factory::createFretDiagram(score->dummy());

    EXPECT_EQ(fd->harmony(), nullptr);
    EXPECT_EQ(fd->harmonyPlainText(), String());

    // [WHEN] We attach a chord symbol to the diagram
    fd->setHarmony(u"Cm7");

    // [THEN] The diagram exposes the nested Harmony and its plain text
    ASSERT_NE(fd->harmony(), nullptr);
    EXPECT_EQ(fd->harmonyPlainText(), u"Cm7");

    delete fd;
    delete score;
}

//---------------------------------------------------------
//   fretDiagramHarmonyApi
//   Test the Plugin API wrappers for FretDiagram and Harmony.
//   Plugins must be able to read the chord name from a fret
//   diagram annotation and from the nested Harmony directly.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramHarmonyApi)
{
    // [GIVEN] A score with a FretDiagram carrying a chord symbol
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());
    domFd->setHarmony(u"Fdim7");

    // Construct the wrapper through the public dispatcher so that
    // the FretDiagram and Harmony branches added in elements.cpp are
    // exercised.
    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    // [WHEN/THEN] The chord symbol is reachable via plainText.
    // displayText depends on layout state and is empty before layout runs;
    // we just exercise the call to confirm the wrapper forwards correctly.
    EXPECT_EQ(apiFd->harmonyPlainText(), QString("Fdim7"));
    apiFd->harmonyDisplayText();

    // [WHEN/THEN] (A) The plugin-facing accessor returns the nested Harmony
    // wrapper (this is the path a real plugin would use).
    apiv1::Harmony* apiHarmony = apiFd->harmony();
    ASSERT_NE(apiHarmony, nullptr);
    EXPECT_EQ(apiHarmony->plainText(), QString("Fdim7"));
    apiHarmony->displayText();
    EXPECT_FALSE(apiHarmony->harmonyName().isEmpty());

    // [WHEN/THEN] (B) The wrap() dispatcher returns the same wrapper too
    // (exercises the API_WRAP(Harmony) branch in elements.cpp).
    apiv1::Harmony* apiHarmonyViaDispatcher
        = qobject_cast<apiv1::Harmony*>(apiv1::wrap(domFd->harmony(), true));
    ASSERT_NE(apiHarmonyViaDispatcher, nullptr);
    EXPECT_EQ(apiHarmonyViaDispatcher->plainText(), QString("Fdim7"));

    delete apiFd;
    delete apiHarmony;
    delete apiHarmonyViaDispatcher;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramSetDotApi
//   Test the Plugin API write method FretDiagram::setDot.
//   Verifies the change is recorded on the undo stack and can
//   be undone, as required by reviewers of PR #32848.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramSetDotApi)
{
    // [GIVEN] A score and an empty FretDiagram, wrapped via the API.
    // FretDiagram::dot(s) returns a placeholder Dot(fret=0) when no dot is set,
    // so we check fret values rather than vector emptiness.
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    EXPECT_EQ(domFd->dot(0).front().fret, 0);

    // [WHEN] We place a dot through the API inside a startCmd/endCmd transaction
    domScore->startCmd(TranslatableString::untranslatable("set dot test"));
    apiFd->setDot(0, 3);
    domScore->endCmd();

    // [THEN] The dot is recorded on the diagram
    std::vector<FretItem::Dot> dots = domFd->dot(0);
    ASSERT_EQ(dots.size(), 1u);
    EXPECT_EQ(dots[0].fret, 3);

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] The dot is gone, confirming the change went through the undo stack
    EXPECT_EQ(domFd->dot(0).front().fret, 0);

    // Negative-path checks: invalid inputs log a warning and return early.
    apiFd->setDot(99, 3);
    apiFd->setDot(0, -1);
    apiFd->setDot(0, 3, false, 99);

    delete apiFd;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramSetMarkerApi
//   Test the Plugin API write method FretDiagram::setMarker.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramSetMarkerApi)
{
    // [GIVEN] A score and an empty FretDiagram, wrapped via the API
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    // [WHEN] We mute a string via the API inside a startCmd/endCmd transaction
    domScore->startCmd(TranslatableString::untranslatable("set marker test"));
    apiFd->setMarker(0, int(FretMarkerType::CROSS));
    domScore->endCmd();

    // [THEN] The marker is recorded
    EXPECT_EQ(domFd->marker(0).mtype, FretMarkerType::CROSS);

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] The marker is gone
    EXPECT_EQ(domFd->marker(0).mtype, FretMarkerType::NONE);

    // Negative-path checks: invalid inputs log a warning and return early.
    apiFd->setMarker(99, int(FretMarkerType::CROSS));
    apiFd->setMarker(0, 99);

    delete apiFd;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramSetBarreApi
//   Test the Plugin API write method FretDiagram::setBarre.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramSetBarreApi)
{
    // [GIVEN] A score and an empty FretDiagram, wrapped via the API
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    EXPECT_FALSE(domFd->barre(2).exists());

    // [WHEN] We add a barre at fret 2 via the API inside a startCmd/endCmd transaction
    domScore->startCmd(TranslatableString::untranslatable("set barre test"));
    apiFd->setBarre(0, 2);
    domScore->endCmd();

    // [THEN] The barre is recorded
    EXPECT_TRUE(domFd->barre(2).exists());

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] The barre is gone
    EXPECT_FALSE(domFd->barre(2).exists());

    // Negative-path checks: invalid inputs log a warning and return early.
    apiFd->setBarre(99, 2);
    apiFd->setBarre(0, 0);

    delete apiFd;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramClearApi
//   Test the Plugin API write method FretDiagram::clear and
//   that the previous content is restored on undo.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramClearApi)
{
    // [GIVEN] A score and a FretDiagram populated with a dot and a marker
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());
    domFd->setDot(0, 3);
    domFd->setMarker(1, FretMarkerType::CROSS);

    ASSERT_FALSE(domFd->isClear());

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    // [WHEN] We clear the diagram via the API inside a startCmd/endCmd transaction
    domScore->startCmd(TranslatableString::untranslatable("clear diagram test"));
    apiFd->clear();
    domScore->endCmd();

    // [THEN] The diagram is empty
    EXPECT_TRUE(domFd->isClear());

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] The previous dot and marker are restored
    EXPECT_FALSE(domFd->isClear());
    ASSERT_EQ(domFd->dot(0).size(), 1u);
    EXPECT_EQ(domFd->dot(0)[0].fret, 3);
    EXPECT_EQ(domFd->marker(1).mtype, FretMarkerType::CROSS);

    delete apiFd;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramFretOffsetApi
//   Test that a script can assign fretOffset, which the
//   FretDiagram wrapper inherits writable from EngravingItem.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramFretOffsetApi)
{
    // [GIVEN] A FretDiagram exposed to a JS engine as `fd`, the way plugins see it
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    QJSEngine engine;
    QJSEngine::setObjectOwnership(apiFd, QJSEngine::CppOwnership);
    engine.globalObject().setProperty("fd", engine.newQObject(apiFd));

    // [WHEN] The script moves the diagram up the neck inside a startCmd/endCmd transaction
    domScore->startCmd(TranslatableString::untranslatable("fret offset script test"));
    QJSValue result = engine.evaluate("fd.fretOffset = 7");
    domScore->endCmd();

    // [THEN] The assignment does not throw and reaches the DOM
    EXPECT_FALSE(result.isError()) << result.toString().toStdString();
    EXPECT_EQ(domFd->fretOffset(), 7);
    EXPECT_EQ(engine.evaluate("fd.fretOffset").toInt(), 7);

    // [WHEN] We undo
    domScore->undoRedo(true, nullptr);

    // [THEN] The diagram is back at the nut
    EXPECT_EQ(domFd->fretOffset(), 0);
    EXPECT_EQ(engine.evaluate("fd.fretOffset").toInt(), 0);

    delete apiFd;
    delete domFd;
    delete domScore;
}

//---------------------------------------------------------
//   fretDiagramGettersApi
//   Test the read-only getters: scalar properties (strings,
//   frets, fretOffset) and collection methods (dots, markers,
//   barres) that allow plugins to read back diagram state.
//---------------------------------------------------------

TEST_F(Engraving_ApiScoreTests, fretDiagramGettersApi)
{
    // [GIVEN] A FretDiagram populated with known content
    MasterScore* domScore = compat::ScoreAccess::createMasterScore(nullptr);
    FretDiagram* domFd = Factory::createFretDiagram(domScore->dummy());

    // Set a dot on string 0 fret 3, a marker on string 1, and a barre at fret 2
    domFd->setDot(0, 3);
    domFd->setMarker(1, FretMarkerType::CROSS);
    domFd->setBarre(2, 5, 2);     // startString=2, endString=5, fret=2
    domFd->setFretOffset(3);

    apiv1::FretDiagram* apiFd
        = qobject_cast<apiv1::FretDiagram*>(apiv1::wrap(domFd, true));
    ASSERT_NE(apiFd, nullptr);

    // [THEN] Scalar properties match the DOM state
    EXPECT_EQ(apiFd->strings(), domFd->strings());
    EXPECT_EQ(apiFd->frets(), domFd->frets());
    EXPECT_EQ(apiFd->property("fretOffset").toInt(), 3);

    // [THEN] dots() returns the dot we placed
    QVariantList dotList = apiFd->dots();
    ASSERT_EQ(dotList.size(), 1);
    QVariantMap dot0 = dotList[0].toMap();
    EXPECT_EQ(dot0["string"].toInt(), 0);
    EXPECT_EQ(dot0["fret"].toInt(), 3);
    EXPECT_EQ(dot0["dotType"].toInt(), int(FretDotType::NORMAL));

    // [THEN] markers() returns the marker we placed
    QVariantList markerList = apiFd->markers();
    ASSERT_EQ(markerList.size(), 1);
    QVariantMap marker0 = markerList[0].toMap();
    EXPECT_EQ(marker0["string"].toInt(), 1);
    EXPECT_EQ(marker0["markerType"].toInt(), int(FretMarkerType::CROSS));

    // [THEN] barres() returns the barre we placed
    QVariantList barreList = apiFd->barres();
    ASSERT_EQ(barreList.size(), 1);
    QVariantMap barre0 = barreList[0].toMap();
    EXPECT_EQ(barre0["fret"].toInt(), 2);
    EXPECT_EQ(barre0["startString"].toInt(), 2);
    EXPECT_EQ(barre0["endString"].toInt(), 5);

    delete apiFd;
    delete domFd;
    delete domScore;
}
