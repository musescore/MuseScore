#include "appfactory.h"

#include "internal/guiapp.h"
#include "internal/consoleapp.h"

#include "global/iapplicationeventcontroller.h"
#include "global/runtime.h"

#include "muse_framework_config.h"
#include "app_config.h"

#ifdef MUSE_MODULE_ACCESSIBILITY
#include "framework/accessibility/accessibilitymodule.h"
#else
#include "framework/stubs/accessibility/accessibilitystubmodule.h"
#endif

#include "framework/actions/actionsmodule.h"
#include "framework/rcommand/rcommandmodule.h"
#include "framework/rcontrol/rcontrolmodule.h"

#ifdef MUSE_MODULE_AUDIO
#include "framework/audio/main/audiomodule.h"
#else
#include "framework/stubs/audio/audiostubmodule.h"
#endif

#ifdef MUSE_MODULE_AUDIOPLUGINS
#include "framework/audioplugins/audiopluginsmodule.h"
#endif

#ifdef MUSE_MODULE_CLOUD
#include "framework/cloud/cloudmodule.h"
#else
#include "framework/stubs/cloud/cloudstubmodule.h"
#endif

#include "framework/draw/drawmodule.h"

#ifdef MUSE_MODULE_DIAGNOSTICS
#include "diagnostics/diagnosticsmodule.h"
#endif

#ifdef MUSE_MODULE_LANGUAGES
#include "framework/languages/languagesmodule.h"
#else
#include "framework/stubs/languages/languagesstubmodule.h"
#endif

#ifdef MUSE_MODULE_LEARN
#include "framework/learn/learnmodule.h"
#else
#include "framework/stubs/learn/learnmodule.h"
#endif

#ifdef MUSE_MODULE_MEDIA
#include "framework/media/mediamodule.h"
#else
#include "framework/stubs/media/mediastubmodule.h"
#endif

#ifdef MUSE_MODULE_MIDI
#include "framework/midi/midimodule.h"
#else
#include "framework/stubs/midi/midistubmodule.h"
#endif

#ifdef MUSE_MODULE_MIDIREMOTE
#include "framework/midiremote/midiremotemodule.h"
#else
#include "framework/stubs/midiremote/midiremotestubmodule.h"
#endif

#ifdef MUSE_MODULE_MPE
#include "framework/mpe/mpemodule.h"
#else
#include "framework/stubs/mpe/mpestubmodule.h"
#endif

#ifdef MUSE_MODULE_MULTIWINDOWS
#include "framework/multiwindows/multiwindowsmodule.h"
#else
#include "framework/stubs/multiwindows/multiwindowsstubmodule.h"
#endif

#ifdef MUSE_MODULE_MUSESAMPLER
#include "framework/musesampler/musesamplermodule.h"
#endif

#ifdef MUSE_MODULE_NETWORK
#include "framework/network/networkmodule.h"
#else
#include "framework/stubs/network/networkstubmodule.h"
#endif

#ifdef MUSE_MODULE_SHORTCUTS
#include "framework/shortcuts_v2/shortcutsmodule.h"
#else
#include "framework/stubs/shortcuts_v2/shortcutsstubmodule.h"
#endif

#ifdef MUSE_MODULE_TOAST
#include "framework/toast/toastmodule.h"
#endif

#ifdef MUSE_MODULE_TOURS
#include "framework/tours/toursmodule.h"
#else
#include "framework/stubs/tours/toursstubmodule.h"
#endif

#ifdef MUSE_MODULE_UI
#include "framework/ui/uimodule.h"
#include "framework/uicomponents/uicomponentsmodule.h"
#endif

#ifdef MUSE_MODULE_DOCKWINDOW
#include "framework/dockwindow/dockmodule.h"
#endif

#ifdef MUSE_MODULE_UPDATE
#include "update/updatemodule.h"
#else
#include "framework/stubs/update/updatestubmodule.h"
#endif

#ifdef MUSE_MODULE_VST
#include "framework/vst/vstmodule.h"
#else
#include "framework/stubs/vst/vststubmodule.h"
#endif

#ifdef MUSE_MODULE_WORKSPACE
#include "framework/workspace/workspacemodule.h"
#else
#include "framework/stubs/workspace/workspacestubmodule.h"
#endif

#ifdef MUSE_MODULE_EXTENSIONS
#include "framework/extensions/extensionsmodule.h"
#else
#include "framework/stubs/extensions/extensionsstubmodule.h"
#endif

#ifdef MUSE_MODULE_INTERACTIVE
#include "framework/interactive/interactivemodule.h"
#endif

// Modules
#ifdef MUE_CONFIGURATION_IS_APPWEB
#include "web/appshell/appshellmodule.h"
#else
#include "appshell/appshellmodule.h"
#endif

#ifdef MUSE_MODULE_TESTFLOW
#include "testflow/testflowmodule.h"
#endif

#ifdef MUSE_MODULE_AUTOMATION
#include "framework/automation/automationmodule.h"
#else
#include "framework/stubs/automation/automationstubmodule.h"
#endif

#ifdef MUE_BUILD_BRAILLE_MODULE
#include "braille/braillemodule.h"
#else
#include "stubs/braille/braillestubmodule.h"
#endif

#ifdef MUE_BUILD_CONVERTER_MODULE
#include "converter/convertermodule.h"
#endif

#include "engraving/engravingmodule.h"

#ifdef MUE_BUILD_IMPEXP_BB_MODULE
#include "importexport/bb/bbmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_ENCORE_MODULE
#include "importexport/encore/enc-module.h"
#endif
#ifdef MUE_BUILD_IMPEXP_BWW_MODULE
#include "importexport/bww/bwwmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_CAPELLA_MODULE
#include "importexport/capella/capellamodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MIDI_MODULE
#include "importexport/midi/midimodule.h"
#else
#include "stubs/importexport/midi/midimodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MLSCORE_MODULE
#include "importexport/mlscore/mlscoremodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MNX_MODULE
#include "importexport/mnx/mnxmodule.h"
#else
#include "stubs/importexport/mnx/mnxmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MUSEDATA_MODULE
#include "importexport/musedata/musedatamodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MUSICXML_MODULE
#include "importexport/musicxml/musicxmlmodule.h"
#else
#include "stubs/importexport/musicxml/musicxmlmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_OVE_MODULE
#include "importexport/ove/ovemodule.h"
#else
#include "stubs/importexport/ove/ovemodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_AUDIOEXPORT_MODULE
#include "importexport/audioexport/audioexportmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_IMAGESEXPORT_MODULE
#include "importexport/imagesexport/imagesexportmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_GUITARPRO_MODULE
#include "importexport/guitarpro/guitarpromodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_MEI_MODULE
#include "importexport/mei/meimodule.h"
#else
#include "stubs/importexport/mei/meimodule.h"
#endif

#ifdef MUE_BUILD_IMPEXP_VIDEOEXPORT_MODULE
#include "importexport/videoexport/videoexportmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_TABLEDIT_MODULE
#include "importexport/tabledit/tableditmodule.h"
#endif
#ifdef MUE_BUILD_IMPEXP_LYRICS_MODULE
#include "importexport/lyricsexport/lyricsexportmodule.h"
#endif

#include "propertiespanel/propertiespanelmodule.h"

#ifdef MUE_BUILD_INSTRUMENTSSCENE_MODULE
#include "instrumentsscene/instrumentsscenemodule.h"
#else
#include "stubs/instrumentsscene/instrumentsscenestubmodule.h"
#endif

#ifdef MUE_BUILD_MUSESOUNDS_MODULE
#include "musesounds/musesoundsmodule.h"
#else
#include "stubs/musesounds/musesoundsstubmodule.h"
#endif

#ifdef MUE_BUILD_NOTATION_MODULE
#include "notation/notationmodule.h"
#else
#include "stubs/notation/notationstubmodule.h"
#endif

#ifdef MUE_BUILD_NOTATIONSCENE_MODULE
#include "notationscene/notationscenemodule.h"
#else
#include "stubs/notationscene/notationscenestubmodule.h"
#endif

#ifdef MUE_BUILD_PALETTE_MODULE
#include "palette/palettemodule.h"
#else
#include "stubs/palette/palettestubmodule.h"
#endif

#ifdef MUE_BUILD_PLAYBACK_MODULE
#include "playback/playbackmodule.h"
#else
#include "stubs/playback/playbackstubmodule.h"
#endif

#ifdef MUE_BUILD_PREFERENCES_MODULE
#include "preferences/preferencesmodule.h"
#endif

#ifdef MUE_BUILD_PRINT_MODULE
#include "print/printmodule.h"
#endif

#ifdef MUE_BUILD_PROJECT_MODULE
#include "project/projectmodule.h"
#else
#include "stubs/project/projectstubmodule.h"
#endif

#ifdef MUE_CONFIGURATION_IS_APPWEB
#include "web/appjs/appjsmodule.h"
#endif

using namespace muse;
using namespace mu::app;

std::shared_ptr<muse::IApplication> AppFactory::newApp(const std::shared_ptr<MuseScoreCmdOptions>& options,
                                                       const std::shared_ptr<IApplicationEventController>& eventController) const
{
    IF_ASSERT_FAILED(options) {
        return nullptr;
    }

    if (eventController) {
        modularity::globalIoc()->registerExport<IApplicationEventController>("app", eventController);
    }

    if (options->runMode == IApplication::RunMode::GuiApp) {
        return newGuiApp(options);
    } else {
        return newConsoleApp(options);
    }
}

std::shared_ptr<muse::IApplication> AppFactory::newGuiApp(const std::shared_ptr<MuseScoreCmdOptions>& options) const
{
    std::shared_ptr<MuseScoreGuiApp> app = std::make_shared<MuseScoreGuiApp>(options);

#ifdef MUSE_MODULE_DIAGNOSTICS
    //! NOTE `diagnostics` must be first, because it installs the crash handler.
    //! For other modules, the order is (and should be) unimportant.
    app->addModule(new muse::diagnostics::DiagnosticsModule());
#endif

    // framework
    app->addModule(new muse::accessibility::AccessibilityModule());
    app->addModule(new muse::actions::ActionsModule());
    app->addModule(new muse::rcommand::RCommandModule());
    app->addModule(new muse::rcontrol::RControlModule());
    app->addModule(new muse::audio::AudioModule());
#ifdef MUSE_MODULE_AUDIOPLUGINS
    app->addModule(new muse::audioplugins::AudioPluginsModule());
#endif
    app->addModule(new muse::automation::AutomationModule());
    app->addModule(new muse::draw::DrawModule());
#ifdef MUSE_MODULE_INTERACTIVE
    app->addModule(new muse::interactive::InteractiveModule());
#endif
    app->addModule(new muse::midi::MidiModule());
    app->addModule(new muse::midiremote::MidiRemoteModule());
    app->addModule(new muse::mpe::MpeModule());

#ifdef MUSE_MODULE_MUSESAMPLER
    bool shouldAddMuseSamplerModule = true;
#ifndef MUSE_MODULE_MUSESAMPLER_LOAD_IN_DEBUG
    if (runtime::isDebug()) {
        shouldAddMuseSamplerModule = false;
        LOGI() << "Not adding MuseSampler module in a debug build";
    }
#endif

    if (shouldAddMuseSamplerModule) {
        app->addModule(new muse::musesampler::MuseSamplerModule());
    }
#endif

    app->addModule(new muse::network::NetworkModule());
    app->addModule(new muse::shortcuts::ShortcutsModule());
#ifdef MUSE_MODULE_UI
    app->addModule(new muse::ui::UiModule());
    app->addModule(new muse::uicomponents::UiComponentsModule());
#endif

#ifdef MUSE_MODULE_DOCKWINDOW
    app->addModule(new muse::dock::DockModule());
#endif
#ifdef MUSE_MODULE_TOAST
    app->addModule(new muse::toast::ToastModule());
#endif
    app->addModule(new muse::tours::ToursModule());
    app->addModule(new muse::vst::VSTModule());
    app->addModule(new muse::media::MediaModule());

// modules
#ifdef MUE_BUILD_APPSHELL_MODULE
    app->addModule(new mu::appshell::AppShellModule());
#endif

#ifdef MUSE_MODULE_TESTFLOW
    app->addModule(new muse::testflow::TestflowModule());
#endif

    app->addModule(new mu::braille::BrailleModule());

    app->addModule(new muse::cloud::CloudModule());

#ifdef MUE_BUILD_CONVERTER_MODULE
    app->addModule(new mu::converter::ConverterModule());
#endif

    app->addModule(new mu::engraving::EngravingModule());

#ifdef MUE_BUILD_IMPEXP_BB_MODULE
    app->addModule(new mu::iex::bb::BBModule());
#endif
#ifdef MUE_BUILD_IMPEXP_ENCORE_MODULE
    app->addModule(new mu::iex::enc::EncoreModule());
#endif
#ifdef MUE_BUILD_IMPEXP_BWW_MODULE
    app->addModule(new mu::iex::bww::BwwModule());
#endif
#ifdef MUE_BUILD_IMPEXP_CAPELLA_MODULE
    app->addModule(new mu::iex::capella::CapellaModule());
#endif
    app->addModule(new mu::iex::midi::MidiModule());
#ifdef MUE_BUILD_IMPEXP_MLSCORE_MODULE
    app->addModule(new mu::iex::mlscore::MlScoreModule());
#endif
    app->addModule(new mu::iex::mnxio::MnxModule());
#ifdef MUE_BUILD_IMPEXP_MUSEDATA_MODULE
    app->addModule(new mu::iex::musedata::MuseDataModule());
#endif
    app->addModule(new mu::iex::musicxml::MusicXmlModule());
    app->addModule(new mu::iex::ove::OveModule());
#ifdef MUE_BUILD_IMPEXP_AUDIOEXPORT_MODULE
    app->addModule(new mu::iex::audioexport::AudioExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_IMAGESEXPORT_MODULE
    app->addModule(new mu::iex::imagesexport::ImagesExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_GUITARPRO_MODULE
    app->addModule(new mu::iex::guitarpro::GuitarProModule());
#endif
    app->addModule(new mu::iex::mei::MeiModule());
#ifdef MUE_BUILD_IMPEXP_VIDEOEXPORT_MODULE
    app->addModule(new mu::iex::videoexport::VideoExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_TABLEDIT_MODULE
    app->addModule(new mu::iex::tabledit::TablEditModule());
#endif
#ifdef MUE_BUILD_IMPEXP_LYRICS_MODULE
    app->addModule(new mu::iex::lrcexport::LyricsExportModule());
#endif

    app->addModule(new mu::propertiespanel::PropertiesPanelModule());
    app->addModule(new mu::instrumentsscene::InstrumentsSceneModule());
    app->addModule(new muse::extensions::ExtensionsModule());
    app->addModule(new muse::languages::LanguagesModule());
    app->addModule(new muse::learn::LearnModule());
    app->addModule(new muse::mi::MultiWindowsModule());
    app->addModule(new mu::musesounds::MuseSoundsModule());
    app->addModule(new mu::notation::NotationModule());
    app->addModule(new mu::notation::NotationSceneModule());
    app->addModule(new mu::palette::PaletteModule());
    app->addModule(new mu::playback::PlaybackModule());
#ifdef MUE_BUILD_PREFERENCES_MODULE
    app->addModule(new mu::preferences::PreferencesModule());
#endif

#ifdef MUE_BUILD_PRINT_MODULE
    app->addModule(new mu::print::PrintModule());
#endif
    app->addModule(new mu::project::ProjectModule());
    app->addModule(new muse::update::UpdateModule());
    app->addModule(new muse::workspace::WorkspaceModule());

#ifdef MUE_CONFIGURATION_IS_APPWEB
    app->addModule(new mu::appjs::AppJsModule());
#endif

    return app;
}

static void addConsoleModules(std::shared_ptr<MuseScoreConsoleApp> app)
{
#ifdef MUSE_MODULE_DIAGNOSTICS
    //! NOTE `diagnostics` must be first, because it installs the crash handler.
    //! For other modules, the order is (an should be) unimportant.
    app->addModule(new muse::diagnostics::DiagnosticsModule());
#endif

    //! TODO Some modules can be removed

    // framework
    app->addModule(new muse::actions::ActionsModule());
    app->addModule(new muse::rcommand::RCommandModule());
    app->addModule(new muse::rcontrol::RControlModule());
    app->addModule(new muse::audio::AudioModule());
#ifdef MUSE_MODULE_AUDIOPLUGINS
    app->addModule(new muse::audioplugins::AudioPluginsModule());
#endif
    app->addModule(new muse::draw::DrawModule());
    app->addModule(new muse::midi::MidiModule());
    app->addModule(new muse::mpe::MpeModule());

#ifdef MUSE_MODULE_MUSESAMPLER
    bool shouldAddMuseSamplerModule = true;
#ifndef MUSE_MODULE_MUSESAMPLER_LOAD_IN_DEBUG
    if (runtime::isDebug()) {
        shouldAddMuseSamplerModule = false;
        LOGI() << "Not adding MuseSampler module in a debug build";
    }
#endif

    if (shouldAddMuseSamplerModule) {
        app->addModule(new muse::musesampler::MuseSamplerModule());
    }
#endif

#ifdef MUSE_MODULE_UI
    app->addModule(new muse::ui::UiModule());
#endif

#ifdef MUSE_MODULE_VST
    app->addModule(new muse::vst::VSTModule());
#endif

    app->addModule(new muse::media::MediaModule());

#ifdef MUSE_MODULE_TESTFLOW
    app->addModule(new muse::testflow::TestflowModule());
#endif

#ifdef MUE_BUILD_CONVERTER_MODULE
    app->addModule(new mu::converter::ConverterModule());
#endif

    app->addModule(new mu::engraving::EngravingModule());

#ifdef MUE_BUILD_IMPEXP_BB_MODULE
    app->addModule(new mu::iex::bb::BBModule());
#endif
#ifdef MUE_BUILD_IMPEXP_ENCORE_MODULE
    app->addModule(new mu::iex::enc::EncoreModule());
#endif
#ifdef MUE_BUILD_IMPEXP_BWW_MODULE
    app->addModule(new mu::iex::bww::BwwModule());
#endif
#ifdef MUE_BUILD_IMPEXP_CAPELLA_MODULE
    app->addModule(new mu::iex::capella::CapellaModule());
#endif
    app->addModule(new mu::iex::midi::MidiModule());
#ifdef MUE_BUILD_IMPEXP_MLSCORE_MODULE
    app->addModule(new mu::iex::mlscore::MlScoreModule());
#endif
    app->addModule(new mu::iex::mnxio::MnxModule());
#ifdef MUE_BUILD_IMPEXP_MUSEDATA_MODULE
    app->addModule(new mu::iex::musedata::MuseDataModule());
#endif
    app->addModule(new mu::iex::musicxml::MusicXmlModule());
    app->addModule(new mu::iex::ove::OveModule());
#ifdef MUE_BUILD_IMPEXP_AUDIOEXPORT_MODULE
    app->addModule(new mu::iex::audioexport::AudioExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_IMAGESEXPORT_MODULE
    app->addModule(new mu::iex::imagesexport::ImagesExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_GUITARPRO_MODULE
    app->addModule(new mu::iex::guitarpro::GuitarProModule());
#endif
    app->addModule(new mu::iex::mei::MeiModule());
#ifdef MUE_BUILD_IMPEXP_VIDEOEXPORT_MODULE
    app->addModule(new mu::iex::videoexport::VideoExportModule());
#endif
#ifdef MUE_BUILD_IMPEXP_TABLEDIT_MODULE
    app->addModule(new mu::iex::tabledit::TablEditModule());
#endif
#ifdef MUE_BUILD_IMPEXP_LYRICS_MODULE
    app->addModule(new mu::iex::lrcexport::LyricsExportModule());
#endif

    app->addModule(new muse::mi::MultiWindowsModule());
    app->addModule(new mu::notation::NotationModule());
    app->addModule(new mu::playback::PlaybackModule());
    app->addModule(new mu::project::ProjectModule());
    app->addModule(new muse::extensions::ExtensionsModule());
    app->addModule(new mu::notation::NotationSceneModule());
}

static void addAudioPluginRegistrationModules(std::shared_ptr<MuseScoreConsoleApp> app)
{
    app->addModule(new muse::audio::AudioModule());

#ifdef MUSE_MODULE_AUDIOPLUGINS
    app->addModule(new muse::audioplugins::AudioPluginsModule());
#endif

#ifdef MUSE_MODULE_VST
    app->addModule(new muse::vst::VSTModule());
#endif
}

std::shared_ptr<muse::IApplication> AppFactory::newConsoleApp(const std::shared_ptr<MuseScoreCmdOptions>& options) const
{
#ifdef MUE_ENABLE_CONSOLEAPP

    std::shared_ptr<MuseScoreConsoleApp> app = std::make_shared<MuseScoreConsoleApp>(options);

    if (options->runMode == muse::IApplication::RunMode::ConsoleApp) {
        addConsoleModules(app);
    } else if (options->runMode == muse::IApplication::RunMode::AudioPluginRegistration) {
        addAudioPluginRegistrationModules(app);
    }

    return app;

#else // MUE_ENABLE_CONSOLEAPP

    UNUSED(options);
    return nullptr;

#endif
}
