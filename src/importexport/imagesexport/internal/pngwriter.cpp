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

#include "pngwriter.h"

#include <cmath>
#include <QImage>
#include <QBuffer>

#include "engraving/dom/masterscore.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/page.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationpainting.h"

#include "log.h"

using namespace mu::iex::imagesexport;
using namespace mu::project;
using namespace mu::notation;
using namespace muse;
using namespace muse::io;

std::vector<INotationWriter::UnitType> PngWriter::supportedUnitTypes() const
{
    return { UnitType::PER_PAGE };
}

Ret PngWriter::writeSync(INotationPtr notation, io::IODevice& destinationDevice, const Options& options)
{
    IF_ASSERT_FAILED(notation) {
        return make_ret(Ret::Code::UnknownError);
    }

    const float CANVAS_DPI = configuration()->exportPngDpiResolution();

    const RectF captureRect = captureRectFromOptions(options);
    const bool isCapture = !captureRect.isEmpty();

    INotationPainting::Options opt;
    opt.fromPage = muse::value(options, OptionKey::PAGE_NUMBER, Val(0)).toInt();
    opt.toPage = opt.fromPage;
    opt.trimMarginPixelSize = configuration()->trimMarginPixelSize();
    opt.deviceDpi = CANVAS_DPI;
    opt.printPageBackground = false; // Printed by us using image.fill

    int width = 0;
    int height = 0;
    if (isCapture) {
        opt.frameRect = captureRect;
        opt.trimMarginPixelSize = -1;
        width = std::lrint(captureRect.width() * CANVAS_DPI / mu::engraving::DPI);
        height = std::lrint(captureRect.height() * CANVAS_DPI / mu::engraving::DPI);
    } else {
        const SizeF pageSizeInch = notation->painting()->pageSizeInch(opt);
        width = std::lrint(pageSizeInch.width() * CANVAS_DPI);
        height = std::lrint(pageSizeInch.height() * CANVAS_DPI);
    }

    const std::vector<mu::engraving::Page*> capturedPages
        = isCapture ? pagesInRect(notation->elements()->msScore()->pages(), captureRect) : std::vector<mu::engraving::Page*> {};
    if (isCapture && capturedPages.empty()) {
        LOGE() << "The capture region is outside every page";
        return make_ret(Ret::Code::UnknownError);
    }

    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        LOGE() << "Cannot create an image of " << width << " x " << height << " px";
        return make_ret(Ret::Code::UnknownError);
    }
    image.setDotsPerMeterX(std::lrint((CANVAS_DPI * 1000) / mu::engraving::INCH));
    image.setDotsPerMeterY(std::lrint((CANVAS_DPI * 1000) / mu::engraving::INCH));

    const bool TRANSPARENT_BACKGROUND = muse::value(options, OptionKey::TRANSPARENT_BACKGROUND,
                                                    Val(configuration()->exportPngWithTransparentBackground())).toBool();
    image.fill(TRANSPARENT_BACKGROUND ? Qt::transparent : Qt::white);

    muse::draw::Painter painter(&image, "pngwriter");

    if (isCapture) {
        for (const mu::engraving::Page* page : capturedPages) {
            opt.fromPage = static_cast<int>(page->pageNumber());
            opt.toPage = opt.fromPage;

            const PointF offset = page->pos() - captureRect.topLeft();
            painter.translate(offset);
            notation->painting()->paintPng(&painter, opt);
            painter.translate(-offset);
        }
    } else {
        notation->painting()->paintPng(&painter, opt);
    }

    if (configuration()->exportPngWithGrayscale()) {
        convertImageToGrayscale(image);
    }

    QByteArray qdata;
    QBuffer buf(&qdata);
    buf.open(QIODevice::WriteOnly);

    if (!image.save(&buf, "png")) {
        LOGE() << "Failed to encode the image as PNG";
        return make_ret(Ret::Code::UnknownError);
    }

    ByteArray data = ByteArray::fromQByteArrayNoCopy(qdata);
    destinationDevice.write(data);

    return true;
}

void PngWriter::convertImageToGrayscale(QImage& image)
{
    // We convert every pixel to gray, preserving alpha channel (necessary for transparent background)
    for (int y = 0; y < image.height(); ++y) {
        QRgb* scanLine = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            QRgb& pixel = scanLine[x];
            uint ci = uint(qGray(pixel));
            pixel = qRgba(ci, ci, ci, qAlpha(pixel));
        }
    }
}
