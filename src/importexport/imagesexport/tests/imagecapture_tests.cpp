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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <gmock/gmock.h>

#include <QImage>

#include "io/buffer.h"
#include "modularity/ioc.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/rendering/iscorerenderer.h"
#include "engraving/tests/utils/scorerw.h"

#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationpaintingmock.h"

#include "importexport/imagesexport/internal/pngwriter.h"
#include "importexport/imagesexport/internal/svgwriter.h"

using namespace ::testing;
using namespace muse;
using namespace mu::engraving;
using namespace mu::iex::imagesexport;
using namespace mu::notation;
using namespace mu::project;

namespace {
const std::string TEST_MODULE("iex_imagesexport_tests");

class ImagesExportConfigurationMock : public IImagesExportConfiguration
{
public:
    MOCK_METHOD(int, exportPdfDpiResolution, (), (const, override));
    MOCK_METHOD(void, setExportPdfDpiResolution, (int), (override));
    MOCK_METHOD(bool, exportPdfWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportPdfWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportPdfWithGrayscale, (), (const, override));
    MOCK_METHOD(void, setExportPdfWithGrayscale, (bool), (override));
    MOCK_METHOD(float, exportPngDpiResolution, (), (const, override));
    MOCK_METHOD(void, setExportPngDpiResolution, (float), (override));
    MOCK_METHOD(void, setExportPngDpiResolutionOverride, (std::optional<float>), (override));
    MOCK_METHOD(bool, exportPngWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportPngWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportPngWithGrayscale, (), (const, override));
    MOCK_METHOD(void, setExportPngWithGrayscale, (bool), (override));
    MOCK_METHOD(bool, exportSvgWithTransparentBackground, (), (const, override));
    MOCK_METHOD(void, setExportSvgWithTransparentBackground, (bool), (override));
    MOCK_METHOD(bool, exportSvgWithIllustratorCompat, (), (const, override));
    MOCK_METHOD(void, setExportSvgWithIllustratorCompat, (bool), (override));
    MOCK_METHOD(int, trimMarginPixelSize, (), (const, override));
    MOCK_METHOD(void, setTrimMarginPixelSize, (std::optional<int>), (override));
};
}

class ImagesExport_ImageCaptureTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_configuration = std::make_shared<NiceMock<ImagesExportConfigurationMock> >();
        ON_CALL(*m_configuration, exportPngDpiResolution()).WillByDefault(Return(300.f));
        ON_CALL(*m_configuration, trimMarginPixelSize()).WillByDefault(Return(-1));
        modularity::globalIoc()->registerExport<IImagesExportConfiguration>(TEST_MODULE, m_configuration);

        m_score.reset(ScoreRW::readScore("data/two_pages.mscx"));
        ASSERT_TRUE(m_score);
        ASSERT_EQ(m_score->npages(), 2u);

        auto elements = std::make_shared<NiceMock<NotationElementsMock> >();
        ON_CALL(*elements, msScore()).WillByDefault(Return(m_score.get()));

        //! NOTE Paints the same way as NotationPainting::paintPng
        auto painting = std::make_shared<NiceMock<NotationPaintingMock> >();
        ON_CALL(*painting, paintPng(_, _)).WillByDefault([this](draw::Painter* painter, const INotationPainting::Options& opt) {
            INotationPainting::Options myopt = opt;
            myopt.isSetViewport = true;
            myopt.isMultiPage = false;
            myopt.isPrinting = true;
            GlobalInject<rendering::IScoreRenderer> renderer;
            renderer()->paintScore(painter, m_score.get(), myopt);
        });

        m_notation = std::make_shared<NiceMock<NotationMock> >();
        ON_CALL(*m_notation, elements()).WillByDefault(Return(elements));
        ON_CALL(*m_notation, painting()).WillByDefault(Return(painting));
    }

    void TearDown() override
    {
        modularity::globalIoc()->unregister<IImagesExportConfiguration>(TEST_MODULE);
    }

    //! NOTE Canvas rect around the notehead of the measure on the given page
    RectF noteRect(size_t pageIdx) const
    {
        const Measure* measure = pageIdx == 0 ? m_score->firstMeasure() : m_score->lastMeasure();
        const Note* note = toChord(measure->findSegment(SegmentType::ChordRest, measure->tick())->element(0))->upNote();
        return note->pageBoundingRect().translated(m_score->pages().at(pageIdx)->pos()).adjusted(-5, -5, 5, 5);
    }

    ByteArray write(INotationWriter& writer, const RectF& rect) const
    {
        INotationWriter::Options options;
        options[INotationWriter::OptionKey::TRANSPARENT_BACKGROUND] = Val(true);
        options[INotationWriter::OptionKey::CAPTURE_RECT_X] = Val(rect.x());
        options[INotationWriter::OptionKey::CAPTURE_RECT_Y] = Val(rect.y());
        options[INotationWriter::OptionKey::CAPTURE_RECT_W] = Val(rect.width());
        options[INotationWriter::OptionKey::CAPTURE_RECT_H] = Val(rect.height());

        ByteArray data;
        io::Buffer buffer(&data);
        buffer.open(io::IODevice::WriteOnly);
        EXPECT_TRUE(writer.writeSync(m_notation, buffer, options));
        return data;
    }

    Ret writeRect(INotationWriter& writer, const RectF& rect, ByteArray& data) const
    {
        INotationWriter::Options options;
        options[INotationWriter::OptionKey::TRANSPARENT_BACKGROUND] = Val(true);
        options[INotationWriter::OptionKey::CAPTURE_RECT_X] = Val(rect.x());
        options[INotationWriter::OptionKey::CAPTURE_RECT_Y] = Val(rect.y());
        options[INotationWriter::OptionKey::CAPTURE_RECT_W] = Val(rect.width());
        options[INotationWriter::OptionKey::CAPTURE_RECT_H] = Val(rect.height());

        io::Buffer buffer(&data);
        buffer.open(io::IODevice::WriteOnly);
        return writer.writeSync(m_notation, buffer, options);
    }

    static int paintedPixels(const QImage& image, const QRect& area)
    {
        int count = 0;
        for (int y = area.top(); y <= area.bottom(); ++y) {
            for (int x = area.left(); x <= area.right(); ++x) {
                count += qAlpha(image.pixel(x, y)) > 127 ? 1 : 0;
            }
        }
        return count;
    }

    QImage capturePng(const RectF& rect) const
    {
        PngWriter writer;
        const ByteArray data = write(writer, rect);
        return QImage::fromData(data.constData(), static_cast<int>(data.size()), "png");
    }

    std::shared_ptr<ImagesExportConfigurationMock> m_configuration;
    std::unique_ptr<MasterScore> m_score;
    std::shared_ptr<NotationMock> m_notation;
};

TEST_F(ImagesExport_ImageCaptureTests, Png_CaptureOnSecondPage_PaintsThatPage)
{
    //! [WHEN] Capturing the same notehead on the first and on the second page
    const QImage first = capturePng(noteRect(0));
    const QImage second = capturePng(noteRect(1));

    //! [THEN] Both captures show about the same
    const int expected = paintedPixels(first, first.rect());
    ASSERT_GT(expected, 0);
    EXPECT_NEAR(paintedPixels(second, second.rect()), expected, expected / 10);
}

TEST_F(ImagesExport_ImageCaptureTests, Png_CaptureAcrossPages_PaintsBothPages)
{
    //! [WHEN] Capturing a rectangle from the notehead on the first page to the one on the second
    const RectF rect = noteRect(0).united(noteRect(1));
    const QImage image = capturePng(rect);

    //! [THEN] Both ends of the image are painted
    const int side = static_cast<int>(image.width() * noteRect(0).width() / rect.width());
    EXPECT_GT(paintedPixels(image, QRect(0, 0, side, image.height())), 0);
    EXPECT_GT(paintedPixels(image, QRect(image.width() - side, 0, side, image.height())), 0);
}

TEST_F(ImagesExport_ImageCaptureTests, Svg_CaptureOnSecondPage_ContainsItsNote)
{
    //! [WHEN] Capturing the notehead on the second page
    SvgWriter writer;
    const ByteArray data = write(writer, noteRect(1));

    //! [THEN] The note is exported
    const std::string svg(data.constChar(), data.size());
    EXPECT_NE(svg.find("class=\"Note\""), std::string::npos);
}

//! NOTE Review candidates. A writer that cannot produce an image must report it.
TEST_F(ImagesExport_ImageCaptureTests, Png_ImageTooBigForQImage_Fails)
{
    //! 80 000 000 x 1 px at 300 dpi: QImage refuses it without allocating
    PngWriter writer;
    ByteArray data;
    EXPECT_FALSE(writeRect(writer, RectF(0, 0, 96000000, 1.2), data));
    EXPECT_EQ(data.size(), 0u);
}

TEST_F(ImagesExport_ImageCaptureTests, Png_RectSmallerThanAPixel_Fails)
{
    PngWriter writer;
    ByteArray data;
    EXPECT_FALSE(writeRect(writer, RectF(0, 0, 0.5, 0.5), data));
    EXPECT_EQ(data.size(), 0u);
}

TEST_F(ImagesExport_ImageCaptureTests, Svg_RectSmallerThanAPixel_Fails)
{
    SvgWriter writer;
    for (const RectF& rect : { RectF(0, 0, 0.5, 100), RectF(0, 0, 100, 0.5) }) {
        ByteArray data;
        EXPECT_FALSE(writeRect(writer, rect, data)) << rect.width() << " x " << rect.height();
        EXPECT_EQ(data.size(), 0u);
    }
    EXPECT_FALSE(m_score->printing());
}

TEST_F(ImagesExport_ImageCaptureTests, Png_RectOutsideEveryPage_Fails)
{
    //! What is left of a capture rectangle after the layout has moved away from it
    PngWriter writer;
    ByteArray data;
    EXPECT_FALSE(writeRect(writer, RectF(1000000, 1000000, 100, 100), data));
    EXPECT_EQ(data.size(), 0u);
}

TEST_F(ImagesExport_ImageCaptureTests, Svg_RectOutsideEveryPage_Fails)
{
    SvgWriter writer;
    ByteArray data;
    EXPECT_FALSE(writeRect(writer, RectF(1000000, 1000000, 100, 100), data));
    EXPECT_EQ(data.size(), 0u);
}

TEST_F(ImagesExport_ImageCaptureTests, Svg_FailedExport_DoesNotLeaveTheScorePrinting)
{
    SvgWriter writer;
    ByteArray data;
    EXPECT_FALSE(writeRect(writer, RectF(1000000, 1000000, 100, 100), data));

    EXPECT_FALSE(m_score->printing());
    EXPECT_FALSE(MScore::svgPrinting);
    EXPECT_FALSE(MScore::pdfPrinting);
}
