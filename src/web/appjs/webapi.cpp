/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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
#include "webapi.h"

#include "wasmsaveasbridge.h"

#ifdef Q_OS_WASM
#include <emscripten/val.h>
#include <emscripten/val.h>
#endif

#include "global/io/file.h"
#include "global/translation.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#ifdef Q_OS_WASM
#include <cstdio>
#include <sys/stat.h>
#endif

#include "project/inotationwriter.h"
#include "project/iprojectfilescontroller.h"
#include "project/inotationwritersregister.h"
#include "notation/inotation.h"
#include "notation/inotationinteraction.h"
#include "engraving/dom/score.h"

// Local patch (web/android): types for the score text editing bridge.
#include <QInputMethodEvent>
#include <QKeyEvent>
#include "playback/iplaybackcontroller.h"

// Local patch (web/android): TAB fret entry keypad (see tabFretInputInfo()).
#include "notation/inotationelements.h"
#include "notation/inotationnoteinput.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/input.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/stringdata.h"

#include "log.h"

using namespace muse;
using namespace mu::appjs;

// Local patch: contextual interfaces are resolved through the IoC at each use.
template <class I>
std::shared_ptr<I> webResolve(const char* module)
{
    return muse::modularity::ioc()->resolve<I>(module);
}

#ifdef Q_OS_WASM
static void callJsProjectReplaced()
{
    emscripten::val::global("__mscoreProjectReplaced")();
}

// Local patch (web/android): pass the saved project's name and whether it is
// the active tab, so the host page names the file after the project that was
// saved and only clears the active tab's recovery draft on its own save.
static void callJsWithBytesAndName(const char* fnname, const char* name, bool isCurrent, const uint8_t* data, size_t size)
{
    emscripten::val jsArray = emscripten::val::global("Uint8Array").new_(
        emscripten::typed_memory_view(size, data)
        );

    // val(const char*) decodes Latin-1 (readLatin1String), which garbles non-ASCII
    // score names; u8string() decodes the UTF-8 bytes correctly.
    emscripten::val::module_property(fnname)(jsArray, emscripten::val::u8string(name ? name : ""), emscripten::val(isCurrent ? 1 : 0));
}

#else

static void callJsWithBytesAndName(const char*, const char*, bool, const uint8_t*, size_t)
{
    NOT_SUPPORTED;
}

#endif

static size_t undoStateIndex(const mu::project::INotationProjectPtr& project)
{
    if (!project || !project->masterNotation()) {
        return 0;
    }
    mu::notation::INotationPtr notation = project->masterNotation()->notation();
    if (!notation || !notation->undoStack()) {
        return 0;
    }
    return notation->undoStack()->currentStateIndex();
}

#ifdef Q_OS_WASM
// Local patch (web/android): multi-score tabs - save target for a score tab:
// /mu/temp/<base>.mscz, with a " (n)" suffix when another open tab already
// uses the same name (see mscore_bridge::wasmScoreSavePath).
static io::path_t wasmSavePathFor(const mu::project::INotationProjectPtr& project)
{
    std::vector<QString> others;
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    if (ctx) {
        for (const mu::project::INotationProjectPtr& other : ctx->openProjects()) {
            if (other && other != project) {
                others.push_back(other->displayName());
            }
        }
    }
    return mscore_bridge::wasmScoreSavePath(project->displayName(), others);
}
#endif

WebApi* WebApi::instance()
{
    static WebApi a;

    return &a;
}

WebApi::ProjectDirtyState& WebApi::dirtyStateFor(const project::INotationProjectPtr& project)
{
    auto it = m_projectDirtyStates.find(project.get());
    if (it == m_projectDirtyStates.end()) {
        ProjectDirtyState state;
        state.baselineStateIndex = undoStateIndex(project);
        state.recoveredUnsaved = false;
        it = m_projectDirtyStates.insert(project.get(), state);
    }
    return it.value();
}

void WebApi::pruneDirtyStates()
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    QList<project::INotationProjectPtr> openProjects = ctx ? ctx->openProjects() : QList<project::INotationProjectPtr> {};

    for (auto it = m_projectDirtyStates.begin(); it != m_projectDirtyStates.end();) {
        bool found = false;
        for (const project::INotationProjectPtr& project : openProjects) {
            if (project.get() == it.key()) {
                found = true;
                break;
            }
        }
        if (found) {
            ++it;
        } else {
            it = m_projectDirtyStates.erase(it);
        }
    }
}

void WebApi::onProjectsChanged()
{
    // Local patch (web/android): multi-score tabs - keep a save listener and a
    // dirty baseline per open project (each score tab saves independently).
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    if (!ctx) {
        return;
    }

    const QList<project::INotationProjectPtr> openProjects = ctx->openProjects();

    // Drop receivers of projects that are no longer open (disconnects them).
    for (auto it = m_projectReceivers.begin(); it != m_projectReceivers.end();) {
        bool found = false;
        for (const project::INotationProjectPtr& project : openProjects) {
            if (project.get() == it->first) {
                found = true;
                break;
            }
        }
        if (found) {
            ++it;
        } else {
            it = m_projectReceivers.erase(it);
        }
    }

    for (const project::INotationProjectPtr& project : openProjects) {
        if (!project) {
            continue;
        }

        dirtyStateFor(project);

        if (m_projectReceivers.find(project.get()) == m_projectReceivers.end()) {
            auto receiver = std::make_unique<muse::async::Asyncable>();
            std::weak_ptr<project::INotationProject> weakProject = project;
            project->saveComplited().onReceive(receiver.get(), [this, weakProject](const muse::io::path_t& path,
                                                                                   project::SaveMode mode) {
                if (auto p = weakProject.lock()) {
                    onProjectSaved(p, path, mode);
                }
            });
            m_projectReceivers.emplace(project.get(), std::move(receiver));
        }
    }

    pruneDirtyStates();
}

void WebApi::init()
{
    auto globalContext = webResolve<mu::context::IGlobalContext>("context");

#ifdef Q_OS_WASM
    // Local patch (web/android): multi-score tabs - when the last score tab
    // is closed the page opens a fresh blank score (window.__mscoreAllProjectsClosed).
    auto checkAllProjectsClosed = [this, globalContext]() {
        const bool hasOpen = !globalContext->openProjects().isEmpty();
        if (m_hadOpenProjects && !hasOpen) {
            emscripten::val::global("__mscoreAllProjectsClosed")();
        }
        m_hadOpenProjects = hasOpen;
    };
#else
    auto checkAllProjectsClosed = []() {};
#endif

    auto onProjects = [this, checkAllProjectsClosed]() {
        onProjectsChanged();
        checkAllProjectsClosed();
    };
    globalContext->openProjectsChanged().onNotify(this, onProjects);

    auto onProjectChanged = [this, globalContext, checkAllProjectsClosed]() {
        m_currentProject = globalContext->currentProject();
        if (m_currentProject) {
            dirtyStateFor(m_currentProject);
        }
        onProjectsChanged();
        checkAllProjectsClosed();
        // Tell the host page: the open project changed (new score, opened
        // file, switched tab, ...) so any autosave draft of the previous
        // project is stale / re-synced.
        callJsProjectReplaced();
    };

    globalContext->currentProjectChanged().onNotify(this, onProjectChanged);

    onProjectsChanged();
    onProjectChanged();
}

void WebApi::deinit()
{
}

void WebApi::load(const void* source, unsigned int len, const std::string& name)
{
    LOGI() << source << ", len: " << len << ", name: " << name;
    ByteArray data = ByteArray::fromRawData(reinterpret_cast<const char*>(source), len);
    // Local patch (web): pick the temp file name from the payload so MuseScore
    // selects the matching reader. Zip payloads are .mscz (what the JS host
    // sends for .mscz/.mscx); plain XML is .mscx or MusicXML.
    // The optional display name is kept as the file base name so the project
    // tab, saved file and exported files carry the real score title instead of
    // a generic "current".
    std::string extension = ".mscz";
    {
        const uint8_t* bytes = data.constData();
        const size_t n = data.size();
        const bool isZip = n >= 4 && bytes[0] == 'P' && bytes[1] == 'K';
        if (!isZip && n > 8) {
            const std::string head(reinterpret_cast<const char*>(bytes), (n < 4096) ? n : 4096);
            if (head.find("<museScore") != std::string::npos) {
                extension = ".mscx";
            } else if (head.find("<score-partwise") != std::string::npos
                       || head.find("<score-timewise") != std::string::npos) {
                extension = ".musicxml";
            } else if (n >= 4 && head[0] == 'M' && head[1] == 'T' && head[2] == 'h' && head[3] == 'd') {
                extension = ".mid";
            }
        }
    }

    std::string baseName = "current";
    if (!name.empty()) {
        const size_t slash = name.find_last_of("/\\");
        baseName = (slash == std::string::npos) ? name : name.substr(slash + 1);
        // Drop a known score suffix; the real extension comes from the payload.
        static const char* knownExts[] = { ".mscz", ".mscx", ".mxl", ".musicxml", ".xml", ".mid", ".midi", ".kar" };
        for (const char* ext : knownExts) {
            const size_t el = std::strlen(ext);
            if (baseName.size() > el) {
                std::string tail = baseName.substr(baseName.size() - el);
                for (char& c : tail) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                if (tail == ext) {
                    baseName.resize(baseName.size() - el);
                    break;
                }
            }
        }
        // Keep the name a safe single path component.
        for (char& c : baseName) {
            const unsigned char u = static_cast<unsigned char>(c);
            if (u < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
                c = '_';
            }
        }
        if (baseName.empty() || baseName == "." || baseName == "..") {
            baseName = "current";
        }
    }

    io::path_t tempFilePath = io::path_t("/mu/temp/" + baseName + extension);

    // Local patch (web/android): multi-score tabs. The current project is no
    // longer closed here: ProjectActionsController::openProject() loads the
    // file into a new tab behind the existing scores (and activates the tab
    // that already has this file open, if any).

    //! NOTE Remove last previous
    io::File::remove(tempFilePath);

    //! NOTE Write new project
    io::File::writeFile(tempFilePath, data);

#ifdef Q_OS_WASM
    // Local patch (web): MuseScore's io::File uses MemFileSystem on wasm, but
    // some readers go straight to Qt/QFile (MIDI import does). Mirror the
    // payload into the real Emscripten filesystem so QFile can open it too.
    {
        ::mkdir("/mu", 0777);
        ::mkdir("/mu/temp", 0777);
        const std::string nativePath = tempFilePath.toStdString();
        if (FILE* f = std::fopen(nativePath.c_str(), "wb")) {
            std::fwrite(data.constData(), 1, data.size(), f);
            std::fclose(f);
        } else {
            LOGE() << "cannot mirror payload to native fs: " << nativePath;
        }
    }
#endif

    webResolve<muse::actions::IActionsDispatcher>("actions")->dispatch("file-open", actions::ActionData::make_arg1(QUrl::fromLocalFile(tempFilePath.toQString())));
}

void WebApi::addSoundFont(const std::string& uri)
{
    webResolve<muse::audio::ISoundFontController>("audio")->addSoundFont(Uri(uri));
}

void WebApi::startAudioProcessing()
{
    webResolve<muse::audio::IStartAudioController>("audio")->startAudioProcessing(IApplication::RunMode::GuiApp);
}

void WebApi::saveScore()
{
    // Local patch (web): the stock code dispatches "file-save", which for a
    // newly-created / imported (e.g. pre-4.x) project asks for a save location
    // through a synchronous dialog that does not exist in the wasm build and
    // aborts. Save directly to the project's current path instead: on success
    // NotationProject emits saveComplited(), which WebApi::onProjectSaved()
    // forwards to JS as onProjectSaved(bytes).
    project::INotationProjectPtr project = m_currentProject;
    if (!project) {
        LOGE() << "saveScore: no current project";
        return;
    }

    // Always write the modern .mscz container under the score's own name: an
    // imported MusicXML project keeps a "*.musicxml" path, and saving to it
    // would emit MusicXML again instead of MuseScore's own format, and a fixed
    // temp name would rename the project tab.
    io::path_t path = wasmSavePathFor(project);

    Ret ret = project->save(path, project::SaveMode::Save, false /* createBackup */);
    if (!ret) {
        LOGE() << "saveScore: failed: " << ret.toString();
    }
}

#ifdef Q_OS_WASM
static void callJsCloseCheckResult(int code)
{
    emscripten::val::global("__mscoreCloseCheckResult")(code);
}

static void callJsAutosaveDraft(const uint8_t* data, size_t size)
{
    emscripten::val jsArray = emscripten::val::global("Uint8Array").new_(
        emscripten::typed_memory_view(size, data)
        );
    emscripten::val::global("__mscoreAutosaveDraft")(jsArray);
}

static void callJsExportResult(const std::string& suffix, int page, int pageCount, const uint8_t* data, size_t size)
{
    emscripten::val jsArray = emscripten::val::global("Uint8Array").new_(
        emscripten::typed_memory_view(size, data)
        );

    emscripten::val::module_property("onProjectExported")(
        emscripten::val(suffix.c_str()), page, pageCount, jsArray);
}

static void callJsExportFailed(const std::string& suffix, const std::string& message)
{
    emscripten::val::module_property("onProjectExportFailed")(
        emscripten::val(suffix.c_str()), emscripten::val(message.c_str()));
}
#else
static void callJsCloseCheckResult(int) {}
static void callJsProjectReplaced() {}
static void callJsAutosaveDraft(const uint8_t*, size_t) {}
static void callJsExportResult(const std::string&, int, int, const uint8_t*, size_t) {}
static void callJsExportFailed(const std::string&, const std::string&) {}
#endif

void WebApi::exportScore(const std::string& suffix)
{
    LOGI() << "exportScore: " << suffix;

    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        callJsExportFailed(suffix, "no current project");
        return;
    }

    auto writers = webResolve<project::INotationWritersRegister>("project");
    if (!writers) {
        callJsExportFailed(suffix, "writers register unavailable");
        return;
    }

    project::INotationWriterPtr writer = writers->writer(suffix);
    if (!writer) {
        callJsExportFailed(suffix, "unsupported format: " + suffix);
        return;
    }

    mu::notation::INotationPtr notation = project->masterNotation()
                                         ? project->masterNotation()->notation()
                                         : nullptr;
    if (!notation) {
        callJsExportFailed(suffix, "no current notation");
        return;
    }

    mu::engraving::Score* score = notation->elements()->msScore();
    if (score && !score->autoLayoutEnabled()) {
        score->doLayout();
    }

    const bool perPage = (suffix == "png" || suffix == "svg");
    int pageCount = 1;
    if (perPage) {
        pageCount = score ? static_cast<int>(score->pages().size()) : 0;
        if (pageCount <= 0) {
            pageCount = 1;
        }
    }

    for (int page = 0; page < pageCount; ++page) {
        const io::path_t outPath = "/mu/temp/export." + suffix;
        io::File file(outPath);
        if (!file.open(io::IODevice::WriteOnly)) {
            callJsExportFailed(suffix, "cannot open export file");
            return;
        }
        file.setMeta("file_path", outPath.toStdString());

        project::INotationWriter::Options options;
        if (perPage) {
            options[project::INotationWriter::OptionKey::PAGE_NUMBER] = muse::Val(page);
        }

        Ret ret = writer->write(notation, file, options);
        file.close();
        if (!ret) {
            LOGE() << "exportScore: writer failed: " << ret.toString();
            callJsExportFailed(suffix, "writer failed: " + ret.toString());
            return;
        }

        ByteArray data;
        Ret readRet = io::File::readFile(outPath, data);
        if (!readRet || data.empty()) {
            callJsExportFailed(suffix, "export produced no data");
            return;
        }

        callJsExportResult(suffix, page, pageCount, data.constData(), data.size());
    }
}

bool WebApi::isProjectModified() const
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        return false;
    }
    auto it = m_projectDirtyStates.find(project.get());
    if (it == m_projectDirtyStates.end()) {
        return false;
    }
    return undoStateIndex(project) != it.value().baselineStateIndex;
}

void WebApi::markProjectBaseline()
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (project) {
        dirtyStateFor(project).baselineStateIndex = undoStateIndex(project);
    }
}

const char* WebApi::projectName() const
{
    m_nameBuf.clear();
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (project) {
        m_nameBuf = project->displayName().toStdString();
    }
    return m_nameBuf.c_str();
}

void WebApi::dispatchAction(const std::string& code)
{
    auto actions = webResolve<muse::actions::IActionsDispatcher>("actions");
    if (!actions) {
        LOGE() << "dispatchAction: no actions dispatcher";
        return;
    }
    actions->dispatch(code);
}

bool WebApi::isAudioStarted() const
{
    auto startAudio = webResolve<muse::audio::IStartAudioController>("audio");
    return startAudio && startAudio->isAudioStarted();
}

bool WebApi::isPlaybackActive() const
{
    auto playback = webResolve<mu::playback::IPlaybackController>("playback");
    return playback && playback->isPlaying();
}

// True once the playback engine has finished loading the score's tracks; the
// "play" action is silently ignored before that point.
bool WebApi::isPlaybackAllowed() const
{
    auto playback = webResolve<mu::playback::IPlaybackController>("playback");
    return playback && playback->isPlayAllowed();
}

bool WebApi::isProjectDirtyForClose(const project::INotationProjectPtr& project) const
{
    if (!project || !project->needSave().val) {
        return false;
    }
    auto it = m_projectDirtyStates.find(project.get());
    if (it == m_projectDirtyStates.end()) {
        return true;
    }
    if (it.value().recoveredUnsaved) {
        return true;
    }
    return undoStateIndex(project) != it.value().baselineStateIndex;
}

bool WebApi::hasUnsavedChangesForClose() const
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    return isProjectDirtyForClose(project);
}

void WebApi::askNextCloseCheck()
{
#ifdef Q_OS_WASM
    // Local patch (web/android): multi-score tabs - ask about each open
    // project with unsaved edits in turn; only proceed with the exit once all
    // of them have been saved or discarded.
    while (!m_closeCheckQueue.empty()) {
        project::INotationProjectPtr project = m_closeCheckQueue.front();
        m_closeCheckQueue.erase(m_closeCheckQueue.begin());
        if (!isProjectDirtyForClose(project)) {
            continue;
        }

        auto interactive = muse::modularity::ioc()->resolve<muse::IInteractive>("global");
        if (!interactive) {
            callJsCloseCheckResult(1);
            return;
        }

        const QString title = muse::qtrc("project", "Do you want to save changes to the score “%1” before closing?")
                              .arg(project->displayName());
        const std::string body = muse::trc("project", "Your changes will be lost if you don’t save them.");

        interactive->question(title.toStdString(), body, {
            IInteractive::Button::Save,
            IInteractive::Button::DontSave,
            IInteractive::Button::Cancel
        }, IInteractive::Button::Save)
        .onResolve(this, [this, project](const IInteractive::Result& result) {
            const IInteractive::Button btn = result.standardButton();
            if (btn == IInteractive::Button::Cancel) {
                m_closeCheckQueue.clear();
                callJsCloseCheckResult(0);
                return;
            }
            if (btn == IInteractive::Button::DontSave) {
                askNextCloseCheck();
                return;
            }
            // Save: write this project under its own name (whether or not it is
            // the active tab); onProjectSaved() hands the bytes to the page,
            // which writes them and then calls continueCloseCheck().
            callJsCloseCheckResult(2);
            const io::path_t path = wasmSavePathFor(project);
            const Ret ret = project->save(path, project::SaveMode::Save, false /*createBackup*/);
            if (!ret) {
                LOGE() << "requestCloseCheck: save failed: " << ret.toString();
                m_closeCheckQueue.clear();
                callJsCloseCheckResult(0);
            }
        });
        return;
    }

    callJsCloseCheckResult(1);
#endif
}

void WebApi::continueCloseCheck(int ok)
{
#ifdef Q_OS_WASM
    if (!ok) {
        m_closeCheckQueue.clear();
        callJsCloseCheckResult(0);
        return;
    }
    askNextCloseCheck();
#else
    Q_UNUSED(ok);
#endif
}

void WebApi::requestCloseCheck()
{
#ifdef Q_OS_WASM
    m_closeCheckQueue.clear();

    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    if (ctx) {
        const project::INotationProjectPtr current = ctx->currentProject();
        if (isProjectDirtyForClose(current)) {
            m_closeCheckQueue.push_back(current);
        }
        for (const project::INotationProjectPtr& project : ctx->openProjects()) {
            if (project && project != current && isProjectDirtyForClose(project)) {
                m_closeCheckQueue.push_back(project);
            }
        }
    }

    if (m_closeCheckQueue.empty()) {
        callJsCloseCheckResult(1);
        return;
    }

    askNextCloseCheck();
#endif
}

int WebApi::getUndoInfo() const
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        return 0;
    }

    unsigned int dirty = hasUnsavedChangesForClose() ? 1u : 0u;
    unsigned int canUndo = 0;
    unsigned int canRedo = 0;
    size_t index = 0;

    mu::notation::INotationPtr notation = project->masterNotation() ? project->masterNotation()->notation() : nullptr;
    if (notation && notation->undoStack()) {
        auto stack = notation->undoStack();
        canUndo = stack->canUndo() ? 1u : 0u;
        canRedo = stack->canRedo() ? 1u : 0u;
        index = stack->currentStateIndex();
    }

    const unsigned int packed = dirty | (canUndo << 1) | (canRedo << 2) | (static_cast<unsigned int>(index) << 8);
    return static_cast<int>(packed);
}

void WebApi::captureAutosaveDraft()
{
#ifdef Q_OS_WASM
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        return;
    }

    const io::path_t path = "/mu/temp/_autosave_draft.mscz";
    io::File::remove(path);

    // SaveMode::AutoSave writes the full score without touching the project's
    // path, dirty state or the undo baseline (and onProjectSaved ignores it).
    const Ret ret = project->save(path, project::SaveMode::AutoSave, false);
    if (!ret) {
        LOGE() << "captureAutosaveDraft: save failed: " << ret.toString();
        return;
    }

    ByteArray data;
    const Ret readRet = io::File::readFile(path, data);
    io::File::remove(path);
    if (!readRet || data.empty()) {
        LOGE() << "captureAutosaveDraft: cannot read the autosave copy";
        return;
    }

    callJsAutosaveDraft(reinterpret_cast<const uint8_t*>(data.constData()), data.size());
#endif
}

void WebApi::saveScoreAs(const std::string& name)
{
#ifdef Q_OS_WASM
    // Save directly here (NOT via the dispatcher: dispatch() is queued, so the
    // pending name would race). NotationProject emits saveComplited() ->
    // onProjectSaved(bytes) -> the page writes Download/MuseScore/<name>.mscz.
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        LOGE() << "saveScoreAs: no current project";
        return;
    }
    const io::path_t path = mscore_bridge::buildWasmSaveAsPath(name, project->displayName());
    const Ret ret = project->save(path, project::SaveMode::SaveAs, false /*createBackup*/);
    if (!ret) {
        LOGE() << "saveScoreAs: failed: " << ret.toString();
    }
#else
    (void)name;
#endif
}

void WebApi::markProjectCleanIfUntouched()
{
#ifdef Q_OS_WASM
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        return;
    }
    // Called by the page ~2.5 s and ~6 s after the default blank score loads,
    // and by the close/open flows: audio-start/view-state churn flags an
    // untouched score as "unsaved" although the user has not edited anything.
    // A real edit moves the undo position away from the baseline (and a
    // recovered draft keeps recoveredUnsaved), so those stay protected.
    ProjectDirtyState& state = dirtyStateFor(project);
    if (state.recoveredUnsaved) {
        return;
    }
    if (undoStateIndex(project) != state.baselineStateIndex) {
        return;
    }
    project->setNeedSave(false);
    state.baselineStateIndex = undoStateIndex(project);
#endif
}

void WebApi::markRecoveredUnsaved()
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    project::INotationProjectPtr project = ctx ? ctx->currentProject() : nullptr;
    if (!project) {
        return;
    }
    ProjectDirtyState& state = dirtyStateFor(project);
    state.recoveredUnsaved = true;
    state.baselineStateIndex = undoStateIndex(project);
    project->markAsUnsaved();
}

// Local patch (web/android): score text editing bridge for touch screens. The
// host page mirrors the Android keyboard / IME into the edited text element
// (see viewer.html: "#textBridge"); see webapi.h for the rationale.
static mu::notation::INotationInteractionPtr currentTextEditInteraction()
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    mu::notation::INotationPtr notation = ctx ? ctx->currentNotation() : nullptr;
    return notation ? notation->interaction() : nullptr;
}

bool WebApi::isTextEditing() const
{
    auto interaction = currentTextEditInteraction();
    return interaction && interaction->isTextEditingStarted();
}

void WebApi::commitText(const std::string& text)
{
    auto interaction = currentTextEditInteraction();
    if (!interaction || !interaction->isTextEditingStarted() || text.empty()) {
        return;
    }

    QInputMethodEvent event;
    event.setCommitString(QString::fromUtf8(text.c_str(), static_cast<int>(text.size())));
    interaction->editText(&event);
}

void WebApi::textEditKey(int key, int modifiers)
{
    auto interaction = currentTextEditInteraction();
    if (!interaction || !interaction->isEditingElement()) {
        return;
    }

    // Text is deliberately empty: committed characters arrive through
    // commitText() (the IME path); this carries editing/navigation keys.
    QKeyEvent event(QEvent::KeyPress, key, Qt::KeyboardModifiers(modifiers));
    interaction->editElement(&event);
}

void WebApi::endTextEdit()
{
    auto interaction = currentTextEditInteraction();
    if (interaction && interaction->isEditingElement()) {
        interaction->endEditElement();
    }
}

// Local patch (web/android): TAB fret entry keypad. While note input is active
// on a TAB staff and there is a note on the current input string at the input
// position (i.e. the user just tapped to create one), the host page shows an
// on-screen numeric keypad for the fret number. tabFretInputInfo() returns
// fret | maxFret << 8 | string << 16, or -1 when the keypad should be hidden.
static mu::engraving::Score* currentEngravingScore()
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    mu::notation::INotationPtr notation = ctx ? ctx->currentNotation() : nullptr;
    if (!notation || !notation->elements()) {
        return nullptr;
    }
    return notation->elements()->msScore();
}

int WebApi::tabFretInputInfo() const
{
    using namespace mu::engraving;

    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    mu::notation::INotationPtr notation = ctx ? ctx->currentNotation() : nullptr;
    if (!notation || !notation->interaction()) {
        return -1;
    }
    mu::notation::INotationInteractionPtr interaction = notation->interaction();
    if (!interaction->noteInput() || !interaction->noteInput()->isNoteInputMode() || interaction->isEditingElement()) {
        return -1;
    }
    Score* score = currentEngravingScore();
    if (!score) {
        return -1;
    }
    const InputState& is = score->inputState();
    if (is.track() == muse::nidx || !is.segment()) {
        return -1;
    }
    const staff_idx_t staffIdx = is.track() / VOICES;
    Staff* staff = score->staff(staffIdx);
    if (!staff) {
        return -1;
    }
    if (staff->staffType(is.tick())->group() != StaffGroup::TAB) {
        return -1;
    }
    const StringData* stringData = staff->part()->stringData(is.tick(), staffIdx);
    if (!stringData) {
        return -1;
    }
    const int string = is.string();
    if (string < 0 || string >= static_cast<int>(stringData->strings())) {
        return -1;
    }
    ChordRest* cr = is.cr();
    if (!cr || !cr->isChord()) {
        return -1;
    }
    for (const Note* note : toChord(cr)->notes()) {
        if (note->string() == string) {
            const int fret = std::max(0, note->fret());
            const int maxFret = stringData->frets();
            return (fret & 0xFF) | ((maxFret & 0xFF) << 8) | ((string & 0xFF) << 16);
        }
    }

    return -1;
}

int WebApi::tabFretInputTick() const
{
    if (tabFretInputInfo() < 0) {
        return -1;
    }
    mu::engraving::Score* score = currentEngravingScore();
    if (!score) {
        return -1;
    }
    mu::engraving::InputState& is = score->inputState();
    if (!is.segment()) {
        return -1;
    }
    return static_cast<int>(is.tick().ticks());
}

void WebApi::setTabFret(int fret)
{
    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    mu::notation::INotationPtr notation = ctx ? ctx->currentNotation() : nullptr;
    if (!notation || !notation->interaction() || tabFretInputInfo() < 0) {
        return;
    }
    notation->interaction()->setTabFret(fret);
}

void WebApi::onProjectSaved(const project::INotationProjectPtr& project, const muse::io::path_t& path,
                            mu::project::SaveMode mode)
{
    // Local patch (web): unattended auto-saves (e.g. the temporary copy made
    // when a newly created project appears) must not reach the host as if the
    // user pressed Save, and must not move the "unmodified" baseline.
    if (mode == mu::project::SaveMode::AutoSave || mode == mu::project::SaveMode::SavePage) {
        return;
    }

    if (!project) {
        return;
    }

    // Saving makes this project's undo position its new "unmodified" baseline
    // (each score tab tracks its own unsaved state).
    ProjectDirtyState& state = dirtyStateFor(project);
    state.baselineStateIndex = undoStateIndex(project);
    state.recoveredUnsaved = false;

    IF_ASSERT_FAILED(io::File::exists(path)) {
        LOGE() << "file does not exist, path: " << path;
        return;
    }

    ByteArray data;
    Ret ret  = io::File::readFile(path, data);
    if (!ret) {
        LOGE() << "failed read file, path: " << path;
        return;
    }

    auto ctx = webResolve<mu::context::IGlobalContext>("context");
    const bool isCurrent = !ctx || ctx->currentProject() == project;
    const QByteArray nameUtf8 = project->displayName().toUtf8();
    callJsWithBytesAndName("onProjectSaved", nameUtf8.constData(), isCurrent, data.constData(), data.size());
}
