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

#include "engravingpluginapihelper.h"

#include "async/async.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep

#include "inotationwriter.h"
#include "types/projectfile.h"

#include "log.h"

using namespace mu::project;
using namespace mu::notation;
using namespace mu::engraving;
using namespace muse;

bool EngravingPluginAPIHelper::writeScore(const QString& name, const QString& ext)
{
    const INotationPtr notation = projectSession()->currentNotation();
    if (!notation) {
        LOGW() << "No notation found";
        return false;
    }

    const auto unitType = determineWriterUnitType(ext.toStdString());
    if (!unitType) {
        LOGW() << "'" << ext << "' format is not supported";
        return false;
    }

    const QString outPath = name.endsWith(ext) ? name : (name + '.' + ext);
    exportProjectScenario()->exportScores({ notation }, outPath, *unitType, /* openDestinationFolderOnExport */ false)
    .onResolve(this, [outPath](const Ret& ret) {
        if (!ret) {
            LOGE() << "score was not written to " << outPath << ": " << ret.toString();
        }
    });

    //! TODO: return promise to js
    return true;
}

Score* EngravingPluginAPIHelper::readScore(const QString& name)
{
    const muse::io::path_t path(name);
    const ProjectFile file(path);

    enqueue([this, file]() {
        return openProjectScenario()->openProject(file);
    });

    //! TODO: return promise to js
    return nullptr;
}

void EngravingPluginAPIHelper::closeScore(Score* expected)
{
    //! The score to close may not be loaded yet when the plugin asks for it,
    //! so what is current is checked when the operation is run
    enqueue([this, expected]() {
        if (expected) {
            const INotationPtr notation = projectSession()->currentNotation();
            if (!notation || !notation->elements() || notation->elements()->msScore() != expected) {
                LOGW() << "Only closing the selected score is currently supported";
                return async::make_promise<Ret>([](auto resolve) {
                    return resolve(make_ok());
                });
            }
        }

        return closeProjectController()->closeOpenedProject();
    });
}

void EngravingPluginAPIHelper::enqueue(Op op)
{
    m_queue.push_back(std::move(op));
    if (!m_running) {
        runNext();
    }
}

void EngravingPluginAPIHelper::runNext()
{
    if (m_queue.empty()) {
        m_running = false;
        return;
    }

    m_running = true;
    Op op = std::move(m_queue.front());
    m_queue.pop_front();

    //! Any result (Busy, Cancel, an error) moves on, so that one failed operation does not stall the rest
    op().onResolve(this, [this](const Ret& ret) {
        if (!ret) {
            LOGD() << "plugin operation failed: " << ret.toString();
        }

        async::Async::call(this, [this]() {
            runNext();
        });
    });
}

std::optional<INotationWriter::UnitType> EngravingPluginAPIHelper::determineWriterUnitType(const std::string& ext) const
{
    const INotationWriterPtr writer = writers()->writer(ext);
    if (!writer) {
        return std::nullopt;
    }

    if (writer->supportsUnitType(INotationWriter::UnitType::PER_PAGE)) {
        return INotationWriter::UnitType::PER_PAGE;
    } else if (writer->supportsUnitType(INotationWriter::UnitType::PER_PART)) {
        return INotationWriter::UnitType::PER_PART;
    } else {
        return INotationWriter::UnitType::MULTI_PART;
    }
}
