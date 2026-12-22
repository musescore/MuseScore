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
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif
#include "types/ret.h"

#include "engraving/dom/interval.h"
#include "engraving/types/types.h"

namespace mu::engraving {
class Chord;
class ChordRest;
class EID;
class EngravingItem;
class EngravingObject;
class Fermata;
class Hairpin;
class GraceNotesGroup;
class Instrument;
class InstrumentChange;
class Measure;
class Note;
class Part;
class Ottava;
class Score;
class Slur;
class Staff;
class Volta;
class TremoloTwoChord;
class Tuplet;
} // namespace mu::engraving

namespace mu::iex::mnxio {
struct MnxChordTargetPosition {
    mnx::FractionValue fraction;
    std::optional<unsigned> graceIndex;
};

/// @brief A half-open range of score ticks, [from, to).
struct MnxTickRange {
    engraving::Fraction from;
    engraving::Fraction to;

    bool contains(const engraving::Fraction& tick) const { return from <= tick && tick < to; }
};

/// @brief What decides whether two instruments a MuseScore part plays are one MNX instrument.
///
/// MNX gives a part one instrument, so a MuseScore part that changes instruments is exported as one MNX
/// part per instrument. Two instruments are the same MNX instrument when their keys are equal.
struct MnxInstrumentKey {
    enum class Kind {
        Pitched,
        Percussion,
        Tab,
    };

    Kind kind = Kind::Pitched;
    /// "family:<name>" for a hand-listed transposition family, otherwise "id:<template id>/<track name>".
    std::string identity;
    /// The instrument's transposition, compared because MNX keeps it on the part.
    engraving::Interval transpose;
    /// The drum kit of a percussion instrument, compared by value, because MNX keeps the kit on the part.
    const engraving::Instrument* kitInstrument = nullptr;

    bool operator==(const MnxInstrumentKey& other) const;
    bool operator!=(const MnxInstrumentKey& other) const { return !(*this == other); }
};

class MnxExporter
{
public:
    MnxExporter(engraving::Score* s, bool exportBeams = true, bool exportRestPositions = false)
        : m_score(s), m_exportBeams(exportBeams), m_exportRestPositions(exportRestPositions) {}
    muse::Ret exportMnx();

    const mnx::Document& mnxDocument() const
    { return m_mnxDocument; }

    // instrument identity (see mnxexportinstruments.cpp)
    static std::optional<std::string_view> mnxTranspositionFamily(const muse::String& templateId);
    static const std::vector<std::pair<std::string_view, std::string_view> >& mnxTranspositionFamilies();
    static MnxInstrumentKey mnxInstrumentKey(const engraving::Part* part, const engraving::Instrument* instrument,
                                             const engraving::Fraction& tick);

    // utility functions
    void createLyrics(mnx::sequence::Event& event, const engraving::ChordRest* cr, std::set<std::string>& lyricLineIds);
    engraving::EID getOrAssignEID(engraving::EngravingObject* item);
    std::optional<mnx::sequence::Event> mnxEventFromCR(const engraving::ChordRest* cr);
    size_t mnxMeasureIndexFromMeasure(const engraving::Measure* measure) const;
    /// @brief The MNX part (index) that holds @p part's music at @p tick, or nullopt if that instrument is not exported.
    std::optional<size_t> mnxPartIdxAt(const engraving::Part* part, const engraving::Fraction& tick) const;
    /// @brief The MNX part (index) and 1-based part staff that hold a score staff's music at @p tick.
    std::optional<std::pair<size_t, int> > mnxPartStaffAt(engraving::staff_idx_t staffIdx, const engraving::Fraction& tick) const;
    /// @brief The MuseScore part that an MNX part (index) was made from.
    const engraving::Part* scorePartFor(size_t mnxPartIdx) const;
    /// @brief The MNX part (index) a ChordRest is exported to: the part in effect at its mnxPartTick.
    std::optional<size_t> mnxPartIdxForChordRest(const engraving::ChordRest* cr) const;
    /// @brief The tick where a ChordRest's unit starts. A tuplet or a two-chord tremolo is one unit, and a
    /// grace note goes with its main chord.
    static engraving::Fraction ownerTick(const engraving::ChordRest* cr);
    /// @brief The tick that decides which MNX part a ChordRest belongs to: its ownerTick, except that a unit
    /// whose first chord's notes are all tied from an earlier chord goes with the chord its tie chain starts in.
    static engraving::Fraction mnxPartTick(const engraving::ChordRest* cr);
    static mnx::Fermata mnxFermataFromFermata(const engraving::Fermata* fermata);
    std::optional<MnxChordTargetPosition> mnxChordTargetPosition(const engraving::Chord* chord, const engraving::Measure* measure);

private:
    enum class ContentContext {
        Sequence,
        Grace,
        Tuplet,
        Tremolo
    };

    struct ExportContext {
        ExportContext(const engraving::Part* partIn, const engraving::Measure* measureIn,
                      mnx::part::Measure mnxMeasureIn, engraving::staff_idx_t staffIdxIn,
                      engraving::voice_idx_t voiceIn, int mnxPartStaffIn)
            : part(partIn),
            measure(measureIn),
            mnxMeasure(mnxMeasureIn),
            staffIdx(staffIdxIn),
            voice(voiceIn),
            mnxPartStaff(mnxPartStaffIn)
        {
        }

        const engraving::Part* part{};
        const engraving::Measure* measure{};
        mnx::part::Measure mnxMeasure;
        engraving::staff_idx_t staffIdx{};
        engraving::voice_idx_t voice{};
        int mnxPartStaff{}; // 1-based staff number within part.
        std::vector<const engraving::Tuplet*> tupletStack;
        std::unordered_set<const engraving::ChordRest*> graceBeforeEmitted;
        std::unordered_set<const engraving::ChordRest*> graceAfterEmitted;
    };

    /// @brief One stretch of a MuseScore part's timeline played by one MNX part (or by no MNX part, for tab).
    struct InstrumentRun {
        MnxTickRange range;
        size_t split = 0; // index into this part's m_splitParts
        const engraving::InstrumentChange* change = nullptr; // the element that brings the instrument in, if any
    };

    /// @brief One MNX part made from a MuseScore part: one instrument it plays.
    struct SplitPart {
        MnxInstrumentKey key;
        std::optional<size_t> mnxPartIdx; // nullopt: not exported (tab)
        std::string id;
        const engraving::Instrument* instrument = nullptr; // the instrument where the part first plays
        engraving::Fraction firstTick;
        const engraving::InstrumentChange* change = nullptr; // the element that first brings the instrument in, if any
        std::vector<MnxTickRange> ranges;
    };

    /// @brief What of a voice cannot be split between two MNX parts: a top-level tuplet, a two-chord
    /// tremolo, or a single ChordRest.
    struct SequenceUnit {
        std::vector<engraving::ChordRest*> chordRests;
        MnxTickRange range;
    };

    static std::vector<SequenceUnit> sequenceUnits(const std::vector<engraving::ChordRest*>& chordRests);
    std::vector<SequenceUnit> ownedSequenceUnits(const std::vector<engraving::ChordRest*>& chordRests) const;
    void appendSplitMeasureContent(mnx::sequence::SequenceContent content, ExportContext& ctx, const std::vector<SequenceUnit>& units);

    void createGlobal();
    bool createParts();
    void buildInstrumentRuns(const engraving::Part* part);
    void createPartMeasures(const engraving::Part* part, mnx::Part& mnxPart);
    void createPerformer(const engraving::Part* part);
    /// @brief The MNX parts (indices) made from a MuseScore part, in the order each first plays.
    std::vector<size_t> mnxPartIndicesFor(const engraving::Part* part) const;
    /// @brief Whether a MuseScore part's MNX parts overlap somewhere. Their performer then cannot have
    /// instrumentChanges.
    bool instrumentsOverlap(const engraving::Part* part) const;
    std::string splitPartId(const engraving::Part* part, const SplitPart& split, size_t ordinal);
    /// @brief Where an instrument change at @p tick takes effect in MNX, or nullopt if the instruments overlap there.
    std::optional<engraving::Fraction> instrumentChangeTick(const engraving::Part* part, const engraving::Fraction& tick) const;
    /// @brief Where the MNX part that plays at @p tick stops playing, if its performer states instrument changes.
    std::optional<engraving::Fraction> instrumentEndTick(const engraving::Part* part, const engraving::Fraction& tick) const;
    void exportInstrumentChangeTexts(const engraving::Measure* measure, const engraving::Part* part, mnx::part::Measure& mnxMeasure);
    const engraving::InstrumentChange* findInstrumentChange(const engraving::Part* part, const engraving::Fraction& tick) const;
    /// @brief The ranges of the current MNX part that overlap @p measure, clipped to it.
    std::vector<MnxTickRange> currentRangesIn(const engraving::Measure* measure) const;
    bool isCurrentAt(const engraving::Fraction& tick) const;
    bool isCurrentChordRest(const engraving::ChordRest* cr) const;
    void createLayout(const std::string& layoutId);
    void createSequences(const engraving::Part* part, const engraving::Measure* measure, mnx::part::Measure& mnxMeasure);
    void createArpeggios(const engraving::Part* part, const engraving::Measure* measure, mnx::part::Measure& mnxMeasure);
    void createVolta(const engraving::Volta* volta);
    void createSlur(const engraving::Slur* slur);
    void createHairpin(const engraving::Hairpin* hairpin);
    void createOttava(const engraving::Ottava* ottava);
    void appendContent(mnx::sequence::SequenceContent content, ExportContext& ctx, const std::vector<engraving::ChordRest*>& chordRests,
                       ContentContext context);
    void appendGrace(mnx::sequence::SequenceContent content, ExportContext& ctx, engraving::GraceNotesGroup& graceNotes);
    void createBeam(ExportContext& ctx, engraving::ChordRest* chordRest);
    size_t appendTuplet(mnx::sequence::SequenceContent, ExportContext & ctx, const std::vector<engraving::ChordRest*>& chordRests,
                        size_t idx, engraving::ChordRest* chordRest, const engraving::Tuplet* tuplet);
    size_t appendTremolo(mnx::sequence::SequenceContent content, ExportContext& ctx, const std::vector<engraving::ChordRest*>& chordRests,
                         size_t idx, engraving::ChordRest* chordRest);
    bool appendEvent(mnx::sequence::SequenceContent, ExportContext & ctx, engraving::ChordRest* chordRest);
    bool createRest(mnx::sequence::Event& mnxEvent, engraving::ChordRest* chordRest);
    bool createNotes(mnx::sequence::Event& mnxEvent, engraving::ChordRest* chordRest);
    void createTies(mnx::sequence::NoteBase& mnxNote, engraving::Note* note);
    const engraving::Tuplet* findTopTuplet(engraving::ChordRest* chordRest, const ExportContext& ctx) const;
    void exportDrumsetKit(const engraving::Part* part, const engraving::Instrument* instrument, mnx::Part& mnxPart,
                          const engraving::Fraction& tick);
    void createMarkings(mnx::sequence::Event& mnxEvent, engraving::ChordRest* cr);

    void exportSpanners();

    engraving::Score* m_score{};
    mnx::Document m_mnxDocument;

    // entity tracking
    std::unordered_map<const engraving::Measure*, size_t> m_measToMnxMeas;
    std::unordered_map<const engraving::ChordRest*, mnx::json_pointer> m_crToMnxEvent;
    std::unordered_map<const engraving::Part*, std::vector<InstrumentRun> > m_partRuns;     // sorted, contiguous
    std::unordered_map<const engraving::Part*, std::vector<SplitPart> > m_splitParts;       // in the order each first plays
    std::unordered_set<const engraving::Part*> m_overlappingParts;                          // see instrumentsOverlap
    const SplitPart* m_currentSplitPart = nullptr;
    std::set<std::string> m_lyricLineIds; // this could be (ordered) map if we ever support lyric line metadata.

    bool m_exportBeams { true };
    bool m_exportRestPositions { false };
};
} // namespace mu::iex::mnxio
