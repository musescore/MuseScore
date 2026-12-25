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
#include "paletterootmodel.h"

using namespace mu::palette;

PaletteRootModel::PaletteRootModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

PaletteRootModel::~PaletteRootModel()
{
    PaletteProvider* provider = paletteProvider_property();
    if (provider) {
        provider->setSearching(false);
    }
}

void PaletteRootModel::classBegin()
{
    init();
}

void PaletteRootModel::init()
{
    commandsController()->paletteSearchRequested().onNotify(this, [this]() {
        emit paletteSearchRequested();
    });

    commandsController()->applyCurrentPaletteElementRequested().onNotify(this, [this]() {
        emit applyCurrentPaletteElementRequested();
    });

    notationCommandsController()->automationModeEnabledChanged().onNotify(this, [this]() {
        emit enabledChanged();
    });
}

bool PaletteRootModel::enabled() const
{
    return !notationCommandsController()->isAutomationModeEnabled();
}

PaletteProvider* PaletteRootModel::paletteProvider_property() const
{
    return dynamic_cast<PaletteProvider*>(paletteProvider().get());
}
