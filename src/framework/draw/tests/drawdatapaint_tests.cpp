/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <gtest/gtest.h>

#include <memory>

#include "draw/bufferedpaintprovider.h"
#include "draw/painter.h"
#include "draw/utils/drawdatapaint.h"

using namespace muse;
using namespace muse::draw;

class Draw_DrawDataPaintTests : public ::testing::Test
{
public:
};

TEST_F(Draw_DrawDataPaintTests, Paint_KeepsTheObjectsAndTheMaskOfEachDrawing)
{
    //! GIVEN Recorded object with a mask, set under its own transform, and object without a mask
    auto recorder = std::make_shared<BufferedPaintProvider>();
    Painter recordPainter(recorder, "record");

    recordPainter.beginObject("masked");
    recordPainter.save();
    recordPainter.translate(10.0, 20.0);
    recordPainter.setMask(RectF(0.0, 0.0, 100.0, 40.0), { RectF(30.0, 10.0, 20.0, 20.0) });
    recordPainter.scale(0.5, 0.5);
    recordPainter.drawLine(LineF(0.0, 0.0, 1.0, 0.0));
    recordPainter.restore();
    recordPainter.endObject();

    recordPainter.beginObject("unmasked");
    recordPainter.drawLine(LineF(0.0, 0.0, 0.0, 1.0));
    recordPainter.endObject();

    //! DO Paint the recorded data into another recorder
    auto target = std::make_shared<BufferedPaintProvider>();
    Painter painter(target, "replay");
    DrawDataPaint::paint(&painter, recorder->drawData());

    //! CHECK The same objects, each drawing has the recorded state
    const DrawDataPtr recorded = recorder->drawData();
    const DrawDataPtr replayed = target->drawData();
    ASSERT_EQ(replayed->item.chilren.size(), 2u);
    for (size_t i = 0; i < 2; ++i) {
        const DrawData::Item& expected = recorded->item.chilren.at(i);
        const DrawData::Item& actual = replayed->item.chilren.at(i);
        EXPECT_EQ(actual.name, expected.name);
        EXPECT_EQ(replayed->states.at(actual.datas.back().state), recorded->states.at(expected.datas.back().state));
    }
}
