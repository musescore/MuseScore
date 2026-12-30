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

#include "chordbracketsettingsmodel.h"

#include "engraving/dom/arpeggio.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

ChordBracketSettingsModel::ChordBracketSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                                     IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel{parent, iocCtx, repository}
{
    setModelType(PropertiesPanelModelType::TYPE_CHORD_BRACKET);
    setElementType(mu::engraving::ElementType::CHORD_BRACKET);
    setTitle(muse::qtrc("propertiespanel", "Chord bracket"));

    createProperties();
}

void ChordBracketSettingsModel::createProperties()
{
    m_bracketRightSide = buildPropertyItem(Pid::BRACKET_RIGHT_SIDE);
    m_hookPos = buildPropertyItem(Pid::BRACKET_HOOK_POS);
    m_hookLen = buildPropertyItem(Pid::BRACKET_HOOK_LEN);
    m_parentheses = buildParenthesesPropertyItem();
}

void ChordBracketSettingsModel::loadProperties()
{
    loadPropertyItem(m_bracketRightSide);
    loadPropertyItem(m_hookPos);
    loadPropertyItem(m_hookLen);
    loadParenthesesPropertyItem(m_parentheses);

    updateIsBracket();
}

void ChordBracketSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    if (hasParenthesesChange(changedPropertyIdSet, changedStyleIdSet)) {
        loadParenthesesPropertyItem(m_parentheses);
    }
}

void ChordBracketSettingsModel::updateIsBracket()
{
    bool isBracket = true;
    for (EngravingItem* item : m_elementList) {
        if (item->isArpeggio() && toArpeggio(item)->arpeggioType() != ArpeggioType::BRACKET) {
            isBracket = false;
            break;
        }
    }

    if (m_isBracket != isBracket) {
        m_isBracket = isBracket;
        emit isBracketChanged(m_isBracket);
    }
}
