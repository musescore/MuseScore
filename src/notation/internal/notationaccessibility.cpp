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

#include "notationaccessibility.h"

#include "translation.h"

#ifndef ENGRAVING_NO_ACCESSIBILITY
#include "engraving/accessibility/accessibleroot.h"
#endif
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"

#include "igetscore.h"
#include "inotationnoteinput.h" // IWYU pragma: keep
#include "inotationinteraction.h" // IWYU pragma: keep
#include "inotationnoteinput.h" // IWYU pragma: keep
#include "notation.h"

using namespace mu::notation;
using namespace muse::async;
using namespace mu::engraving;
#ifndef ENGRAVING_NO_ACCESSIBILITY
using namespace muse::accessibility;
#endif

NotationAccessibility::NotationAccessibility(const Notation* notation)
    : m_getScore(notation), m_notation(notation)
{
    notation->interaction()->selectionChanged().onNotify(this, [this]() {
        updateAccessibilityInfo();
    });

    notation->notationChanged().onReceive(this, [this](const muse::RectF&) {
        updateAccessibilityInfo();
    });

    notation->interaction()->noteInput()->stateChanged().onNotify(this, [this]() {
        updateAccessibilityInfo();
    });
}

const mu::engraving::Score* NotationAccessibility::score() const
{
    return m_getScore->score();
}

const mu::engraving::Selection* NotationAccessibility::selection() const
{
    return &score()->selection();
}

muse::ValCh<std::string> NotationAccessibility::accessibilityInfo() const
{
    return m_accessibilityInfo;
}

void NotationAccessibility::setMapToScreenFunc(const AccessibleMapToScreenFunc& func)
{
#ifndef ENGRAVING_NO_ACCESSIBILITY
    score()->rootItem()->accessible()->accessibleRoot()->setMapToScreenFunc(func);
    score()->dummy()->rootItem()->accessible()->accessibleRoot()->setMapToScreenFunc(func);
#else
    UNUSED(func)
#endif
}

void NotationAccessibility::setEnabled(bool enabled)
{
#ifndef ENGRAVING_NO_ACCESSIBILITY
    std::vector<AccessibleRoot*> roots {
        score()->rootItem()->accessible()->accessibleRoot(),
        score()->dummy()->rootItem()->accessible()->accessibleRoot()
    };

    EngravingItem* selectedElement = selection()->element();
    AccessibleItemPtr selectedElementAccItem = selectedElement ? selectedElement->accessible() : nullptr;

    for (AccessibleRoot* root : roots) {
        root->setEnabled(enabled);

        if (!enabled) {
            root->setFocusedElement(nullptr);
            continue;
        }

        if (!selectedElementAccItem) {
            continue;
        }

        if (selectedElementAccItem->accessibleRoot() == root) {
            root->setFocusedElement(selectedElementAccItem);
        }
    }
#else
    UNUSED(enabled)
#endif
}

void NotationAccessibility::updateAccessibilityInfo()
{
    if (!score()) {
        return;
    }

    String newAccessibilityInfo;

    if (selection()->isSingle()) {
        newAccessibilityInfo = singleElementAccessibilityInfo();
    } else if (selection()->isRange()) {
        newAccessibilityInfo = rangeAccessibilityInfo();
    } else if (selection()->isList()) {
        newAccessibilityInfo = muse::mtrc("notation", "List selection");
    }

    // first, so that it stays visible in a narrow status bar
    const INotationInteractionPtr interaction = m_notation->interaction();
    const INotationNoteInputPtr noteInput = interaction ? interaction->noteInput() : nullptr;
    const String pendingTuplet = noteInput ? noteInput->pendingTupletInfo() : String();
    if (!pendingTuplet.isEmpty()) {
        newAccessibilityInfo = newAccessibilityInfo.isEmpty() ? pendingTuplet : pendingTuplet + u"; " + newAccessibilityInfo;
    }

    // Simplify whitespace and remove newlines
    newAccessibilityInfo = newAccessibilityInfo.simplified();

    setAccessibilityInfo(newAccessibilityInfo);
}

void NotationAccessibility::setAccessibilityInfo(const String& info)
{
    std::string infoStd = info.toStdString();

    if (m_accessibilityInfo.val == infoStd) {
        return;
    }

    m_accessibilityInfo.set(infoStd);
}

String NotationAccessibility::rangeAccessibilityInfo() const
{
    const mu::engraving::Segment* endSegment = selection()->endSegment();

    if (!endSegment) {
        endSegment = score()->lastSegment();
    } else {
        endSegment = endSegment->prev1MM();
    }

    EngravingItem::BarBeat startBarbeat = selection()->startSegment()->barbeat();

    String start = muse::mtrc("engraving", "Start measure: %1").arg(String::number(startBarbeat.bar));
    if (startBarbeat.displayedBar != startBarbeat.bar) {
        start += u"; " + muse::mtrc("engraving", "Start displayed measure: %1").arg(startBarbeat.displayedBar);
    }
    start += u"; " + muse::mtrc("engraving", "Start beat: %1").arg(startBarbeat.beat);

    EngravingItem::BarBeat endBarbeat = endSegment->barbeat();
    String end = muse::mtrc("engraving", "End measure: %1").arg(String::number(endBarbeat.bar));
    if (endBarbeat.displayedBar != endBarbeat.bar) {
        end += u"; " + muse::mtrc("engraving", "End displayed measure: %1").arg(endBarbeat.displayedBar);
    }
    end += u"; " + muse::mtrc("engraving", "End beat: %1").arg(endBarbeat.beat);

    return muse::mtrc("notation", "Range selection; %1; %2")
           .arg(start, end);
}

String NotationAccessibility::singleElementAccessibilityInfo() const
{
    const EngravingItem* element = selection()->element();
    if (!element) {
        return String();
    }

    String accessibilityInfo = element->accessibleInfo();
    String barsAndBeats = element->formatBarsAndBeats();

    if (!barsAndBeats.isEmpty()) {
        accessibilityInfo += u"; " + barsAndBeats;
    }

    if (element->hasStaff()) {
        String staff = muse::mtrc("notation", "Staff %1").arg(element->staffIdx() + 1);

        String staffName = element->originPart()->longName(element->tick());
        if (staffName.isEmpty()) {
            staffName = element->originPart()->partName();
        }

        if (staffName.isEmpty()) {
            accessibilityInfo = String(u"%1; %2").arg(accessibilityInfo, staff);
        } else {
            accessibilityInfo = String(u"%1; %2 (%3)").arg(accessibilityInfo, staff, staffName);
        }
    }

    return accessibilityInfo;
}
