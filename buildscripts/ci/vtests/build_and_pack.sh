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

trap 'echo Build failed; exit 1' ERR

BUILD_TOOLS=$HOME/build_tools
ARTIFACTS_DIR=build.artifacts
BUILD_DIR=build.debug

cat $BUILD_TOOLS/environment.sh
source $BUILD_TOOLS/environment.sh

# =========== Build =======================

bash ./buildscripts/ci/tools/make_build_mode_env.sh -m devel
bash ./buildscripts/ci/tools/make_build_number.sh
MUSE_APP_BUILD_MODE=$(cat ./$ARTIFACTS_DIR/env/app_build_mode.env)
BUILD_NUMBER=$(cat ./$ARTIFACTS_DIR/env/build_number.env)
MUSESCORE_REVISION=$(git rev-parse --short=7 HEAD)

cmake --fresh --preset ci-vtest \
    -DMUSE_APP_BUILD_MODE="$MUSE_APP_BUILD_MODE" \
    -DCMAKE_BUILD_NUMBER="$BUILD_NUMBER" \
    -DMUSESCORE_REVISION="$MUSESCORE_REVISION"
cmake --build $BUILD_DIR
cmake --install $BUILD_DIR

bash ./buildscripts/ci/linux/tools/prepare_appdir.sh $BUILD_DIR 4portable

bash ./buildscripts/ci/tools/make_release_channel_env.sh -c $MUSE_APP_BUILD_MODE
bash ./buildscripts/ci/tools/make_version_env.sh $BUILD_NUMBER
bash ./buildscripts/ci/tools/make_revision_env.sh $MUSESCORE_REVISION
bash ./buildscripts/ci/tools/make_branch_env.sh

# =========== Pack ==========================

INSTALL_DIR="$(cat $BUILD_DIR/PREFIX.txt)" # MuseScore was installed here
APP_IMAGE_NAME=MuseScore-Studio-vtest

# Make AppImage
bash ./buildscripts/ci/linux/tools/make_appimage.sh "${INSTALL_DIR}" "${APP_IMAGE_NAME}.AppImage"
mv "${INSTALL_DIR}/../${APP_IMAGE_NAME}.AppImage" "${ARTIFACTS_DIR}/"
