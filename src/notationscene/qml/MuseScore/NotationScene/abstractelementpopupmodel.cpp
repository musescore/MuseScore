/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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

#include "abstractelementpopupmodel.h"

#include "engraving/dom/property.h"
#include "engraving/dom/score.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notation/view/inotationviewstate.h"
#include "notation/view/elementpopuptypes.h"

#include "log.h"

using namespace mu::notation;

static const QHash<PopupModelType, mu::engraving::ElementTypeSet> POPUP_DEPENDENT_ELEMENT_TYPES = {
    { PopupModelType::TYPE_HARP_DIAGRAM, { mu::engraving::ElementType::HARP_DIAGRAM } },
    { PopupModelType::TYPE_CAPO, { mu::engraving::ElementType::CAPO } },
    { PopupModelType::TYPE_STRING_TUNINGS, { mu::engraving::ElementType::STRING_TUNINGS } },
    { PopupModelType::TYPE_SOUND_FLAG, { mu::engraving::ElementType::SOUND_FLAG, mu::engraving::ElementType::STAFF_TEXT } },
    { PopupModelType::TYPE_STAFF_VISIBILITY, { mu::engraving::ElementType::STAFF_VISIBILITY_INDICATOR } },
    { PopupModelType::TYPE_DYNAMIC, { mu::engraving::ElementType::DYNAMIC } },
    { PopupModelType::TYPE_TEXT,
      { mu::engraving::ElementType::TEXT,
        mu::engraving::ElementType::STAFF_TEXT,
        mu::engraving::ElementType::SYSTEM_TEXT,
        mu::engraving::ElementType::EXPRESSION,
        mu::engraving::ElementType::PLAYTECH_ANNOTATION,
        mu::engraving::ElementType::REHEARSAL_MARK,
        mu::engraving::ElementType::INSTRUMENT_CHANGE,
        mu::engraving::ElementType::FINGERING,
        mu::engraving::ElementType::STICKING,
        mu::engraving::ElementType::LYRICS,
        mu::engraving::ElementType::FIGURED_BASS,
        mu::engraving::ElementType::TEMPO_TEXT,
        mu::engraving::ElementType::PLAY_COUNT_TEXT } },
    { PopupModelType::TYPE_PARTIAL_TIE, { mu::engraving::ElementType::PARTIAL_TIE_SEGMENT, mu::engraving::ElementType::TIE_SEGMENT } },
    { PopupModelType::TYPE_STAVE_SHARING_CHANGE, { mu::engraving::ElementType::STAVE_SHARING_CHANGE } },
};

AbstractElementPopupModel::AbstractElementPopupModel(PopupModelType modelType, QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this)), m_modelType(modelType)
{
}

PopupModelType AbstractElementPopupModel::modelType() const
{
    return m_modelType;
}

QRect AbstractElementPopupModel::itemRect() const
{
    return m_itemRect;
}

bool AbstractElementPopupModel::hasElementEditPopup(const EngravingItem* element)
{
    return mu::notation::hasElementEditPopup(element);
}

bool AbstractElementPopupModel::hasTextStylePopup(const EngravingItem* element)
{
    return mu::notation::hasTextStylePopup(element);
}

PopupModelType AbstractElementPopupModel::modelTypeFromElement(const engraving::ElementType& elementType)
{
    return static_cast<PopupModelType>(elementPopupType(elementType));
}

muse::PointF AbstractElementPopupModel::fromLogical(muse::PointF point) const
{
    return currentNotation() ? currentNotation()->viewState()->matrix().map(point) : muse::PointF();
}

muse::RectF AbstractElementPopupModel::fromLogical(muse::RectF rect) const
{
    return currentNotation() ? currentNotation()->viewState()->matrix().map(rect) : muse::RectF();
}

INotationUndoStackPtr AbstractElementPopupModel::undoStack() const
{
    return currentNotation() ? currentNotation()->undoStack() : nullptr;
}

void AbstractElementPopupModel::beginCommand(const muse::TranslatableString& actionName)
{
    if (undoStack()) {
        undoStack()->prepareChanges(actionName);
    }
}

void AbstractElementPopupModel::beginMultiCommands(const muse::TranslatableString& actionName)
{
    beginCommand(actionName);

    if (undoStack()) {
        undoStack()->lock();
    }
}

void AbstractElementPopupModel::endCommand()
{
    if (undoStack()) {
        undoStack()->commitChanges();
    }
}

void AbstractElementPopupModel::endMultiCommands()
{
    if (undoStack()) {
        undoStack()->unlock();
    }

    endCommand();
}

void AbstractElementPopupModel::updateNotation()
{
    if (!currentNotation()) {
        return;
    }

    currentNotation()->notationChanged().send(muse::RectF());
}

INotationPtr AbstractElementPopupModel::currentNotation() const
{
    return projectSession()->currentNotation();
}

void AbstractElementPopupModel::changeItemProperty(mu::engraving::Pid id, const engraving::PropertyValue& value)
{
    IF_ASSERT_FAILED(m_item) {
        return;
    }

    mu::engraving::PropertyFlags flags = m_item->propertyFlags(id);
    if (flags == mu::engraving::PropertyFlags::STYLED) {
        flags = mu::engraving::PropertyFlags::UNSTYLED;
    }

    beginCommand(muse::TranslatableString("undoableAction", "Edit %1").arg(mu::engraving::propertyUserName(id)));
    m_item->undoChangeProperty(id, value, flags);
    endCommand();
    updateNotation();
}

void AbstractElementPopupModel::changeItemProperty(mu::engraving::Pid id, const engraving::PropertyValue& value,
                                                   mu::engraving::PropertyFlags flags)
{
    IF_ASSERT_FAILED(m_item) {
        return;
    }

    beginCommand(muse::TranslatableString("undoableAction", "Edit %1").arg(mu::engraving::propertyUserName(id)));
    m_item->undoChangeProperty(id, value, flags);
    endCommand();
    updateNotation();
}

INotationInteractionPtr AbstractElementPopupModel::interaction() const
{
    INotationPtr notation = projectSession()->currentNotation();
    return notation ? notation->interaction() : nullptr;
}

INotationSelectionPtr AbstractElementPopupModel::selection() const
{
    INotationInteractionPtr interaction = this->interaction();
    return interaction ? interaction->selection() : nullptr;
}

mu::engraving::Score* AbstractElementPopupModel::score() const
{
    INotationElementsPtr elements = currentNotation() ? currentNotation()->elements() : nullptr;
    return elements ? elements->msScore() : nullptr;
}

void AbstractElementPopupModel::init()
{
    m_item = nullptr;

    INotationSelectionPtr selection = this->selection();
    if (!selection) {
        return;
    }

    INotationUndoStackPtr undoStack = this->undoStack();
    if (!undoStack) {
        return;
    }

    mu::engraving::Score* score = this->score();
    if (!score) {
        return;
    }

    m_item = selection->element();

    score->elementDestroyed().onReceive(this, [this](EngravingItem* destroyed) {
        if (m_item == destroyed) {
            onItemDestroyed();
        }
    });

    undoStack->changesChannel().onReceive(this, [this] (const engraving::ScoreChanges& changes) {
        if (ignoreTextEditingChanges() && changes.isTextEditing) {
            return;
        }

        for (ElementType type : dependentElementTypes()) {
            if (muse::contains(changes.changedTypes, type)) {
                emit dataChanged();
                updateItemRect();
                return;
            }
        }
    });

    updateItemRect();
}

mu::engraving::ElementType AbstractElementPopupModel::elementType() const
{
    return firstElementTypeOfPopup(static_cast<ElementPopupType>(m_modelType));
}

const mu::engraving::ElementTypeSet& AbstractElementPopupModel::dependentElementTypes() const
{
    auto it = POPUP_DEPENDENT_ELEMENT_TYPES.find(m_modelType);
    if (it != POPUP_DEPENDENT_ELEMENT_TYPES.end()) {
        return it.value();
    }

    static const engraving::ElementTypeSet dummy;
    return dummy;
}

void AbstractElementPopupModel::onItemDestroyed()
{
    m_item = nullptr;
}

void AbstractElementPopupModel::updateItemRect()
{
    const QRect rect = m_item ? fromLogical(m_item->canvasBoundingRect()).toQRect() : QRect();

    if (m_itemRect != rect) {
        m_itemRect = rect;
        emit itemRectChanged(rect);
    }
}
