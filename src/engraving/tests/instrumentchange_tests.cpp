/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/editinstrumentchange.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "engraving/compat/midi/midipatch.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const muse::io::path_t INSTRUMENTCHANGE_DATA_DIR("instrumentchange_data/");

class Engraving_InstrumentChangeTests : public ::testing::Test
{
public:
    MasterScore* test_pre(const muse::io::path_t& fileName);
    void test_post(MasterScore* score, const muse::io::path_t& fileName);
};

MasterScore* Engraving_InstrumentChangeTests::test_pre(const muse::io::path_t& fileName)
{
    MasterScore* score = ScoreRW::readScore(INSTRUMENTCHANGE_DATA_DIR + fileName + ".mscx");
    EXPECT_TRUE(score);
    return score;
}

void Engraving_InstrumentChangeTests::test_post(MasterScore* score, const muse::io::path_t& fileName)
{
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, fileName + "-test.mscx", INSTRUMENTCHANGE_DATA_DIR + fileName + "-ref.mscx"));
    delete score;
}

TEST_F(Engraving_InstrumentChangeTests, testAdd)
{
    MasterScore* score = test_pre("add");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = new InstrumentChange(s);
    ic->setTrack(0);
    ic->setXmlText("Instrument");
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    score->undoAddElement(ic);
    score->endCmd();
    test_post(score, "add");
}

TEST_F(Engraving_InstrumentChangeTests, testDelete)
{
    MasterScore* score = test_pre("delete");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    score->deleteItem(ic);
    score->doLayout();
    test_post(score, "delete");
}

TEST_F(Engraving_InstrumentChangeTests, testChange)
{
    MasterScore* score   = test_pre("change");
    ASSERT_TRUE(score);
    Measure* m           = score->firstMeasure()->nextMeasure();
    Segment* s           = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    Instrument* ni       = score->staff(1)->part()->instrument();
    ic->setInstrument(new Instrument(*ni));
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    ic->setXmlText("Instrument Oboe");
    score->undo(new ChangeInstrument(ic, ic->instrument()));
    score->endCmd();
    score->doLayout();
    test_post(score, "change");
}

TEST_F(Engraving_InstrumentChangeTests, testMixer)
{
    MasterScore* score = test_pre("mixer");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = static_cast<InstrumentChange*>(s->annotations()[0]);
    int idx = score->staff(0)->channel(s->tick(), 0);
    InstrChannel* c = score->staff(0)->part()->instrument(s->tick())->channel(idx);
    MidiPatch mp;
    mp.bank = 0;
    mp.drum = false;
    mp.name = "Viola";
    mp.prog = 41;
    mp.synti = "Fluid";
    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    ic->setXmlText("Mixer Viola");
    score->undo(new ChangePatch(score, c, mp));
    score->endCmd();
    score->doLayout();
    test_post(score, "mixer");
}

TEST_F(Engraving_InstrumentChangeTests, testCopy)
{
    MasterScore* score = test_pre("copy");
    ASSERT_TRUE(score);
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = static_cast<InstrumentChange*>(s->annotations()[0]);
    m = m->nextMeasure();
    s = m->first(SegmentType::ChordRest);
    InstrumentChange* nic = new InstrumentChange(*ic);
    nic->setOwnershipParent(s);
    nic->setTrack(4);
    score->undoAddElement(nic);
    score->doLayout();
    test_post(score, "copy");
}

TEST_F(Engraving_InstrumentChangeTests, testPasteKeepsCustomText)
{
    MasterScore* score = test_pre("copy");
    Measure* m = score->firstMeasure()->nextMeasure();
    Segment* s = m->first(SegmentType::ChordRest);
    InstrumentChange* ic = toInstrumentChange(s->annotations()[0]);
    ic->setInit(true);
    ic->setXmlText(u"Custom label");

    score->select(ic);
    ASSERT_TRUE(score->selection().canCopy());
    QMimeData* mimeData = new QMimeData;
    mimeData->setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());

    Measure* target = m->nextMeasure()->nextMeasure();
    Segment* targetSeg = target->first(SegmentType::ChordRest);
    score->select(targetSeg->element(0));

    score->startCmd(TranslatableString::untranslatable("Instrument change tests"));
    QMimeDataAdapter ma(mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, 0);
    score->endCmd();

    EngravingItem* pasted = targetSeg->findAnnotation(ElementType::INSTRUMENT_CHANGE, 0, 0);
    ASSERT_TRUE(pasted);
    InstrumentChange* nic = toInstrumentChange(pasted);
    EXPECT_EQ(nic->plainText(), u"Custom label");
    EXPECT_EQ(nic->instrument()->id(), ic->instrument()->id());

    delete score;
}
