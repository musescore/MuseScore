#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

# Completes an installed portable build, so that make_appimage.sh can turn it into an AppImage

trap 'echo Prepare AppDir failed; exit 1' ERR

BUILD_DIR="$1"      # the install dir is read from its PREFIX.txt
INSTALL_SUFFIX="$2" # MUSE_APP_INSTALL_SUFFIX of the build, e.g. "4portable" or "4portablenightly"

if [ -z "$BUILD_DIR" ]; then echo "error: not set BUILD_DIR"; exit 1; fi
if [ -z "$INSTALL_SUFFIX" ]; then echo "error: not set INSTALL_SUFFIX"; exit 1; fi

BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"
cd "$(cat "$BUILD_DIR/PREFIX.txt")"

ln -sf . usr # we installed into the root of our AppImage but some tools expect a "usr" subdirectory

mscore="mscore${INSTALL_SUFFIX}"
desktop="org.musescore.MuseScore${INSTALL_SUFFIX}.desktop"
icon="${mscore}.png"
manifest="install_manifest.txt"

cp "share/applications/${desktop}" "${desktop}"
cp "share/icons/hicolor/128x128/apps/${icon}" "${icon}"
sed <"$BUILD_DIR/${manifest}" >"${manifest}" -rn 's/.*(share\/)(applications|icons|man|metainfo|mime)(.*)/\1\2\3/p'
