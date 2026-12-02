/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "searchcommandsparser.h"

using namespace mu::notation;

static const muse::String REHEARSAL_MARK_CODE(u"r");
static const muse::String PAGE_CODE(u"p");

SearchCommandsParser::SearchData SearchCommandsParser::parse(const muse::String& searchCommand)
{
    SearchData data;
    if (searchCommand.isEmpty()) {
        return data;
    }

    data = parseMeasureCommand(searchCommand);
    if (data.isValid()) {
        return data;
    }

    data = parsePageCommand(searchCommand);
    if (data.isValid()) {
        return data;
    }

    data = parseRehearsalMarkCommand(searchCommand);
    return data;
}

SearchCommandsParser::SearchData SearchCommandsParser::parseMeasureCommand(const muse::String& searchCommand)
{
    muse::StringList parts = searchCommand.split(muse::Char(u'-'), muse::SkipEmptyParts);

    if (parts.size() == 2) {
        bool ok1, ok2 = false;
        size_t startMeasure = parts[0].trimmed().toUInt(&ok1);
        size_t endMeasure = parts[1].trimmed().toUInt(&ok2);

        if (ok1 && ok2 && (startMeasure <= endMeasure)) {
            return SearchData::makeMeasureRange(startMeasure, endMeasure);
        }
        return SearchData{};
    } else {
        bool ok = false;
        size_t measureIndex = searchCommand.trimmed().toUInt(&ok);

        if (ok) {
            return SearchData::makeMeasure(measureIndex);
        }
    }

    return SearchData{};
}

SearchCommandsParser::SearchData SearchCommandsParser::parsePageCommand(const muse::String& searchCommand)
{
    muse::String qsearchCommand = searchCommand.toLower();

    if (!qsearchCommand.startsWith(PAGE_CODE) || qsearchCommand.size() <= PAGE_CODE.size()) {
        return SearchData{};
    }

    if (!qsearchCommand.at(PAGE_CODE.size()).isDigit()) {
        return SearchData{};
    }

    bool ok = false;
    size_t pageIndex = qsearchCommand.mid(PAGE_CODE.size()).trimmed().toUInt(&ok);

    if (ok) {
        return SearchData::makePage(pageIndex);
    }

    return SearchData{};
}

SearchCommandsParser::SearchData SearchCommandsParser::parseRehearsalMarkCommand(const muse::String& searchCommand)
{
    muse::String qsearchCommand = searchCommand.toLower();

    if (qsearchCommand.startsWith(REHEARSAL_MARK_CODE) && qsearchCommand.size() > REHEARSAL_MARK_CODE.size()) {
        return SearchData::makeRehearsalMark(qsearchCommand.mid(REHEARSAL_MARK_CODE.size()));
    }

    return SearchData::makeRehearsalMark(qsearchCommand);
}
