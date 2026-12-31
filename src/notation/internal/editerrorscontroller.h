/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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

#include <optional>

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "types/ret.h"
#include "types/string.h"

#include "interactive/iinteractive.h"
#ifndef ENGRAVING_NO_ACCESSIBILITY
#include "accessibility/iaccessibilitycontroller.h"
#endif

#include "../inotationconfiguration.h"

namespace mu::notation {
class EditErrorsController : public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<muse::IInteractive> interactive = { this };
#ifndef ENGRAVING_NO_ACCESSIBILITY
    muse::ContextInject<muse::accessibility::IAccessibilityController> accessibilityController = { this };
#endif

public:
    EditErrorsController(const muse::modularity::ContextPtr& iocCtx);

    /// Shows the engraving error or warning that `ret` carries, if any
    void showError(const muse::Ret& ret);

private:
    void announce(const muse::String& announcement);

    std::optional<muse::RetCode> m_currentDialogError;
};
}
