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

#pragma once

#include "modularity/imoduleinterface.h"
#include "async/promise.h"
#include "async/notification.h"
#include "types/ret.h"

#include "project/types/projectfile.h"

namespace mu::appshell {
class IStartupScenario : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IStartupScenario)

public:
    virtual ~IStartupScenario() = default;

    virtual void setStartupType(const std::optional<std::string>& type) = 0;

    virtual bool isStartWithNewFileAsSecondaryInstance() const = 0;

    virtual const project::ProjectFile& startupScoreFile() const = 0;
    virtual void setStartupScoreFile(const std::optional<project::ProjectFile>& file) = 0;

    virtual void runOnSplashScreen() = 0;
    virtual muse::async::Promise<muse::Ret> runAfterSplashScreen() = 0;

    //! NOTE Notified when the startup page has been opened, before the startup actions (e.g. opening a score) run
    virtual muse::async::Notification startupPageOpened() const = 0;

    virtual bool startupCompleted() const = 0;
};
}
