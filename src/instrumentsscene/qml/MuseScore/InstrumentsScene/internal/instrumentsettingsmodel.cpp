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

#include "instrumentsettingsmodel.h"

#include "engraving/types/types.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationparts.h"
#include "notation/inotationundostack.h" // IWYU pragma: keep

using namespace muse;
using namespace mu::instrumentsscene;
using namespace mu::notation;
using namespace mu::engraving;

InstrumentSettingsModel::InstrumentSettingsModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void InstrumentSettingsModel::load(const QVariant& instrument)
{
    if (!notationParts()) {
        return;
    }

    QVariantMap map = instrument.toMap();
    m_instrumentKey.partId = ID(map["partId"]);
    m_instrumentKey.instrumentId = map["instrumentId"].toString();
    m_instrumentKey.tick = Part::MAIN_INSTRUMENT_TICK;

    const Part* part = notationParts()->part(m_instrumentKey.partId);
    if (!part) {
        return;
    }

    m_instrumentName = part->instrument()->nameAsPlainText();
    m_instrumentAbbreviature = part->instrument()->abbreviatureAsPlainText();
    m_number = part->instrument()->number();
    m_hideWhenEmpty = static_cast<int>(part->hideWhenEmpty());
    m_hideStavesWhenIndividuallyEmpty = part->hideStavesWhenIndividuallyEmpty();
    m_hasMultipleStaves = part->nstaves() > 1;

    context()->currentNotationChanged().onNotify(this, [this]() {
        emit isMainScoreChanged();
    });

    emit dataChanged();
    emit hideWhenEmptyChanged();
    emit hideStavesWhenIndividuallyEmptyChanged();
    emit hasMultipleStavesChanged();
}

QString InstrumentSettingsModel::instrumentName() const
{
    return m_instrumentName;
}

QString InstrumentSettingsModel::abbreviature() const
{
    return m_instrumentAbbreviature;
}

int InstrumentSettingsModel::number() const
{
    return m_number;
}

int InstrumentSettingsModel::hideWhenEmpty() const
{
    return m_hideWhenEmpty;
}

bool InstrumentSettingsModel::hideStavesWhenIndividuallyEmpty() const
{
    return m_hideStavesWhenIndividuallyEmpty;
}

bool InstrumentSettingsModel::hasMultipleStaves() const
{
    return m_hasMultipleStaves;
}

bool InstrumentSettingsModel::isMainScore() const
{
    return currentNotation() == currentMasterNotation();
}

void InstrumentSettingsModel::setInstrumentName(const QString& name)
{
    if (m_instrumentName == name || !notationParts()) {
        return;
    }

    m_instrumentName = name;
    notationParts()->setInstrumentName(m_instrumentKey, muse::String::fromQString(name));
}

void InstrumentSettingsModel::setAbbreviature(const QString& abbreviature)
{
    if (m_instrumentAbbreviature == abbreviature || !notationParts()) {
        return;
    }

    m_instrumentAbbreviature = abbreviature;
    notationParts()->setInstrumentAbbreviature(m_instrumentKey, muse::String::fromQString(abbreviature));
}

void InstrumentSettingsModel::setNumber(int v)
{
    if (m_number == v || !notationParts()) {
        return;
    }

    m_number = v;
    notationParts()->setInstrumentNumber(m_instrumentKey, v);
    emit dataChanged();
}

void InstrumentSettingsModel::setHideWhenEmpty(int value)
{
    if (m_hideWhenEmpty == value || !notationParts()) {
        return;
    }

    const Part* part = notationParts()->part(m_instrumentKey.partId);
    if (!part) {
        return;
    }

    currentNotation()->undoStack()->prepareChanges(muse::TranslatableString("undoableAction", "Change instrument settings"));

    Part* mutablePart = const_cast<Part*>(part);
    mutablePart->undoChangeProperty(Pid::HIDE_WHEN_EMPTY, PropertyValue(static_cast<AutoOnOff>(value)));

    currentNotation()->undoStack()->commitChanges();

    m_hideWhenEmpty = value;
    emit hideWhenEmptyChanged();
}

void InstrumentSettingsModel::setHideStavesWhenIndividuallyEmpty(bool value)
{
    if (m_hideStavesWhenIndividuallyEmpty == value || !notationParts()) {
        return;
    }

    const Part* part = notationParts()->part(m_instrumentKey.partId);
    if (!part) {
        return;
    }

    currentNotation()->undoStack()->prepareChanges(muse::TranslatableString("undoableAction", "Change instrument settings"));

    Part* mutablePart = const_cast<Part*>(part);
    mutablePart->undoChangeProperty(Pid::HIDE_STAVES_WHEN_INDIVIDUALLY_EMPTY, PropertyValue(value));

    currentNotation()->undoStack()->commitChanges();

    m_hideStavesWhenIndividuallyEmpty = value;
    emit hideStavesWhenIndividuallyEmptyChanged();
}

INotationPtr InstrumentSettingsModel::currentNotation() const
{
    return context()->currentNotation();
}

INotationPtr InstrumentSettingsModel::currentMasterNotation() const
{
    IMasterNotationPtr master = context()->masterNotation();
    return master ? master->notation() : nullptr;
}

INotationPartsPtr InstrumentSettingsModel::notationParts() const
{
    INotationPtr notation = currentNotation();
    return notation ? notation->parts() : nullptr;
}
