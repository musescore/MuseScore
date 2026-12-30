#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
#
# Build MuseScore Studio 4.7.4 for WebAssembly (app-web configuration).
# Used to produce the engine shipped with the Android/GeckoView shell; the
# same steps work for any browser host.
#
# Toolchain (see README.md in this directory for the two toolchain-side
# patches that are also required):
#   * emsdk 3.1.50 (the toolchain Qt 6.7.3 was built with)
#   * Qt 6.7.3 wasm_singlethread (modules: qt5compat, qtshadertools)
#   * Ninja, Python 3, git-bash on Windows
#
# Environment overrides:
#   EMSDK=/path/to/emsdk
#   QT_WASM=/path/to/qt/6.7.3/wasm_singlethread
#   QT_HOST_PATH=/path/to/qt/6.7.3/msvc2019_64   (host Qt for moc/rcc)
#   BUILD_DIR=build.release   (relative to the source root, or an absolute
#                              short path such as /d/b - Windows MAX_PATH
#                              breaks moc output paths on deep trees)
#   JOBS=6
set -euo pipefail

SRC="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
EMSDK="${EMSDK:-/d/dsh-musescore-plugin/emsdk}"
QT_WASM="${QT_WASM:-/d/dsh-musescore-plugin/qt/6.7.3/wasm_singlethread}"
QT_HOST_PATH="${QT_HOST_PATH:-D:/dsh-musescore-plugin/qt/6.7.3/msvc2019_64}"
JOBS="${JOBS:-6}"
BUILD_DIR="${BUILD_DIR:-build.release}"

if [ ! -f "$EMSDK/emsdk_env.sh" ]; then echo "emsdk missing at $EMSDK"; exit 1; fi
if [ ! -f "$QT_WASM/lib/cmake/Qt6/qt.toolchain.cmake" ]; then
  echo "Qt wasm toolchain missing at $QT_WASM"; exit 1
fi

export PATH="$EMSDK:$PATH"
# shellcheck disable=SC1091
source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
echo "emcc: $(command -v emcc) $(emcc --version 2>&1 | grep -i emscripten | head -1)"

# Relative BUILD_DIR is inside the source tree (ignored by .gitignore);
# absolute BUILD_DIR is used as-is (e.g. /d/b).
case "$BUILD_DIR" in
  /*|[A-Za-z]:*) ;;
  *) BUILD_DIR="$SRC/$BUILD_DIR" ;;
esac
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

cmake "$SRC" -GNinja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$QT_WASM/lib/cmake/Qt6/qt.toolchain.cmake" \
  -DQT_HOST_PATH="$QT_HOST_PATH" \
  -DMUSESCORE_BUILD_CONFIGURATION=app-web \
  -DMUSE_APP_BUILD_MODE=dev \
  -DCMAKE_BUILD_NUMBER=0 \
  -DMUSESCORE_REVISION=local \
  -DMUE_RUN_LRELEASE=ON \
  -DMUE_DOWNLOAD_SOUNDFONT=OFF \
  -DMUE_BUILD_IMPEXP_MNX_MODULE=OFF \
  -DMUSE_MODULE_VST=OFF \
  -DMUSE_MODULE_NETWORK_WEBSOCKET=OFF \
  -DMUSE_MODULE_AUDIO_PIPEWIRE=OFF \
  -DMUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT=OFF \
  -DMUSE_ENABLE_UNIT_TESTS=OFF \
  -DMUSE_COMPILE_USE_UNITY=ON

# Qt 6.7's qmltyperegistrar emits registration snippets that do not compile
# with Qt 6.7 (see qmltype-patch.py). The *_qmltyperegistrations.cpp files are
# generated into the build tree during the build, so patch them and retry
# whenever a build attempt stops because of one (up to a few rounds).
for attempt in 1 2 3 4; do
  echo "=== ninja -j $JOBS (attempt $attempt) ==="
  if ninja -j "$JOBS"; then
    break
  fi
  if [ "$attempt" = "4" ]; then
    echo "ninja failed after $attempt attempts"
    exit 1
  fi
  echo "=== qmltype-patch.py ==="
  python "$HERE/qmltype-patch.py" "$BUILD_DIR" || true
  python "$HERE/qmltype-patch.py" "$SRC" || true
done
echo "=== MuseScore wasm build finished ==="
ls -l "$SRC/build.artifacts/MuseScoreStudio.wasm" "$SRC/build.artifacts/MuseScoreStudio.js"
