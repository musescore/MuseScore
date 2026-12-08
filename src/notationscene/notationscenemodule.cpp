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
#include "notationscenemodule.h"

#include "modularity/ioc.h"
#include "interactive/iinteractiveuriregister.h"

#include "internal/notationsceneconfiguration.h"
#include "internal/midiinputoutputcontroller.h"
#include "internal/notationsceneactioncontroller.h"
#include "internal/qt/qtclipboard.h"
#include "internal/notationviewconfiguration.h"
#include "internal/notationviewplayback.h"

#include "widgets/breaksdialog.h"
#include "widgets/editstaff.h"
#include "widgets/editstringdata.h"
#include "widgets/editstyle.h"
#include "widgets/measureproperties.h"
#include "widgets/pagesettings.h"
#include "widgets/realizeharmonydialog.h"
#include "widgets/selectdialog.h"
#include "widgets/selectnotedialog.h"
#include "widgets/stafftextpropertiesdialog.h"
#include "widgets/transposedialog.h"
#include "widgets/tupletdialog.h"

using namespace mu::notation;
using namespace muse;
using namespace muse::modularity;

static const std::string mname("notationscene");

std::string NotationSceneModule::moduleName() const
{
    return mname;
}

void NotationSceneModule::registerExports()
{
    m_configuration = std::make_shared<NotationSceneConfiguration>();

    globalIoc()->registerExport<INotationSceneConfiguration>(mname, m_configuration);
    globalIoc()->registerExport<IClipboard>(mname, new QtClipboard());
    m_viewConfiguration = std::make_shared<NotationViewConfiguration>();
    globalIoc()->registerExport<INotationViewConfiguration>(mname, m_viewConfiguration);
}

void NotationSceneModule::resolveImports()
{
    auto ir = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>("notationscene");
    if (ir) {
        ir->registerWidgetUri<EditStyle>(Uri("musescore://notation/style"));
        ir->registerWidgetUri<PageSettings>(Uri("musescore://notation/pagesettings"));
        ir->registerWidgetUri<MeasurePropertiesDialog>(Uri("musescore://notation/measureproperties"));
        ir->registerWidgetUri<BreaksDialog>(Uri("musescore://notation/breaks"));
        ir->registerWidgetUri<EditStaff>(Uri("musescore://notation/staffproperties"));
        ir->registerWidgetUri<EditStringData>(Uri("musescore://notation/editstrings"));
        ir->registerWidgetUri<TransposeDialog>(Uri("musescore://notation/transpose"));
        ir->registerWidgetUri<SelectNoteDialog>(Uri("musescore://notation/selectnote"));
        ir->registerWidgetUri<SelectDialog>(Uri("musescore://notation/selectelement"));
        ir->registerWidgetUri<TupletDialog>(Uri("musescore://notation/othertupletdialog"));
        ir->registerWidgetUri<StaffTextPropertiesDialog>(Uri("musescore://notation/stafftextproperties"));
        ir->registerWidgetUri<RealizeHarmonyDialog>(Uri("musescore://notation/realizechordsymbols"));

        ir->registerQmlUri(Uri("musescore://notation/parts"), "MuseScore.NotationScene", "PartsDialog");
        ir->registerQmlUri(Uri("musescore://notation/selectmeasurescount"), "MuseScore.NotationScene", "SelectMeasuresCountDialog");
        ir->registerQmlUri(Uri("musescore://notation/editgridsize"), "MuseScore.NotationScene", "EditGridSizeDialog");
        ir->registerQmlUri(Uri("musescore://notation/percussionpanelpadswap"), "MuseScore.NotationScene", "PercussionPanelPadSwapDialog");
        ir->registerQmlUri(Uri("musescore://notation/editpercussionshortcut"), "MuseScore.NotationScene", "EditPercussionShortcutDialog");
        ir->registerQmlUri(Uri("musescore://notation/midiquantize"), "MuseScore.NotationScene", "MidiQuantizeDialog");
    }
}

void NotationSceneModule::onInit(const IApplication::RunMode&)
{
    m_configuration->init();
    m_viewConfiguration->init();
}

IContextSetup* NotationSceneModule::newContext(const muse::modularity::ContextPtr& ctx) const
{
    return new NotationSceneContext(ctx);
}

void NotationSceneContext::registerExports()
{
    m_midiInputOutputController = std::make_shared<MidiInputOutputController>(iocContext());
    m_actionController = std::make_shared<NotationSceneActionController>(iocContext());

    ioc()->registerExport<INotationViewPlayback>(mname, new NotationViewPlayback(iocContext()));
}

void NotationSceneContext::onInit(const IApplication::RunMode& mode)
{
    m_actionController->init();

    if (mode == IApplication::RunMode::GuiApp) {
        m_midiInputOutputController->init();
    }
}
