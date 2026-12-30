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
#include <string>
#include <vector>

#include "draw/bufferedpaintprovider.h"
#include "draw/painter.h"
#include "draw/utils/drawdatapaint.h"

using namespace muse;
using namespace muse::draw;

class PaintCallsLog : public BufferedPaintProvider
{
public:
    using BufferedPaintProvider::drawText;

    void drawPath(const PainterPath&) override { calls.push_back("drawPath"); }
    void drawText(const PointF&, const String&) override { calls.push_back("drawText"); }

    std::vector<std::string> calls;
};

class Draw_BufferedPaintProviderTests : public ::testing::Test
{
public:
};

TEST_F(Draw_BufferedPaintProviderTests, Restore_DrawingAfterRestoreHasTheStateOfSave)
{
    auto provider = std::make_shared<BufferedPaintProvider>();
    Painter painter(provider, "test");

    painter.setPen(Pen(Color::BLACK, 2.0));
    painter.translate(10.0, 20.0);
    painter.drawLine(LineF(0.0, 0.0, 1.0, 0.0));

    painter.save();
    painter.scale(0.5, 0.5);
    painter.setPen(Pen(Color::RED, 7.0));
    painter.restore();

    painter.drawLine(LineF(0.0, 0.0, 0.0, 1.0));

    const DrawDataPtr drawData = provider->drawData();
    const DrawData::State& beforeSave = drawData->states.at(drawData->item.datas.front().state);
    const DrawData::State& afterRestore = drawData->states.at(drawData->item.datas.back().state);
    EXPECT_EQ(afterRestore, beforeSave);
}

TEST_F(Draw_BufferedPaintProviderTests, SetMask_KeepsTheTransformItIsSetUnder)
{
    auto provider = std::make_shared<BufferedPaintProvider>();
    Painter painter(provider, "test");

    painter.translate(10.0, 20.0);
    const Transform maskTransform = provider->transform();
    painter.setMask(RectF(0.0, 0.0, 100.0, 40.0), { RectF(30.0, 10.0, 20.0, 20.0) });

    painter.scale(0.5, 0.5);
    painter.drawLine(LineF(0.0, 0.0, 0.0, 1.0));

    const DrawDataPtr drawData = provider->drawData();
    const DrawData::State& state = drawData->states.at(drawData->item.datas.back().state);
    ASSERT_TRUE(state.mask);
    EXPECT_EQ(state.mask->transform, maskTransform);
    EXPECT_NE(state.transform, maskTransform);
}

TEST_F(Draw_BufferedPaintProviderTests, Objects_EachDrawingHasTheCurrentState)
{
    auto provider = std::make_shared<BufferedPaintProvider>();
    Painter painter(provider, "test");

    painter.drawLine(LineF(0.0, 0.0, 1.0, 0.0));

    painter.beginObject("child");
    const Pen childPen(Color::RED, 7.0);
    painter.setPen(childPen);
    painter.drawLine(LineF(0.0, 0.0, 0.0, 1.0));
    painter.endObject();

    painter.drawLine(LineF(0.0, 0.0, 1.0, 1.0));

    const DrawDataPtr drawData = provider->drawData();
    const DrawData::Item& parent = drawData->item;
    const DrawData::Item& child = parent.chilren.back();
    EXPECT_EQ(drawData->states.at(child.datas.back().state).pen, childPen);
    EXPECT_EQ(drawData->states.at(parent.datas.back().state).pen, childPen);
}

TEST_F(Draw_BufferedPaintProviderTests, Order_PathAfterTextIsKept)
{
    auto recorder = std::make_shared<BufferedPaintProvider>();
    Painter recorderPainter(recorder, "test");

    PainterPath path;
    path.addRect(RectF(0.0, 0.0, 10.0, 10.0));

    recorderPainter.drawText(PointF(1.0, 2.0), u"text");
    recorderPainter.drawPath(path);

    auto callsLog = std::make_shared<PaintCallsLog>();
    Painter painter(callsLog, "test");
    DrawDataPaint::paint(&painter, recorder->drawData());

    EXPECT_EQ(callsLog->calls, (std::vector<std::string> { "drawText", "drawPath" }));
}
