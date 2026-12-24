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
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

# Prints the MUSE_APP_BUILD_MODE CMake option value for a build mode of the workflows

case "$1" in
"devel"|"nightly") echo dev;;
"testing")         echo testing;;
"stable")          echo release;;
*) echo "error: Not valid build mode: '$1', allowed: 'devel', 'nightly', 'testing', 'stable'" >&2; exit 1;;
esac
