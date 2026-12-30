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
#ifndef MU_CONTEXT_IGLOBALCONTEXT_H
#define MU_CONTEXT_IGLOBALCONTEXT_H

#include <QList>

#include "async/notification.h"
#include "modularity/imoduleinterface.h"
#include "project/inotationproject.h"
#include "audio/main/iplayer.h"
#include "iplaybackstate.h"

namespace mu::context {
class IGlobalContext : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(mu::context::IGlobalContext)

public:
    virtual ~IGlobalContext() = default;

    virtual void setCurrentProject(const project::INotationProjectPtr& project) = 0;
    virtual project::INotationProjectPtr currentProject() const = 0;
    virtual muse::async::Notification currentProjectChanged() const = 0;

    // Local patch (web/android): multi-score tabs in the single-window wasm
    // build. Every project that has been opened or created in this window
    // stays alive in this list until it is closed; on the desktop build the
    // list only ever contains the current project (one project per window).
    virtual QList<project::INotationProjectPtr> openProjects() const = 0;
    virtual muse::async::Notification openProjectsChanged() const = 0;
    virtual void removeOpenProject(const project::INotationProjectPtr& project) = 0;

    virtual notation::IMasterNotationPtr currentMasterNotation() const = 0;
    virtual muse::async::Notification currentMasterNotationChanged() const = 0;

    virtual void setCurrentNotation(const notation::INotationPtr& notation) = 0;
    virtual notation::INotationPtr currentNotation() const = 0;
    virtual muse::async::Notification currentNotationChanged() const = 0;

    virtual void setCurrentPlayer(const muse::audio::IPlayerPtr& player) = 0;
    virtual IPlaybackStatePtr playbackState() const = 0;
};
}

#endif // MU_CONTEXT_IGLOBALCONTEXT_H
