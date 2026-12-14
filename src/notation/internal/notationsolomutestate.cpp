/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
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
#include "serialization/json.h"

#include "engraving/infrastructure/mscreader.h"

#include "notationsolomutestate.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::notation;

Ret NotationSoloMuteState::read(const engraving::MscReader& reader, const muse::io::path_t& pathPrefix)
{
    const ByteArray json = reader.readAudioSettingsJsonFile(pathPrefix);

    if (json.empty()) {
        return make_ret(Ret::Code::UnknownError);
    }

    const JsonObject rootObj = JsonDocument::fromJson(json).rootObject();

    const JsonValue tracksValue = rootObj.value("tracks");
    const JsonArray tracksArray = tracksValue.isArray() ? tracksValue.toArray() : JsonArray();
    for (size_t i = 0; i < tracksArray.size(); ++i) {
        const JsonObject trackObject = tracksArray.at(i).toObject();

        const InstrumentTrackId id = {
            ID(trackObject.value("partId").toStdString()),
            trackObject.value("instrumentId").toString()
        };

        const JsonObject soloMuteObj = trackObject.value("soloMuteState").toObject();
        SoloMuteState soloMuteState;
        soloMuteState.mute = soloMuteObj.value("mute").toBool();
        soloMuteState.solo = soloMuteObj.value("solo").toBool();

        m_trackSoloMuteStatesMap.emplace(id, std::move(soloMuteState));
    }

    return make_ret(Ret::Code::Ok);
}

Ret NotationSoloMuteState::write(io::IODevice* out)
{
    JsonObject rootObj;
    JsonArray tracksArray;

    for (const auto& pair : m_trackSoloMuteStatesMap) {
        JsonObject currentTrack;
        currentTrack["instrumentId"] = pair.first.instrumentId;
        currentTrack["partId"] = pair.first.partId.toStdString();

        JsonObject soloMuteStateObject;
        soloMuteStateObject["mute"] = pair.second.mute;
        soloMuteStateObject["solo"] = pair.second.solo;

        currentTrack["soloMuteState"] = soloMuteStateObject;
        tracksArray.append(currentTrack);
    }

    rootObj["tracks"] = tracksArray;

    out->write(JsonDocument(rootObj).toJson());

    return make_ret(Ret::Code::Ok);
}

bool NotationSoloMuteState::trackSoloMuteStateExists(const engraving::InstrumentTrackId& partId) const
{
    auto search = m_trackSoloMuteStatesMap.find(partId);
    return search != m_trackSoloMuteStatesMap.end();
}

const INotationSoloMuteState::SoloMuteState& NotationSoloMuteState::trackSoloMuteState(const InstrumentTrackId& partId) const
{
    auto search = m_trackSoloMuteStatesMap.find(partId);

    if (search == m_trackSoloMuteStatesMap.end()) {
        static const SoloMuteState dummySoloMuteState;
        return dummySoloMuteState;
    }

    return search->second;
}

void NotationSoloMuteState::setTrackSoloMuteState(const InstrumentTrackId& partId, const SoloMuteState& state)
{
    auto it = m_trackSoloMuteStatesMap.find(partId);
    if (it != m_trackSoloMuteStatesMap.end() && it->second == state) {
        return;
    }

    m_trackSoloMuteStatesMap.insert_or_assign(partId, state);
    m_trackSoloMuteStateChanged.send(partId, state);
}

void NotationSoloMuteState::removeTrackSoloMuteState(const engraving::InstrumentTrackId& trackId)
{
    auto soloMuteSearch = m_trackSoloMuteStatesMap.find(trackId);
    if (soloMuteSearch != m_trackSoloMuteStatesMap.end()) {
        m_trackSoloMuteStatesMap.erase(soloMuteSearch);
    }
}

muse::async::Channel<InstrumentTrackId, INotationSoloMuteState::SoloMuteState> NotationSoloMuteState::trackSoloMuteStateChanged() const
{
    return m_trackSoloMuteStateChanged;
}
