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
#pragma once

#include <QHash>

#include <memory>
#include <unordered_map>
#include <vector>

#include "global/async/asyncable.h"

#include "global/modularity/ioc.h"
#include "global/iinteractive.h"
#include "actions/iactionsdispatcher.h"
#include "context/iglobalcontext.h"
#include "audio/main/istartaudiocontroller.h"
#include "audio/main/isoundfontcontroller.h"

namespace mu::appjs {
// Local patch: these interfaces are contextual (not global), so the static
// GlobalInject members were dropped; webapi.cpp resolves them at call sites.
class WebApi : public muse::async::Asyncable
{
public:

    static WebApi* instance();

    void init();
    void deinit();

    void load(const void* source, unsigned int len, const std::string& name = std::string());
    // Local patch (web/android): display name of the current project, used by
    // the shell to name saved / exported files ("My Score.mscz").
    const char* projectName() const;
    void addSoundFont(const std::string& uri);
    void startAudioProcessing();
    void saveScore();

    // Local patch (web/android): export the current score to @p suffix
    // ("musicxml", "mxl", "mid", "png", "svg", "pdf", ...). Results (and
    // failures) are handed to JS via onProjectExported / onProjectExportFailed.
    void exportScore(const std::string& suffix);

    // Local patch (web/android): true when the open project has unsaved
    // changes, measured as "the undo stack moved away from the baseline that
    // was recorded when the project was opened or last saved". Used by the
    // host page to ask before replacing the score.
    bool isProjectModified() const;
    void markProjectBaseline();

    // Local patch (web/android): run any registered action by code/uri, e.g.
    // "action://notation/undo" or "action://notation/redo". Lets the touch UI
    // offer commands that normally only have keyboard shortcuts.
    void dispatchAction(const std::string& code);

    // Local patch (web/android): state queries for the host page's transport
    // button (real-time playback) and audio-export availability.
    bool isAudioStarted() const;
    bool isPlaybackActive() const;
    bool isPlaybackAllowed() const;

    // Local patch (web/android): file-safety helpers for the shell page.
    // True when closing / switching language should ask to save: the project
    // was edited since open/save (undo position differs from the baseline) or
    // it was restored from an autosave draft.
    bool hasUnsavedChangesForClose() const;

    // Prompts (native QML question dialog) Save / Don't save / Cancel when the
    // project has unsaved edits; reports back to JS via
    // window.__mscoreCloseCheckResult(code): 0 = cancel, 1 = proceed without
    // saving, 2 = save started (caller waits for onProjectSaved to finish).
    // Local patch (web/android): multi-score tabs - every open project with
    // unsaved edits is asked about in turn before the app exits.
    void requestCloseCheck();

    // Called by the host page after it finished writing the file of a save
    // that was started by requestCloseCheck (code 2); ok = 1 resumes the
    // close check (next dirty tab, or proceed), ok = 0 aborts it.
    void continueCloseCheck(int ok);

    // Packed undo/dirty state for the autosave watcher:
    // bit0 = unsaved-for-close, bit1 = canUndo, bit2 = canRedo,
    // bits 8.. = undo stack state index.
    int getUndoInfo() const;

    // Serialises the current project (without marking it saved or changing its
    // path) to a temp .mscz and hands the bytes to JS via
    // window.__mscoreAutosaveDraft(Uint8Array).
    void captureAutosaveDraft();

    // Marks the project restored from an autosave draft as unsaved so closing
    // asks to save it and saving writes it to Downloads/MuseScore.
    void markRecoveredUnsaved();

    // Local patch (web/android): after the default blank score loads, some
    // deferred view-state updates mark it "unsaved" although the user has not
    // edited anything. The page calls this (guarded by "undo position has not
    // moved") to clear the flag so exiting does not nag about an untouched
    // blank score.
    void markProjectCleanIfUntouched();

    // Local patch (web/android): Save As. Stores the requested file name and
    // dispatches "file-save-as" (the wasm branch of saveProject saves to
    // /mu/temp/<name>.mscz; onProjectSaved then hands the bytes to JS).
    void saveScoreAs(const std::string& name);

    // Local patch (web/android): score text editing bridge for touch screens.
    // While a text element is being edited (double-tap on the score text), the
    // host page mirrors the Android keyboard/IME into the editor: committed
    // text goes through QInputMethodEvent (the desktop IME path) and editing
    // keys through QKeyEvent (the desktop keyboard path). This avoids the Qt
    // wasm text-input context, which loses those events in the embedded
    // GeckoView browser.
    bool isTextEditing() const;
    void commitText(const std::string& text);
    void textEditKey(int key, int modifiers);
    void endTextEdit();

    // Local patch (web/android): TAB fret entry keypad for touch screens.
    // While note input is active on a TAB staff and a note exists on the
    // current input string at the input position, tabFretInputInfo() returns
    // the packed state (fret | maxFret << 8 | string << 16) and
    // tabFretInputTick() the input position (segment tick); both return -1
    // otherwise. setTabFret() sets that note's fret (clamped to the string
    // data fret limit) so the page's on-screen keypad can enter fret numbers
    // the same way the hardware keyboard does, including Backspace.
    int tabFretInputInfo() const;
    int tabFretInputTick() const;
    void setTabFret(int fret);

private:

    WebApi() = default;

    // Local patch (web/android): multi-score tabs - dirty state is tracked per
    // open project so every score tab (and its save prompt) is independent.
    struct ProjectDirtyState {
        size_t baselineStateIndex = 0;
        bool recoveredUnsaved = false;
    };

    ProjectDirtyState& dirtyStateFor(const project::INotationProjectPtr& project);
    void pruneDirtyStates();
    bool isProjectDirtyForClose(const project::INotationProjectPtr& project) const;
    void onProjectsChanged();
    void askNextCloseCheck();
    void onProjectSaved(const project::INotationProjectPtr& project, const muse::io::path_t& path, mu::project::SaveMode mode);

    project::INotationProjectPtr m_currentProject;
    QHash<const project::INotationProject*, ProjectDirtyState> m_projectDirtyStates;
    std::unordered_map<const project::INotationProject*, std::unique_ptr<muse::async::Asyncable> > m_projectReceivers;
    std::vector<project::INotationProjectPtr> m_closeCheckQueue;
    bool m_hadOpenProjects = false;
    mutable std::string m_nameBuf;
};
}
