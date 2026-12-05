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

#include "global/async/asyncable.h"

#include "types/string.h"
#include "modularity/ioc.h"
#include "interactive/iinteractive.h"
#ifndef ENGRAVING_NO_ACCESSIBILITY
#include "framework/accessibility/iaccessibilitycontroller.h"
#endif
#include "../inotationconfiguration.h"

#include "engraving/editing/editerror.h"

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

    void checkAndShowMScoreError();
    void showError(mu::engraving::EditError error);

private:
    void announce(const muse::String& announcement);

    mu::engraving::EditError m_currentDialogError = mu::engraving::EditError::MS_NO_ERROR;
};
}
