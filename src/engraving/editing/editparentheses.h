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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <optional>
#include <vector>

#include "global/allocator.h"

#include "../dom/parenthesis.h"
#include "../dom/property.h"
#include "../types/types.h"

#include "transaction/undoablecommand.h"

namespace mu::engraving {
class Articulation;
class Chord;
class Measure;
class Note;
class Score;
class Selection;
class Transaction;

class EditParentheses
{
public:
    struct ParenthesisState {
        bool exists = false;
        bool visible = true;
        bool autoplace = true;
        PointF offset;
        Color color;
        std::optional<int> z;
        ParenthesisStyle style = ParenthesisStyle::PARENTHESIS;
        PropertyFlags styleFlags = PropertyFlags::STYLED;
        Spatium topExtension = 0.0_sp;
        Spatium bottomExtension = 0.0_sp;
        Spatium midWidth = Parenthesis::DEFAULT_MID_WIDTH;
        PropertyFlags midWidthFlags = PropertyFlags::STYLED;
        Spatium endWidth = Parenthesis::DEFAULT_END_WIDTH;
        PropertyFlags endWidthFlags = PropertyFlags::STYLED;
        double curvature = Parenthesis::DEFAULT_CURVATURE;
        PropertyFlags curvatureFlags = PropertyFlags::STYLED;
        Spatium bracketLineWidth = Parenthesis::DEFAULT_BRACKET_LINE_WIDTH;
        PropertyFlags bracketLineWidthFlags = PropertyFlags::STYLED;
        Spatium bracketHookLen = Parenthesis::DEFAULT_BRACKET_HOOK_LEN;
        PropertyFlags bracketHookLenFlags = PropertyFlags::STYLED;
        DirectionV bracketHookPos = DirectionV::AUTO;
        bool useSmuflSymbol = false;
        PropertyFlags useSmuflSymbolFlags = PropertyFlags::STYLED;
        bool repeatAtSystemBreak = false;
        PropertyFlags repeatAtSystemBreakFlags = PropertyFlags::STYLED;
        bool syncPair = true;
        bool spanStaff = false;
        int spanStavesAbove = 0;
        int spanStavesBelow = 0;

        static ParenthesisState capture(const Parenthesis* paren);
        void applyPropertiesTo(Parenthesis* paren, bool applySyncPair = true) const;
        void applyCommonPropertiesTo(Parenthesis* paren) const;
        void applyStyleSpecificPropertiesTo(Parenthesis* paren) const;
    };

    struct ParenthesisPairState {
        bool generated = false;
        ParenthesisState left;
        ParenthesisState right;

        static ParenthesisPairState capture(const ParenthesisGroup* group);
    };

    static EngravingItem* canonicalTarget(EngravingItem* item);
    static const EngravingItem* canonicalTarget(const EngravingItem* item);
    static bool canHaveParentheses(const EngravingItem* item);
    static bool canAcceptParenthesisPrototype(const EngravingItem* item, const Parenthesis* prototype);
    static std::vector<EngravingItem*> collectTargetsForPrototype(const Score* score, const Selection& sel, const Parenthesis* prototype,
                                                                  bool allowRangeNotes = false);

    static void applyPairStateToParenthesisGroup(EngravingItem* owner, const ParenthesisGroup* group, const ParenthesisPairState& state,
                                                 bool syncLinked = true);
    static void syncParenthesisToPartner(Parenthesis* target, const Parenthesis* source);
    static void setParenthesisSyncPair(const std::vector<Parenthesis*>& parens, bool sync);

    static std::vector<EngravingItem*> applyParenthesisToItems(Transaction& tx, const std::vector<EngravingItem*>& items,
                                                               const Parenthesis* prototype,
                                                               std::optional<ParenthesesMode> mode = std::nullopt);
    static std::vector<EngravingItem*> applyParenthesisToRange(Transaction& tx, Score* score, const Selection& sel,
                                                               const Parenthesis* prototype,
                                                               std::optional<ParenthesesMode> modeOverride = std::nullopt);

    static void toggleParentheses(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style = std::nullopt);

    static void addParenthesesToItems(Transaction& tx, const std::vector<EngravingItem*>& items,
                                      std::optional<ParenthesisStyle> style = std::nullopt);
    static void removeParenthesesFromItems(Transaction& tx, const std::vector<EngravingItem*>& items);
    //! Removes group-managed parentheses (committing isolation unlink first).
    //! Returns false for direct host parentheses so Score::undoRemoveElement handles them.
    static bool removeManagedParenthesis(Parenthesis* paren, bool removeLinked = true);
    static void detachElementFromGroupIfNeeded(EngravingItem* item, bool removeLinked = true);

    static void addParenthesesToNotes(Transaction& tx, const std::vector<Note*>& notes,
                                      std::optional<ParenthesisStyle> style = std::nullopt);
    static void addParenthesesToNotes(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style = std::nullopt);
    static void removeParenthesesFromNotes(Transaction& tx, const std::vector<Note*>& notes);
    static void removeParenthesesFromNotes(Transaction& tx, Score* score);
    static void toggleParenthesesOnNotes(Transaction& tx, Score* score, std::optional<ParenthesisStyle> style = std::nullopt);

    static void addParenthesesToArticulations(Transaction& tx, const std::vector<Articulation*>& articulations,
                                              std::optional<ParenthesisStyle> style = std::nullopt);
    static void removeParenthesesFromArticulations(Transaction& tx, const std::vector<Articulation*>& articulations);

    static void addParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool addToLinked = true,
                                    bool generated = false);
    //! Attaches pre-built parentheses (e.g., from clipboard paste) to a group owner with undo and linked-staff propagation.
    static void undoAddParenthesisGroup(EngravingItem* owner, Parenthesis* leftParen, Parenthesis* rightParen,
                                        std::vector<EngravingItem*> elements, bool addToLinked = true);
    static void removeElementsFromParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool removeFromLinked = true,
                                                   bool generated = false);
    static void removeSingleGroupParenthesis(EngravingItem* owner, Parenthesis* paren, bool removeFromLinked = true);
    //! Deselects and parks generated group parentheses on dummy before removing and deleting the group.
    static void detachGeneratedParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group);
    //! Links two single-sided passage boundary parentheses across distinct groups via partner EIDs (including linked staves).
    static void couplePassageBoundaryPair(Parenthesis* leftParen, Parenthesis* rightParen);

    //! Validates Measure-owned parenthesis groups and splits groups whose elements diverged in tick/measure.
    static void validateAndSplitParenthesisGroups(Measure* measure);

    static void triggerLayoutForGroup(const EngravingItem* owner, const ParenthesisGroup* group);

private:
    static std::vector<EngravingItem*> applyParenthesisToNoteRestItems(const std::vector<EngravingItem*>& items,
                                                                       const Parenthesis* prototype, ParenthesesMode mode);
    static std::vector<EngravingItem*> applyParenthesisToAccidentals(const std::vector<EngravingItem*>& accidentals,
                                                                     const Parenthesis* prototype, ParenthesesMode mode);
    static std::vector<EngravingItem*> applyParenthesisToSignatureGroups(const std::vector<EngravingItem*>& items,
                                                                         const Parenthesis* prototype, ParenthesesMode mode);
    static std::vector<EngravingItem*> applyParenthesisToBarLineGroups(const std::vector<EngravingItem*>& items,
                                                                       const Parenthesis* prototype, ParenthesesMode mode);
    static std::vector<EngravingItem*> applyParenthesisToArticulations(const std::vector<Articulation*>& articulations,
                                                                       const Parenthesis* prototype, ParenthesesMode mode);

    static void undoAddParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, bool addToLinked, bool generated);
    static void undoRemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* parenKey,
                                                      bool removeFromLinked);
    static void undoRemoveParenthesisGroup(EngravingItem* owner, Parenthesis* leftParen, Parenthesis* rightParen, bool removeFromLinked);

    static void doAddParenthesisGroup(EngravingItem* owner, std::vector<EngravingItem*> elements, Parenthesis* leftParen,
                                      Parenthesis* rightParen);
    static void doRemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* parenKey);
    static void doRemoveParenthesisGroup(EngravingItem* owner, Parenthesis* parenKey);
};

class MoveParenthesisGroup : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, MoveParenthesisGroup)

    EngravingItem* m_src = nullptr;
    EngravingItem* m_dst = nullptr;
    ParenthesisGroup* m_group = nullptr;

    void moveGroup(EngravingItem* from, EngravingItem* to);
    void redo() override;
    void undo() override;

public:
    MoveParenthesisGroup(EngravingItem* src, EngravingItem* dst, ParenthesisGroup* group);

    UNDO_NAME("MoveParenthesisGroup")
    UNDO_TYPE(CommandType::ModifyParenthesisGroup)
    UNDO_CHANGED_OBJECTS({ m_src, m_dst })
};

class AddParenthesisGroup : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, AddParenthesisGroup)

    EngravingItem* m_owner = nullptr;
    ParenthesisGroup* m_group = nullptr;

    void redo() override;
    void undo() override;
    void cleanup(bool wasDone) override;

public:
    AddParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group);

    UNDO_NAME("AddParenthesisGroup")
    UNDO_TYPE(CommandType::AddParenthesisGroup)
    UNDO_CHANGED_OBJECTS({ m_owner })
};

class RemoveParenthesisGroup : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, RemoveParenthesisGroup)

    EngravingItem* m_owner = nullptr;
    ParenthesisGroup* m_group = nullptr;

    void redo() override;
    void undo() override;
    void cleanup(bool wasDone) override;

public:
    RemoveParenthesisGroup(EngravingItem* owner, ParenthesisGroup* group);

    UNDO_NAME("RemoveParenthesisGroup")
    UNDO_TYPE(CommandType::RemoveParenthesisGroup)
    UNDO_CHANGED_OBJECTS({ m_owner })
};

class RemoveElementFromParenthesisGroup : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, RemoveElementFromParenthesisGroup)

    EngravingItem* m_owner = nullptr;
    EngravingItem* m_element = nullptr;
    Parenthesis* m_paren = nullptr;

    void redo() override;
    void undo() override;

public:
    RemoveElementFromParenthesisGroup(EngravingItem* owner, EngravingItem* element, Parenthesis* paren);

    UNDO_NAME("RemoveElementFromParenthesisGroup")
    UNDO_TYPE(CommandType::ModifyParenthesisGroup)
    UNDO_CHANGED_OBJECTS({ m_owner, m_element })
};

class RemoveSingleGroupParenthesis : public UndoableCommand
{
    OBJECT_ALLOCATOR(engraving, RemoveSingleGroupParenthesis)

    EngravingItem* m_owner = nullptr;
    ParenthesisGroup* m_group = nullptr;
    Parenthesis* m_paren = nullptr;
    DirectionH m_direction = DirectionH::LEFT;

    void redo() override;
    void undo() override;
    void cleanup(bool wasDone) override;

public:
    RemoveSingleGroupParenthesis(EngravingItem* owner, ParenthesisGroup* group, Parenthesis* paren);

    UNDO_NAME("RemoveSingleGroupParenthesis")
    UNDO_TYPE(CommandType::ModifyParenthesisGroup)
    UNDO_CHANGED_OBJECTS({ m_owner })
};
}
