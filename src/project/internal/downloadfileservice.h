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

#include "idownloadfileservice.h"

#include "async/asyncable.h"
#include "modularity/ioc.h"

#include "io/ifilesystem.h"
#include "network/inetworkconfiguration.h"
#include "network/inetworkmanagercreator.h"
#include "network/itrustedhostsservice.h"

#include "inotationreadersregister.h"
#include "iprojectconfiguration.h"

namespace mu::project {
class DownloadFileService : public IDownloadFileService, public muse::async::Asyncable, public muse::Contextable
{
public:
    muse::GlobalInject<IProjectConfiguration> configuration;
    muse::GlobalInject<INotationReadersRegister> readers;
    muse::GlobalInject<muse::io::IFileSystem> fileSystem;
    muse::GlobalInject<muse::network::INetworkConfiguration> networkConfiguration;
    muse::GlobalInject<muse::network::INetworkManagerCreator> networkManagerCreator;
    muse::GlobalInject<muse::network::ITrustedHostsService> trustedHostsService;

    DownloadFileService(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    muse::async::Promise<muse::Ret> validateUrl(const QUrl& fileUrl) override;
    muse::Progress downloadFile(const QUrl& fileUrl, const QString& token) override;

private:
    void startDownload(const QUrl& fileUrl, const QString& token, muse::Progress progress);
    muse::RetVal<muse::io::path_t> saveDownloadedFile(const QUrl& fileUrl, const muse::ProgressResult& res, const QByteArray& data);
    bool isFileSupported(const std::string& suffix) const;

    muse::network::INetworkManagerPtr m_networkManager;
};
}
