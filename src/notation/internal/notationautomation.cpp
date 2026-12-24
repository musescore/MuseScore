/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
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

#include "notationautomation.h"

#include "engraving/automation/automationregion.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/navigation.h"
#include "engraving/editing/transaction/transaction.h"

#include "project/inotationproject.h"
#include "project/iprojectaudiosettings.h"

#include "audio/common/audiotypes.h"

#include "../inotation.h"
#include "../inotationelements.h"
#include "../utilities/notationautomationdisplaymapping.h"

#include "translation.h"
#include "log.h"

using namespace mu::notation;
using namespace mu::engraving;

constexpr static int NUDGE_MORE_UNITS = 10;
constexpr static double NUDGE_POSITION_SPATIUMS = 0.1;
constexpr static double NUDGE_POSITION_MORE_SPATIUMS = 1.0;

static AutomationCurveKey curveKeyForLane(AutomationLane lane, const Staff* staff)
{
    const AutomationType type = automationTypeOf(lane);

    switch (lane) {
    case AutomationLane::Dynamics:
        return AutomationCurveKey::staff(type, staff->id());
    case AutomationLane::Tempo:
    case AutomationLane::MasterVolume:
    case AutomationLane::MasterPan:
        return AutomationCurveKey::global(type);
    case AutomationLane::Volume:
    case AutomationLane::Pan: {
        const Part* part = staff->part();
        const InstrumentTrackId trackId { part->id(), part->instrumentId() };
        return AutomationCurveKey::instrument(type, trackId);
    }
    }

    return AutomationCurveKey();
}

//! NOTE: A point's in value comes before its out value
static bool isEarlierPoint(const AutomationPointKey& a, const AutomationPointKey& b)
{
    if (a.tick != b.tick) {
        return a.tick < b.tick;
    }

    return a.inValue && !b.inValue;
}

//! NOTE: Points generated from the score, or tied to one of its items, can't be moved or deleted
static bool isRestrictedPoint(const mu::engraving::AutomationPoint& point)
{
    return point.generated || point.itemId.has_value();
}

//! NOTE: An edit can turn a point into a "both" point, in which case the point is addressed by its out value
static std::vector<AutomationPointKey> canonicalPoints(const AutomationData& data, const std::vector<AutomationPointKey>& points)
{
    std::vector<AutomationPointKey> result;
    for (AutomationPointKey ref : points) {
        if (isBothPoint(data.curve(ref.curveKey), ref.tick)) {
            ref.inValue = false;
        }
        if (!muse::contains(result, ref)) {
            result.push_back(ref);
        }
    }

    return result;
}

//! NOTE: The first tick at least one step (of the given distance) along from tick, within the region tick is in
static std::optional<utick_t> nudgedTick(const Staff* staff, utick_t tick, bool towardsEnd, double distanceInSpatiums)
{
    const std::optional<AutomationRegion> region = AutomationRegion::regionAt(staff->score(), tick);
    const std::optional<std::pair<double, double> > xRange = region ? region->pointXRange() : std::nullopt;
    const std::optional<double> x = region ? region->xAtTick(tick) : std::nullopt;
    const double regionWidth = region ? region->canvasRect(staff->idx()).width() : 0.0;
    if (!xRange || !x || regionWidth <= 0.0) {
        return std::nullopt;
    }

    const double deltaX = (towardsEnd ? 1.0 : -1.0) * distanceInSpatiums * staff->spatium(Fraction::fromTicks(tick)) / regionWidth;
    double newX = *x;
    while (towardsEnd ? newX < xRange->second : newX > xRange->first) {
        newX = std::clamp(newX + deltaX, xRange->first, xRange->second);

        const std::optional<utick_t> newTick = region->tickAtX(newX);
        if (newTick && (towardsEnd ? *newTick > tick : *newTick < tick)) {
            return newTick;
        }
    }

    return std::nullopt;
}

NotationAutomation::NotationAutomation(project::INotationProject* project, INotationUndoStackPtr undoStack,
                                       const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx), m_project(project), m_undoStack(std::move(undoStack))
{
    if (configuration()) {
        configuration()->currentAutomationLaneChanged().onNotify(this, [this]() {
            setSelectedPoints({});
        });
    }
}

bool NotationAutomation::isAutomationModeEnabled() const
{
    return m_isAutomationModeEnabled;
}

void NotationAutomation::setAutomationModeEnabled(bool enabled)
{
    if (m_isAutomationModeEnabled == enabled) {
        return;
    }
    m_isAutomationModeEnabled = enabled;

    if (!enabled) {
        setSelectedPoints({});
    }

    m_automationModeEnabledChanged.notify();
}

muse::async::Notification NotationAutomation::automationModeEnabledChanged() const
{
    return m_automationModeEnabledChanged;
}

AutomationDataConstPtr NotationAutomation::automationData() const
{
    return m_masterScore ? m_masterScore->automationData() : nullptr;
}

void NotationAutomation::editPoints(const AutomationCurveKey& key, AutomationPointEdits& edits)
{
    IF_ASSERT_FAILED(m_masterScore && m_undoStack) {
        return;
    }

    m_undoStack->transaction(muse::TranslatableString("undoableAction", "Edit automation points"),
                             [&](engraving::Transaction&) {
        m_masterScore->editAutomationPoints(key, edits);
    });
}

AutomationCurveKeyList NotationAutomation::staffCurveKeys(const Score* score) const
{
    AutomationCurveKeyList keys;
    if (!score || !configuration()) {
        return keys;
    }

    const AutomationLane lane = configuration()->currentAutomationLane();

    staff_idx_t firstShownStaffIdx = muse::nidx;
    for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
        if (score->staff(staffIdx)->show()) {
            firstShownStaffIdx = staffIdx;
            break;
        }
    }

    keys.reserve(score->nstaves());
    for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
        const Staff* staff = score->staff(staffIdx);
        AutomationCurveKey key = staff->isPrimaryStaff() ? curveKeyForLane(lane, staff) : AutomationCurveKey();

        // Score-scoped automation is only shown on the score's first staff, and instrument-scoped automation on the
        // instrument's first staff
        const bool isShownOnStaff = key.isGlobal() ? staffIdx == firstShownStaffIdx : !key.trackId().has_value() || staff->isTop();
        if (!isShownOnStaff) {
            key = AutomationCurveKey();
        }

        keys.push_back(key);
    }

    return keys;
}

std::vector<AutomationPointKey> NotationAutomation::selectedPoints() const
{
    return m_selectedPoints;
}

void NotationAutomation::setSelectedPoints(const std::vector<AutomationPointKey>& points)
{
    if (m_selectedPoints == points) {
        return;
    }

    m_selectedPoints = points;
    m_selectedPointsChanged.notify();
}

muse::async::Notification NotationAutomation::selectedPointsChanged() const
{
    return m_selectedPointsChanged;
}

muse::async::Notification NotationAutomation::resetEditStateRequested() const
{
    return m_resetEditStateRequested;
}

muse::Ret NotationAutomation::navigate(MoveDirection direction, bool toTopBottom)
{
    if (!m_isAutomationModeEnabled) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    const Score* score = currentScore();
    IF_ASSERT_FAILED(score) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    const std::vector<AutomationPointKey> selection = m_selectedPoints;
    const AutomationCurveKeyList keys = staffCurveKeys(score);

    std::optional<AutomationPointKey> target;
    if (selection.empty()) {
        target = Navigation::firstAutomationPoint(score, keys);
    } else {
        switch (direction) {
        case MoveDirection::Right:
            target = Navigation::nextAutomationPoint(score, keys, *std::max_element(selection.begin(), selection.end(), isEarlierPoint));
            break;
        case MoveDirection::Left:
            target = Navigation::prevAutomationPoint(score, keys, *std::min_element(selection.begin(), selection.end(), isEarlierPoint));
            break;
        case MoveDirection::Up:
            target = Navigation::automationPointAbove(score, keys, selection, toTopBottom);
            break;
        case MoveDirection::Down:
            target = Navigation::automationPointBelow(score, keys, selection, toTopBottom);
            break;
        case MoveDirection::Undefined:
            break;
        }
    }

    if (target) {
        setSelectedPoints({ *target });
    }

    notifyActionFinished(Action::Navigate, target ? Status::Done : Status::NoTarget, direction, selection);
    return muse::make_ok();
}

muse::Ret NotationAutomation::nudge(MoveDirection direction, bool more)
{
    if (!m_isAutomationModeEnabled) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    if (direction == MoveDirection::Up || direction == MoveDirection::Down) {
        nudgeValue(direction, more);
    } else {
        nudgePosition(direction, more);
    }

    return muse::make_ok();
}

void NotationAutomation::nudgeValue(MoveDirection direction, bool more)
{
    const std::vector<AutomationPointKey> selection = m_selectedPoints;
    if (selection.empty()) {
        notifyActionFinished(Action::NudgeValue, Status::NoSelection, direction, selection);
        return;
    }

    const Score* score = currentScore();
    const AutomationDataConstPtr data = automationData();
    IF_ASSERT_FAILED(score && data) {
        return;
    }

    //! NOTE: Only the points on the curve of the first selected point are nudged
    const AutomationCurveKey key = selection.front().curveKey;
    const AutomationCurve& curve = data->curve(key);
    const int units = (direction == MoveDirection::Up ? 1 : -1) * (more ? NUDGE_MORE_UNITS : 1);

    //! NOTE: The in and out values of a point can both be selected, in which case both changes go into one point
    std::map<utick_t, mu::engraving::AutomationPoint> editedPoints;
    for (const AutomationPointKey& ref : selection) {
        const auto it = ref.curveKey == key ? curve.find(ref.tick) : curve.end();
        if (it == curve.end()) {
            continue;
        }

        const std::optional<muse::real_t> value = pointInOutValue(curve, ref.tick, ref.inValue);
        if (!value) {
            continue;
        }

        const bool isMuseSampler = isMuseSamplerDynamics(score, key, ref.tick);
        const muse::real_t newValue = NotationAutomationDisplayMapping::nudged(key.type, isMuseSampler, *value, units);
        if (newValue == *value) {
            continue;
        }

        const auto editedIt = editedPoints.find(ref.tick);
        const mu::engraving::AutomationPoint& basePoint = editedIt != editedPoints.end() ? editedIt->second : it->second;
        editedPoints[ref.tick] = withValue(basePoint, isBothPoint(curve, ref.tick), ref.inValue, newValue);
    }

    if (!editedPoints.empty()) {
        AutomationPointEdits edits;
        for (const auto& [tick, point] : editedPoints) {
            edits.push_back({ tick, AutomationPointEdit::MovePoint { point, tick } });
        }

        editPoints(key, edits);

        if (const AutomationDataConstPtr editedData = automationData()) {
            setSelectedPoints(canonicalPoints(*editedData, selection));
        }
    }

    notifyActionFinished(Action::NudgeValue, Status::Done, direction, selection);
}

void NotationAutomation::nudgePosition(MoveDirection direction, bool more)
{
    const std::vector<AutomationPointKey> selection = m_selectedPoints;
    if (selection.empty()) {
        notifyActionFinished(Action::NudgePosition, Status::NoSelection, direction, selection);
        return;
    }

    const Score* score = currentScore();
    const AutomationDataConstPtr data = automationData();
    IF_ASSERT_FAILED(score && data) {
        return;
    }

    //! NOTE: Only the points on the curve of the first selected point are moved
    const AutomationCurveKey key = selection.front().curveKey;
    const Staff* staff = score->staff(muse::indexOf(staffCurveKeys(score), key));
    const AutomationCurve& curve = data->curve(key);
    const bool towardsEnd = direction == MoveDirection::Right;
    const double distanceInSpatiums = more ? NUDGE_POSITION_MORE_SPATIUMS : NUDGE_POSITION_SPATIUMS;

    //! NOTE: Moving the points furthest along the direction of travel first keeps them from landing on each other
    std::vector<AutomationPointKey> points;
    std::copy_if(selection.begin(), selection.end(), std::back_inserter(points), [&key](const AutomationPointKey& ref) {
        return ref.curveKey == key;
    });
    std::sort(points.begin(), points.end(), isEarlierPoint);
    if (towardsEnd) {
        std::reverse(points.begin(), points.end());
    }

    AutomationPointEdits edits;
    std::vector<AutomationPointKey> movedPoints;
    std::vector<AutomationPointKey> unmovedPoints;
    std::set<utick_t> handledTicks;

    for (const AutomationPointKey& ref : points) {
        const auto it = curve.find(ref.tick);
        if (it == curve.end() || !handledTicks.insert(ref.tick).second) {
            continue;
        }

        const std::optional<muse::real_t> value = pointInOutValue(curve, ref.tick, ref.inValue);
        const std::optional<utick_t> newTick = staff && value && !isRestrictedPoint(it->second)
                                               ? nudgedTick(staff, ref.tick, towardsEnd, distanceInSpatiums) : std::nullopt;
        if (!newTick) {
            unmovedPoints.push_back(ref);
            continue;
        }

        const AutomationPointEdits pointEdits = mu::engraving::pointEdits(curve, ref, *newTick, *value);
        edits.insert(edits.end(), pointEdits.begin(), pointEdits.end());
        movedPoints.push_back({ key, *newTick, false });
    }

    if (edits.empty()) {
        notifyActionFinished(Action::NudgePosition, Status::NotAllowed, direction, selection);
        return;
    }

    editPoints(key, edits);

    //! NOTE: The moved points come first, as the first selected point is the one that's described
    movedPoints.insert(movedPoints.end(), unmovedPoints.begin(), unmovedPoints.end());
    setSelectedPoints(movedPoints);
    notifyActionFinished(Action::NudgePosition, Status::Done, direction, selection);
}

muse::Ret NotationAutomation::deleteSelected(MoveDirection selectDirection)
{
    if (!m_isAutomationModeEnabled) {
        return muse::make_ret(muse::Ret::Code::NotSupported);
    }

    const std::vector<AutomationPointKey> selection = m_selectedPoints;
    if (selection.empty()) {
        notifyActionFinished(Action::Delete, Status::NoSelection, selectDirection, selection);
        return muse::make_ok();
    }

    const Score* score = currentScore();
    const AutomationDataConstPtr data = automationData();
    IF_ASSERT_FAILED(score && data) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }

    //! NOTE: Only the points on the curve of the first selected point are deleted. Deleting the in or out value of a point
    //! deletes the whole point
    const AutomationCurveKey key = selection.front().curveKey;
    const AutomationCurve& curve = data->curve(key);

    std::vector<AutomationPointKey> points;
    AutomationPointEdits edits;
    std::set<utick_t> deletedTicks;
    for (const AutomationPointKey& ref : selection) {
        if (!(ref.curveKey == key)) {
            continue;
        }
        points.push_back(ref);

        const auto it = curve.find(ref.tick);
        if (it != curve.end() && !isRestrictedPoint(it->second) && deletedTicks.insert(ref.tick).second) {
            edits.push_back({ ref.tick, AutomationPointEdit::ErasePoint {} });
        }
    }

    if (edits.empty()) {
        notifyActionFinished(Action::Delete, Status::NotAllowed, selectDirection, selection);
        return muse::make_ok();
    }

    //! NOTE: The point selected afterwards is the nearest one along the staff that isn't being deleted
    const AutomationCurveKeyList keys = staffCurveKeys(score);
    const bool forwards = selectDirection == MoveDirection::Right;
    const auto neighbourOf = [score, &keys, forwards](const AutomationPointKey& ref) {
        return forwards ? Navigation::nextAutomationPoint(score, keys, ref) : Navigation::prevAutomationPoint(score, keys, ref);
    };

    std::optional<AutomationPointKey> neighbour = neighbourOf(forwards ? *std::max_element(points.begin(), points.end(), isEarlierPoint)
                                                              : *std::min_element(points.begin(), points.end(), isEarlierPoint));
    while (neighbour && muse::contains(deletedTicks, neighbour->tick)) {
        neighbour = neighbourOf(*neighbour);
    }

    editPoints(key, edits);

    //! NOTE: Deleting a point can change whether the point after it is a "both" point
    const AutomationDataConstPtr editedData = automationData();
    if (neighbour && editedData) {
        const AutomationCurve& editedCurve = editedData->curve(neighbour->curveKey);
        const bool isInOutPoint = editedCurve.contains(neighbour->tick) && !isBothPoint(editedCurve, neighbour->tick);
        neighbour->inValue = forwards && isInOutPoint;
    }

    setSelectedPoints(neighbour ? std::vector<AutomationPointKey> { *neighbour } : std::vector<AutomationPointKey>());
    notifyActionFinished(Action::Delete, Status::Done, selectDirection, selection);
    return muse::make_ok();
}

muse::async::Channel<AutomationActionResult> NotationAutomation::actionFinished() const
{
    return m_actionFinished;
}

void NotationAutomation::setMasterScore(engraving::MasterScore* masterScore)
{
    m_masterScore = masterScore;
    setSelectedPoints({});
}

const Score* NotationAutomation::currentScore() const
{
    const INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    const Score* score = notation ? notation->elements()->msScore() : nullptr;
    return score && score->masterScore() == m_masterScore ? score : m_masterScore;
}

bool NotationAutomation::isMuseSamplerDynamics(const Score* score, const AutomationCurveKey& key, utick_t tick) const
{
    if (key.type != AutomationType::Dynamics || !score || !m_project) {
        return false;
    }

    const project::IProjectAudioSettingsPtr settings = m_project->audioSettings();
    const std::optional<muse::ID> staffId = key.staffId();
    const Staff* staff = staffId ? score->staffById(*staffId) : nullptr;
    const Part* part = staff ? staff->part() : nullptr;
    if (!settings || !part) {
        return false;
    }

    const InstrumentTrackId trackId { part->id(), part->instrumentId(Fraction::fromTicks(tick)) };
    return muse::audio::isResourceType(settings->trackInputParams(trackId).resourceMeta,
                                       muse::audio::AudioResourceType::MuseSamplerSoundPack);
}

void NotationAutomation::notifyActionFinished(Action action, Status status, MoveDirection direction,
                                              const std::vector<AutomationPointKey>& previousSelection)
{
    AutomationActionResult result;
    result.action = action;
    result.status = status;
    result.direction = direction;
    result.previousSelection = previousSelection;
    m_actionFinished.send(result);
}
