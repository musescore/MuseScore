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
#include "dotsettingsmodel.h"

#include "engraving/dom/note.h"
#include "engraving/dom/notedot.h"
#include "engraving/editing/editparentheses.h"

#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

DotSettingsModel::DotSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setModelType(PropertiesPanelModelType::TYPE_NOTEDOT);
    setTitle(muse::qtrc("propertiespanel", "Dot"));

    createProperties();
}

void DotSettingsModel::createProperties()
{
    m_parentheses = buildParenthesesPropertyItem();
    m_dotPosition = buildPropertyItem(Pid::DOT_POSITION,
                                      [this](const Pid pid, const QVariant& newValue) {
        setPropertyValue(m_notes, pid, newValue);
        loadProperties();
    },
                                      nullptr,
                                      [this](const Pid pid) {
        resetPropertyValue(m_notes, pid);
        loadProperties();
    });
}

void DotSettingsModel::requestElements()
{
    m_dots.clear();
    m_notes.clear();
    m_elementList.clear();

    auto appendUnique = [](QList<EngravingItem*>& list, EngravingItem* item) {
        if (item && !list.contains(item)) {
            list.push_back(item);
        }
    };

    // Direct NoteDot selection (supports both note dots and rest dots)
    for (EngravingItem* item : m_repository->findElementsByType(ElementType::NOTEDOT)) {
        if (!item || !item->isNoteDot()) {
            continue;
        }
        appendUnique(m_dots, item);
        appendUnique(m_elementList, item);
        if (Note* note = toNoteDot(item)->note()) {
            appendUnique(m_notes, note);
        }
    }

    // Selected noteheads expose their augmentation dots and Pid::DOT_POSITION on the Note
    for (EngravingItem* item : m_repository->findElementsByType(ElementType::NOTEHEAD)) {
        if (!item || !item->isNote()) {
            continue;
        }
        Note* note = toNote(item);
        if (note->dots().empty()) {
            continue;
        }
        appendUnique(m_notes, note);
        appendUnique(m_elementList, note);
        for (NoteDot* dot : note->dots()) {
            appendUnique(m_dots, dot);
        }
    }

    if (m_elementList.isEmpty()) {
        loadParenthesesPropertyItem(m_parentheses);
        if (m_dotPosition) {
            m_dotPosition->setIsVisible(false);
            m_dotPosition->setIsEnabled(false);
        }
    }
}

void DotSettingsModel::loadProperties()
{
    loadParenthesesPropertyItem(m_parentheses);

    if (!m_dotPosition) {
        return;
    }

    if (m_notes.isEmpty()) {
        m_dotPosition->setIsVisible(false);
        m_dotPosition->setIsEnabled(false);
        return;
    }

    loadPropertyItem(m_dotPosition, m_notes);
    m_dotPosition->setIsVisible(true);
}

void DotSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    if (muse::contains(changedPropertyIdSet, Pid::DURATION)
        || muse::contains(changedPropertyIdSet, Pid::DURATION_TYPE_WITH_DOTS)) {
        // Adding or removing dots changes m_dots
        updateProperties();
        return;
    }

    if (muse::contains(changedPropertyIdSet, Pid::DOT_POSITION) && !m_notes.isEmpty()) {
        loadPropertyItem(m_dotPosition, m_notes);
    }

    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

QList<EngravingItem*> DotSettingsModel::parenthesesTargetElements() const
{
    QList<EngravingItem*> targets;
    for (EngravingItem* item : m_dots) {
        if (EditParentheses::canHaveParentheses(item)) {
            targets.push_back(item);
        }
    }
    return targets;
}

bool DotSettingsModel::shouldUpdateWhenEmpty() const
{
    return true;
}

PropertyItem* DotSettingsModel::parentheses() const
{
    return m_parentheses;
}

PropertyItem* DotSettingsModel::dotPosition() const
{
    return m_dotPosition;
}
