# MuseScore Studio 4.7 — WebAssembly engine (Android/touch build)

This branch (`wasm-4.7.4`) is based on the upstream `4.7` branch — rebased
onto its current head (which carries the 4.7.5–4.7.8 fixes; the patches were
originally developed against tag `v4.7.4`) — and contains the complete
MuseScore Studio 4.7 source tree plus the patches needed to build it for
`app-web` (WebAssembly) with **Qt 6.7.3 `wasm_singlethread` / emsdk 3.1.50**
and run it inside an Android WebView (GeckoView) touch shell. Every source
change made for this port is marked with a `Local patch (web/android)`
(or `Local patch` / `Local patch (web/android build)`) comment.

Nothing here changes the desktop builds: the behavioural changes are guarded
by `Q_OS_WASM` / `CC_IS_EMCC` where they could affect other platforms.

This directory contains the **build materials** (this document, the build
script, the Qt 6.7 type-registration fixup script, and the reference Android
host page). The compiled `.wasm`/`.js` binaries are *not* committed (they are
build outputs, ignored by `.gitignore`); they are reproducible with
`wasm-build.sh`.

## Toolchain

| Tool | Version | Notes |
|---|---|---|
| MuseScore | 4.7 branch head (4.7.8) | upstream wasm CI expects Qt ≥ 6.8 |
| Qt | 6.7.3 `wasm_singlethread` (`qt5compat`, `qtshadertools`) | newest Qt wasm packages still shipped by the Qt online repo |
| Qt host | 6.7.3 desktop install (e.g. `msvc2019_64`) | passed via `-DQT_HOST_PATH` for moc/rcc when cross-compiling |
| emsdk | 3.1.50 | the toolchain Qt 6.7.3 was built with; newer emsdk has an incompatible embind ABI (`_embind_register_function`) |
| Ninja, Python 3, git-bash (Windows) | | build directory should be on a short path (e.g. `D:/b`) because Windows `MAX_PATH` breaks moc output paths in the deep tree |

### Toolchain-side patches (outside the repository)

Two files in the installed toolchain need local fixes; they are not part of
this repository and must be applied by hand once:

1. **`emsdk/upstream/emscripten/tools/extract_metadata.py`** — the LLVM
   `target_features` section may contain `+bulk-memory-opt` /
   `+call-indirect-overlong`, which emscripten forwards as `--enable-*`
   options to the bundled `wasm-opt` (binaryen 116). Those are not wasm-opt
   passes and the link fails. Filter the flags against the `--enable-*` set
   known to the bundled binaryen:

   ```python
   known = set(['--enable-' + x for x in (
       'sign-ext', 'threads', 'mutable-globals', 'nontrapping-float-to-int', 'simd',
       'bulk-memory', 'exception-handling', 'tail-call', 'reference-types', 'multivalue',
       'gc', 'memory64', 'relaxed-simd', 'extended-const', 'strings', 'multimemory',
       'typed-continuations', 'typed-function-references', 'mvp-features')])
   features = [f for f in features if f in known]
   ```

2. **`<qt>/lib/cmake/Qt6Qml/Qt6QmlMacros.cmake`** — in the static wasm build
   the QML plugins/types are registered explicitly by
   `src/app/qmlstaticplugins.cpp` / `guiapp.cpp`. In the qmldir-generation
   code (`_qt_internal_create_qmldir`, ~lines 1287-1345 of the Qt 6.7.3 file)
   two blocks must be disabled (comment out):
   - the `plugin <name>` / `classname <class>` lines — otherwise the engine
     finds the qmldir, loads the matching static plugin and its
     `registerTypes()` collides with the explicit registration
     (`Namespace 'Muse.Ui' has already been used for type registration`);
   - the `import <x>` / `optional import` / `default import` lines —
     MuseScore's CMake stores CMake target names there (`import TARGET`,
     `import muse_ui_qml`), which the runtime cannot resolve
     (`module "muse_ui_qml" is not installed`).
   QML files import their dependencies explicitly anyway, so the imports
   resolve through the explicit module registry. (This patch only affects
   the wasm Qt install; desktop installs are untouched.)

## Source patches on this branch (summary)

All changes are relative to the upstream `4.7` branch; search for `Local patch` to find every
hunk. Main areas:

### 1. Build system and Qt 6.7 compatibility

- `buildscripts/cmake/SetupQt6.cmake`: drop the Qt floor from 6.8 to 6.7
  (`find_package(Qt6 6.7 REQUIRED)`, `REQUIRES 6.7 SUPPORTS_UP_TO 6.7`).
- `buildscripts/cmake/SetupBuildEnvironment.cmake`,
  `buildscripts/cmake/GetPlatformInfo.cmake`: wasm/em++ detection fixes
  (`CC_IS_EMCC`, `OS_IS_WASM`).
- `SetupConfigure.cmake`: APP-WEB configuration enables the Inspector module
  (`MUE_BUILD_INSPECTOR_QML`) and the wasm-specific compile options; wasm
  build disables unused modules.
- `src/app/CMakeLists.txt`, `src/app/exported_functions.cmake`: exported
  functions list for `webapi_export.cpp`, embedded i18n resources.
- `src/web/appshell/CMakeLists.txt`, `src/web/appshell/appshellmodule.{h,cpp}`:
  module registration on the current `muse_create_module` API.
- `src/web/audioengine/CMakeLists.txt`: pull `GetPlatformInfo`, link order
  fix, Qt include dirs for the audio/common + audio/engine targets.
- `src/inspector/qml/MuseScore/Inspector/CMakeLists.txt`: on Windows/em++
  the ~60 include directories overflow the cmd.exe 8K command line limit.
  If a short junction `D:/is` (pointing to this directory) exists it is used
  as the include prefix, otherwise the normal source path is used.
- `src/framework/uicomponents/qml/Muse/UiComponents/CMakeLists.txt`: qrc /
  `AUTORCC` fix for the QML module plugin.
- Qt 6.7 API guards: `QFont::PreferTypoLineMetrics`
  (`src/framework/draw/...`), `QString::fromUcs4` (`src/engraving/api/v1/util.*`),
  `QSortFilterProxyModel::beginFilterChange` (`sortfilterproxymodel.cpp`),
  `QT_NO_PROCESS` guards (`qmlpluginapi.cpp`, `util.cpp`), `QSslSocket` guard
  (`src/app/main.cpp`), embind header includes, `pdfwriter.cpp` Qt 6.7 build fix.
- `src/app/qmlstaticplugins.cpp` (new): explicitly imports every
  `Muse.*` / `MuseScore.*` QML plugin and pins the per-module
  `QQmlModuleRegistration` objects so the static wasm linker keeps them.

### 2. wasm runtime, QML load chain and audio

- `src/app/internal/guiapp.cpp`: register all QML modules before loading
  `:/qml/Main.qml` on wasm (resources embedded in the wasm; no external
  filesystem).
- `src/app/appfactory.cpp`, `src/web/appshell/internal/startupscenario.*`:
  startup/splash handling for wasm.
- `src/web/appjs/distr/muimpl.js`, `audiodriver.js`: loader/audio glue fixes.
- `src/framework/audio/...` (`webaudiodriver.*`, `webaudiochannel.cpp`,
  `webrpcchannel.cpp`, `audiomodule.cpp`, `websoundfontcontroller.h`,
  `audiotypes.h`, `audioengine.cpp`, `sequenceplayer.cpp`,
  `soundfontrepository.h`, `playback.cpp`, `startaudiocontroller.cpp`):
  `IAudioDriver` interface sync, `ContextInject`/`Contextable` fixes,
  playback deadlock fixes (worklet `process()` must not hold the engine lock
  across `execOperation`; RPC listener non-blocking; `Init`/addSoundFont
  handshake ordering), start-up diagnostics.
- `src/web/interactive` / `src/framework/global/internal/platform/web/webinteractive.*`:
  file download / open file bridge on wasm (native FS mirror for MIDI import),
  plus the Android file-picker bridge hook.
- QML import fixes for the static web QML load (`ArrowScrollButton.qml`,
  `MuseSoundsParams.qml`, Inspector QML files).
- `src/web/appjs/viewer/viewer.html`: web demo viewer page fixes.

- `src/project/internal/convertfiletoscoreservice.cpp` (4.7.8): the new
  `ConvertFileToScoreService::init()` dereferences `IMuseScoreComService`
  unconditionally, but the app-web build disables the cloud module
  (`MUSE_MODULE_CLOUD=OFF`; `cloud_stub` only registers
  `IAuthorizationService`), so `ProjectModule::onInit()` crashed with an
  "indirect call to null" on wasm. The cloud prefetch is now guarded by a
  null check.

### 3. Web/Android host bridge (`webapi`, project controller, file safety)

- `src/web/appjs/webapi.{h,cpp}`, `src/app/webapi_export.cpp`: the host API
  exported to JavaScript:
  - loading by name (`loadNamed`), `projectName`, `saveScore`, `saveScoreAs`,
    `exportScore`, `dispatchAction`, audio state queries;
  - file-safety helpers: `isProjectModified`, `markProjectBaseline`,
    `markProjectCleanIfUntouched`, `markRecoveredUnsaved`, `getUndoInfo`,
    `captureAutosaveDraft`, `hasUnsavedChangesForClose`, `requestCloseCheck`,
    `continueCloseCheck`;
  - text-edit bridge: `isTextEditing`, `commitText`, `textEditKey`,
    `endTextEdit`;
  - TAB fret keypad: `tabFretInputInfo`, `tabFretInputTick`, `setTabFret`;
  - per-project dirty state, project-replaced / all-projects-closed JS hooks.
- `src/web/appjs/wasmsaveasbridge.h` (new): Save-As name bridge helper and
  unique save-path computation for open scores with the same display name.
- `src/project/internal/projectactionscontroller.{h,cpp}`,
  `src/project/iprojectfilescontroller.h`,
  `src/project/internal/notationproject.cpp`, `src/project/inotationproject.h`,
  `src/project/qml/.../exportdialogmodel.cpp`, `newscoremodel.cpp`,
  `ChooseInstrumentsAndTemplatesPage.qml`,
  `src/instrumentsscene/.../instrumentsonscorelistmodel.*`:
  wasm branches for new/open/save/save-as/close; export dialog filtered to the
  writers available in this build (pdf/png/svg/mid/mxl/musicxml/xml) and to
  the master score; instrument list additions.

### 4. Multi-score tabs (in the existing score tab strip)

- `src/context/iglobalcontext.h`, `src/context/internal/globalcontext.{h,cpp}`:
  `openProjects()`, `openProjectsChanged()`, `removeOpenProject()`; wasm keeps
  all open projects alive (with per-project last notation) instead of
  replacing the current one.
- `src/notationscene/qml/.../notationswitchlistmodel.{h,cpp}`: tab list from
  all open projects (each project's master score + its open excerpts), per-tab
  `needSave`/title, cross-project switching.
- `src/project/...`: `closeProjectTab` / `closeOtherProjectTabs` /
  `closeAllProjectTabs` (per-tab save prompt, close last tab → blank score).

### 5. TAB fret keypad support

- `src/notation/inotationinteraction.h`,
  `src/notation/internal/notationinteraction.{h,cpp}`: `setTabFret(fret)`
  (undoable "Set fret N").
- `src/engraving/dom/score.h`, `src/engraving/editing/cmd.cpp`:
  `Score::cmdSetFret(fret)` — sets the absolute fret on the note at the
  current TAB input position/string (clamped to the string's frets, open
  string = 0, updates pitch + tpc).

### 6. UI: Chinese UI, touch-screen fixes, 15 px base font + scaled frames

- `src/web/i18n/` (new): `musescore_zh_CN.qm`, `instruments_zh_CN.qm`
  (built from the upstream `zh_CN` translations), `NotoSansSC-Regular.otf`
  (SIL OFL 1.1), `embeddedtranslations.{h,cpp}`, `i18n.qrc`;
  `src/app/main.cpp` installs them at start-up (the wasm build has no
  `languages` module / locale files on disk).
- `src/framework/ui/internal/uiconfiguration.cpp`: wasm base UI font 15 px.
- `src/framework/ui/api/themeapi.{h,cpp}`: `uiScale` (wasm = 15/12 = 1.25,
  desktop 1.0) and scaled `defaultButtonSize`; QML components
  (`FlatButton`, `StyledToolBar*`, `StyledTab*`, `StyledMenu*`, `MenuMetrics`,
  `PopupContent`, `StyledDropdown*`, `TextInput*`, `CheckBox`, `ButtonBox`,
  `StyledGroupBox`, `ValueListItem`, `SearchField`, `StyledToolTip`,
  `ExpandableBlank*`, `StandardDialog*`, `NotationSwitch*`, `NoteInputBar`,
  `ViewModeControl`, `PlaybackToolBarActions`, `MeasureAndBeatFields`,
  `PalettesPanel*`, `InspectorForm`, web `Main.qml`/`AppMenuBar.qml`/
  `NotationFrame.qml`) multiply their hard-coded frame sizes by
  `ui.theme.uiScale`.
- Touch menu fixes: `popupviewclosecontroller.*`, `popupview.*`,
  `StyledMenu.qml`, `StyledMenuItem.qml`, `StyledMenuLoader.qml`,
  `AppMenuBar.qml`, `appmenumodel.cpp` (also restores the File menu and adds
  the Zoom submenu + view-mode items on web) — hover/click sequences on a
  touch screen no longer open-then-close menus/submenus.
- `src/web/appshell/qml/NotationFrame.qml`, `Main.qml`: web layout without the
  demo toolbar tab, plus the floating view-mode/zoom strip at the bottom-right
  of the score area (`ViewModeControl` + zoom preset menu).
- `src/web/appshell/view/applicationuiactions.cpp`, `notationpagemodel.*`:
  web adjustments for the 4.7 interfaces.
- Inspector/playback QML import completeness for the static wasm build.

## Building

From git-bash (Windows) or bash:

```sh
export EMSDK=/path/to/emsdk                 # 3.1.50
export QT_WASM=/path/to/qt/6.7.3/wasm_singlethread
export QT_HOST_PATH=/path/to/qt/6.7.3/msvc2019_64   # host Qt (moc/rcc)
export BUILD_DIR=/d/b                       # short path recommended
bash buildscripts/wasm-4.7.4-android/wasm-build.sh
```

The script configures CMake with `-DMUSESCORE_BUILD_CONFIGURATION=app-web`
(Release, Ninja, unity build, dev mode, `MUE_RUN_LRELEASE=ON`,
`MUE_DOWNLOAD_SOUNDFONT=OFF`, `MUE_BUILD_IMPEXP_MNX_MODULE=OFF`, no VST /
WebSocket / PipeWire / Crashpad / unit tests) and runs `ninja`, applying
`qmltype-patch.py` to the generated QML type registration sources and
retrying whenever a build attempt stops on them (up to 4 rounds).

CMake fetches HarfBuzz into `<build-dir>/_deps/harfbuzz` with
`file(DOWNLOAD)`. If that download fails on your host (the file ends up
0 bytes), copy the `_deps/harfbuzz` directory (harfbuzz.cmake +
harfbuzz_src.7z) from a previous working build directory before configuring.

Outputs land in `<source>/build.artifacts/`:
`MuseScoreStudio.wasm`, `MuseScoreStudio.js`, `MuseScoreStudio.html`,
`qtloader.js`, `MuseAudio.js`, `distr/`, `sound/`, `viewer/`.

The build verified for this branch (2026-12-31, branch head after rebasing
onto the upstream 4.7 branch head, Qt 6.7.3 / emsdk 3.1.50, Windows host):

| artifact | size | sha1 |
|---|---|---|
| `MuseScoreStudio.wasm` | 93,631,681 B | `0d2da8a56b9da7b6b139d5c9d5b789edd4418090` |
| `MuseScoreStudio.js` | 294,467 B | `4df41ee412e38b44688bdbcbb768dacc26fd4c88` |

`qmltype-patch.py` drops the `QMetaType::fromType<Namespace>()` lines that
Qt 6.7's `qmltyperegistrar` emits next to
`qmlRegisterNamespaceAndRevisions` calls (namespaces are not valid
`QMetaType` template arguments in 6.7) and adds the missing
`view/iconcodes.h` / `foreign.h` includes in the `Muse.Ui` module
registration.

## Android host page

`android-host-page.html` is the reference host page used by the Android
GeckoView shell (served from an on-device loopback HTTP server). It wires the
page to the exported WebApi functions above:

- open file: system picker → `POST /api/picked` → `Module.openFileDialog`
  callback → `loadNamed`;
- save / export: `onProjectSaved` / `onProjectExported` callbacks →
  `POST /api/export-file` → MediaStore `Download/MuseScore/`;
- unsaved-changes protection: autosave draft (`captureAutosaveDraft`), close
  check (`requestCloseCheck` → save prompt → `continueCloseCheck`),
  save-as name dialog, recovery dialog;
- hidden textarea bridge for touch text editing (`isTextEditing` /
  `commitText` / `textEditKey` / `endTextEdit`);
- TAB fret keypad (`#tabFretPad`, `tabFretInputInfo` / `setTabFret`);
- language toggle (中文 / EN), toasts, boot state reporting.

It is self-contained (no build step) and is included here only as reference
for how the wasm engine's exports are consumed; the Android shell app itself
(Java/GeckoView wrapper) lives in a separate repository.

## Verification

- **Build**: the branch head compiles and links with the toolchain above
  (`wasm-build.sh`, ~35 min on a 10-core Windows host); artifact sizes and
  sha1 are listed above.
- **Runtime**: the engine was exercised on an Android 12 x86_64 emulator
  (1920×1080, touch only) with the wasm built from the same patch set on the
  `v4.7.4` tag:
  - load / edit / save (.mscz) / export (PDF, PNG, SVG, MIDI, MusicXML) and
    playback (51 MB soundfont) work;
  - multi-score tabs in the original tab strip: New Score / Open append a new
    tab instead of replacing the current score, each tab keeps its own undo
    history, `*` flag, and save file (same-name tabs get ` (2)` suffixes);
    closing a dirty tab prompts per tab; closing the last tab reloads a blank
    score;
  - TAB note input with the on-screen fret keypad (auto-opens when a note is
    created on a TAB staff; digits 0–9, backspace, two-digit frets);
  - 15 px UI text with frames/buttons/menus/tabs/dialogs scaled by 1.25.
  A first run of the rebased build on that emulator exposed the missing
  cloud-service guard in `ConvertFileToScoreService::init()` (see above),
  which is fixed now; the fixed rebased build itself was re-built
  (compile/link verified) but not re-run on the emulator.

Known limitations: the autosave draft is kept for the active tab only; each
open tab keeps its full score in memory; switching tabs re-prepares the
playback engine (~1–2 s); shared zoom/scroll across tabs; the fret keypad is
offered only for TAB staffs in note-input mode with an existing note.

## License

The engine remains GPL-3.0-only. `src/web/i18n/NotoSansSC-Regular.otf` is
Noto Sans SC, licensed under the SIL Open Font License 1.1; the `.qm`
catalogs are compiled from the upstream MuseScore translations.
