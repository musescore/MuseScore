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
#pragma once

#include <memory>
#include <vector>

#include <QObject>
#include <QQmlParserStatus>
#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "interactive/iinteractive.h"
#include "io/ifilesystem.h"
#include "notation/inotation.h"
#include "project/iprojectsession.h"
#include "importexport/imagesexport/iimagesexportconfiguration.h"
#include "project/inotationwritersregister.h"

namespace mu::notation {
class ImageCapturePanelModel : public QObject, public QQmlParserStatus, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT

    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::GlobalInject<project::INotationWritersRegister> writersRegister;
    muse::GlobalInject<muse::io::IFileSystem> fileSystem;
    muse::GlobalInject<iex::imagesexport::IImagesExportConfiguration> exportConfiguration;

    Q_PROPERTY(bool captureModeEnabled READ captureModeEnabled WRITE setCaptureModeEnabled NOTIFY captureModeEnabledChanged)
    Q_PROPERTY(bool hasCapture READ hasCapture NOTIFY hasCaptureChanged)
    Q_PROPERTY(bool noteInputMode READ isNoteInputMode NOTIFY noteInputModeChanged)
    Q_PROPERTY(QString captureInfo READ captureInfo NOTIFY captureInfoChanged)
    Q_PROPERTY(int exportFormatIndex READ exportFormatIndex WRITE setExportFormatIndex NOTIFY exportFormatIndexChanged)
    Q_PROPERTY(QString exportButtonText READ exportButtonText NOTIFY exportButtonTextChanged)

public:
    explicit ImageCapturePanelModel(QObject* parent = nullptr);
    ~ImageCapturePanelModel() override;

    bool captureModeEnabled() const;
    void setCaptureModeEnabled(bool enabled);

    bool hasCapture() const;
    bool isNoteInputMode() const;

    QString captureInfo() const;

    int exportFormatIndex() const;
    void setExportFormatIndex(int index);

    QString exportButtonText() const;

    Q_INVOKABLE void exportCapture();
    Q_INVOKABLE void clearCapture();

signals:
    void captureModeEnabledChanged();
    void hasCaptureChanged();
    void captureInfoChanged();
    void noteInputModeChanged();
    void exportFormatIndexChanged();
    void exportButtonTextChanged();

private:
    void classBegin() override;
    void componentComplete() override {}

    void writeCapture(const muse::io::path_t& path, const muse::RectF& bounds, const std::string& formatId, bool useTransparentBackground);

    INotationPtr currentNotation() const;
    INotationInteractionPtr currentInteraction() const;

    void onNotationChanged();
    void applyCaptureMode();
    void updateCaptureInfo();

    bool m_captureModeEnabled = false;
    std::vector<std::weak_ptr<INotationInteraction> > m_capturingInteractions; // one per tab that got capture mode
    int m_exportFormatIndex = 0; // 0 = PNG, 1 = SVG
};
}
