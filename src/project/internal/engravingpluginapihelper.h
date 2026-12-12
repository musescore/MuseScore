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

#include <deque>
#include <functional>

#include "engraving/iengravingpluginapihelper.h"

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "async/promise.h"
#include "types/ret.h"
#include "project/iprojectsession.h"
#include "iexportprojectscenario.h"
#include "inotationwritersregister.h"
#include "iopenprojectscenario.h"
#include "icloseprojectscenario.h"

namespace mu::project {
class EngravingPluginAPIHelper : public engraving::IEngravingPluginAPIHelper, public muse::Contextable, public muse::async::Asyncable
{
public:
    muse::GlobalInject<INotationWritersRegister> writers;
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<IOpenProjectScenario> openProjectScenario = { this };
    muse::ContextInject<ICloseProjectScenario> closeProjectController = { this };
    muse::ContextInject<IExportProjectScenario> exportProjectScenario = { this };

    EngravingPluginAPIHelper(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    bool writeScore(const QString& name, const QString& ext) override;
    engraving::Score* readScore(const QString& name) override;
    void closeScore(engraving::Score* expected) override;

private:
    //! Scenario calls are asynchronous, so plugin calls are run one after another
    using Op = std::function<muse::async::Promise<muse::Ret>()>;

    void enqueue(Op op);
    void runNext();

    std::optional<INotationWriter::UnitType> determineWriterUnitType(const std::string& ext) const;

    std::deque<Op> m_queue;
    bool m_running = false;
};
}
