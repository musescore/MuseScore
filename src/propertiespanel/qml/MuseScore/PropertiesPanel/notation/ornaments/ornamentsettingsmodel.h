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

namespace mu::propertiespanel {
class OrnamentSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * placement READ placement CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * parentheses READ parentheses CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * intervalAbove READ intervalAbove CONSTANT)
    Q_PROPERTY(bool isIntervalAboveAvailable READ isIntervalAboveAvailable NOTIFY isIntervalAboveAvailableChanged)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * intervalBelow READ intervalBelow CONSTANT)
    Q_PROPERTY(bool isIntervalBelowAvailable READ isIntervalBelowAvailable NOTIFY isIntervalBelowAvailableChanged)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * intervalStep READ intervalStep CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * intervalType READ intervalType CONSTANT)
    Q_PROPERTY(bool isFullIntervalChoiceAvailable READ isFullIntervalChoiceAvailable NOTIFY isFullIntervalChoiceAvailableChanged)
    Q_PROPERTY(bool isPerfectStep READ isPerfectStep NOTIFY isPerfectStepChanged)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * showAccidental READ showAccidental CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * startOnUpperNote READ startOnUpperNote CONSTANT)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * showCueNote READ showCueNote CONSTANT)

public:
    explicit OrnamentSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    PropertyItem* placement() const;
    PropertyItem* parentheses() const;
    PropertyItem* intervalAbove() const;
    PropertyItem* intervalBelow() const;
    PropertyItem* intervalStep() const;
    PropertyItem* intervalType() const;
    PropertyItem* showAccidental() const;
    PropertyItem* showCueNote() const;
    PropertyItem* startOnUpperNote() const;

    bool isIntervalAboveAvailable() const;
    bool isIntervalBelowAvailable() const;
    bool isFullIntervalChoiceAvailable() const;
    bool isPerfectStep() const;

public slots:
    void setIsIntervalAboveAvailable(bool available);
    void setIsIntervalBelowAvailable(bool available);
    void setIsFullIntervalChoiceAvailable(bool available);
    void setIsPerfectStep(bool isPerfect);

signals:
    void isIntervalAboveAvailableChanged(bool available);
    void isIntervalBelowAvailableChanged(bool available);
    void isFullIntervalChoiceAvailableChanged(bool available);
    void isPerfectStepChanged(bool perfect);

private:
    void updateIsIntervalAboveAvailable();
    void updateIsIntervalBelowAvailable();
    void updateIsFullIntervalChoiceAvailable();
    void updateIsPerfectStep();
    void setIntervalStep(engraving::Pid id, mu::engraving::IntervalStep step);
    void setIntervalType(engraving::Pid id, mu::engraving::IntervalType type);
    QList<mu::engraving::EngravingItem*> parenthesesTargetElements() const override;

private:
    PropertyItem* m_placement = nullptr;
    PropertyItem* m_parentheses = nullptr;

    PropertyItem* m_intervalAbove = nullptr;
    bool m_isIntervalAboveAvailable = false;

    PropertyItem* m_intervalBelow = nullptr;
    bool m_isIntervalBelowAvailable = false;

    PropertyItem* m_intervalStep = nullptr;
    PropertyItem* m_intervalType = nullptr;
    bool m_isFullIntervalChoiceAvailable = false;
    bool m_isPerfectStep = false;

    PropertyItem* m_showAccidental = nullptr;
    PropertyItem* m_startOnUpperNote = nullptr;

    PropertyItem* m_showCueNote = nullptr;
};
}
