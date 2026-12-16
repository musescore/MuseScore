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
#pragma once

#include "appshell/internal/istartupscenario.h"

#include "global/async/asyncable.h"
#include "global/modularity/ioc.h"
#include "interactive/iinteractive.h"

namespace mu::appshell {
class StartupScenario : public IStartupScenario, public muse::Contextable, public muse::async::Asyncable
{
    muse::ContextInject<muse::IInteractive> interactive = { this };

public:
    StartupScenario(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void setStartupType(const std::optional<std::string>& type) override;

    bool isStartWithNewFileAsSecondaryInstance() const override;

    const project::ProjectFile& startupScoreFile() const override;
    void setStartupScoreFile(const std::optional<project::ProjectFile>& file) override;

    void runOnSplashScreen() override;
    muse::async::Promise<muse::Ret> runAfterSplashScreen() override;
    muse::async::Notification startupPageOpened() const override;
    bool startupCompleted() const override;

private:

    bool m_startupCompleted = false;
    muse::async::Notification m_startupPageOpened;
};
}
