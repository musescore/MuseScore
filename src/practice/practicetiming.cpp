/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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
#include "practicetiming.h"

#include <cmath>

#include "engraving/dom/score.h"
#include "engraving/types/constants.h"

namespace mu::practice {
double practiceCountInDurationSeconds(const mu::engraving::TimeSigFrac& meter,
                                      const mu::engraving::BeatsPerSecond& tempo,
                                      int bars)
{
    if (bars <= 0 || meter.denominator() <= 0 || !std::isfinite(tempo.val) || tempo.val <= 0.0) {
        return 0.0;
    }

    const double beatsPerBar = meter.numerator() * 4.0 / meter.denominator();
    return bars * beatsPerBar / tempo.val;
}

double practiceCountInDurationSeconds(const mu::engraving::Score* score, int tick, int bars)
{
    if (!score || bars <= 0) {
        return 0.0;
    }

    const mu::engraving::TimeSigFrac meter = score->sigmap()->timesig(tick).nominal();
    const mu::engraving::BeatsPerSecond tempo = score->multipliedTempo(mu::engraving::Fraction::fromTicks(tick));
    return practiceCountInDurationSeconds(meter, tempo, bars);
}

double practiceCountInBeatDurationSeconds(const mu::engraving::Score* score, int tick)
{
    if (!score) {
        return 0.0;
    }

    const auto& meter = score->sigmap()->timesig(tick).nominal();
    const auto tempo = score->multipliedTempo(mu::engraving::Fraction::fromTicks(tick));
    if (!std::isfinite(tempo.val) || tempo.val <= 0.0) {
        return 0.0;
    }

    const int beatTicks = meter.isBeatedCompound(tempo.val) ? meter.beatTicks() : meter.dUnitTicks();
    return beatTicks / static_cast<double>(mu::engraving::Constants::DIVISION) / tempo.val;
}
}
