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
#include "globalcontext.h"

#include "notation/imasternotation.h"

using namespace mu::context;
using namespace mu::project;
using namespace mu::notation;
using namespace muse::async;

GlobalContext::GlobalContext()
{
    m_playbackState = std::make_shared<PlaybackState>();
}

void GlobalContext::setCurrentProject(const INotationProjectPtr& project)
{
    if (m_currentProject == project) {
        return;
    }

#ifdef Q_OS_WASM
    // Re-entrant call from an openProjectsChanged listener while a new tab is
    // being registered: the outer call continues right after the notify.
    if (m_addingOpenProject) {
        return;
    }

    // Local patch (web/android): multi-score tabs. Remember the notation shown
    // in the project we are leaving so switching back to its tab restores the
    // same excerpt/part, and keep every project alive in m_openProjects.
    if (m_currentProject && m_currentNotation && project) {
        bool remembered = false;
        for (auto& entry : m_lastNotations) {
            if (entry.first == m_currentProject) {
                entry.second = m_currentNotation;
                remembered = true;
                break;
            }
        }
        if (!remembered) {
            m_lastNotations.append({ m_currentProject, m_currentNotation });
        }
    }

    if (project && !m_openProjects.contains(project)) {
        m_addingOpenProject = true;
        m_openProjects.append(project);
        m_openProjectsChanged.notify();
        m_addingOpenProject = false;
    }
#endif

    m_currentProject = project;

    INotationPtr notation = project ? project->masterNotation()->notation() : nullptr;
#ifdef Q_OS_WASM
    if (project) {
        for (const auto& entry : m_lastNotations) {
            if (entry.first == project) {
                INotationPtr last = entry.second.lock();
                if (last && last->isOpen()) {
                    notation = last;
                }
                break;
            }
        }
    }
#endif
    doSetCurrentNotation(notation);

    m_currentProjectChanged.notify();
    m_currentNotationChanged.notify();
}

INotationProjectPtr GlobalContext::currentProject() const
{
    return m_currentProject;
}

Notification GlobalContext::currentProjectChanged() const
{
    return m_currentProjectChanged;
}

QList<INotationProjectPtr> GlobalContext::openProjects() const
{
#ifdef Q_OS_WASM
    // Local patch (web/android): all projects kept open as tabs.
    return m_openProjects;
#else
    if (m_currentProject) {
        return { m_currentProject };
    }
    return {};
#endif
}

Notification GlobalContext::openProjectsChanged() const
{
    return m_openProjectsChanged;
}

void GlobalContext::removeOpenProject(const INotationProjectPtr& project)
{
#ifdef Q_OS_WASM
    // Local patch (web/android): drop a closed tab from the open list.
    if (!project) {
        return;
    }

    for (int i = m_lastNotations.size() - 1; i >= 0; --i) {
        if (m_lastNotations.at(i).first == project) {
            m_lastNotations.removeAt(i);
        }
    }

    if (m_openProjects.removeOne(project)) {
        m_openProjectsChanged.notify();
    }
#else
    Q_UNUSED(project);
#endif
}

IMasterNotationPtr GlobalContext::currentMasterNotation() const
{
    return m_currentProject ? m_currentProject->masterNotation() : nullptr;
}

Notification GlobalContext::currentMasterNotationChanged() const
{
    //! NOTE Same as project
    return m_currentProjectChanged;
}

void GlobalContext::setCurrentNotation(const INotationPtr& notation)
{
    if (m_currentNotation == notation) {
        return;
    }

    doSetCurrentNotation(notation);
    m_currentNotationChanged.notify();
}

INotationPtr GlobalContext::currentNotation() const
{
    return m_currentNotation;
}

Notification GlobalContext::currentNotationChanged() const
{
    return m_currentNotationChanged;
}

void GlobalContext::doSetCurrentNotation(const INotationPtr& notation)
{
    if (m_currentNotation == notation) {
        return;
    }

    m_currentNotation = notation;

    if (m_currentNotation) {
        m_currentNotation->setIsOpen(true);
    }
}

void GlobalContext::setCurrentPlayer(const muse::audio::IPlayerPtr& player)
{
    m_playbackState->setPlayer(player);
}

IPlaybackStatePtr GlobalContext::playbackState() const
{
    return m_playbackState;
}
