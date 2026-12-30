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
#include "textsettingsmodel.h"

#include <QFont>

#include "translation.h"
#include "realfn.h"

#include "types/commontypes.h"
#include "types/texttypes.h"

#include "engraving/dom/dynamic.h"
#include "engraving/dom/score.h"
#include "engraving/dom/textbase.h"
#include "engraving/editing/editparentheses.h"
#include "engraving/types/typesconv.h"

#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationinteraction.h" // IWYU pragma: keep

#include "palette/palettecommands.h"
#include "notation/notationcommands.h"

#include "log.h"

using namespace mu::propertiespanel;
using namespace mu::engraving;
using namespace mu::palette;
using namespace mu::notation;

TextSettingsModel::TextSettingsModel(QObject* parent, const muse::modularity::ContextPtr& iocCtx, IElementRepositoryService* repository)
    : PropertiesPanelAbstractModel(parent, iocCtx, repository)
{
    setSectionType(PropertiesPanelSectionType::SECTION_TEXT);
    setTitle(muse::qtrc("propertiespanel", "Text"));
    createProperties();

    isTextEditingChanged().onNotify(this, [this]() {
        loadProperties();
        setIsSpecialCharactersInsertionAvailable(isTextEditingStarted());
        updateTextPropertiesAvailability();
    });

    setIsSpecialCharactersInsertionAvailable(isTextEditingStarted());
    updateTextPropertiesAvailability();
}

void TextSettingsModel::createProperties()
{
    m_fontFamily = buildPropertyItem(Pid::FONT_FACE);
    m_fontStyle = buildPropertyItem(Pid::FONT_STYLE);
    m_fontSize = buildPropertyItem(Pid::FONT_SIZE);
    m_textLineSpacing = buildPropertyItem(mu::engraving::Pid::TEXT_LINE_SPACING);

    m_horizontalAlignment = buildPropertyItem(mu::engraving::Pid::ALIGN, [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, QVariantList({ newValue.toInt(), m_verticalAlignment->value().toInt() }));
    }, [this](const mu::engraving::Sid sid, const QVariant& newValue) {
        updateStyleValue(sid, QVariantList({ newValue.toInt(), m_verticalAlignment->value().toInt() }));
        emit requestReloadPropertyItems();
    });

    m_verticalAlignment = buildPropertyItem(mu::engraving::Pid::ALIGN, [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, QVariantList({ m_horizontalAlignment->value().toInt(), newValue.toInt() }));
    }, [this](const mu::engraving::Sid sid, const QVariant& newValue) {
        updateStyleValue(sid, QVariantList({ m_horizontalAlignment->value().toInt(), newValue.toInt() }));
        emit requestReloadPropertyItems();
    });

    m_horizontalPosition = buildPropertyItem(Pid::POSITION);

    m_symbolSize = buildPropertyItem(mu::engraving::Pid::MUSIC_SYMBOL_SIZE);
    m_symbolScale = buildPropertyItem(mu::engraving::Pid::MUSICAL_SYMBOLS_SCALE, [this](const Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, newValue.toDouble() / 100);
    }, [this](const Sid sid, const QVariant& newValue) {
        updateStyleValue(sid, newValue.toDouble() / 100);
        emit requestReloadPropertyItems();
    });

    m_isSizeSpatiumDependent = buildPropertyItem(mu::engraving::Pid::SIZE_SPATIUM_DEPENDENT);
    m_parentheses = buildParenthesesPropertyItem();

    m_frameType = buildPropertyItem(mu::engraving::Pid::FRAME_TYPE, [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, newValue);

        updateFramePropertiesAvailability();
    });

    m_frameBorderColor = buildPropertyItem(mu::engraving::Pid::FRAME_FG_COLOR);
    m_frameFillColor = buildPropertyItem(mu::engraving::Pid::FRAME_BG_COLOR);
    m_frameThickness = buildPropertyItem(mu::engraving::Pid::FRAME_WIDTH);
    m_frameMargin = buildPropertyItem(mu::engraving::Pid::FRAME_PADDING);
    m_frameCornerRadius = buildPropertyItem(mu::engraving::Pid::FRAME_ROUND);

    m_textType = buildPropertyItem(mu::engraving::Pid::TEXT_STYLE, [this](const mu::engraving::Pid pid, const QVariant& newValue) {
        onPropertyValueChanged(pid, newValue);
        emit requestReloadPropertyItems();
    });
    m_textPlacement = buildPropertyItem(mu::engraving::Pid::PLACEMENT);
    m_textScriptAlignment = buildPropertyItem(mu::engraving::Pid::TEXT_SCRIPT_ALIGN);
}

void TextSettingsModel::requestElements()
{
    m_elementList.clear();
    for (EngravingItem* elem : m_repository->findElementsByType(ElementType::TEXT)) {
        EngravingObject* parent = elem->ownershipParent();
        if (!parent || !parent->isTextLineBaseSegment()) {
            m_elementList << elem;
            continue;
        }
        // Get/set properties of the TextLineBase instead of the text itself...
        TextLineBaseSegment* tlbs = toTextLineBaseSegment(parent);
        TextLineBase* tlb = tlbs->textLineBase();
        if (!m_elementList.contains(tlb)) {
            m_elementList << tlb;
        }
    }
}

void TextSettingsModel::loadProperties()
{
    static const PropertyIdSet textPropertyIdSet {
        Pid::FONT_FACE,
        Pid::FONT_STYLE,
        Pid::FONT_SIZE,
        Pid::TEXT_LINE_SPACING,
        Pid::ALIGN,
        Pid::POSITION,
        Pid::MUSIC_SYMBOL_SIZE,
        Pid::MUSICAL_SYMBOLS_SCALE,
        Pid::TEXT_SIZE_SPATIUM_DEPENDENT,
        Pid::FRAME_TYPE,
        Pid::FRAME_BG_COLOR,
        Pid::FRAME_FG_COLOR,
        Pid::FRAME_WIDTH,
        Pid::FRAME_PADDING,
        Pid::FRAME_ROUND,
        Pid::TEXT_STYLE,
        Pid::PLACEMENT,
        Pid::TEXT_SCRIPT_ALIGN
    };

    loadProperties(textPropertyIdSet);
    loadParenthesesPropertyItem(m_parentheses);
}

void TextSettingsModel::loadProperties(const PropertyIdSet& propertyIdSet)
{
    if (muse::contains(propertyIdSet, Pid::FONT_FACE)) {
        loadPropertyItem(m_fontFamily, [](const QVariant& elementPropertyValue) -> QVariant {
            return elementPropertyValue.toString() == mu::engraving::TextBase::UNDEFINED_FONT_FAMILY
                   ? QVariant() : elementPropertyValue.toString();
        });

        m_fontFamily->setIsEnabled(true);
    }

    if (muse::contains(propertyIdSet, Pid::FONT_STYLE)) {
        loadPropertyItem(m_fontStyle, [](const QVariant& elementPropertyValue) -> QVariant {
            return elementPropertyValue.toInt() == static_cast<int>(mu::engraving::FontStyle::Undefined)
                   ? QVariant() : elementPropertyValue.toInt();
        });

        m_fontStyle->setIsEnabled(true);
    }

    if (muse::contains(propertyIdSet, Pid::FONT_SIZE)) {
        loadPropertyItem(m_fontSize, [](const QVariant& elementPropertyValue) -> QVariant {
            return muse::RealIsEqual(elementPropertyValue.toDouble(), mu::engraving::TextBase::UNDEFINED_FONT_SIZE)
                   ? QVariant() : elementPropertyValue.toDouble();
        });

        m_fontSize->setIsEnabled(true);
    }

    if (muse::contains(propertyIdSet, Pid::TEXT_LINE_SPACING)) {
        loadPropertyItem(m_textLineSpacing, formatDoubleFunc);
    }

    if (muse::contains(propertyIdSet, Pid::ALIGN)) {
        loadPropertyItem(m_horizontalAlignment, [](const QVariant& elementPropertyValue) -> QVariant {
            QVariantList list = elementPropertyValue.toList();
            return list.size() >= 2 ? list[0] : QVariant();
        });

        loadPropertyItem(m_verticalAlignment, [](const QVariant& elementPropertyValue) -> QVariant {
            QVariantList list = elementPropertyValue.toList();
            return list.size() >= 2 ? list[1] : QVariant();
        });
    }

    if (muse::contains(propertyIdSet, Pid::POSITION)) {
        loadPropertyItem(m_horizontalPosition);
    }

    if (muse::contains(propertyIdSet, Pid::MUSIC_SYMBOL_SIZE)) {
        loadPropertyItem(m_symbolSize);
    }

    if (muse::contains(propertyIdSet, Pid::MUSICAL_SYMBOLS_SCALE)) {
        loadPropertyItem(m_symbolScale, [](const QVariant& elementPropertyValue) -> QVariant {
            return static_cast<int>(muse::DataFormatter::roundDouble(elementPropertyValue.toDouble() * 100.0));
        });
    }

    if (muse::contains(propertyIdSet, Pid::TEXT_SIZE_SPATIUM_DEPENDENT)) {
        loadPropertyItem(m_isSizeSpatiumDependent);
    }

    if (muse::contains(propertyIdSet, Pid::FRAME_TYPE)) {
        loadPropertyItem(m_frameType);
    }
    if (muse::contains(propertyIdSet, Pid::FRAME_FG_COLOR)) {
        loadPropertyItem(m_frameBorderColor);
    }
    if (muse::contains(propertyIdSet, Pid::FRAME_BG_COLOR)) {
        loadPropertyItem(m_frameFillColor);
    }

    if (muse::contains(propertyIdSet, Pid::FRAME_WIDTH)) {
        loadPropertyItem(m_frameThickness, formatDoubleFunc);
    }
    if (muse::contains(propertyIdSet, Pid::FRAME_PADDING)) {
        loadPropertyItem(m_frameMargin, formatDoubleFunc);
    }
    if (muse::contains(propertyIdSet, Pid::FRAME_ROUND)) {
        loadPropertyItem(m_frameCornerRadius, formatDoubleFunc);
    }

    if (muse::contains(propertyIdSet, Pid::TEXT_STYLE)) {
        loadPropertyItem(m_textType);
    }
    if (muse::contains(propertyIdSet, Pid::PLACEMENT)) {
        loadPropertyItem(m_textPlacement);
    }
    if (muse::contains(propertyIdSet, Pid::TEXT_SCRIPT_ALIGN)) {
        loadPropertyItem(m_textScriptAlignment, [](const QVariant& elementPropertyValue) -> QVariant {
            return elementPropertyValue.toInt() == static_cast<int>(mu::engraving::VerticalAlignment::AlignUndefined)
                   ? QVariant() : elementPropertyValue.toInt();
        });
    }

    updateTextPropertiesAvailability();
    updateFramePropertiesAvailability();
    updateStaffPropertiesAvailability();
    updateIsDynamicSpecificSettings();
    updateIsHorizontalAlignmentAvailable();
    updateIsSystemObjectBelowBottomStaff();
    updateIsSymbolSizeAvailable();
    updateIsScriptSizeAvailable();
    updateIsLineSpacingAvailable();
    updateIsPositionAvailable();
    updateUsePositionRelativeToLine();
    updateLeftPositionText();
    updateCenterPositionText();
    updateRightPositionText();
}

void TextSettingsModel::onNotationChanged(const PropertyIdSet& changedProperyIds, const StyleIdSet& changedStyleIds)
{
    loadProperties(changedProperyIds);

    if (hasParenthesesChange(changedProperyIds, changedStyleIds)) {
        loadParenthesesPropertyItem(m_parentheses);
    }

    for (Sid s : {
        Sid::user1Name,
        Sid::user2Name,
        Sid::user3Name,
        Sid::user4Name,
        Sid::user5Name,
        Sid::user6Name,
        Sid::user7Name,
        Sid::user8Name,
        Sid::user9Name,
        Sid::user10Name,
        Sid::user11Name,
        Sid::user12Name
    }) {
        if (changedStyleIds.find(s) != changedStyleIds.cend()) {
            m_textStyles.clear();
            emit textStylesChanged();
            break;
        }
    }
}

void TextSettingsModel::insertSpecialCharacters()
{
    commandDispatcher()->dispatch(ToggleSpecialCharactersCommand {});
}

void TextSettingsModel::showStaffTextProperties()
{
    commandDispatcher()->dispatch(OpenStaffTextPropertiesCommand::id);
}

PropertyItem* TextSettingsModel::fontFamily() const
{
    return m_fontFamily;
}

PropertyItem* TextSettingsModel::fontStyle() const
{
    return m_fontStyle;
}

PropertyItem* TextSettingsModel::fontSize() const
{
    return m_fontSize;
}

PropertyItem* TextSettingsModel::textLineSpacing() const
{
    return m_textLineSpacing;
}

PropertyItem* TextSettingsModel::horizontalAlignment() const
{
    return m_horizontalAlignment;
}

PropertyItem* TextSettingsModel::verticalAlignment() const
{
    return m_verticalAlignment;
}

PropertyItem* TextSettingsModel::horizontalPosition() const
{
    return m_horizontalPosition;
}

PropertyItem* TextSettingsModel::symbolSize() const
{
    return m_symbolSize;
}

PropertyItem* TextSettingsModel::symbolScale() const
{
    return m_symbolScale;
}

PropertyItem* TextSettingsModel::isSizeSpatiumDependent() const
{
    return m_isSizeSpatiumDependent;
}

PropertyItem* TextSettingsModel::parentheses() const
{
    return m_parentheses;
}

QList<EngravingItem*> TextSettingsModel::parenthesesTargetElements() const
{
    QList<EngravingItem*> targets;
    for (EngravingItem* item : m_elementList) {
        // Dynamic, Tuplet, and Spanners expose their own dedicated ParenthesesSection in their respective tabs
        if (!item || item->isDynamic() || item->isTuplet() || item->isSpanner() || item->isSpannerSegment()) {
            continue;
        }
        if (EditParentheses::canHaveParentheses(item)) {
            targets.push_back(item);
        }
    }
    return targets;
}

PropertyItem* TextSettingsModel::frameType() const
{
    return m_frameType;
}

PropertyItem* TextSettingsModel::frameBorderColor() const
{
    return m_frameBorderColor;
}

PropertyItem* TextSettingsModel::frameFillColor() const
{
    return m_frameFillColor;
}

PropertyItem* TextSettingsModel::frameThickness() const
{
    return m_frameThickness;
}

PropertyItem* TextSettingsModel::frameMargin() const
{
    return m_frameMargin;
}

PropertyItem* TextSettingsModel::frameCornerRadius() const
{
    return m_frameCornerRadius;
}

PropertyItem* TextSettingsModel::textType() const
{
    return m_textType;
}

PropertyItem* TextSettingsModel::textPlacement() const
{
    return m_textPlacement;
}

PropertyItem* TextSettingsModel::textScriptAlignment() const
{
    return m_textScriptAlignment;
}

QVariantList TextSettingsModel::textStyles()
{
    if (m_textStyles.empty()) {
        m_textStyles.reserve(int(TextStyleType::TEXT_TYPES));

        auto notation = currentNotation();
        Score* score = notation ? notation->elements()->msScore() : nullptr;

        for (int t = int(TextStyleType::DEFAULT) + 1; t < int(TextStyleType::TEXT_TYPES); ++t) {
            QVariantMap style;
            style["text"] = (score
                             ? score->getTextStyleUserName(static_cast<TextStyleType>(t))
                             : TConv::userName(static_cast<TextStyleType>(t)))
                            .qTranslated();
            style["value"] = t;
            m_textStyles << style;
        }
    }

    return m_textStyles;
}

bool TextSettingsModel::areTextPropertiesAvailable() const
{
    return m_areTextPropertiesAvailable;
}

bool TextSettingsModel::areStaffTextPropertiesAvailable() const
{
    return m_areStaffTextPropertiesAvailable;
}

bool TextSettingsModel::isSpecialCharactersInsertionAvailable() const
{
    return m_isSpecialCharactersInsertionAvailable;
}

bool TextSettingsModel::isDynamicSpecificSettings() const
{
    return m_isDynamicSpecificSettings;
}

bool TextSettingsModel::isHorizontalAlignmentAvailable() const
{
    return m_isHorizontalAlignmentAvailable;
}

bool TextSettingsModel::isSymbolSizeAvailable() const
{
    return m_isSymbolSizeAvailable;
}

bool TextSettingsModel::isScriptSizeAvailable() const
{
    return m_isScriptSizeAvailable;
}

bool TextSettingsModel::isLineSpacingAvailable() const
{
    return m_isLineSpacingAvailable;
}

bool TextSettingsModel::isPositionAvailable() const
{
    return m_isPositionAvailable;
}

bool TextSettingsModel::usePositionRelativeToLine() const
{
    return m_usePositionRelativeToLine;
}

QString TextSettingsModel::leftPositionText() const
{
    return m_leftPositionText;
}

QString TextSettingsModel::centerPositionText() const
{
    return m_centerPositionText;
}

QString TextSettingsModel::rightPositionText() const
{
    return m_rightPositionText;
}

void TextSettingsModel::setAreTextPropertiesAvailable(bool areTextPropertiesAvailable)
{
    if (m_areTextPropertiesAvailable == areTextPropertiesAvailable) {
        return;
    }

    m_areTextPropertiesAvailable = areTextPropertiesAvailable;
    emit areTextPropertiesAvailableChanged(m_areTextPropertiesAvailable);
}

void TextSettingsModel::setAreStaffTextPropertiesAvailable(bool areStaffTextPropertiesAvailable)
{
    if (m_areStaffTextPropertiesAvailable == areStaffTextPropertiesAvailable) {
        return;
    }

    m_areStaffTextPropertiesAvailable = areStaffTextPropertiesAvailable;
    emit areStaffTextPropertiesAvailableChanged(m_areStaffTextPropertiesAvailable);
}

void TextSettingsModel::setIsSpecialCharactersInsertionAvailable(bool isSpecialCharactersInsertionAvailable)
{
    if (m_isSpecialCharactersInsertionAvailable == isSpecialCharactersInsertionAvailable) {
        return;
    }

    m_isSpecialCharactersInsertionAvailable = isSpecialCharactersInsertionAvailable;
    emit isSpecialCharactersInsertionAvailableChanged(m_isSpecialCharactersInsertionAvailable);
}

void TextSettingsModel::setIsDynamicSpecificSettings(bool isOnlyDynamics)
{
    if (isOnlyDynamics == m_isDynamicSpecificSettings) {
        return;
    }

    m_isDynamicSpecificSettings = isOnlyDynamics;
    emit isDynamicSpecificSettingsChanged(m_isDynamicSpecificSettings);
}

void TextSettingsModel::setIsHorizontalAlignmentAvailable(bool isHorizontalAlignmentAvailable)
{
    if (isHorizontalAlignmentAvailable == m_isHorizontalAlignmentAvailable) {
        return;
    }

    m_isHorizontalAlignmentAvailable = isHorizontalAlignmentAvailable;
    emit isHorizontalAlignmentAvailableChanged(m_isHorizontalAlignmentAvailable);
}

void TextSettingsModel::setIsSymbolSizeAvailable(bool isSymbolSizeAvailable)
{
    if (isSymbolSizeAvailable == m_isSymbolSizeAvailable) {
        return;
    }

    m_isSymbolSizeAvailable = isSymbolSizeAvailable;
    emit isSymbolSizeAvailableChanged(m_isSymbolSizeAvailable);
}

void TextSettingsModel::setIsScriptSizeAvailable(bool isScriptSizeAvailable)
{
    if (isScriptSizeAvailable == m_isScriptSizeAvailable) {
        return;
    }

    m_isScriptSizeAvailable = isScriptSizeAvailable;
    emit isScriptSizeAvailableChanged(m_isScriptSizeAvailable);
}

void TextSettingsModel::setIsLineSpacingAvailable(bool isLineSpacingAvailable)
{
    if (isLineSpacingAvailable == m_isLineSpacingAvailable) {
        return;
    }

    m_isLineSpacingAvailable = isLineSpacingAvailable;
    emit isLineSpacingAvailableChanged(m_isLineSpacingAvailable);
}

void TextSettingsModel::setIsPositionAvailableChanged(bool isPositionAvailable)
{
    if (isPositionAvailable == m_isPositionAvailable) {
        return;
    }

    m_isPositionAvailable = isPositionAvailable;
    emit isPositionAvailableChanged(m_isPositionAvailable);
}

void TextSettingsModel::setUsePositionRelativeToLineChanged(bool usePositionRelativeToLine)
{
    if (usePositionRelativeToLine == m_usePositionRelativeToLine) {
        return;
    }

    m_usePositionRelativeToLine = usePositionRelativeToLine;
    emit usePositionRelativeToLineChanged(m_usePositionRelativeToLine);
}

void TextSettingsModel::setLeftPositionText(QString leftPositionText)
{
    if (leftPositionText == m_leftPositionText) {
        return;
    }

    m_leftPositionText = leftPositionText;
    emit leftPositionTextChanged(m_leftPositionText);
}

void TextSettingsModel::setCenterPositionText(QString centerPositionText)
{
    if (centerPositionText == m_centerPositionText) {
        return;
    }

    m_centerPositionText = centerPositionText;
    emit centerPositionTextChanged(m_centerPositionText);
}

void TextSettingsModel::setRightPositionText(QString rightPositionText)
{
    if (rightPositionText == m_rightPositionText) {
        return;
    }

    m_rightPositionText = rightPositionText;
    emit rightPositionTextChanged(m_rightPositionText);
}

void TextSettingsModel::updateFramePropertiesAvailability()
{
    bool isFrameVisible = static_cast<TextTypes::FrameType>(m_frameType->value().toInt())
                          != TextTypes::FrameType::FRAME_TYPE_NONE;

    m_frameThickness->setIsEnabled(isFrameVisible);
    m_frameBorderColor->setIsEnabled(isFrameVisible);
    m_frameFillColor->setIsEnabled(isFrameVisible);
    m_frameMargin->setIsEnabled(isFrameVisible);
    m_frameCornerRadius->setIsEnabled(
        static_cast<TextTypes::FrameType>(m_frameType->value().toInt()) == TextTypes::FrameType::FRAME_TYPE_SQUARE);
}

void TextSettingsModel::updateStaffPropertiesAvailability()
{
    bool isAvailable = static_cast<TextStyleType>(m_textType->value().toInt()) == TextStyleType::STAFF;

    setAreStaffTextPropertiesAvailable(isAvailable && !m_textType->isUndefined());
}

void TextSettingsModel::updateIsDynamicSpecificSettings()
{
    bool isOnlyDynamic = true;
    for (EngravingItem* item : m_elementList) {
        if (!item->isDynamic()) {
            isOnlyDynamic = false;
            break;
        }
    }
    setIsDynamicSpecificSettings(isOnlyDynamic);
}

void TextSettingsModel::updateIsHorizontalAlignmentAvailable()
{
    bool available = false;
    for (EngravingItem* item : m_elementList) {
        bool isPureAlignedDynamic = item->isDynamic() && toDynamic(item)->centerOnNotehead();
        if (!isPureAlignedDynamic) {
            available = true;
            break;
        }
    }
    setIsHorizontalAlignmentAvailable(available);
}

void TextSettingsModel::updateIsSymbolSizeAvailable()
{
    bool available = false;
    for (EngravingItem* item : m_elementList) {
        if (item->isTextLineBase() && !(item->isOttava() || item->isPedal())) {
            available = true;
            break;
        }

        if (!item->isTextBase()) {
            continue;
        }

        if (toTextBase(item)->hasSymbolSize()) {
            available = true;
            break;
        }
    }
    setIsSymbolSizeAvailable(available);
}

void TextSettingsModel::updateIsScriptSizeAvailable()
{
    bool available = true;
    for (EngravingItem* item : m_elementList) {
        if (item->isHarmony()) {
            available = false;
            break;
        }
    }

    setIsScriptSizeAvailable(available);
}

void TextSettingsModel::updateIsLineSpacingAvailable()
{
    bool available = true;
    for (EngravingItem* item : m_elementList) {
        if (item->isHarmony()) {
            available = false;
            break;
        }
    }

    setIsLineSpacingAvailable(available);
}

void TextSettingsModel::updateIsPositionAvailable()
{
    bool available = false;
    for (EngravingItem* item : m_elementList) {
        if (item->isTextLineBase() || item->isMeasureNumber() || item->isLyrics()) {
            available = false;
            break;
        } else if (!item->hasVoiceAssignmentProperties()) {
            available = true;
        }
    }

    setIsPositionAvailableChanged(available);
}

void TextSettingsModel::updateUsePositionRelativeToLine()
{
    bool useBarlineIcon = false;
    for (EngravingItem* item : m_elementList) {
        if (!item->isTextBase()) {
            continue;
        }
        if (!toTextBase(item)->positionRelativeToNoteheadRest()) {
            useBarlineIcon = true;
        }
    }

    setUsePositionRelativeToLineChanged(useBarlineIcon);
}

void TextSettingsModel::updateLeftPositionText()
{
    for (EngravingItem* item : m_elementList) {
        if (!item->parent()) {
            continue;
        }

        if (item->parent()->isBox()) {
            setLeftPositionText(muse::qtrc("propertiespanel", "Left-align text box within frame"));
        } else if (item->isTextBase() && toTextBase(item)->positionRelativeToNoteheadRest()) {
            setLeftPositionText(muse::qtrc("propertiespanel", "Left-align text box to note/rest"));
        } else {
            setLeftPositionText(muse::qtrc("propertiespanel", "Left-align text box to barline"));
        }
        return;
    }
}

void TextSettingsModel::updateCenterPositionText()
{
    for (EngravingItem* item : m_elementList) {
        if (!item->parent()) {
            continue;
        }

        if (item->parent()->isBox()) {
            setCenterPositionText(muse::qtrc("propertiespanel", "Horizontally center text box within frame"));
        } else if (item->isTextBase() && toTextBase(item)->positionRelativeToNoteheadRest()) {
            setCenterPositionText(muse::qtrc("propertiespanel", "Horizontally center text box to note/rest"));
        } else {
            setCenterPositionText(muse::qtrc("propertiespanel", "Horizontally center text box to barline"));
        }
        return;
    }
}

void TextSettingsModel::updateRightPositionText()
{
    for (EngravingItem* item : m_elementList) {
        if (!item->parent()) {
            continue;
        }

        if (item->parent()->isBox()) {
            setRightPositionText(muse::qtrc("propertiespanel", "Right-align text box within frame"));
        } else if (item->isTextBase() && toTextBase(item)->positionRelativeToNoteheadRest()) {
            setRightPositionText(muse::qtrc("propertiespanel", "Right-align text box to note/rest"));
        } else {
            setRightPositionText(muse::qtrc("propertiespanel", "Right-align text box to barline"));
        }
        return;
    }
}

bool TextSettingsModel::isTextEditingStarted() const
{
    IF_ASSERT_FAILED(context() && context()->currentNotation()) {
        return false;
    }

    return context()->currentNotation()->interaction()->isTextEditingStarted();
}

muse::async::Notification TextSettingsModel::isTextEditingChanged() const
{
    IF_ASSERT_FAILED(context() && context()->currentNotation()) {
        return muse::async::Notification();
    }

    return context()->currentNotation()->interaction()->textEditingChanged();
}

void TextSettingsModel::updateTextPropertiesAvailability()
{
    bool available = true;
    for (EngravingItem* item : m_elementList) {
        if (item->isHarmony() && isTextEditingStarted()) {
            available = false;
        }
    }

    setAreTextPropertiesAvailable(available);
}
