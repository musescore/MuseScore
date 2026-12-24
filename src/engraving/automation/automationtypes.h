/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "global/containers.h"
#include "global/types/id.h"
#include "global/types/number.h"
#include "global/types/sharedmap.h"

#include "mpe/automationpoint.h"

#include "engraving/infrastructure/eid.h"
#include "engraving/types/types.h"

#include <algorithm>
#include <optional>
#include <set>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

namespace mu::engraving {
struct AutomationPoint {
    using Ease = muse::mpe::AutomationPoint::Ease;
    using ArrivalFromPrevious = muse::mpe::AutomationPoint::ArrivalFromPrevious;
    using ExplicitArrival = muse::mpe::AutomationPoint::ExplicitArrival;
    using InValue = muse::mpe::AutomationPoint::InValue;

    muse::mpe::AutomationPoint value;
    std::optional<EID> itemId; // valid if it was created from an engraving item (e.g., Dynamic)
    bool generated = false; // true if the point was generated automatically and hasn't been edited by the user

    bool operator==(const AutomationPoint& p) const
    {
        return value == p.value && itemId == p.itemId && generated == p.generated;
    }
};

using utick_t = int;
using AutomationCurve = muse::SharedMap<utick_t, AutomationPoint>;

inline std::optional<AutomationPoint::Ease> ease(const AutomationPoint& point) noexcept
{
    return muse::mpe::ease(point.value);
}

inline muse::real_t resolveInValue(const AutomationCurve& curve, AutomationCurve::const_iterator it)
{
    const std::optional<muse::real_t> prevOutValue = it == curve.begin()
                                                     ? std::nullopt : std::optional(std::prev(it)->second.value.outValue);
    return muse::mpe::resolveInValue(it->second.value, prevOutValue);
}

//! NOTE: nullopt if there's no point at or before tick
inline std::optional<muse::real_t> evaluateCurveAt(const AutomationCurve& curve, utick_t tick)
{
    const AutomationCurve::const_iterator it = muse::findLessOrEqual(curve, tick);
    if (it == curve.cend()) {
        return std::nullopt;
    }

    const AutomationCurve::const_iterator next = std::next(it);
    if (next == curve.cend()) {
        return it->second.value.outValue;
    }

    const muse::real_t t = static_cast<muse::real_t>(tick - it->first) / static_cast<muse::real_t>(next->first - it->first);
    return muse::mpe::evaluateAt(next->second.value, it->second.value.outValue, t);
}

enum class AutomationType : unsigned char {
    Unknown = 0,
    Dynamics,
    Tempo,
    Volume,
    Pan,
};

struct AutomationCurveKey {
    //! NOTE: applies to a whole instrument (e.g. Volume, Pan)
    struct Instrument {
        InstrumentTrackId trackId;

        bool isValid() const { return trackId.isValid(); }
        bool operator==(const Instrument& o) const { return trackId == o.trackId; }
        bool operator<(const Instrument& o) const { return trackId < o.trackId; }
    };

    //! NOTE: applies to a specific staff (and optionally voice) (e.g. Dynamics)
    struct StaffVoice {
        muse::ID staffId;
        std::optional<size_t> voiceIdx;

        bool isValid() const { return staffId.isValid(); }
        bool operator==(const StaffVoice& o) const { return staffId == o.staffId && voiceIdx == o.voiceIdx; }
        bool operator<(const StaffVoice& o) const { return std::tie(staffId, voiceIdx) < std::tie(o.staffId, o.voiceIdx); }
    };

    //! NOTE: std::monostate scope means the key applies to the whole score (e.g. Tempo)
    using Scope = std::variant<std::monostate, Instrument, StaffVoice>;

    AutomationType type = AutomationType::Unknown;
    Scope scope;

    static AutomationCurveKey global(AutomationType type)
    {
        AutomationCurveKey key;
        key.type = type;
        return key;
    }

    static AutomationCurveKey instrument(AutomationType type, const InstrumentTrackId& trackId)
    {
        AutomationCurveKey key;
        key.type = type;
        key.scope = Instrument { trackId };
        return key;
    }

    static AutomationCurveKey staff(AutomationType type, const muse::ID& staffId, std::optional<size_t> voiceIdx = std::nullopt)
    {
        AutomationCurveKey key;
        key.type = type;
        key.scope = StaffVoice { staffId, voiceIdx };
        return key;
    }

    bool isValid() const
    {
        if (type == AutomationType::Unknown) {
            return false;
        }

        return std::visit([](const auto& s) {
            using T = std::decay_t<decltype(s)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                return true;
            } else {
                return s.isValid();
            }
        }, scope);
    }

    bool isGlobal() const
    {
        return std::holds_alternative<std::monostate>(scope);
    }

    std::optional<InstrumentTrackId> trackId() const
    {
        const Instrument* instrument = std::get_if<Instrument>(&scope);
        return instrument ? std::optional(instrument->trackId) : std::nullopt;
    }

    std::optional<muse::ID> staffId() const
    {
        const StaffVoice* staffVoice = std::get_if<StaffVoice>(&scope);
        return staffVoice ? std::optional(staffVoice->staffId) : std::nullopt;
    }

    std::optional<size_t> voiceIdx() const
    {
        const StaffVoice* staffVoice = std::get_if<StaffVoice>(&scope);
        return staffVoice ? staffVoice->voiceIdx : std::nullopt;
    }

    //! NOTE: same staff, but the shared (voice-independent) curve
    AutomationCurveKey withoutVoice() const
    {
        AutomationCurveKey copy = *this;
        if (StaffVoice* staffVoice = std::get_if<StaffVoice>(&copy.scope)) {
            staffVoice->voiceIdx = std::nullopt;
        }
        return copy;
    }

    bool operator==(const AutomationCurveKey& k) const
    {
        return type == k.type && scope == k.scope;
    }

    bool operator<(const AutomationCurveKey& k) const
    {
        return std::tie(type, scope) < std::tie(k.type, k.scope);
    }
};

using AutomationCurveMap = muse::SharedMap<AutomationCurveKey, AutomationCurve>;

//! NOTE: Indexed by staff - the automation curve shown on each staff, or an invalid key if there isn't one
using AutomationCurveKeyList = std::vector<AutomationCurveKey>;

inline const AutomationCurveKey TEMPO_KEY = AutomationCurveKey::global(AutomationType::Tempo);

//! NOTE: A "both" point has equal resolved in and out values
struct AutomationPointKey {
    AutomationCurveKey curveKey;
    utick_t tick = 0;
    bool inValue = false;

    bool operator==(const AutomationPointKey& r) const
    {
        return curveKey == r.curveKey && tick == r.tick && inValue == r.inValue;
    }
};

struct AutomationPointEdit {
    //! NOTE: write point at tick
    struct SetPoint {
        AutomationPoint point;
    };
    //! NOTE: write point at tick, removing whatever point currently sits at from
    struct MovePoint {
        AutomationPoint point;
        utick_t from = 0;
    };
    //! NOTE: erase whatever point currently sits at tick
    struct ErasePoint {};

    utick_t tick = 0; // destination tick for SetPoint/MovePoint, or the tick to erase for ErasePoint
    std::variant<SetPoint, MovePoint, ErasePoint> change;
};

using AutomationPointEdits = std::vector<AutomationPointEdit>;

inline bool isBothPoint(const AutomationCurve& curve, utick_t tick)
{
    const auto it = curve.find(tick);
    if (it == curve.end()) {
        return false;
    }
    return resolveInValue(curve, it) == it->second.value.outValue;
}

//! NOTE: inValue selects resolved in vs out value at tick
inline std::optional<muse::real_t> pointInOutValue(const AutomationCurve& curve, utick_t tick, bool inValue)
{
    const auto it = curve.find(tick);
    if (it == curve.end()) {
        return std::nullopt;
    }
    return inValue ? resolveInValue(curve, it) : it->second.value.outValue;
}

//! NOTE: Setting a "both" point sets both its in and out values
inline AutomationPoint withValue(const AutomationPoint& point, bool both, bool inValue, muse::real_t value)
{
    AutomationPoint editedPoint = point;
    const AutomationPoint::Ease preservedEase = ease(editedPoint).value_or(AutomationPoint::Ease::none());

    if (both) {
        editedPoint.value.outValue = value;
        editedPoint.value.inValue = AutomationPoint::ExplicitArrival { value, preservedEase };
    } else if (inValue) {
        // An explicit arrival value no longer follows whatever precedes it
        editedPoint.value.inValue = AutomationPoint::ExplicitArrival { value, preservedEase };
    } else {
        editedPoint.value.outValue = value;
    }
    editedPoint.generated = false;

    return editedPoint;
}

//! NOTE: Applies ref's in/out value at newTick, moving the point when needed. Moving the in or out value of a point that
//! isn't a "both" point to another tick leaves a "both" point at the old tick and a new "both" point at newTick
inline AutomationPointEdits pointEdits(const AutomationCurve& curve, const AutomationPointKey& ref, utick_t newTick, muse::real_t newValue)
{
    const auto it = curve.find(ref.tick);
    if (it == curve.end()) {
        return {};
    }

    const AutomationPoint& existingPoint = it->second;
    const bool isBoth = isBothPoint(curve, ref.tick);

    if (newTick == ref.tick || isBoth) {
        return {
            { newTick, AutomationPointEdit::MovePoint { withValue(existingPoint, isBoth, ref.inValue, newValue), ref.tick } }
        };
    }

    // The old tick becomes a "both" point, so its in value is frozen to its out value (it no longer follows the out value
    // if it's edited again later)
    const AutomationPoint::Ease originalEase = ease(existingPoint).value_or(AutomationPoint::Ease::none());

    AutomationPoint updatedOldPoint = existingPoint;
    if (!ref.inValue) {
        updatedOldPoint.value.outValue = resolveInValue(curve, it);
    }
    updatedOldPoint.value.inValue = AutomationPoint::ExplicitArrival { updatedOldPoint.value.outValue, originalEase };
    updatedOldPoint.generated = false;

    AutomationPoint newPoint;
    newPoint.value.outValue = newValue;
    newPoint.value.inValue = AutomationPoint::ExplicitArrival { newPoint.value.outValue, originalEase };
    newPoint.itemId = existingPoint.itemId;

    return {
        { ref.tick, AutomationPointEdit::SetPoint { updatedOldPoint } },
        { newTick, AutomationPointEdit::SetPoint { newPoint } }
    };
}

struct AutomationChanges {
    bool isFullReset = false;
    std::set<AutomationCurveKey> affectedKeys;
    utick_t tickFrom = -1;
    utick_t tickTo = -1;

    bool isEmpty() const
    {
        return !isFullReset && affectedKeys.empty();
    }

    void extend(utick_t from, utick_t to)
    {
        tickFrom = (tickFrom < 0) ? from : std::min(tickFrom, from);
        tickTo = std::max(tickTo, to);
    }

    void extend(const AutomationCurveKey& key, utick_t from, utick_t to)
    {
        affectedKeys.insert(key);
        extend(from, to);
    }

    void clear()
    {
        *this = {};
    }
};
}
