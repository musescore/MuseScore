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
#ifndef MU_CONTEXT_GLOBALCONTEXT_H
#define MU_CONTEXT_GLOBALCONTEXT_H

#include <utility>

#include "../iglobalcontext.h"

#include "playbackstate.h"

namespace mu::context {
class GlobalContext : public IGlobalContext
{
public:

    GlobalContext();

    void setCurrentProject(const project::INotationProjectPtr& project) override;
    project::INotationProjectPtr currentProject() const override;
    muse::async::Notification currentProjectChanged() const override;

    // Local patch (web/android): multi-score tabs (wasm single-window build).
    QList<project::INotationProjectPtr> openProjects() const override;
    muse::async::Notification openProjectsChanged() const override;
    void removeOpenProject(const project::INotationProjectPtr& project) override;

    notation::IMasterNotationPtr currentMasterNotation() const override;
    muse::async::Notification currentMasterNotationChanged() const override;

    void setCurrentNotation(const notation::INotationPtr& notation) override;
    notation::INotationPtr currentNotation() const override;
    muse::async::Notification currentNotationChanged() const override;

    void setCurrentPlayer(const muse::audio::IPlayerPtr& player) override;
    IPlaybackStatePtr playbackState() const override;

private:
    void doSetCurrentNotation(const notation::INotationPtr& notation);

    project::INotationProjectPtr m_currentProject;
    muse::async::Notification m_currentProjectChanged;

    // Local patch (web/android): projects kept alive as tabs in this window
    // (wasm only; see openProjects()).
    QList<project::INotationProjectPtr> m_openProjects;
    muse::async::Notification m_openProjectsChanged;
    bool m_addingOpenProject = false;
    // Last notation shown per project, so switching back to a tab returns to
    // the same part/excerpt that was open there.
    QList<std::pair<project::INotationProjectPtr, std::weak_ptr<notation::INotation> > > m_lastNotations;

    notation::INotationPtr m_currentNotation;
    muse::async::Notification m_currentNotationChanged;

    std::shared_ptr<PlaybackState> m_playbackState;
};
}

#endif // MU_CONTEXT_GLOBALCONTEXT_H
