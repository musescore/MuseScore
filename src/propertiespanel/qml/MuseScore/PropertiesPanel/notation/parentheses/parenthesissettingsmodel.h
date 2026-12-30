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
#pragma once

#include <vector>

#include <qqmlintegration.h>

#include "engraving/dom/parenthesis.h"
#include "propertiespanelabstractmodel.h"

namespace mu::propertiespanel {
class ParenthesisSettingsModel : public PropertiesPanelAbstractModel
{
    Q_OBJECT
    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable from QML")

    Q_PROPERTY(mu::propertiespanel::PropertyItem * syncPair READ syncPair CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * style READ style CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * useSmuflSymbol READ useSmuflSymbol CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * repeatAtSystemBreak READ repeatAtSystemBreak CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * topExtension READ topExtension CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bottomExtension READ bottomExtension CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * verticalExtension READ verticalExtension CONSTANT)
    Q_PROPERTY(double minTopExtension READ minTopExtension NOTIFY minExtensionsChanged)
    Q_PROPERTY(double minBottomExtension READ minBottomExtension NOTIFY minExtensionsChanged)

    Q_PROPERTY(bool hasRoundParentheses READ hasRoundParentheses NOTIFY filteredParenthesesChanged)
    Q_PROPERTY(bool hasBracketParentheses READ hasBracketParentheses NOTIFY filteredParenthesesChanged)

    Q_PROPERTY(mu::propertiespanel::PropertyItem * midWidth READ midWidth CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * endWidth READ endWidth CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * curvature READ curvature CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bracketLineWidth READ bracketLineWidth CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bracketHookLen READ bracketHookLen CONSTANT)
    Q_PROPERTY(mu::propertiespanel::PropertyItem * bracketHookPos READ bracketHookPos CONSTANT)

public:
    explicit ParenthesisSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository);

    PropertyItem* syncPair() const;
    PropertyItem* style() const;
    PropertyItem* useSmuflSymbol() const;
    PropertyItem* repeatAtSystemBreak() const;
    PropertyItem* topExtension() const;
    PropertyItem* bottomExtension() const;
    PropertyItem* verticalExtension() const;
    double minTopExtension() const;
    double minBottomExtension() const;

    bool hasRoundParentheses() const;
    bool hasBracketParentheses() const;

    PropertyItem* midWidth() const;
    PropertyItem* endWidth() const;
    PropertyItem* curvature() const;
    PropertyItem* bracketLineWidth() const;
    PropertyItem* bracketHookLen() const;
    PropertyItem* bracketHookPos() const;

signals:
    void minExtensionsChanged();
    void filteredParenthesesChanged();

private:
    void createProperties() override;
    void requestElements() override;
    void loadProperties() override;
    void onNotationChanged(const mu::engraving::PropertyIdSet& changedPropertyIdSet,
                           const mu::engraving::StyleIdSet& changedStyleIdSet) override;

    void loadRevertOnlyPropertyItem(PropertyItem* propertyItem, const QList<mu::engraving::EngravingItem*>& elements);
    void subscribeToSelectionChanged();
    void updateFilteredParentheses();
    std::vector<mu::engraving::Parenthesis*> pairedParentheses() const;
    void loadSyncPair();
    void loadUseSmuflSymbol();
    void loadRepeatAtSystemBreak();
    void onSyncPairChanged(const QVariant& newValue);
    void onExtensionChanged(mu::engraving::Pid pid, const QVariant& newValue);
    void updateVerticalExtension();
    void updateMinExtensions();
    void resetVerticalExtension();

    PropertyItem* m_syncPair = nullptr;
    PropertyItem* m_style = nullptr;
    PropertyItem* m_useSmuflSymbol = nullptr;
    PropertyItem* m_repeatAtSystemBreak = nullptr;
    PropertyItem* m_topExtension = nullptr;
    PropertyItem* m_bottomExtension = nullptr;
    PropertyItem* m_verticalExtension = nullptr;

    PropertyItem* m_midWidth = nullptr;
    PropertyItem* m_endWidth = nullptr;
    PropertyItem* m_curvature = nullptr;
    PropertyItem* m_bracketLineWidth = nullptr;
    PropertyItem* m_bracketHookLen = nullptr;
    PropertyItem* m_bracketHookPos = nullptr;

    QList<mu::engraving::EngravingItem*> m_roundParentheses;
    QList<mu::engraving::EngravingItem*> m_bracketParentheses;
    bool m_hasRoundParentheses = false;
    bool m_hasBracketParentheses = false;

    double m_minTopExtension = mu::engraving::Parenthesis::UNBOUNDED_MIN_EXTENSION.val();
    double m_minBottomExtension = mu::engraving::Parenthesis::UNBOUNDED_MIN_EXTENSION.val();
};
}
