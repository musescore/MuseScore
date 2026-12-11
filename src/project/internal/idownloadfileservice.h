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
#pragma once

#include "modularity/imoduleinterface.h"

#include "async/promise.h"
#include "progress.h"
#include "types/ret.h"

class QString;
class QUrl;

namespace mu::project {
//! Downloads files for the open-file deep link: musescore://open-file?url=<file url>&token=<token>
class IDownloadFileService : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IDownloadFileService)

public:
    virtual ~IDownloadFileService() = default;

    //! Checks that a file may be downloaded from the url: it's well-formed and its host is trusted
    virtual muse::async::Promise<muse::Ret> validateUrl(const QUrl& fileUrl) = 0;

    //! Checks the url and downloads the file with the token into a temporary file of a supported format.
    //! The progress finishes with the path of the file (the caller removes it) or with an error; canceling it cancels the download
    virtual muse::Progress downloadFile(const QUrl& fileUrl, const QString& token) = 0;
};
}
