/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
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

#include <string>

#include "types/string.h"
#include "types/uri.h"

namespace mu::musesounds {
enum class MuseHubPage {
    MuseSounds,
    FreeMuseSounds,
    MuseSoundsCore,
    MuseSoundsPro,
    Plugins,
    SoundLibrary,
    MuseSamplerUpdate,
};

struct MuseHubUrls {
    std::string museHubUri;
    std::string webUrl;
};

struct SoundLibraryInfo {
    muse::String id;
    muse::String code;
    muse::String title = {};
    muse::String subtitle = {};
    muse::UriQuery thumbnail = {};

    bool operator==(const SoundLibraryInfo& o) const
    {
        return id == o.id
               && code == o.code
               && title == o.title
               && subtitle == o.subtitle
               && thumbnail == o.thumbnail;
    }
};
using SoundLibraryInfoList = std::vector<SoundLibraryInfo>;

struct SoundCatalogInfo {
    muse::String title;
    SoundLibraryInfoList soundLibraries;

    bool operator==(const SoundCatalogInfo& o) const
    {
        return title == o.title && soundLibraries == o.soundLibraries;
    }
};
using SoundCatalogInfoList = std::vector<SoundCatalogInfo>;
}
