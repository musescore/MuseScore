#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2021 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
echo "Build MuseScore"
#set -x
trap 'echo Build failed; exit 1' ERR

BUILD_NUMBER=""
BUILD_MODE=""
CRASH_REPORT_URL=""
BUILD_CRASHPAD_CLIENT="OFF"
DEBUG_INFO="ON"

while [[ "$#" -gt 0 ]]; do
    case $1 in
        -n|--number) BUILD_NUMBER="$2"; shift ;;
        --build_mode) BUILD_MODE="$2"; shift ;;
        --crash_log_url) CRASH_REPORT_URL="$2"; BUILD_CRASHPAD_CLIENT=ON; shift ;;
        --debug_info) DEBUG_INFO="$2"; shift ;;
        *) echo "Unknown parameter passed: $1"; exit 1 ;;
    esac
    shift
done

if [ -z "$BUILD_NUMBER" ]; then echo "error: not set BUILD_NUMBER"; exit 1; fi
if [ -z "$BUILD_MODE" ]; then echo "error: not set BUILD_MODE"; exit 1; fi

MUSE_APP_BUILD_MODE=$(bash ./buildscripts/ci/tools/get_app_build_mode.sh "$BUILD_MODE")

echo "BUILD_MODE: $BUILD_MODE"
echo "MUSE_APP_BUILD_MODE: $MUSE_APP_BUILD_MODE"
echo "BUILD_NUMBER: $BUILD_NUMBER"
echo "CRASH_REPORT_URL: $CRASH_REPORT_URL"

MUSESCORE_REVISION=$(git rev-parse --short=7 HEAD)

PRESET=ci-macos
if [ "$DEBUG_INFO" == "OFF" ]; then PRESET=ci-macos-no-debug-info; fi

cmake --version
echo "ninja version $(ninja --version)"

# --fresh: switching presets must not leave behind values cached by the previous one
cmake --fresh --preset "$PRESET" \
    -DMUSE_APP_BUILD_MODE="$MUSE_APP_BUILD_MODE" \
    -DCMAKE_BUILD_NUMBER="$BUILD_NUMBER" \
    -DMUSESCORE_REVISION="$MUSESCORE_REVISION" \
    -DMUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT="$BUILD_CRASHPAD_CLIENT" \
    -DMUSE_MODULE_DIAGNOSTICS_CRASHREPORT_URL="$CRASH_REPORT_URL"
cmake --build build.release
cmake --install build.release

bash ./buildscripts/ci/tools/make_release_channel_env.sh -c $MUSE_APP_BUILD_MODE
bash ./buildscripts/ci/tools/make_version_env.sh $BUILD_NUMBER
bash ./buildscripts/ci/tools/make_revision_env.sh $MUSESCORE_REVISION
bash ./buildscripts/ci/tools/make_branch_env.sh
