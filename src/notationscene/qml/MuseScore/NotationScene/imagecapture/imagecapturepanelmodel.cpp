/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited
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
#include "imagecapturepanelmodel.h"

#include <algorithm>

#include "types/translatablestring.h"
#include "project/inotationproject.h"
#include "project/inotationwriter.h"
#include "project/inotationwritersregister.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"
#include "io/path.h"
#include "io/file.h"

#include "log.h"

using namespace mu::notation;
using namespace muse;

ImageCapturePanelModel::ImageCapturePanelModel(QObject* parent)
    : QObject(parent), Contextable(muse::iocCtxForQmlObject(this))
{
}

ImageCapturePanelModel::~ImageCapturePanelModel()
{
    m_captureModeEnabled = false;
    applyCaptureMode();
}

void ImageCapturePanelModel::classBegin()
{
    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onNotationChanged();
    });

    onNotationChanged();
}

void ImageCapturePanelModel::onNotationChanged()
{
    emit noteInputModeChanged();

    INotationInteractionPtr interaction = currentInteraction();
    if (!interaction) {
        return;
    }

    if (INotationNoteInputPtr noteInput = interaction->noteInput()) {
        noteInput->stateChanged().onNotify(this, [this]() {
            emit noteInputModeChanged();
        }, muse::async::Asyncable::Mode::SetReplace);
    }

    interaction->selectionChanged().onNotify(this, [this]() {
        updateCaptureInfo();
    }, muse::async::Asyncable::Mode::SetReplace);

    // A relayout or Esc drops the capture region without necessarily changing the selection
    currentNotation()->notationChanged().onReceive(this, [this](const muse::RectF&) {
        updateCaptureInfo();
    }, muse::async::Asyncable::Mode::SetReplace);

    applyCaptureMode();
    updateCaptureInfo();
}

void ImageCapturePanelModel::applyCaptureMode()
{
    if (!m_captureModeEnabled) {
        for (const std::weak_ptr<INotationInteraction>& weak : m_capturingInteractions) {
            if (INotationInteractionPtr interaction = weak.lock()) {
                interaction->setImageCaptureMode(false);
            }
        }
        m_capturingInteractions.clear();
        return;
    }

    INotationInteractionPtr interaction = currentInteraction();
    if (!interaction) {
        return;
    }

    interaction->setImageCaptureMode(true);

    const bool isTracked = std::any_of(m_capturingInteractions.cbegin(), m_capturingInteractions.cend(),
                                       [&interaction](const std::weak_ptr<INotationInteraction>& weak) {
        return weak.lock() == interaction;
    });
    if (!isTracked) {
        m_capturingInteractions.push_back(interaction);
    }
}

bool ImageCapturePanelModel::captureModeEnabled() const
{
    return m_captureModeEnabled;
}

void ImageCapturePanelModel::setCaptureModeEnabled(bool enabled)
{
    if (m_captureModeEnabled == enabled) {
        return;
    }

    m_captureModeEnabled = enabled;

    applyCaptureMode();

    emit captureModeEnabledChanged();

    // Update capture info when mode changes
    updateCaptureInfo();
}

bool ImageCapturePanelModel::hasCapture() const
{
    INotationInteractionPtr interaction = currentInteraction();
    if (!interaction) {
        return false;
    }

    muse::RectF bounds = interaction->captureBounds();
    return !bounds.isEmpty();
}

bool ImageCapturePanelModel::isNoteInputMode() const
{
    INotationInteractionPtr interaction = currentInteraction();
    INotationNoteInputPtr noteInput = interaction ? interaction->noteInput() : nullptr;
    return noteInput && noteInput->isNoteInputMode();
}

QString ImageCapturePanelModel::captureInfo() const
{
    INotationInteractionPtr interaction = currentInteraction();
    if (!interaction) {
        return QString();
    }

    muse::RectF bounds = interaction->captureBounds();
    if (bounds.isEmpty()) {
        if (m_captureModeEnabled) {
            return muse::qtrc("notation", "Shift+drag to create capture region");
        }
        return muse::qtrc("notation", "Enable capture mode to begin");
    }

    // Show dimensions in staff spaces (sp)
    return muse::qtrc("notation", "Region: %1 × %2 sp")
           .arg(QString::number(bounds.width(), 'f', 1))
           .arg(QString::number(bounds.height(), 'f', 1));
}

int ImageCapturePanelModel::exportFormatIndex() const
{
    return m_exportFormatIndex;
}

void ImageCapturePanelModel::setExportFormatIndex(int index)
{
    if (m_exportFormatIndex == index) {
        return;
    }

    m_exportFormatIndex = index;
    emit exportFormatIndexChanged();
    emit exportButtonTextChanged();
}

QString ImageCapturePanelModel::exportButtonText() const
{
    switch (m_exportFormatIndex) {
    case 0:
        return muse::qtrc("notation", "Export as PNG...");
    case 1:
        return muse::qtrc("notation", "Export as SVG...");
    default:
        return muse::qtrc("notation", "Export...");
    }
}

void ImageCapturePanelModel::exportCapture()
{
    INotationPtr notation = currentNotation();
    INotationInteractionPtr interaction = currentInteraction();
    if (!notation || !interaction) {
        LOGE() << "No notation or interaction available";
        return;
    }

    muse::RectF bounds = interaction->captureBounds();
    LOGI() << "Export capture bounds: " << bounds.x() << ", " << bounds.y()
           << " size: " << bounds.width() << " x " << bounds.height();
    if (bounds.isEmpty()) {
        LOGW() << "No capture region defined";
        return;
    }

    // Determine format based on selection
    std::string formatId;
    std::string formatFilter;
    std::string defaultExtension;
    bool useTransparentBackground;

    switch (m_exportFormatIndex) {
    case 0: // PNG
        formatId = "png";
        formatFilter = muse::trc("project/export", "PNG image") + " (*.png)";
        defaultExtension = ".png";
        useTransparentBackground = exportConfiguration()->exportPngWithTransparentBackground();
        break;
    case 1: // SVG
        formatId = "svg";
        formatFilter = muse::trc("project/export", "SVG image") + " (*.svg)";
        defaultExtension = ".svg";
        useTransparentBackground = exportConfiguration()->exportSvgWithTransparentBackground();
        break;
    default:
        LOGE() << "Unknown format index: " << m_exportFormatIndex;
        return;
    }

    // Show file save dialog
    io::path_t defaultPath = notation->project()->path();
    if (!defaultPath.empty()) {
        muse::io::path_t baseName = muse::io::basename(defaultPath);
        defaultPath = muse::io::dirpath(defaultPath) + "/" + baseName.toString() + "_capture" + defaultExtension;
    } else {
        defaultPath = "capture" + defaultExtension;
    }

    interactive()->selectSavingFile(
        muse::trc("notation", "Export Image Capture"),
        defaultPath,
        { formatFilter }
        ).onResolve(this, [this, bounds, formatId, useTransparentBackground](const io::path_t& selectedPath) {
        if (!selectedPath.empty()) {
            writeCapture(selectedPath, bounds, formatId, useTransparentBackground);
        }
    });
}

void ImageCapturePanelModel::writeCapture(const muse::io::path_t& selectedPath, const muse::RectF& bounds,
                                          const std::string& formatId, bool useTransparentBackground)
{
    INotationPtr notation = currentNotation();
    if (!notation) {
        return;
    }

    // Get writer for selected format
    project::INotationWriterPtr writer = writersRegister()->writer(formatId);
    if (!writer) {
        LOGE() << formatId << " writer not available";
        interactive()->error(muse::trc("notation", "Export failed"),
                             muse::trc("notation", "Export format is not available."));
        return;
    }

    // Prepare export options
    project::INotationWriter::Options options;
    options[project::INotationWriter::OptionKey::TRANSPARENT_BACKGROUND] = Val(useTransparentBackground);
    // Add capture rectangle option - pass components separately since Val doesn't preserve RectF
    options[project::INotationWriter::OptionKey::CAPTURE_RECT_X] = Val(bounds.x());
    options[project::INotationWriter::OptionKey::CAPTURE_RECT_Y] = Val(bounds.y());
    options[project::INotationWriter::OptionKey::CAPTURE_RECT_W] = Val(bounds.width());
    options[project::INotationWriter::OptionKey::CAPTURE_RECT_H] = Val(bounds.height());
    LOGI() << "Exporting as " << formatId << " with capture rect components in options";

    // Export to file
    muse::io::File file(selectedPath);
    if (!file.open(muse::io::File::WriteOnly)) {
        LOGE() << "Failed to open file for writing: " << selectedPath;
        interactive()->error(muse::trc("notation", "Export failed"),
                             muse::trc("notation", "Could not open file for writing."));
        return;
    }

    file.setMeta("file_path", selectedPath.toStdString());

    Ret ret = writer->writeSync(notation, file, options);
    //! NOTE The image writers don't check the result of writing to the file
    bool written = !file.hasError();
    const uint64_t expectedSize = file.size();
    file.close();

    //! NOTE The file system loses errors of flushing on close, so the size on disk is checked too
    if (ret && written) {
        const RetVal<uint64_t> size = fileSystem()->fileSize(selectedPath);
        written = size.ret && size.val == expectedSize;
    }
    if (ret && !written) {
        ret = make_ret(Ret::Code::UnknownError, muse::trc("notation", "Could not write the file."));
    }

    if (!ret) {
        LOGE() << "Export failed: " << ret.toString();
        interactive()->error(muse::trc("notation", "Export failed"),
                             ret.text().empty() ? muse::trc("notation", "Could not create the image.") : ret.text());
    } else {
        LOGI() << "Successfully exported capture to: " << selectedPath;
        interactive()->info(muse::trc("notation", "Export successful"),
                            muse::trc("notation", "Image capture exported successfully."));
    }
}

void ImageCapturePanelModel::clearCapture()
{
    INotationInteractionPtr interaction = currentInteraction();
    if (interaction) {
        interaction->clearImageCapture();
        updateCaptureInfo();
    }
}

INotationPtr ImageCapturePanelModel::currentNotation() const
{
    return projectSession()->currentNotation();
}

INotationInteractionPtr ImageCapturePanelModel::currentInteraction() const
{
    INotationPtr notation = currentNotation();
    return notation ? notation->interaction() : nullptr;
}

void ImageCapturePanelModel::updateCaptureInfo()
{
    emit hasCaptureChanged();
    emit captureInfoChanged();
}
