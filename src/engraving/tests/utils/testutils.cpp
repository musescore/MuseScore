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
#include "testutils.h"

#include <algorithm>

#include "gtest/gtest.h"

#include "engraving/dom/excerpt.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"

using namespace mu::engraving;

Score* TestUtils::createPart(MasterScore* masterScore, size_t partNumber)
{
    std::vector<Part*> parts;
    parts.push_back(masterScore->parts().at(partNumber));
    Score* nscore = masterScore->createScore();
    if (!nscore) {
        ADD_FAILURE() << "nscore is null";
        return nullptr;
    }

    Excerpt* ex = new Excerpt(masterScore);
    ex->setExcerptScore(nscore);
    ex->setParts(parts);
    ex->setName(parts.front()->partName());
    Excerpt::createExcerpt(ex);

    //! NOTE: Takes the place of the part's uninitialised excerpt, as opening the part does in the app
    std::vector<Excerpt*>& excerpts = masterScore->excerpts();
    auto uninit = std::find_if(excerpts.begin(), excerpts.end(), [&parts](const Excerpt* e) {
        return !e->excerptScore() && e->parts() == parts;
    });
    if (uninit != excerpts.end()) {
        delete *uninit;
        *uninit = ex;
    } else {
        excerpts.push_back(ex);
    }
    masterScore->setExcerptsChanged(true);

    return nscore;
}

Score* TestUtils::createEmptyPart(MasterScore* masterScore)
{
    Score* nscore = masterScore->createScore();
    if (!nscore) {
        ADD_FAILURE() << "nscore is null";
        return nullptr;
    }

    Excerpt* ex = new Excerpt(masterScore);
    ex->setExcerptScore(nscore);

    Excerpt::createExcerpt(ex);

    masterScore->excerpts().push_back(ex);
    masterScore->setExcerptsChanged(true);

    return nscore;
}

void TestUtils::createParts(MasterScore* masterScore, size_t numberOfParts)
{
    EXPECT_TRUE(numberOfParts > 0);

    for (size_t part = 0; part < numberOfParts; part++) {
        createPart(masterScore, part);
    }
}
