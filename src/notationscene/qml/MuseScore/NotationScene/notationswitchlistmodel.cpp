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

#include "notationswitchlistmodel.h"

#include "log.h"

using namespace mu::notation;
using namespace mu::project;

NotationSwitchListModel::NotationSwitchListModel(QObject* parent)
    : QAbstractListModel(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    m_notationChangedReceiver = std::make_unique<muse::async::Asyncable>();
}

void NotationSwitchListModel::load()
{
    TRACEFUNC;

    onCurrentProjectChanged();
    context()->currentProjectChanged().onNotify(m_notationChangedReceiver.get(), [this]() {
        onCurrentProjectChanged();
    });

    // Local patch (web/android): multi-score tabs. The tab list follows the
    // list of open projects: every open project contributes one tab (its
    // master score) followed by its open excerpts (parts).
    context()->openProjectsChanged().onNotify(m_notationChangedReceiver.get(), [this]() {
        onCurrentProjectChanged();
    });

    onCurrentNotationChanged();
    context()->currentNotationChanged().onNotify(m_notationChangedReceiver.get(), [this]() {
        onCurrentNotationChanged();
    });
}

void NotationSwitchListModel::onCurrentProjectChanged()
{
    async_disconnectAll();

    loadNotations();

    for (const INotationProjectPtr& project : context()->openProjects()) {
        if (!project) {
            continue;
        }

        IMasterNotationPtr masterNotation = project->masterNotation();
        if (masterNotation) {
            masterNotation->excerptsChanged().onNotify(this, [this]() {
                loadNotations();
            });
        }

        listenProjectSavingStatusChanged(project);
    }
}

void NotationSwitchListModel::onCurrentNotationChanged()
{
    INotationPtr notation = context()->currentNotation();
    if (!notation) {
        return;
    }

    int currentNotationIndex = m_notations.indexOf(notation);
    emit currentNotationIndexChanged(currentNotationIndex);
}

void NotationSwitchListModel::loadNotations()
{
    TRACEFUNC;

    beginResetModel();
    m_notations.clear();

    for (const INotationProjectPtr& project : context()->openProjects()) {
        if (!project) {
            continue;
        }

        IMasterNotationPtr masterNotation = project->masterNotation();
        if (!masterNotation) {
            continue;
        }

        INotationPtr masterNotationNotation = masterNotation->notation();
        if (!masterNotationNotation) {
            continue;
        }

        m_notations << masterNotationNotation;

        for (const IExcerptNotationPtr& excerpt: masterNotation->excerpts()) {
            if (excerpt->notation()->isOpen()) {
                m_notations << excerpt->notation();
            }

            listenNotationOpeningStatus(excerpt->notation());
            listenExcerptNotationTitleChanged(excerpt);
        }
    }

    endResetModel();

    if (!m_notations.contains(context()->currentNotation())) {
        // Mid-switch (open list updated before the new project becomes
        // current): the currentProjectChanged notification reloads us again.
        if (m_notations.isEmpty() || !context()->currentProject()) {
            return;
        }

        IMasterNotationPtr currentMaster = currentMasterNotation();
        int index = currentMaster ? m_notations.indexOf(currentMaster->notation()) : -1;
        if (index < 0) {
            index = 0;
        }
        setCurrentNotation(index);
    }
}

void NotationSwitchListModel::listenNotationOpeningStatus(INotationPtr notation)
{
    INotationWeakPtr weakNotationPtr = notation;

    notation->openChanged().onNotify(this, [this, weakNotationPtr]() {
        INotationPtr notation = weakNotationPtr.lock();
        if (!notation) {
            return;
        }

        if (notation->isOpen()) {
            if (m_notations.contains(notation)) {
                return;
            }

            // Local patch (web/android): multi-score tabs - insert the tab
            // right after the last tab of its own project.
            int insertAt = m_notations.size();
            INotationProjectPtr project = projectForNotation(notation);
            if (project && project->masterNotation()) {
                IMasterNotationPtr master = project->masterNotation();
                for (int i = m_notations.size() - 1; i >= 0; --i) {
                    INotationPtr existing = m_notations.at(i);
                    bool sameProject = existing == master->notation();
                    if (!sameProject) {
                        for (const IExcerptNotationPtr& excerpt : master->excerpts()) {
                            if (excerpt->notation() == existing) {
                                sameProject = true;
                                break;
                            }
                        }
                    }
                    if (sameProject) {
                        insertAt = i + 1;
                        break;
                    }
                }
            }

            beginInsertRows(QModelIndex(), insertAt, insertAt);
            m_notations.insert(insertAt, notation);
            endInsertRows();
        } else {
            int notationIndex = m_notations.indexOf(notation);
            if (notationIndex < 0) {
                return;
            }

            beginRemoveRows(QModelIndex(), notationIndex, notationIndex);
            m_notations.removeAt(notationIndex);
            endRemoveRows();
        }
    }, Asyncable::Mode::SetReplace);
}

void NotationSwitchListModel::listenExcerptNotationTitleChanged(IExcerptNotationPtr excerptNotation)
{
    INotationWeakPtr weakNotationPtr = excerptNotation->notation();

    excerptNotation->nameChanged().onNotify(this, [this, weakNotationPtr]() {
        INotationPtr notation = weakNotationPtr.lock();
        if (!notation) {
            return;
        }

        int index = m_notations.indexOf(notation);
        if (index < 0) {
            return;
        }
        QModelIndex modelIndex = this->index(index);
        emit dataChanged(modelIndex, modelIndex, { RoleTitle });
    }, Asyncable::Mode::SetReplace);
}

void NotationSwitchListModel::listenProjectSavingStatusChanged(INotationProjectPtr project)
{
    if (!project || !project->masterNotation()) {
        return;
    }

    // Local patch (web/android): multi-score tabs - every open project keeps
    // its own "unsaved changes" flag, so each tab shows its own * marker.
    INotationWeakPtr weakMasterNotationPtr = project->masterNotation()->notation();

    project->needSave().notification.onNotify(this, [this, weakMasterNotationPtr]() {
        INotationPtr masterNotation = weakMasterNotationPtr.lock();
        if (!masterNotation) {
            return;
        }

        int index = m_notations.indexOf(masterNotation);
        if (index < 0) {
            return;
        }
        QModelIndex modelIndex = this->index(index);
        emit dataChanged(modelIndex, modelIndex, { RoleNeedSave, RoleIsCloud });
    });

    project->displayNameChanged().onNotify(this, [this, weakMasterNotationPtr]() {
        INotationPtr masterNotation = weakMasterNotationPtr.lock();
        if (!masterNotation) {
            return;
        }

        int index = m_notations.indexOf(masterNotation);
        if (index < 0) {
            return;
        }
        QModelIndex modelIndex = this->index(index);
        emit dataChanged(modelIndex, modelIndex, { RoleTitle, RoleIsCloud });
    });
}

INotationPtr NotationSwitchListModel::currentNotation() const
{
    return context()->currentNotation();
}

IMasterNotationPtr NotationSwitchListModel::currentMasterNotation() const
{
    return context()->currentMasterNotation();
}

INotationProjectPtr NotationSwitchListModel::projectForNotation(const INotationPtr& notation) const
{
    if (!notation) {
        return nullptr;
    }

    for (const INotationProjectPtr& project : context()->openProjects()) {
        if (!project || !project->masterNotation()) {
            continue;
        }

        IMasterNotationPtr masterNotation = project->masterNotation();
        if (masterNotation->notation() == notation) {
            return project;
        }

        for (const IExcerptNotationPtr& excerpt : masterNotation->excerpts()) {
            if (excerpt->notation() == notation) {
                return project;
            }
        }
    }

    return nullptr;
}

QVariant NotationSwitchListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) {
        return QVariant();
    }

    INotationPtr notation = m_notations[index.row()];
    INotationProjectPtr project = projectForNotation(notation);

    switch (role) {
    case RoleTitle: return QVariant::fromValue(notation->name());
    case RoleNeedSave: {
        bool needSave = project && project->needSave().val && isMasterNotation(notation);
        return QVariant::fromValue(needSave);
    }
    case RoleIsCloud: {
        bool isCloud = project && project->isCloudProject() && isMasterNotation(notation);
        return QVariant::fromValue(isCloud);
    }
    }

    return QVariant();
}

int NotationSwitchListModel::rowCount(const QModelIndex&) const
{
    return m_notations.size();
}

QHash<int, QByteArray> NotationSwitchListModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { RoleTitle, "title" },
        { RoleNeedSave, "needSave" },
        { RoleIsCloud, "isCloud" }
    };

    return roles;
}

void NotationSwitchListModel::setCurrentNotation(int index)
{
    if (!isIndexValid(index)) {
        return;
    }

    INotationPtr notation = m_notations[index];

    // Local patch (web/android): multi-score tabs - switching to a tab that
    // belongs to another score also makes that project the current one.
    INotationProjectPtr project = projectForNotation(notation);
    if (project && project != context()->currentProject()) {
        context()->setCurrentProject(project);
    }

    context()->setCurrentNotation(notation);
}

void NotationSwitchListModel::closeNotation(int index)
{
    if (!isIndexValid(index)) {
        return;
    }

    INotationPtr notation = m_notations[index];
    INotationProjectPtr project = projectForNotation(notation);

    if (isMasterNotation(notation)) {
        // Local patch (web/android): multi-score tabs - file-close closes the
        // active score tab (with its own save prompt), so make this tab's
        // project current first.
        if (project && project != context()->currentProject()) {
            context()->setCurrentProject(project);
        }
        dispatcher()->dispatch("file-close");
    } else if (project && project->masterNotation()) {
        if (notation == currentNotation()) {
            // Set new current notation
            context()->setCurrentNotation(project->masterNotation()->notation());
        }
        project->masterNotation()->setExcerptIsOpen(notation, false);
    }
}

void NotationSwitchListModel::closeOtherNotations(int index)
{
    if (!isIndexValid(index)) {
        return;
    }

    INotationPtr notationToKeepOpen = m_notations[index];
    INotationProjectPtr projectToKeep = projectForNotation(notationToKeepOpen);
    if (!projectToKeep || !projectToKeep->masterNotation()) {
        return;
    }

    context()->setCurrentProject(projectToKeep);
    context()->setCurrentNotation(notationToKeepOpen);

    // Excerpts of the project that stays open (its master score tab is the
    // project itself and can only be closed by closing the tab).
    IMasterNotationPtr masterNotation = projectToKeep->masterNotation();
    for (const IExcerptNotationPtr& excerpt : masterNotation->excerpts()) {
        if (excerpt->notation() != notationToKeepOpen && excerpt->notation()->isOpen()) {
            masterNotation->setExcerptIsOpen(excerpt->notation(), false);
        }
    }

    // Local patch (web/android): multi-score tabs - close the tabs of the
    // other scores too.
    if (filesController()) {
        filesController()->closeOtherProjectTabs(projectToKeep);
    }
}

void NotationSwitchListModel::closeAllNotations()
{
    // Local patch (web/android): multi-score tabs - close every score tab.
    if (filesController()) {
        filesController()->closeAllProjectTabs();
    } else {
        dispatcher()->dispatch("file-close");
    }
}

QVariantList NotationSwitchListModel::contextMenuItems(int index) const
{
    if (!isIndexValid(index)) {
        return {};
    }

    QVariantList result {
        QVariantMap { { "id", "close-tab" }, { "title", muse::qtrc("notation", "Close tab") } },
    };

    bool canCloseOtherTabs = rowCount() > 2 || (rowCount() == 2 && isMasterNotation(m_notations[index]));
    if (canCloseOtherTabs) {
        result << QVariantMap { { "id", "close-other-tabs" }, { "title", muse::qtrc("notation", "Close other tabs") } };
    }

    bool canCloseAllTabs = rowCount() > 1;
    if (canCloseAllTabs) {
        result << QVariantMap { { "id", "close-all-tabs" }, { "title", muse::qtrc("notation", "Close all tabs") } };
    }

    return result;
}

void NotationSwitchListModel::handleContextMenuItem(int index, const QString& itemId)
{
    if (itemId == "close-tab") {
        closeNotation(index);
    } else if (itemId == "close-other-tabs") {
        closeOtherNotations(index);
    } else if (itemId == "close-all-tabs") {
        closeAllNotations();
    }
}

bool NotationSwitchListModel::isIndexValid(int index) const
{
    return index >= 0 && index < m_notations.size();
}

bool NotationSwitchListModel::isMasterNotation(const INotationPtr notation) const
{
    INotationProjectPtr project = projectForNotation(notation);
    return project && project->masterNotation() && project->masterNotation()->notation() == notation;
}
