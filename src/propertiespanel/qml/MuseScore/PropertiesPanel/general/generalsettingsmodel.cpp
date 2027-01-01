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
#include "generalsettingsmodel.h"

#include "engraving/dom/fret.h"
#include "engraving/dom/harmony.h"

#include "engraving/editing/editvisibility.h"
#include "engraving/editing/transaction/transaction.h"

#include "notation/inotationelements.h"

#include "translation.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;

GeneralSettingsModel::GeneralSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx,
                                           IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    createProperties();

    setTitle(muse::qtrc("propertiespanel", "General"));
    setSectionType(PropertiesPanelSectionType::SECTION_GENERAL);

    m_playbackProxyModel = new PlaybackProxyModel(this, iocCtx, repository);
    m_playbackProxyModel->init();

    m_appearanceSettingsModel = new AppearanceSettingsModel(this, iocCtx, repository);
    m_appearanceSettingsModel->init();
}

void GeneralSettingsModel::createProperties()
{
    m_isVisible = buildPropertyItem(Pid::VISIBLE, [this](const mu::engraving::Pid, const QVariant& newValue) {
        onVisibleChanged(newValue.toBool());
    });

    m_isSmall = buildPropertyItem(Pid::SMALL, [this](const mu::engraving::Pid, const QVariant& newValue) {
        setPropertyValue(m_elementsForIsSmallProperty, Pid::SMALL, newValue);
    });

    m_isAutoPlaceAllowed = buildPropertyItem(Pid::AUTOPLACE, [this](const mu::engraving::Pid, const QVariant& newValue) {
        setPropertyValue(elementsForIsAutoPlaceProperty(), Pid::AUTOPLACE, newValue);
        m_appearanceSettingsModel->onNotationChanged({ Pid::AUTOPLACE }, {});
    }, nullptr, [this](const mu::engraving::Pid pid) {
        resetPropertyValue(elementsForIsAutoPlaceProperty(), pid);
        loadProperties();
        m_appearanceSettingsModel->onNotationChanged({ Pid::AUTOPLACE }, {});
    });
    m_isPlayable = buildPropertyItem(Pid::PLAY);
}

void GeneralSettingsModel::requestElements()
{
    m_elementList = m_repository->takeAllElements();

    QSet<EngravingItem*> elementsForIsSmallProperty;
    QSet<EngravingItem*> elementsForIsVisibleProperty;
    QSet<EngravingItem*> elementsForIsAutoPlaceProperty;
    QSet<EngravingItem*> elementsForIsPlayableProperty;

    for (EngravingItem* element : m_elementList) {
        if (element->isHarmony() && toHarmony(element)->isInFretBox()) {
            continue;
        }
        if (element->isFretDiagram() && toFretDiagram(element)->isInFretBox()) {
            continue;
        }

        // Trill cue note is small by definition, so isSmall property does not apply
        if (element->isNote() && toNote(element)->isTrillCueNote()) {
            continue;
        }

        EngravingItem* chord = element->findAncestor(ElementType::CHORD);

        if (chord) {
            elementsForIsSmallProperty.insert(chord);
        } else {
            elementsForIsSmallProperty.insert(element);
        }

        elementsForIsVisibleProperty.insert(element);
        elementsForIsPlayableProperty.insert(element);

        if (autoplaceAppliesToType(element->type())) {
            elementsForIsAutoPlaceProperty.insert(element);
        }
    }

    m_elementsForIsSmallProperty = elementsForIsSmallProperty.values();
    m_elementsForIsVisibleProperty = elementsForIsVisibleProperty.values();
    m_elementsForIsAutoPlaceProperty = elementsForIsAutoPlaceProperty.values();
    m_elementsForIsPlayableProperty = elementsForIsPlayableProperty.values();
}

void GeneralSettingsModel::loadProperties()
{
    static const PropertyIdSet propertyIdSet {
        Pid::VISIBLE,
        Pid::AUTOPLACE,
        Pid::PLAY,
        Pid::SMALL,
    };

    loadProperties(propertyIdSet);
    updateAreGeneralPropertiesAvailable();
}

void GeneralSettingsModel::onNotationChanged(const PropertyIdSet& changedPropertyIdSet, const StyleIdSet& changedStyleIdSet)
{
    loadProperties(changedPropertyIdSet);

    m_appearanceSettingsModel->onNotationChanged(changedPropertyIdSet, changedStyleIdSet);
    m_playbackProxyModel->onNotationChanged(changedPropertyIdSet, changedStyleIdSet);
}

void GeneralSettingsModel::loadProperties(const mu::engraving::PropertyIdSet& propertyIdSet)
{
    if (muse::contains(propertyIdSet, Pid::VISIBLE)) {
        loadPropertyItem(m_isVisible, m_elementsForIsVisibleProperty);
    }

    loadPropertyItem(m_isAutoPlaceAllowed, elementsForIsAutoPlaceProperty());

    if (muse::contains(propertyIdSet, Pid::PLAY)) {
        bool isMaster = isMasterNotation();
        m_isPlayable->setIsVisible(isMaster);

        if (isMaster) {
            loadPropertyItem(m_isPlayable, m_elementsForIsPlayableProperty);
        }
    }

    if (muse::contains(propertyIdSet, Pid::SMALL)) {
        loadPropertyItem(m_isSmall, m_elementsForIsSmallProperty);
    }
}

void GeneralSettingsModel::onCurrentNotationChanged()
{
    m_appearanceSettingsModel->onCurrentNotationChanged();
    m_playbackProxyModel->onCurrentNotationChanged();
}

void GeneralSettingsModel::onVisibleChanged(bool visible)
{
    const muse::TranslatableString actionName = visible
                                                ? TranslatableString("undoableAction", "Make element(s) visible")
                                                : TranslatableString("undoableAction", "Make element(s) invisible");

    beginCommand(actionName);

    Score* score = currentNotation()->elements()->msScore();

    for (EngravingItem* item : m_elementList) {
        EditVisibility::undoChangeVisible(score->transactionManager()->currentOrDummyTransaction(), item, visible);
    }

    updateNotation();
    endCommand();
}

PropertyItem* GeneralSettingsModel::isVisible() const
{
    return m_isVisible;
}

QList<EngravingItem*> GeneralSettingsModel::elementsForIsAutoPlaceProperty() const
{
    QList<EngravingItem*> elements;
    for (EngravingItem* element : m_elementsForIsAutoPlaceProperty) {
        if (element->autoplaceApplies()) {
            elements.push_back(element);
        }
    }
    return elements;
}

PropertyItem* GeneralSettingsModel::isAutoPlaceAllowed() const
{
    return m_isAutoPlaceAllowed;
}

PropertyItem* GeneralSettingsModel::isPlayable() const
{
    return m_isPlayable;
}

PropertyItem* GeneralSettingsModel::isSmall() const
{
    return m_isSmall;
}

PlaybackProxyModel* GeneralSettingsModel::playbackProxyModel() const
{
    return m_playbackProxyModel;
}

AppearanceSettingsModel* GeneralSettingsModel::appearanceSettingsModel() const
{
    return m_appearanceSettingsModel;
}

bool GeneralSettingsModel::areGeneralPropertiesAvailable()
{
    return m_areGeneralPropertiesAvailable;
}

void GeneralSettingsModel::updateAreGeneralPropertiesAvailable()
{
    static const std::set<ElementType> TYPES_NO_PROPERTIES = {
        ElementType::LAYOUT_BREAK,
        ElementType::SYSTEM_LOCK_INDICATOR
    };

    bool available = true;
    for (const EngravingItem* item : m_elementList) {
        if (item && muse::contains(TYPES_NO_PROPERTIES, item->type())) {
            available = false;
            break;
        }
    }

    if (m_areGeneralPropertiesAvailable != available) {
        m_areGeneralPropertiesAvailable = available;
        emit areGeneralPropertiesAvailableChanged(m_areGeneralPropertiesAvailable);
    }
}
