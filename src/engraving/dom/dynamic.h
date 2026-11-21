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

#pragma once

#include "textbase.h"

namespace muse::draw {
class Painter;
}

namespace mu::engraving {
class Transaction;
class Measure;
class Segment;

struct Dyn {
    DynamicType type = DynamicType::OTHER;
    int velocity = -1;              // associated midi velocity (0-127, -1 = none)
    int changeInVelocity = 0;
    bool accent = 0;                // if true add velocity to current chord velocity
    const char* text = nullptr;     // utf8 text of dynamic
};

//-----------------------------------------------------------------------------
//   @@ Dynamic
///    dynamics marker; determines midi velocity
//
//   @P range  enum (Dynamic.STAFF, .PART, .SYSTEM)
//-----------------------------------------------------------------------------

class Dynamic final : public TextBase
{
    OBJECT_ALLOCATOR(engraving, Dynamic)
    DECLARE_CLASSOF(ElementType::DYNAMIC)

public:
    struct ChangeSpeedItem {
        DynamicSpeed speed = DynamicSpeed::NORMAL;
        const char* name = nullptr;
    };

    struct RepeatDynamicLevels {
        std::vector<DynamicType> levels;

        DynamicType levelForPass(int playbackCount) const
        {
            if (levels.empty()) {
                return DynamicType::OTHER;
            }
            if (playbackCount <= 1) {
                return levels.front();
            }

            const size_t index = static_cast<size_t>(playbackCount - 1);
            return index >= levels.size() ? levels.back() : levels[index];
        }
    };

    Dynamic(DummyParentOr<Segment> parent);
    Dynamic(const Dynamic&);
    Dynamic* clone() const override { return new Dynamic(*this); }
    void setOwnershipParent(DummyParentOr<Segment> parent) { EngravingItem::setOwnershipParent(parent); }
    Segment* segment() const { return (Segment*)ownershipParent(); }
    Measure* measure() const { return (Measure*)ownershipParent()->ownershipParent(); }

    void setDynamicType(DynamicType val) { m_dynamicType = val; }
    void setDynamicType(const String&);
    void setXmlText(const char* str) { setXmlText(String::fromUtf8(str)); }
    void setXmlText(const String&) override;

    DynamicType dynamicType() const { return m_dynamicType; }
    DynamicType dynamicTypeForPlayback(int playbackCount) const;
    bool hasRepeatPlaybackLevels() const { return !m_repeatPlaybackLevels.levels.empty(); }
    const RepeatDynamicLevels& repeatPlaybackLevels() const { return m_repeatPlaybackLevels; }
    void setRepeatPlaybackLevels(const String& levels);
    String repeatPlaybackLevelsAsString() const;
    int subtype() const override { return static_cast<int>(m_dynamicType); }
    TranslatableString subtypeUserName() const override;

    void reset() override;

    void setVelocity(int v) { m_velocity = v; }
    int velocity() const;

    int changeInVelocity() const;
    void setChangeInVelocity(int val);
    Fraction velocityChangeLength(BeatsPerSecond tempo) const;
    static Fraction maxVelocityChangeLength(BeatsPerSecond tempo);
    bool isVelocityChangeAvailable() const;

    DynamicSpeed velChangeSpeed() const { return m_velChangeSpeed; }
    void setVelChangeSpeed(DynamicSpeed val) { m_velChangeSpeed = val; }

    PropertyValue getProperty(Pid propertyId) const override;
    bool setProperty(Pid propertyId, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid id) const override;
    Sid getPropertyStyle(Pid) const override;

    std::unique_ptr<ElementGroup> getDragGroup(std::function<bool(const EngravingItem*)> isDragged) override;

    String accessibleInfo() const override;
    String screenReaderInfo() const override;

    static String dynamicText(DynamicType t);
    bool hasCustomText() const { return dynamicText(m_dynamicType) != xmlText(); }

    Expression* snappedExpression() const;
    HairpinSegment* findSnapBeforeHairpinAcrossSystemBreak() const;

    bool playDynamic() const { return m_playDynamic; }
    void setPlayDynamic(bool v) { m_playDynamic = v; }

    bool acceptDrop(EditData& ed) const override;
    EngravingItem* drop(Transaction& tx, EditData& ed) override;

    static int dynamicVelocity(DynamicType t);
    static const std::vector<Dyn>& dynamicList() { return DYN_LIST; }

    // Approximated, as dynamics are music font glyphs
    double halfXHeight() const { return 0.46 * spatium() * symbolScale(); }

    bool hasVoiceAssignmentProperties() const override { return true; }

    void startEdit(EditData&) override;
    void endEdit(EditData&) override;
    int gripsCount() const override;
    std::vector<PointF> gripsPositions(const EditData& = EditData()) const override;
    void dragGrip(EditData& editData) override;
    void endDragGrip(EditData&) override;

    bool isEditAllowed(EditData&) const override;

    bool positionRelativeToNoteheadRest() const override { return true; }
    bool sizeIsSpatiumDependent() const override { return true; }

    Hairpin* leftHairpin() const { return m_leftHairpin; }
    Hairpin* rightHairpin() const { return m_rightHairpin; }

    bool hasLeftGrip() const;
    bool hasRightGrip() const;

    void resetLeftDragOffset() { m_leftDragOffset = 0.0; }
    void resetRightDragOffset() { m_rightDragOffset = 0.0; }

    double leftDragOffset() const { return m_leftDragOffset; }
    double rightDragOffset() const { return m_rightDragOffset; }

    void findAdjacentHairpins();

    Shape symShapeWithCutouts(SymId id) const override;

    static Dyn dynInfo(DynamicType type);

private:

    M_PROPERTY(bool, avoidBarLines, setAvoidBarLines)
    M_PROPERTY(bool, centerOnNotehead, setCenterOnNotehead)

    std::pair<DynamicType, String> parseDynamicText(const String&) const;
    std::optional<std::vector<DynamicType>> parseRepeatPlaybackLevels(const String&, const std::vector<Dyn>&) const;
    DynamicType m_dynamicType = DynamicType::OTHER;
    RepeatDynamicLevels m_repeatPlaybackLevels;
    bool m_playDynamic = true;

    mutable PointF m_dragOffset;
    int m_velocity = -1;           // associated midi velocity 0-127

    int m_changeInVelocity = 128;
    DynamicSpeed m_velChangeSpeed = DynamicSpeed::NORMAL;

    static const std::vector<Dyn> DYN_LIST;

    double m_leftDragOffset = 0.0;
    double m_rightDragOffset = 0.0;

    Hairpin* m_leftHairpin = nullptr;
    Hairpin* m_rightHairpin = nullptr;
};
}
