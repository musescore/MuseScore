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
#include "practicemodule.h"

#include "modularity/ioc.h"

#include "ipracticecontroller.h"
#include "internal/practicecontroller.h"

using namespace mu::practice;
using namespace muse;
using namespace muse::modularity;

std::string PracticeModule::moduleName() const
{
    return "practice";
}

void PracticeModule::registerExports()
{
    m_controller = std::make_shared<PracticeController>(iocContext());
    ioc()->registerExport<IPracticeController>(moduleName(), m_controller);
}

void PracticeModule::onInit(const IApplication::RunMode&)
{
    m_controller->init();
}
