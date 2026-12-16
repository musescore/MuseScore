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

#include "async/notification.h"
#include "modularity/imoduleinterface.h"
#include "notation/inotation_fwd.h"

#ifdef MUE_PROJECT_SUPPORT
#include "project/inotationproject_fwd.h"
#endif

namespace mu::project {
class IProjectSession : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(mu::project::IProjectSession)

public:
    virtual ~IProjectSession() = default;

#ifdef MUE_PROJECT_SUPPORT
    virtual void setProject(const project::INotationProjectPtr& project) = 0;
    virtual project::INotationProjectPtr project() const = 0;
    virtual muse::async::Notification projectChanged() const = 0;
#endif

    virtual notation::IMasterNotationPtr masterNotation() const = 0;
    virtual muse::async::Notification masterNotationChanged() const = 0;

    virtual void setCurrentNotation(const notation::INotationPtr& notation) = 0;
    virtual notation::INotationPtr currentNotation() const = 0;
    virtual muse::async::Notification currentNotationChanged() const = 0;
};
}
