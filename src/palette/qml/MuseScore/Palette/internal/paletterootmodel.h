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

#include <QObject>
#include <QQmlParserStatus>
#include <qqmlintegration.h>

#include "async/asyncable.h"

#include "modularity/ioc.h"
#include "notation/inotationcommandscontroller.h"

#include "internal/paletteprovider.h"
#include "internal/ipalettecommandscontroller.h"

namespace mu::palette {
// TODO: Refactor entire palette module so that these are not necessary anymore
struct PaletteProviderForeign {
    Q_GADGET
    QML_FOREIGN(PaletteProvider)
    QML_NAMED_ELEMENT(PaletteProvider)
    QML_UNCREATABLE("Must be created in C++ only")
};

struct AbstractPaletteControllerForeign {
    Q_GADGET
    QML_FOREIGN(AbstractPaletteController)
    QML_NAMED_ELEMENT(PaletteController)
    QML_UNCREATABLE("Must be created in C++ only")
};

struct UserPaletteControllerForeign {
    Q_GADGET
    QML_FOREIGN(UserPaletteController)
    QML_NAMED_ELEMENT(UserPaletteController)
    QML_UNCREATABLE("Must be created in C++ only")
};

struct PaletteElementEditorForeign {
    Q_GADGET
    QML_FOREIGN(PaletteElementEditor)
    QML_NAMED_ELEMENT(PaletteElementEditor)
    QML_UNCREATABLE("Must be created in C++ only")
};

struct PaletteTreeModelForeign {
    Q_GADGET
    QML_FOREIGN(PaletteTreeModel)
    QML_NAMED_ELEMENT(PaletteTreeModel)
    QML_UNCREATABLE("Must be created in C++ only")
};

struct FilterPaletteTreeModelForeign {
    Q_GADGET
    QML_FOREIGN(FilterPaletteTreeModel)
    QML_NAMED_ELEMENT(FilterPaletteTreeModel)
    QML_UNCREATABLE("Must be created in C++ only")
};

class PaletteRootModel : public QObject, public QQmlParserStatus, public muse::async::Asyncable, public muse::Contextable
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(mu::palette::PaletteProvider * paletteProvider READ paletteProvider_property CONSTANT)
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)

    muse::ContextInject<IPaletteProvider> paletteProvider = { this };
    muse::ContextInject<IPaletteCommandsController> commandsController = { this };
    muse::ContextInject<mu::notation::INotationCommandsController> notationCommandsController = { this };

    QML_ELEMENT

public:
    explicit PaletteRootModel(QObject* parent = nullptr);
    ~PaletteRootModel() override;

    PaletteProvider* paletteProvider_property() const;

    bool enabled() const;

signals:
    void paletteSearchRequested();
    void applyCurrentPaletteElementRequested();
    void enabledChanged();

private:
    void classBegin() override;
    void componentComplete() override {}
    void init();
};
}
