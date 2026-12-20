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
#include "mnxexporter.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "engraving/dom/barline.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/staff.h"
#include "log.h"
#include "internal/shared/mnxtypesconv.h"

using namespace mu::engraving;

namespace mu::iex::mnxio {
namespace {
// One staff of the layout and the MNX parts it draws from.
struct LayoutStaff {
    const Staff* staff{};             // the MuseScore staff it shows
    std::vector<std::string> partIds; // the parts it draws from
    int staffNum{};                   // the staff number in each of those parts
    bool repeatsPart{};               // whether earlier layout staves already show this MuseScore part
};

struct LayoutGroupSpan {
    size_t start{}; // index of the first layout staff
    size_t end{};   // index of the last layout staff
    size_t column{};
    BracketType type{ BracketType::NO_BRACKET };
};

struct LayoutGroupNode {
    LayoutGroupSpan span;
    std::vector<size_t> children;
};

struct LayoutBuildContext {
    const std::vector<LayoutStaff>* staves{};
    const std::vector<LayoutGroupNode>* nodes{};
};
} // namespace

//---------------------------------------------------------
//   containsSpan
//---------------------------------------------------------

static bool containsSpan(const LayoutGroupSpan& parent, const LayoutGroupSpan& child)
{
    return parent.start <= child.start && parent.end >= child.end;
}

//---------------------------------------------------------
//   sortChildIndices
//---------------------------------------------------------

static void sortChildIndices(std::vector<size_t>& childIdxs, const std::vector<LayoutGroupNode>& nodes)
{
    std::sort(childIdxs.begin(), childIdxs.end(), [&](size_t lhs, size_t rhs) {
        const LayoutGroupSpan& a = nodes[lhs].span;
        const LayoutGroupSpan& b = nodes[rhs].span;
        if (a.start != b.start) {
            return a.start < b.start;
        }
        if (a.end != b.end) {
            return a.end > b.end;
        }
        return a.column < b.column;
    });
}

//---------------------------------------------------------
//   calcLayoutStaves
//---------------------------------------------------------

// Each MNX part gets one set of staves. The parts of a performer with instrument changes are played one
// at a time, so they share one set, which always shows the instrument in effect.
static std::vector<LayoutStaff> calcLayoutStaves(const MnxExporter* exporter)
{
    std::vector<LayoutStaff> result;
    const Part* previousPart = nullptr;
    for (const mnx::PerformerPart& performerPart : exporter->mnxDocument().calcPerformerParts()) {
        const mnx::Part& referencePart = performerPart.referencePart();
        const Part* part = exporter->scorePartFor(referencePart.calcArrayIndex());
        IF_ASSERT_FAILED(part) {
            continue;
        }
        for (int staffNum = 1; staffNum <= referencePart.staves(); ++staffNum) {
            LayoutStaff layoutStaff;
            layoutStaff.staff = part->staff(static_cast<staff_idx_t>(staffNum - 1));
            layoutStaff.staffNum = staffNum;
            layoutStaff.repeatsPart = part == previousPart;
            for (const mnx::Part& mnxPart : performerPart.parts) {
                if (staffNum <= mnxPart.staves()) {
                    layoutStaff.partIds.push_back(mnxPart.id().value());
                }
            }
            result.push_back(std::move(layoutStaff));
        }
        previousPart = part;
    }
    return result;
}

//---------------------------------------------------------
//   startsRepeatedPart
//   whether a layout staff is where a MuseScore part is shown again for another of its instruments
//---------------------------------------------------------

static bool startsRepeatedPart(const LayoutStaff& layoutStaff)
{
    return layoutStaff.repeatsPart && layoutStaff.staffNum == 1;
}

//---------------------------------------------------------
//   buildGroupSpans
//---------------------------------------------------------

static std::vector<LayoutGroupSpan> buildGroupSpans(const std::vector<LayoutStaff>& staves)
{
    std::vector<LayoutGroupSpan> groups;
    groups.reserve(staves.size());

    for (size_t start = 0; start < staves.size(); ++start) {
        const Staff* staff = staves[start].staff;
        const staff_idx_t lastPartStaff = staff->part()->staves().back()->idx();
        for (const BracketItem* bracket : staff->score()->brackets(staff->idx())) {
            if (!bracket || bracket->bracketSpan() == 0) {
                continue;
            }
            const staff_idx_t lastStaff = staff->idx() + bracket->bracketSpan() - 1;
            // Overlapping instruments of one part each have their own layout staves, all made from the same
            // MuseScore staves. So this loop finds the same bracket once per instrument. For a piano that
            // overlaps a harpsichord, the part's brace is wanted both times: once around the piano's two
            // staves and once around the harpsichord's. A bracket that reaches into other parts is wanted
            // only the first time, and encloses the staves of both instruments.
            const bool withinPart = lastStaff <= lastPartStaff;
            if (!withinPart && staves[start].repeatsPart) {
                continue;
            }
            size_t end = start;
            bool hasBarlineGrouping = false;
            for (size_t next = start + 1; next < staves.size() && staves[next].staff->idx() <= lastStaff; ++next) {
                if (withinPart && startsRepeatedPart(staves[next])) {
                    break;
                }
                hasBarlineGrouping |= !startsRepeatedPart(staves[next]) && staves[end].staff->barLineSpan();
                end = next;
            }
            if (bracket->bracketType() == BracketType::NO_BRACKET && !hasBarlineGrouping) {
                continue;
            }
            groups.push_back({ start, end, bracket->column(), bracket->bracketType() });
        }
    }

    std::sort(groups.begin(), groups.end(), [](const LayoutGroupSpan& a, const LayoutGroupSpan& b) {
        if (a.start != b.start) {
            return a.start < b.start;
        }
        if (a.end != b.end) {
            return a.end > b.end;
        }
        return a.column < b.column;
    });

    return groups;
}

//---------------------------------------------------------
//   buildGroupNodes
//---------------------------------------------------------

static void buildGroupNodes(const std::vector<LayoutGroupSpan>& groups, std::vector<LayoutGroupNode>& nodes,
                            std::vector<size_t>& rootChildren)
{
    nodes.clear();
    rootChildren.clear();
    nodes.reserve(groups.size());

    for (const LayoutGroupSpan& group : groups) {
        const size_t nodeIdx = nodes.size();
        nodes.push_back({ group, {} });

        std::optional<size_t> parentIdx;
        for (size_t candidate = 0; candidate < nodeIdx; ++candidate) {
            const LayoutGroupSpan& parentSpan = nodes[candidate].span;
            if (!containsSpan(parentSpan, group) || parentSpan.column >= group.column) {
                continue;
            }
            if (!parentIdx) {
                parentIdx = candidate;
                continue;
            }
            const LayoutGroupSpan& bestSpan = nodes[*parentIdx].span;
            if (parentSpan.column > bestSpan.column) {
                parentIdx = candidate;
                continue;
            }
            const size_t parentSpanSize = parentSpan.end - parentSpan.start;
            const size_t bestSpanSize = bestSpan.end - bestSpan.start;
            if (parentSpan.column == bestSpan.column && parentSpanSize < bestSpanSize) {
                parentIdx = candidate;
            }
        }

        if (parentIdx) {
            nodes[*parentIdx].children.push_back(nodeIdx);
        } else {
            rootChildren.push_back(nodeIdx);
        }
    }

    for (auto& node : nodes) {
        sortChildIndices(node.children, nodes);
    }
    sortChildIndices(rootChildren, nodes);
}

//---------------------------------------------------------
//   mensurStricheSpanFrom
//---------------------------------------------------------

static int mensurStricheSpanFrom(const Staff* staff)
{
    IF_ASSERT_FAILED(staff) {
        return 0;
    }
    const int lines = staff->lines(Fraction(0, 1)) - 1;
    return lines <= 0 ? BARLINE_SPAN_1LINESTAFF_TO : 2 * lines;
}

//---------------------------------------------------------
//   isSinglePartGroup
//---------------------------------------------------------

static bool isSinglePartGroup(const LayoutBuildContext& ctx, const LayoutGroupSpan& span)
{
    const auto first = ctx.staves->begin() + span.start;
    const auto last = ctx.staves->begin() + span.end;
    return std::all_of(first, last + 1, [&](const LayoutStaff& layoutStaff) {
        return layoutStaff.staff->part() == first->staff->part();
    });
}

//---------------------------------------------------------
//   calcGroupBarlineOverride
//---------------------------------------------------------

static mnx::StaffGroupBarlineOverride calcGroupBarlineOverride(const LayoutBuildContext& ctx, const LayoutGroupSpan& span)
{
    if (span.end <= span.start) {
        return mnx::StaffGroupBarlineOverride::None;
    }

    bool allConnected = true;
    bool allMensurstrich = true;

    for (size_t idx = span.start; idx < span.end; ++idx) {
        if (startsRepeatedPart(ctx.staves->at(idx + 1))) {
            continue; // the score has no barline connection here
        }
        const Staff* staff = ctx.staves->at(idx).staff;
        if (!staff->barLineSpan()) {
            allConnected = false;
            break;
        }

        const bool hasMensurSpan = (staff->barLineTo() == 0)
                                   && (staff->barLineFrom() == mensurStricheSpanFrom(staff));
        allMensurstrich = allMensurstrich && hasMensurSpan;
    }

    if (!allConnected) {
        return mnx::StaffGroupBarlineOverride::None;
    }
    if (allMensurstrich) {
        return mnx::StaffGroupBarlineOverride::Mensurstrich;
    }
    return mnx::StaffGroupBarlineOverride::Unified;
}

//---------------------------------------------------------
//   buildContent
//---------------------------------------------------------

static void buildContent(LayoutBuildContext& ctx, mnx::layout::LayoutContent content,
                         size_t start, size_t end, const std::vector<size_t>& children)
{
    size_t staffIdx = start;
    size_t childPos = 0;
    const auto& nodes = *ctx.nodes;
    while (staffIdx <= end && staffIdx < ctx.staves->size()) {
        while (childPos < children.size()
               && nodes[children[childPos]].span.end < staffIdx) {
            ++childPos;
        }
        if (childPos < children.size()
            && nodes[children[childPos]].span.start == staffIdx) {
            const LayoutGroupNode& node = nodes[children[childPos]];
            auto mnxGroup = content.appendGroup();
            switch (calcGroupBarlineOverride(ctx, node.span)) {
            case mnx::StaffGroupBarlineOverride::None:
                mnxGroup.set_or_clear_barlineStyle(mnx::StaffGroupBarlineStyle::Individual);
                break;
            case mnx::StaffGroupBarlineOverride::Unified:
                mnxGroup.set_or_clear_barlineStyle(isSinglePartGroup(ctx, node.span)
                                                   ? mnx::StaffGroupBarlineStyle::Instrument
                                                   : mnx::StaffGroupBarlineStyle::Unified);
                break;
            case mnx::StaffGroupBarlineOverride::Mensurstrich:
                mnxGroup.set_or_clear_barlineStyle(mnx::StaffGroupBarlineStyle::Mensurstrich);
                break;
            }
            const mnx::LayoutSymbol symbol = toMnxLayoutSymbol(node.span.type);
            mnxGroup.set_or_clear_symbol(symbol);
            buildContent(ctx, mnxGroup.content(), node.span.start, node.span.end, node.children);
            staffIdx = node.span.end + 1;
            ++childPos;
        } else {
            const LayoutStaff& layoutStaff = ctx.staves->at(staffIdx);
            auto mnxStaff = content.appendStaff();
            for (const std::string& partId : layoutStaff.partIds) {
                mnxStaff.sources().append(partId).set_or_clear_staff(layoutStaff.staffNum);
            }
            ++staffIdx;
        }
    }
}

//---------------------------------------------------------
//   createLayout
//---------------------------------------------------------

void MnxExporter::createLayout(const std::string& layoutId)
{
    // This must come first. Once there is a layout, it has a say in which parts share staves.
    const std::vector<LayoutStaff> staves = calcLayoutStaves(this);

    auto mnxLayout = m_mnxDocument.ensure_layouts().append();
    if (!layoutId.empty()) {
        m_mnxDocument.assignId(mnxLayout, layoutId);
    }
    if (staves.empty()) {
        return;
    }

    std::vector<LayoutGroupNode> nodes;
    std::vector<size_t> rootChildren;
    buildGroupNodes(buildGroupSpans(staves), nodes, rootChildren);

    LayoutBuildContext ctx;
    ctx.staves = &staves;
    ctx.nodes = &nodes;

    buildContent(ctx, mnxLayout.content(), 0, staves.size() - 1, rootChildren);
}
} // namespace mu::iex::mnxio
