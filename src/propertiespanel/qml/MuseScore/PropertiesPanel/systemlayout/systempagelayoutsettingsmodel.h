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

#include <qqmlintegration.h>

#include "propertiespanelabstractmodel.h"
#include "notation/notationtypes.h"
#include "rcommand/icommandsstate.h"

namespace mu::propertiespanel {
class SystemPageLayoutSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(QString shortcutMoveSystemUpPage READ shortcutMoveSystemUpPage CONSTANT)
    Q_PROPERTY(QString shortcutMoveSystemDownPage READ shortcutMoveSystemDownPage CONSTANT)
    Q_PROPERTY(QString shortcutMoveMeasureUpSystem READ shortcutMoveMeasureUpSystem CONSTANT)
    Q_PROPERTY(QString shortcutMoveMeasureDownSystem READ shortcutMoveMeasureDownSystem CONSTANT)
    Q_PROPERTY(QString shortcutToggleSystemLock READ shortcutToggleSystemLock CONSTANT)
    Q_PROPERTY(QString shortcutTogglePageLock READ shortcutTogglePageLock CONSTANT)
    Q_PROPERTY(QString shortcutMakeIntoSystem READ shortcutMakeIntoSystem CONSTANT)
    Q_PROPERTY(QString shortcutMakeIntoPage READ shortcutMakeIntoPage CONSTANT)

    Q_PROPERTY(bool allSystemsAreLocked READ allSystemsAreLocked NOTIFY allSystemsAreLockedChanged)
    Q_PROPERTY(bool allPagesAreLocked READ allPagesAreLocked NOTIFY allPagesAreLockedChanged)
    Q_PROPERTY(bool isBoxOnlySelection READ isBoxOnlySelection NOTIFY isBoxOnlySelectionChanged)
    Q_PROPERTY(bool isSystemTabAvailable READ isSystemTabAvailable NOTIFY isSystemTabAvailableChanged)

    Q_PROPERTY(int systemCount READ systemCount NOTIFY systemCountChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pageCountChanged)

    Q_PROPERTY(bool isToggleSystemLockEnabled READ isToggleSystemLockEnabled NOTIFY commandStatesChanged)
    Q_PROPERTY(bool isMoveNextPrevSystemEnabled READ isMoveNextPrevSystemEnabled NOTIFY commandStatesChanged)
    Q_PROPERTY(bool isMakeIntoSystemEnabled READ isMakeIntoSystemEnabled NOTIFY commandStatesChanged)
    Q_PROPERTY(bool isTogglePageLockEnabled READ isTogglePageLockEnabled NOTIFY commandStatesChanged)
    Q_PROPERTY(bool isMoveNextPrevPageEnabled READ isMoveNextPrevPageEnabled NOTIFY commandStatesChanged)
    Q_PROPERTY(bool isMakeIntoPageEnabled READ isMakeIntoPageEnabled NOTIFY commandStatesChanged)

    Q_PROPERTY(bool isSystemLayoutAvailable READ isSystemLayoutAvailable NOTIFY isSystemLayoutAvailableChanged)

    muse::ContextInject<muse::rcommand::ICommandsState> commandsState = { this };

public:
    explicit SystemPageLayoutSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                           IElementRepositoryService* repository);

    void createProperties() override { }
    void loadProperties() override;
    void requestElements() override { }

    bool isEmpty() const override;
    bool shouldUpdateOnEmptyPropertyAndStyleIdSets() const override;

    Q_INVOKABLE void moveSystemUpPage();
    QString shortcutMoveSystemUpPage() const;
    Q_INVOKABLE void moveMeasureUpSystem();
    QString shortcutMoveMeasureUpSystem() const;

    Q_INVOKABLE void moveSystemDownPage();
    QString shortcutMoveSystemDownPage() const;
    Q_INVOKABLE void moveMeasureDownSystem();
    QString shortcutMoveMeasureDownSystem() const;

    Q_INVOKABLE void toggleSystemLock();
    QString shortcutToggleSystemLock() const;
    Q_INVOKABLE void togglePageLock();
    QString shortcutTogglePageLock() const;
    bool allSystemsAreLocked() const;
    bool allPagesAreLocked() const;

    Q_INVOKABLE void makeIntoSystem();
    QString shortcutMakeIntoSystem() const;
    Q_INVOKABLE void makeIntoPage();
    QString shortcutMakeIntoPage() const;

    bool isBoxOnlySelection() const;
    bool isSystemTabAvailable() const;

    bool isSystemLayoutAvailable() const;
    Q_INVOKABLE void switchToPageView();

    int systemCount() const;
    int pageCount() const;

    bool isToggleSystemLockEnabled() const;
    bool isMoveNextPrevSystemEnabled() const;
    bool isMakeIntoSystemEnabled() const;
    bool isTogglePageLockEnabled() const;
    bool isMoveNextPrevPageEnabled() const;
    bool isMakeIntoPageEnabled() const;

protected:
    void onNotationChanged(const mu::engraving::PropertyIdSet&, const mu::engraving::StyleIdSet&) override;

private:
    void updateAllSystemsAreLocked();
    void updateAllPagesAreLocked();
    void updateIsBoxOnlySelection(const QSet<mu::notation::BoxType>& boxTypes);
    void updateIsSystemTabAvailable(const QSet<mu::notation::BoxType>& boxTypes);
    void updateIsSystemLayoutAvailable();

    QSet<mu::notation::BoxType> boxTypesInSelection() const;

    void updateSystemCount();
    void updatePageCount();

signals:
    void allSystemsAreLockedChanged(bool allLocked);
    void allPagesAreLockedChanged(bool allLocked);
    void isBoxOnlySelectionChanged(bool isBoxOnlySelection);
    void isSystemTabAvailableChanged(bool isSystemTabAvailable);
    void isSystemLayoutAvailableChanged(bool available);
    void systemCountChanged(int count);
    void pageCountChanged(int count);
    void commandStatesChanged();

private:
    bool m_allSystemsAreLocked = false;
    bool m_allPagesAreLocked = false;
    bool m_isBoxOnlySelection = false;
    bool m_isSystemTabAvailable = false;
    bool m_isSystemLayoutAvailable = false;

    size_t m_systemCount = 0;
    size_t m_pageCount = 0;

    std::map<muse::rcommand::Command, bool> m_commandsEnabledMap;
};
}
