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
#include <algorithm>
#include <array>
#include <initializer_list>
#include <optional>
#include <stack>
#include <vector>

#include "mnximporter.h"
#include "internal/shared/mnxformattedtext.h"
#include "internal/shared/mnxtypesconv.h"

#include "engraving/dom/accidental.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordline.h"
#include "engraving/dom/drumset.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/instrchange.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/keysig.h"
#include "engraving/dom/laissezvib.h" // IWYU pragma: keep
#include "engraving/dom/lyrics.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurerepeat.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/part.h"
#include "engraving/dom/partialtie.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/score.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftext.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/tiejumppointlist.h"
#include "engraving/dom/tremolotwochord.h"
#include "engraving/dom/tuplet.h"
#include "engraving/dom/utils.h"
#include "engraving/dom/volta.h"
#include "engraving/editing/editmeasurerepeat.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/types/symnames.h"

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif

using namespace mu::engraving;

namespace mu::iex::mnxio {
namespace {
struct LyricLineInterval {
    engraving::Fraction start;
    engraving::Fraction end;
};
} // namespace

//---------------------------------------------------------
//   intervalsOverlap
//   Return true if lyric intervals overlap.
//---------------------------------------------------------

static bool intervalsOverlap(const LyricLineInterval& a, const LyricLineInterval& b)
{
    return !(a.end < b.start || b.end < a.start);
}

//---------------------------------------------------------
//   tupletHasOnlySpacesAndGraces
//   Detect tuplets that contain only spaces and grace containers.
//---------------------------------------------------------

static bool tupletHasOnlySpacesAndGraces(const mnx::sequence::Tuplet& tuplet)
{
    const auto& content = tuplet.content();
    for (const auto& item : content) {
        if (item.type() == mnx::sequence::Space::ContentTypeValue) {
            continue;
        }
        if (item.type() == mnx::sequence::Grace::ContentTypeValue) {
            continue;
        }
        if (item.type() == mnx::sequence::Tuplet::ContentTypeValue) {
            const auto nested = item.get<mnx::sequence::Tuplet>();
            if (!tupletHasOnlySpacesAndGraces(nested)) {
                return false;
            }
            continue;
        }
        return false;
    }
    return true;
}

//---------------------------------------------------------
//   hideTrailingGapRests
//   Turn the gap rests that end a tuplet into invisible rests. MuseScore draws a
//   tuplet's bracket to the end of its last chord or rest, which a gap rest does
//   not have.
//---------------------------------------------------------

static void hideTrailingGapRests(Tuplet* tuplet)
{
    const auto& elements = tuplet->elements();
    for (auto it = elements.rbegin(); it != elements.rend(); ++it) {
        if (!(*it)->isRest() || !toRest(*it)->isGap()) {
            break;
        }
        Rest* rest = toRest(*it);
        rest->setGap(false);
        rest->setVisible(false);
    }
}

//---------------------------------------------------------
//   createSlur
//   Create a MuseScore slur from an MNX slur attached to start chord/rest.
//---------------------------------------------------------

void MnxImporter::createSlur(const mnx::sequence::Slur& mnxSlur, engraving::ChordRest* startCR)
{
    ChordRest* targetCR = mnxEventIdToCR(mnxSlur.target());
    if (!targetCR) {
        LOGW() << "slur target was event with eventId " << mnxSlur.target() << " that was not mapped.";
        LOGW() << mnxSlur.dump(2);
        return;
    }
    Slur* slur = Factory::createSlur(m_score->dummy());
    slur->setTrack(startCR->track());
    slur->setTrack2(targetCR->track());
    slur->setStartElement(startCR);
    slur->setEndElement(targetCR);
    slur->setTick(startCR->tick());
    slur->setTick2(targetCR->tick());
    m_score->addElement(slur);

    if (const auto lineType = mnxSlur.lineType()) {
        setAndStyleProperty(slur, Pid::SLUR_STYLE_TYPE, toMuseScoreSlurStyleType(lineType.value()));
    }
    const mnx::SlurTieSide side = mnxSlur.side() != mnx::SlurTieSide::Auto ? mnxSlur.side() : mnxSlur.sideEnd();
    if (side != mnx::SlurTieSide::Auto) {
        setAndStyleProperty(slur, Pid::SLUR_DIRECTION, toMuseScoreSlurTieDirection(side));
    }
    /// @todo implement side and sideEnd in opposite directions, if/when MuseScore supports it.
    /// @todo endNote and startNote are not supported by MuseScore (yet?)
}

//---------------------------------------------------------
//   buildLyricLineVerseMap
//   Map MNX lyric line ids to MuseScore verse numbers per staff.
//---------------------------------------------------------

void MnxImporter::buildLyricLineVerseMap()
{
    m_lyricLineToVerse.clear();

    const auto& lineOrder = mnxDocument().getEntityMap().getLyricLineOrder();
    std::unordered_map<std::string, size_t> lineOrderIndex;
    lineOrderIndex.reserve(lineOrder.size());
    for (size_t i = 0; i < lineOrder.size(); ++i) {
        lineOrderIndex.emplace(lineOrder[i], i);
    }

    const bool hasLineOrder = !lineOrderIndex.empty();
    for (auto& [staffIdx, lineUsage] : m_lyricLineUsage) {
        struct LineEntry {
            std::string id;
            LyricLineInterval interval;
        };
        std::vector<LineEntry> entries;
        entries.reserve(lineUsage.size());
        for (const auto& [lineId, usage] : lineUsage) {
            entries.push_back(LineEntry { lineId, { usage.first, usage.second } });
        }

        std::sort(entries.begin(), entries.end(),
                  [&](const LineEntry& a, const LineEntry& b) {
            if (hasLineOrder) {
                const auto aIt = lineOrderIndex.find(a.id);
                const auto bIt = lineOrderIndex.find(b.id);
                const bool aIn = aIt != lineOrderIndex.end();
                const bool bIn = bIt != lineOrderIndex.end();
                if (aIn && bIn && aIt->second != bIt->second) {
                    return aIt->second < bIt->second;
                }
                if (aIn != bIn) {
                    return aIn;
                }
            }
            if (a.interval.start < b.interval.start) {
                return true;
            }
            if (b.interval.start < a.interval.start) {
                return false;
            }
            return a.id < b.id;
        });

        std::vector<std::vector<LyricLineInterval> > verseIntervals;
        auto& lineToVerse = m_lyricLineToVerse[staffIdx];
        for (const auto& entry : entries) {
            size_t verseIndex = 0;
            for (; verseIndex < verseIntervals.size(); ++verseIndex) {
                bool overlaps = false;
                for (const auto& interval : verseIntervals[verseIndex]) {
                    if (intervalsOverlap(interval, entry.interval)) {
                        overlaps = true;
                        break;
                    }
                }
                if (!overlaps) {
                    break;
                }
            }
            if (verseIndex == verseIntervals.size()) {
                verseIntervals.emplace_back();
            }
            verseIntervals[verseIndex].push_back(entry.interval);
            lineToVerse.emplace(entry.id, static_cast<int>(verseIndex));
        }
    }
}

//---------------------------------------------------------
//   createLyrics
//   Create MuseScore lyrics for a chord/rest from an MNX event.
//---------------------------------------------------------

void MnxImporter::createLyrics(const mnx::sequence::Event& mnxEvent, engraving::ChordRest* cr)
{
    auto applyExtender = [&](const mnx::sequence::EventLyricLine& line, Lyrics* lyric) {
        if (const auto extender = line.extender(); extender&& extender->show() && extender->target()) {
            const auto info = mnxDocument().getEntityMap().tryGetEventInfo(*extender->target());
            if (!info) {
                return;
            }
            const Fraction endTick = m_mnxMeasToTick.at(info->measureIndex)
                                     + toMuseScoreFraction(info->elapsedTime);
            // Lyrics::ticks() measures from the lyric's chord onset to the target chord's onset.
            if (endTick >= cr->tick()) {
                lyric->setTicks(endTick == cr->tick() ? Lyrics::TEMP_MELISMA_TICKS : endTick - cr->tick());
            }
        }
    };
    /// @todo import lyric line metadata (i.e., language code) somehow?
    if (const auto lyrics = mnxEvent.lyrics()) {
        if (const auto lines = lyrics->lines()) {
            const auto& mnxLineOrder = mnxDocument().getEntityMap().getLyricLineOrder();
            const auto staffIt = m_lyricLineToVerse.find(cr->staffIdx());
            if (!mnxLineOrder.empty()) {
                for (size_t lineIndex = 0; lineIndex < mnxLineOrder.size(); lineIndex++) {
                    const auto it = lines->find(mnxLineOrder[lineIndex]);
                    if (it == lines->end() || it->second.text().empty()) {
                        continue;
                    }
                    int verse = static_cast<int>(lineIndex);
                    if (staffIt != m_lyricLineToVerse.end()) {
                        const auto mapped = staffIt->second.find(mnxLineOrder[lineIndex]);
                        if (mapped != staffIt->second.end()) {
                            verse = mapped->second;
                        }
                    }
                    Lyrics* lyric = Factory::createLyrics(cr);
                    lyric->setTrack(cr->track());
                    lyric->setVerse(verse);
                    lyric->setXmlText(String::fromStdString(it->second.text()));
                    lyric->setSyllabic(toMuseScoreLyricsSyllabic(it->second.type()));
                    /// @todo styled text when supported by MNX.
                    applyExtender(it->second, lyric);
                    cr->add(lyric);
                }
                return;
            }
            for (const auto& [lineId, line] : *lines) {
                if (line.text().empty()) {
                    continue;
                }
                Lyrics* lyric = Factory::createLyrics(cr);
                lyric->setTrack(cr->track());
                int verse = 0;
                if (staffIt != m_lyricLineToVerse.end()) {
                    const auto mapped = staffIt->second.find(lineId);
                    if (mapped != staffIt->second.end()) {
                        verse = mapped->second;
                    }
                }
                lyric->setVerse(verse);
                lyric->setXmlText(String::fromStdString(line.text()));
                lyric->setSyllabic(toMuseScoreLyricsSyllabic(line.type()));
                applyExtender(line, lyric);
                cr->add(lyric);
            }
        }
    }
}

//---------------------------------------------------------
//   updateLyricLineUsageForEvent
//   Track lyric line intervals per staff for verse assignment.
//---------------------------------------------------------

void MnxImporter::updateLyricLineUsageForEvent(const mnx::sequence::Event& event, const mnx::Sequence& sequence,
                                               engraving::Measure* measure, engraving::track_idx_t curTrackIdx,
                                               const mnx::FractionValue& startTick)
{
    const auto lyrics = event.lyrics();
    if (!lyrics) {
        return;
    }
    const auto lines = lyrics->lines();
    if (!lines) {
        return;
    }
    const staff_idx_t baseStaffIdx = track2staff(curTrackIdx);
    const int eventStaff = event.staff_or(sequence.staff());
    int crossStaffMove = eventStaff - sequence.staff();
    // Cross-staff lyric events should reserve a verse on the staff where the event lands.
    staff_idx_t targetStaffIdx = static_cast<staff_idx_t>(int(baseStaffIdx) + crossStaffMove);
    if (!m_score->staff(targetStaffIdx)) {
        targetStaffIdx = baseStaffIdx;
    }
    const engraving::Fraction tick = measure->tick() + toMuseScoreFraction(startTick);
    auto& lineUsage = m_lyricLineUsage[targetStaffIdx];
    for (const auto& [lineId, line] : *lines) {
        if (line.text().empty()) {
            continue;
        }
        auto it = lineUsage.find(lineId);
        if (it == lineUsage.end()) {
            lineUsage.emplace(lineId, std::make_pair(tick, tick));
        } else {
            if (tick < it->second.first) {
                it->second.first = tick;
            }
            if (it->second.second < tick) {
                it->second.second = tick;
            }
        }
    }
}

//---------------------------------------------------------
//   createTies
//   Create MuseScore ties (including laissez vibrer and jump ties) from MNX tie data.
//---------------------------------------------------------

void MnxImporter::createTies(const mnx::Array<mnx::sequence::Tie>& ties, engraving::Note* startNote)
{
    bool createdNonJumpTie = false;
    for (const mnx::sequence::Tie& mnxTie : ties) {
        if (mnxTie.targetType() == mnx::TieTargetType::CrossJump) {
            continue;
        }

        const bool isLv = mnxTie.lv() || !mnxTie.target();
        Note* targetNote = nullptr;
        if (!isLv) {
            const auto target = mnxTie.target();
            targetNote = target ? mnxNoteIdToNote(target.value()) : nullptr;
            if (!targetNote) {
                if (target) {
                    LOGW() << "Skipping tie to note with noteId " << target.value() << " that was not mapped.";
                    LOGW() << mnxTie.dump(2);
                }
                continue;
            }
        }

        Tie* tie = isLv ? Factory::createLaissezVib(startNote) : Factory::createTie(startNote);
        tie->setStartNote(startNote);
        tie->setTick(startNote->tick());
        tie->setTrack(startNote->track());
        startNote->setTieFor(tie);
        const DirectionV tieDir = toMuseScoreSlurTieDirection(mnxTie.side());
        if (tieDir != DirectionV::AUTO) {
            setAndStyleProperty(tie, Pid::SLUR_DIRECTION, tieDir);
        }
        if (!isLv) {
            tie->setEndNote(targetNote);
            tie->setTick2(targetNote->tick());
            tie->setTrack2(targetNote->track());
            targetNote->setTieBack(tie);
        }
        createdNonJumpTie = true;
        break;
    }

    Tie* startTie = startNote->tieFor();
    if (createdNonJumpTie && startTie && startTie->isLaissezVib()) {
        return;
    }

    struct JumpTieTarget {
        mnx::sequence::Tie tie;
        Note* targetNote = nullptr;
    };
    std::vector<JumpTieTarget> jumpTargets;
    for (const mnx::sequence::Tie& mnxTie : ties) {
        if (mnxTie.targetType() != mnx::TieTargetType::CrossJump) {
            continue;
        }

        const auto target = mnxTie.target();
        Note* targetNote = target ? mnxNoteIdToNote(target.value()) : nullptr;
        if (!targetNote) {
            if (target) {
                LOGW() << "tie target was note with noteId " << target.value() << " that was not mapped.";
                LOGW() << mnxTie.dump(2);
            }
            continue;
        }
        jumpTargets.push_back(JumpTieTarget { mnxTie, targetNote });
    }

    // sort may not be strictly necessary
    std::sort(jumpTargets.begin(), jumpTargets.end(),
              [](const JumpTieTarget& a, const JumpTieTarget& b) {
        if (a.targetNote->tick() != b.targetNote->tick()) {
            return a.targetNote->tick() < b.targetNote->tick();
        }
        return a.targetNote->track() < b.targetNote->track();
    });

    for (const JumpTieTarget& jumpTarget : jumpTargets) {
        const mnx::sequence::Tie& mnxTie = jumpTarget.tie;
        Note* targetNote = jumpTarget.targetNote;

        const DirectionV tieDir = toMuseScoreSlurTieDirection(mnxTie.side());
        if (!startTie || startTie->isPartialTie()) {
            PartialTie* tie = Factory::createPartialTie(startNote);
            tie->setStartNote(startNote);
            tie->setTick(startNote->tick());
            tie->setTrack(startNote->track());
            startNote->setTieFor(tie);
            startTie = tie;
            setAndStyleProperty(tie, Pid::SLUR_DIRECTION, tieDir);
        }

        TieJumpPointList* jumpPoints = startTie->tieJumpPoints();
        IF_ASSERT_FAILED(jumpPoints) {
            continue;
        }
        const int jumpPointIdx = static_cast<int>(jumpPoints->size());
        TieJumpPoint* jumpPoint = new TieJumpPoint(targetNote, true, jumpPointIdx, false);
        jumpPoints->add(jumpPoint);
        jumpPoints->undoAddTieToScore(jumpPoint);
        if (Tie* endTie = jumpPoint->endTie()) {
            setAndStyleProperty(endTie, Pid::SLUR_DIRECTION, tieDir);
        }
    }
}

//---------------------------------------------------------
//   createAccidentals
//   Apply MNX accidental display to a MuseScore note.
//---------------------------------------------------------

void MnxImporter::createAccidentals(const mnx::sequence::Note& mnxNote, Note* note, Measure* measure)
{
    const auto accidentalDisplay = mnxNote.accidentalDisplay();
    bool forceAccidental = accidentalDisplay && accidentalDisplay->force();
    bool showAccidental = accidentalDisplay ? accidentalDisplay->show() : false;
    bool hasEnclosure = false;
    mnx::BracketEnclosureSymbol enclosureSymbol = mnx::BracketEnclosureSymbol::Parentheses;
    if (accidentalDisplay) {
        if (const auto enclosure = accidentalDisplay->enclosure()) {
            hasEnclosure = true;
            enclosureSymbol = enclosure->symbol();
        }
    }

    if (!forceAccidental) {
        if (!m_useAccidentalDisplay) {
            return;
        }
        IF_ASSERT_FAILED(measure) {
            return;
        }
        AccidentalVal accVal = tpc2alter(note->tpc());
        AccidentalVal currentVal = measure->findAccidental(note);
        // autoShow mirrors the default accidental state at this note before forcing any override.
        bool autoShow = accVal != currentVal;
        if (autoShow == showAccidental) {
            return;
        }
    }

    AccidentalVal accVal = tpc2alter(note->tpc());
    AccidentalType accType = Accidental::value2subtype(accVal);
    Accidental* accidental = Factory::createAccidental(note);
    accidental->setAccidentalType(accType);
    accidental->setRole(AccidentalRole::USER);
    accidental->setVisible(showAccidental);
    if (showAccidental && hasEnclosure) {
        accidental->setBracket(enclosureSymbol == mnx::BracketEnclosureSymbol::Parentheses
                               ? AccidentalBracket::PARENTHESIS
                               : AccidentalBracket::BRACKET);
    }
    note->add(accidental);
}

//---------------------------------------------------------
//   importRestProperties
//   Import rest properties.
//---------------------------------------------------------

//---------------------------------------------------------
//   importEnclosure
//   Enclose a note or rest in parentheses. It must already be in the score.
//---------------------------------------------------------

// MnxItem is an MNX note, kit note, rest, or full-measure rest, whose markings may carry an enclosure.
template<typename MnxItem>
static void importEnclosure(const MnxItem& mnxItem, EngravingItem* item)
{
    const auto markings = mnxItem.markings();
    const auto enclosure = markings ? markings->enclosure() : std::nullopt;
    if (!enclosure) {
        return;
    }
    if (enclosure->symbol() == mnx::BracketEnclosureSymbol::Brackets) {
        LOGI() << "MuseScore cannot enclose a " << item->typeName() << " in square brackets; using parentheses: "
               << mnxItem.pointer().to_string();
    }
    item->setParenthesesMode(ParenthesesMode::BOTH);
}

//---------------------------------------------------------
//   importNotehead
//   Apply an MNX notehead to a note. It must already be in its chord.
//---------------------------------------------------------

static void importNotehead(const mnx::sequence::NoteBase& mnxNote, Note* note)
{
    const auto mnxNotehead = mnxNote.notehead();
    if (!mnxNotehead) {
        return;
    }
    const NoteHeadGroup group = toMuseScoreNoteHeadGroup(mnxNotehead->shape());
    const NoteHeadType autoType = note->chord()->durationType().headType();
    if (const auto glyph = mnxNotehead->glyph()) {
        if (SymNames::symIdByName(glyph.value()) == SymId::noteheadNull) {
            // MuseScore has no empty head. A hidden note keeps its stem, beam and articulations.
            note->setHeadGroup(group);
            note->setVisible(false);
            return;
        }
        // The glyph names the head exactly, including a head type other than the duration's.
        if (const auto head = findMuseScoreNoteHead(glyph.value(), group, autoType)) {
            note->setHeadGroup(head->first);
            if (head->second != autoType) {
                note->setHeadType(head->second);
            }
            return;
        }
        LOGI() << "notehead glyph \"" << glyph.value() << "\" is not one MuseScore draws: " << mnxNote.pointer().to_string();
    }
    note->setHeadGroup(group);
}

void MnxImporter::importRestProperties(const mnx::sequence::Rest& mnxRest, Rest* rest)
{
    importEnclosure(mnxRest, rest);

    /// @todo Override rest positioning if MuseScore exposes a straightforward staff-line override for rests.
}

void MnxImporter::importRestProperties(const mnx::sequence::FullMeasureRest& mnxFullMeasureRest, Rest* rest)
{
    importEnclosure(mnxFullMeasureRest, rest);
}

//---------------------------------------------------------
//   emitGapRest
//   Emit a spacer (gap) rest for MNX space content.
//---------------------------------------------------------

Rest* MnxImporter::emitGapRest(Measure* measure, track_idx_t curTrackIdx,
                               const mnx::FractionValue& startTick, const mnx::FractionValue& duration,
                               Tuplet* tupletToAdd)
{
    Segment* segment = measure->getSegmentR(SegmentType::ChordRest, toMuseScoreFraction(startTick));
    TDuration d(toMuseScoreFraction(duration));
    if (!d.isValid()) {
        return nullptr;
    }
    Rest* rest = Factory::createRest(segment, d);
    rest->setDurationType(d);
    rest->setGap(true);
    rest->setTrack(curTrackIdx);
    rest->setTicks(rest->actualDurationType().fraction());
    segment->add(rest);
    if (tupletToAdd) {
        tupletToAdd->add(rest);
    }
    return rest;
}

//---------------------------------------------------------
//   createNote
//   Create a MuseScore note from an MNX note, applying transposition.
//---------------------------------------------------------

Note* MnxImporter::createNote(const mnx::sequence::Note& mnxNote, Chord* chord, Staff* baseStaff,
                              const Fraction& tick, int ottavaDisplacement, track_idx_t curTrackIdx)
{
    Note* note = Factory::createNote(chord);
    note->setTrack(curTrackIdx);
    auto pitch = mnxNote.pitch();
    NoteVal nval = toMuseScoreNoteVal(pitch, baseStaff->concertKey(tick), ottavaDisplacement);
    // calcTransposed accounts for MNX transposeWritten.
    NoteVal nvalTransposed = toMuseScoreNoteVal(pitch.calcTransposed(), baseStaff->key(tick), ottavaDisplacement);
    nval.tpc2 = nvalTransposed.tpc2;
    note->setNval(nval);
    chord->add(note);
    if (const auto markings = mnxNote.markings()) {
        auto addSlide = [&](ChordLineType type) {
            ChordLine* line = Factory::createChordLine(chord);
            line->setTrack(note->track());
            line->setChordLineType(type);
            line->setNote(note);
            chord->add(line);
        };
        if (const auto slide = markings->slideIn()) {
            addSlide(slide->type() == mnx::SlideIntoNoteType::Scoop ? ChordLineType::SCOOP : ChordLineType::PLOP);
        }
        if (const auto slide = markings->slideOut()) {
            addSlide(slide->type() == mnx::SlideOutOfNoteType::Falloff ? ChordLineType::FALL : ChordLineType::DOIT);
        }
    }
    m_mnxNoteToNote.emplace(mnxNote.pointer().to_string(), note);
    return note;
}

//---------------------------------------------------------
//   createTuplet
//   Create a MuseScore tuplet from an MNX tuplet container.
//---------------------------------------------------------

Tuplet* MnxImporter::createTuplet(const mnx::sequence::Tuplet& mnxTuplet, Measure* measure, track_idx_t curTrackIdx,
                                  const mnx::FractionValue& startTick)
{
    // MuseScore counts a tuplet in its inner note value: three eighths in the time of one quarter is 3:2 eighths.
    TDuration baseLen = toMuseScoreDuration(mnxTuplet.inner().duration());
    mnx::FractionValue ratioDivisor = mnxTuplet.outer() / mnxTuplet.inner().duration();
    if (!baseLen.isValid() || ratioDivisor.remainder() != 0) {
        LOGE() << "Unable to import tuplet at " << mnxTuplet.pointer().to_string();
        LOGE() << mnxTuplet.dump(2);
        return nullptr;
    }
    Fraction tupletRatio = Fraction(mnxTuplet.inner().multiple(), ratioDivisor.quotient());

    Tuplet* t = Factory::createTuplet(measure);
    t->setTrack(curTrackIdx);
    t->setTick(measure->tick() + toMuseScoreFraction(startTick));
    t->setRatio(tupletRatio);
    t->setBaseLen(baseLen);
    Fraction f = baseLen.fraction() * tupletRatio.denominator();
    t->setTicks(f.reduced());
    // options
    t->setNumberType(toMuseScoreTupletNumberType(mnxTuplet.showNumber()));
    t->setBracketType(toMuseScoreTupletBracketType(mnxTuplet.bracket()));
    t->setDirection(toMuseScoreDirectionV(mnxTuplet.placement()));
    return t;
}

//---------------------------------------------------------
//   createTremolo
//   Create a two-note tremolo from an MNX MultiNoteTremolo.
//---------------------------------------------------------

void MnxImporter::createTremolo(const mnx::sequence::MultiNoteTremolo& mnxTremolo,
                                Measure* measure, track_idx_t curTrackIdx,
                                const mnx::FractionValue& startTick, const mnx::FractionValue& endTick)
{
    const auto startTick2 = startTick + (endTick - startTick) / 2;
    engraving::Chord* c1 = measure->findChord(measure->tick() + toMuseScoreFraction(startTick), curTrackIdx);
    engraving::Chord* c2 = measure->findChord(measure->tick() + toMuseScoreFraction(startTick2), curTrackIdx);
    IF_ASSERT_FAILED(c1 && c2 && c1->ticks() == c2->ticks()) {
        LOGE() << "Unable to import tremolo at " << mnxTremolo.pointer().to_string();
        LOGE() << mnxTremolo.dump(2);
        return;
    }
    int tremoloBeamsNum = int(TremoloType::C8) - 1 + mnxTremolo.marks();
    tremoloBeamsNum = std::clamp(tremoloBeamsNum, int(TremoloType::C8), int(TremoloType::C256));
    if (tremoloBeamsNum <= c1->durationType().hooks()) {
        return; // no tremolo is possible
    }

    Fraction d = c1->ticks() / 2;
    c1->setDurationType(d.reduced());
    c1->setTicks(c1->actualDurationType().fraction());
    c2->setDurationType(c1->durationType());
    c2->setTicks(c1->ticks());

    if (m_useBeams && c1->durationType().hooks() > 0) {
        /// @todo revisit this when tremolo beaming is addressed by MNX
        // When m_useBeams is true, the importer explicitly sets every beam from MNX beam arrays,
        // leaving everything else unbeamed. However, MNX does not include tremolo events in those
        // arrays. This code beams each tremolo separately, as implied by the current MNX spec,
        // but there is an open issue about this with MNX.
        c1->setBeamMode(BeamMode::BEGIN);
        c2->setBeamMode(BeamMode::END);
    }

    TremoloTwoChord* tremolo = Factory::createTremoloTwoChord(c1);
    tremolo->setTremoloType(TremoloType(tremoloBeamsNum));
    tremolo->setTrack(curTrackIdx);
    tremolo->setVisible(c1->notes().front()->visible());
    tremolo->setChords(c1, c2);
    c1->setTremoloTwoChord(tremolo);
}

//---------------------------------------------------------
//   importEvent
//   Return the created ChordRest when importing an MNX event (nullptr if skipped).
//---------------------------------------------------------

ChordRest* MnxImporter::importEvent(const mnx::sequence::Event& event,
                                    track_idx_t curTrackIdx, Measure* measure, const mnx::FractionValue& startTick,
                                    const mnx::FractionValue& actualDuration,
                                    Tuplet* tuplet, TremoloTwoChord* activeTremolo)
{
    const TDuration d = toMuseScoreDuration(event.duration());
    if (!d.isValid()) {
        LOGW() << "Given ChordRest duration not supported in MuseScore";
        return nullptr;
    }

    const engraving::Fraction eventTick = toMuseScoreFraction(startTick);
    Segment* segment = measure->getSegmentR(SegmentType::ChordRest, eventTick);
    mnx::Sequence sequence = event.getSequence();

    ChordRest* cr = nullptr;
    const int eventStaff = event.staff_or(sequence.staff());
    int crossStaffMove = eventStaff - sequence.staff();
    staff_idx_t staffIdx = track2staff(curTrackIdx);
    Staff* baseStaff = m_score->staff(staffIdx);
    Staff* targetStaff = baseStaff;
    if (crossStaffMove != 0) {
        const staff_idx_t targetStaffIdxCandidate = static_cast<staff_idx_t>(int(staffIdx) + crossStaffMove);
        Staff* candidateStaff = m_score->staff(targetStaffIdxCandidate);
        const TrackRange basePartTrackRange = baseStaff->part()->trackRange();
        const bool canUseCandidate = candidateStaff && candidateStaff->visible()
                                     && candidateStaff->isLinked() == baseStaff->isLinked()
                                     && staff2track(staffIdx) >= basePartTrackRange.startTrack
                                     && staff2track(targetStaffIdxCandidate) < basePartTrackRange.endTrack
                                     && candidateStaff->staffType(eventTick)->group() == baseStaff->staffType(eventTick)->group();
        if (canUseCandidate) {
            targetStaff = candidateStaff;
        } else {
            crossStaffMove = 0;
        }
    }
    IF_ASSERT_FAILED(baseStaff && targetStaff) {
        LOGE() << "Event " << event.pointer().to_string() << " has invalid staff " << eventStaff << ".";
        return nullptr;
    }

    if (const auto& mnxRest = event.rest()) {
        Rest* rest = Factory::createRest(segment, d);
        cr = toChordRest(rest);
    } else {
        const auto& notes = event.notes();
        const auto& kitNotes = event.kitNotes();
        const int ottavaDisplacement = mnxDocument().getEntityMap().getOttavaShift(event);
        if ((notes && !notes->empty()) || (kitNotes && !kitNotes->empty())) {
            engraving::Chord* chord = Factory::createChord(segment);
            if (notes && !notes->empty()) {
                for (size_t i = 0; i < event.notes()->size(); i++) {
                    createNote(notes->at(i), chord, baseStaff, segment->tick(), ottavaDisplacement, curTrackIdx);
                }
            }
            if (kitNotes && !kitNotes->empty()) {
                const auto mnxPart = event.getEnclosingElement<mnx::Part>();
                const Drumset* drumset = targetStaff->part()->instrument(segment->tick())->drumset();
                for (const auto& kitNote : kitNotes.value()) {
                    int midiPitch = -1;
                    if (mnxPart) {
                        auto kitIt = m_mnxKitComponentToMidi.find({ mnxPart->calcArrayIndex(), kitNote.kitComponent() });
                        if (kitIt != m_mnxKitComponentToMidi.end()) {
                            midiPitch = kitIt->second;
                        }
                    }
                    if (!pitchIsValid(midiPitch)) {
                        LOGW() << "Kit note has unknown kit component \"" << kitNote.kitComponent()
                               << "\" at " << kitNote.pointer().to_string();
                        continue;
                    }
                    NoteVal nval;
                    nval.pitch = midiPitch;
                    if (drumset && drumset->isValid(midiPitch)) {
                        nval.headGroup = drumset->noteHead(midiPitch);
                    }
                    engraving::Note* note = Factory::createNote(chord);
                    note->setTrack(curTrackIdx);
                    note->setNval(nval);
                    chord->add(note);
                    m_mnxNoteToNote.emplace(kitNote.pointer().to_string(), note);
                }
            }
            if (chord->notes().empty()) {
                LOGW() << "Event " << event.pointer().to_string() << " has no valid notes.";
                delete chord;
                return nullptr;
            }
            if (const auto stemDir = event.stemDirection()) {
                chord->setStemDirection(stemDir.value() == mnx::StemDirection::Up ? DirectionV::UP : DirectionV::DOWN);
            }
            if (m_useBeams && d.hooks() > 0 && !mnxDocument().getEntityMap().tryGetBeam(event)) {
                chord->setBeamMode(BeamMode::NONE);
            }
            cr = toChordRest(chord);
        } else {
            LOGW() << "Event " << event.pointer().to_string() << " is neither rest nor chord.";
            return nullptr;
        }
    }
    cr->setDurationType(d);
    cr->setStaffMove(crossStaffMove);
    cr->setTrack(curTrackIdx);
    if (cr->durationType().isMeasure()) {
        cr->setTicks(measure->stretchedLen(baseStaff)); // baseStaff because that's the staff the cr 'belongs to'
    } else {
        cr->setTicks(cr->actualDurationType().fraction());
    }
    importMarkings(event, cr, toMuseScoreFraction(startTick + actualDuration), measure);
    if (!event.isGrace()) {
        segment->add(cr);
        if (tuplet) {
            tuplet->add(cr);
        }
        if (activeTremolo) {
            activeTremolo->add(cr);
        }
    }
    m_mnxEventToCR.emplace(event.pointer().to_string(), cr);
    return cr;
}

//---------------------------------------------------------
//   importNonGraceEvents
//   Import non-grace events and return true if any ChordRest was created.
//---------------------------------------------------------

bool MnxImporter::importNonGraceEvents(const mnx::Sequence& sequence, Measure* measure,
                                       track_idx_t curTrackIdx, GraceNeighborsMap& graceNeighbors)
{
    bool insertedCR = false;
    // Each entry is a tuplet that was created, with the MNX tuplet that opened it. A tuplet that
    // could not be created pushes nothing, so only the MNX tuplet that pushed an entry pops it.
    struct ActiveTuplet {
        std::string mnxPointer;
        Tuplet* tuplet = nullptr;
    };
    std::stack<ActiveTuplet> activeTuplets;
    const auto innermostTuplet = [&activeTuplets]() -> Tuplet* {
        return activeTuplets.empty() ? nullptr : activeTuplets.top().tuplet;
    };
    TremoloTwoChord* activeTremolo = nullptr;

    ChordRest* lastCR = nullptr;
    std::vector<std::string> pendingNext;

    // If the part is one of several that a performer plays, import only what lies where it is played.
    // Elsewhere MNX allows only rests and spaces, but a file may still have notes there.
    const auto mnxPart = sequence.getEnclosingElement<mnx::Part>();
    IF_ASSERT_FAILED(mnxPart) {
        return false;
    }
    const bool combined = isCombined(mnxPart.value());
    const auto isPlayed = [&](const mnx::FractionValue& start, const mnx::FractionValue& duration) {
        return !combined || isPlaying(mnxPart.value(), measure->tick() + toMuseScoreFraction(start),
                                      measure->tick() + toMuseScoreFraction(start + duration));
    };
    // Keeps a rest that is not played in its entirety for importCrossingRests, with the stretches of it in which
    // its part is played.
    const auto recordCrossingRest = [&](CrossingRest crossingRest) {
        const Fraction from = measure->tick() + toMuseScoreFraction(crossingRest.startTick);
        const Fraction to = from + toMuseScoreFraction(crossingRest.duration);
        for (const InstrumentRun& run : importedPartFor(mnxPart.value()).runs) {
            if (run.mnxPartIdx != mnxPart->calcArrayIndex()) {
                continue;
            }
            const Fraction playedFrom = std::max(from, run.from);
            const Fraction playedTo = run.to ? std::min(to, run.to.value()) : to;
            if (playedFrom < playedTo) {
                crossingRest.playedRanges.emplace_back(playedFrom, playedTo);
            }
        }
        if (!crossingRest.playedRanges.empty()) {
            m_crossingRests.push_back(std::move(crossingRest));
        }
    };

    mnx::util::SequenceWalkHooks hooks;
    hooks.onFullMeasure = [&](const mnx::Sequence&,
                              const mnx::sequence::FullMeasureRest& mnxFullMeasureRest,
                              const mnx::FractionValue& startTick,
                              const mnx::FractionValue& actualDuration,
                              mnx::util::SequenceWalkContext&) {
        if (!isPlayed(startTick, actualDuration)) {
            recordCrossingRest({ mnxFullMeasureRest, curTrackIdx, startTick, actualDuration, {} });
            return true;
        }
        if (Rest* rest = createFullMeasureRest(mnxFullMeasureRest, measure, curTrackIdx)) {
            lastCR = rest;
            insertedCR = true;
        }
        return true;
    };
    hooks.onItem = [&](const mnx::sequence::SequenceContentObject& item, const mnx::FractionValue& startDuration,
                       const mnx::FractionValue& expectedActualDuration, mnx::util::SequenceWalkContext& ctx) {
        if (!isPlayed(startDuration, expectedActualDuration)) {
            if (item.type() == mnx::sequence::Grace::ContentTypeValue) {
                // Grace notes just after the last note the part plays before a change belong to that note.
                const Fraction tick = measure->tick() + toMuseScoreFraction(ctx.elapsedTime);
                if (lastCR && instrumentRunAt(mnxPart.value(), tick - Fraction::eps())) {
                    graceNeighbors[item.pointer().to_string()] = { lastCR, nullptr };
                }
            } else if (item.calcHasNotes()) {
                LOGW() << "Skipping notes where their performer plays another part: " << item.pointer().to_string();
            }
            return mnx::util::SequenceWalkControl::SkipChildren;
        }
        if (item.type() == mnx::sequence::Grace::ContentTypeValue) {
            /// @todo refactor this if MuseScore allows grace notes to be normal.
            const auto grace = item.get<mnx::sequence::Grace>();
            const std::string key = grace.pointer().to_string();
            graceNeighbors[key] = { lastCR, nullptr }; // store prev neighbor
            pendingNext.push_back(key);
            return mnx::util::SequenceWalkControl::SkipChildren;
        } else if (item.type() == mnx::sequence::Tuplet::ContentTypeValue) {
            const auto mnxTuplet = item.get<mnx::sequence::Tuplet>();
            // MuseScore does not like tuplets that contain only gap rests, and a tuplet that cannot
            // be created cannot hold its content. Either way the tuplet becomes a single gap rest
            // in whatever encloses it, and its content is skipped.
            Tuplet* t = tupletHasOnlySpacesAndGraces(mnxTuplet) ? nullptr : createTuplet(mnxTuplet, measure, curTrackIdx, ctx.elapsedTime);
            if (!t) {
                emitGapRest(measure, curTrackIdx, ctx.elapsedTime, mnxTuplet.outer(), innermostTuplet());
                return mnx::util::SequenceWalkControl::SkipChildren;
            }
            if (Tuplet* parent = innermostTuplet()) {
                parent->add(t); // reparent tuplet
            }
            activeTuplets.push({ item.pointer().to_string(), t });
        } else if (item.type() == mnx::sequence::MultiNoteTremolo::ContentTypeValue) {
            const auto mnxTremolo = item.get<mnx::sequence::MultiNoteTremolo>();
            auto content = mnxTremolo.content();
            if (content.size() != 2) {
                LOGE() << "Tremolo at " << mnxTremolo.pointer().to_string() << " has " << content.size()
                       << " events and cannot be imported.";
                LOGE() << mnxTremolo.dump(2);
                return mnx::util::SequenceWalkControl::SkipChildren;
            }
            using MnxEv = mnx::sequence::Event;
            if (content[0].type() != MnxEv::ContentTypeValue || content[1].type() != MnxEv::ContentTypeValue) {
                LOGE() << "Tremolo at " << mnxTremolo.pointer().to_string() << " contains other content than events";
                LOGE() << mnxTremolo.dump(2);
                return mnx::util::SequenceWalkControl::SkipChildren;
            }
        } else if (item.type() == mnx::sequence::Space::ContentTypeValue) {
            // Note that if we are inside a tuplet (ctx.timeRatio != 1), we must emit a gap rest here.
            // For now, though, we emit a gap rest for *any* spacer, since that seems to be the intent of them.
            const auto mnxSpace = item.get<mnx::sequence::Space>();
            emitGapRest(measure, curTrackIdx, ctx.elapsedTime, mnxSpace.duration(), innermostTuplet());
        }
        return mnx::util::SequenceWalkControl::Continue;
    };
    hooks.onEvent = [&](const mnx::sequence::Event& event,
                        const mnx::FractionValue& startTick,
                        const mnx::FractionValue& actualDuration, mnx::util::SequenceWalkContext& ctx) {
        IF_ASSERT_FAILED(!ctx.inGrace) {
            LOGE() << "Encountered grace when processing non-grace.";
            return true;
        }
        if (!isPlayed(startTick, actualDuration)) {
            if (event.rest() && ctx.timeRatio == mnx::FractionValue(1)) {
                recordCrossingRest({ event, curTrackIdx, startTick, actualDuration, {} });
            }
            pendingNext.clear();
            return true;
        }
        updateLyricLineUsageForEvent(event, sequence, measure, curTrackIdx, startTick);
        if (ChordRest* cr = importEvent(event, curTrackIdx, measure, startTick, actualDuration, innermostTuplet(), activeTremolo)) {
            if (event.fermata()) {
                importFermata(event.fermata().value(), cr);
            }
            lastCR = cr;
            insertedCR = true;
            for (const auto& key : pendingNext) {
                auto it = graceNeighbors.find(key);
                if (it != graceNeighbors.end()) {
                    it->second.second = cr; // store next neighbor
                }
            }
            pendingNext.clear();
        }
        return true;
    };
    hooks.onAfterItem = [&](const mnx::sequence::SequenceContentObject& item, const mnx::FractionValue& startDuration,
                            const mnx::FractionValue& actualDuration, mnx::util::SequenceWalkContext& ctx) {
        if (item.type() == mnx::sequence::Tuplet::ContentTypeValue) {
            if (!activeTuplets.empty() && activeTuplets.top().mnxPointer == item.pointer().to_string()) {
                hideTrailingGapRests(activeTuplets.top().tuplet);
                activeTuplets.pop();
            }
        } else if (item.type() == mnx::sequence::MultiNoteTremolo::ContentTypeValue) {
            if (!isPlayed(startDuration, actualDuration)) {
                return;
            }
            createTremolo(item.get<mnx::sequence::MultiNoteTremolo>(), measure, curTrackIdx, startDuration, ctx.elapsedTime);
        }
    };

    mnx::util::walkSequenceContent(sequence, hooks);

    return insertedCR;
}

//---------------------------------------------------------
//   importGraceEvents
//   Import grace-note events using neighbor context.
//---------------------------------------------------------

void MnxImporter::importGraceEvents(const mnx::Sequence& sequence, Measure* measure,
                                    track_idx_t curTrackIdx, const GraceNeighborsMap& graceNeighbors)
{
    mnx::util::SequenceWalkHooks hooks;
    hooks.onEvent = [&](const mnx::sequence::Event& event,
                        const mnx::FractionValue& startTick,
                        const mnx::FractionValue& actualDuration, mnx::util::SequenceWalkContext& ctx) {
        if (ctx.inGrace) {
            if (event.rest()) {
                LOGW() << "encountered unsupported grace note rest at " << event.pointer().to_string();
                return true;
            }
            auto grace = event.container<mnx::sequence::Grace>();
            auto [leftNeighbor, rightNeighbor] = muse::value(graceNeighbors, grace.pointer().to_string());
            const bool useRight = rightNeighbor && rightNeighbor->isChord();
            const bool useLeft = !useRight && leftNeighbor && leftNeighbor->isChord();
            if (useRight || useLeft) {
                if (ChordRest* cr = importEvent(event, curTrackIdx, measure, startTick, actualDuration, nullptr, nullptr)) {
                    engraving::Chord* gc = toChord(cr);
                    TDuration d = gc->durationType();
                    if (useRight && grace.slash() && grace.content().size() == 1) {
                        gc->setNoteType(engraving::NoteType::ACCIACCATURA);
                    } else {
                        gc->setNoteType(duraTypeToGraceNoteType(d.type(), useLeft));
                        gc->setShowStemSlash(grace.slash());
                    }
                    Chord* graceParent = nullptr;
                    if (useRight) {
                        graceParent = toChord(rightNeighbor);
                        gc->setGraceIndex(graceParent->graceNotesBefore().size());
                        graceParent->add(gc);
                    } else if (useLeft) {
                        graceParent = toChord(leftNeighbor);
                        gc->setGraceIndex(0);
                        graceParent->add(gc);
                    }
                    if (event.fermata()) {
                        DO_ASSERT_X(graceParent, "no parent found for grace note");
                        if (graceParent) {
                            importFermata(event.fermata().value(), graceParent);
                        }
                    }
                }
            }
        }
        return true;
    };

    mnx::util::walkSequenceContent(sequence, hooks);
}

//---------------------------------------------------------
//   importSequences
//   Import all sequences for a part measure into a MuseScore measure.
//---------------------------------------------------------

void MnxImporter::importSequences(const mnx::Part& mnxPart, const mnx::part::Measure& partMeasure,
                                  Measure* measure)
{
    auto& sequenceTracks = m_partMeasureSequenceTracks[partMeasure.pointer().to_string()];
    sequenceTracks.clear();

    struct SequenceVoice {
        mnx::Sequence sequence;
        staff_idx_t staffIdx = muse::nidx;
        voice_idx_t voice = muse::nidx;
        DirectionV forcedStem = DirectionV::AUTO;
    };
    std::vector<SequenceVoice> sequenceVoices;
    std::vector<std::array<bool, VOICES> > usedVoices(mnxPart.staves());

    for (const auto& sequence : partMeasure.sequences()) {
        if (sequence.staff() > mnxPart.staves()) {
            LOGE() << "Sequence " << sequence.pointer().to_string()
                   << " specifies non-existent staff " << sequence.staff()
                   << " for MNX part at " << mnxPart.pointer().to_string() << ".";
            continue;
        }
        const staff_idx_t curStaffIdx = muse::value(m_mnxPartStaffToStaff,
                                                    std::make_pair(mnxPart.calcArrayIndex(), sequence.staff()),
                                                    muse::nidx);
        IF_ASSERT_FAILED(curStaffIdx != muse::nidx) {
            LOGE() << "Sequence " << sequence.pointer().to_string()
                   << " specifies unmapped staff " << sequence.staff()
                   << " for MNX part at " << mnxPart.pointer().to_string() << ".";
            return;
        }
        sequenceVoices.push_back({ sequence, curStaffIdx });
    }

    // Assign voices. Sequences hinted as upper have first choice of voices 1 and 3, and those
    // hinted as lower of voices 2 and 4, which are where MuseScore points stems up and down.
    // Unhinted sequences take whatever is left.
    const auto takeVoice = [&](SequenceVoice& sv, std::initializer_list<voice_idx_t> candidates) {
        auto& used = usedVoices[static_cast<size_t>(sv.sequence.staff() - 1)];
        for (const voice_idx_t voice : candidates) {
            if (!used[voice]) {
                used[voice] = true;
                sv.voice = voice;
                return true;
            }
        }
        return false;
    };
    const auto warnTooManyVoices = [&](const SequenceVoice& sv) {
        LOGW() << "Part measure " << partMeasure.pointer().to_string()
               << " contains too many voices for staff " << sv.sequence.staff() << ". This sequence is skipped.";
    };
    for (SequenceVoice& sv : sequenceVoices) {
        const mnx::DirectionHint hint = sv.sequence.directionHint();
        if (hint == mnx::DirectionHint::Auto) {
            continue;
        }
        const bool isUpper = hint == mnx::DirectionHint::Upper;
        if (isUpper ? takeVoice(sv, { 0, 2 }) : takeVoice(sv, { 1, 3 })) {
            continue;
        }
        // Its voice points stems the other way, so hold them to the hint.
        if (takeVoice(sv, { 0, 1, 2, 3 })) {
            sv.forcedStem = isUpper ? DirectionV::UP : DirectionV::DOWN;
        } else {
            warnTooManyVoices(sv);
        }
    }
    for (SequenceVoice& sv : sequenceVoices) {
        if (sv.sequence.directionHint() == mnx::DirectionHint::Auto && !takeVoice(sv, { 0, 1, 2, 3 })) {
            warnTooManyVoices(sv);
        }
    }

    // pass1: import non-grace-note events to ChordRest
    for (const SequenceVoice& sv : sequenceVoices) {
        if (sv.voice == muse::nidx) {
            continue;
        }
        const track_idx_t curTrackIdx = staff2track(sv.staffIdx, sv.voice);
        GraceNeighborsMap graceNeighbors;
        if (importNonGraceEvents(sv.sequence, measure, curTrackIdx, graceNeighbors)) {
            importGraceEvents(sv.sequence, measure, curTrackIdx, graceNeighbors); // if MuseScore refactors graces, maybe we don't need this.
            sequenceTracks.emplace(sv.sequence.pointer().to_string(), curTrackIdx);
            m_importedVoices[sv.staffIdx][sv.voice] = true;
            if (sv.forcedStem != DirectionV::AUTO) {
                for (Segment* segment = measure->first(SegmentType::ChordRest); segment;
                     segment = segment->next(SegmentType::ChordRest)) {
                    EngravingItem* item = segment->element(curTrackIdx);
                    if (item && item->isChord() && toChord(item)->stemDirection() == DirectionV::AUTO) {
                        toChord(item)->setStemDirection(sv.forcedStem);
                    }
                }
            }
        }
    }

    if (isPlaying(mnxPart, measure->tick(), measure->endTick())) {
        fillMeasure(importedPartFor(mnxPart).part, measure); // otherwise importPartMeasures does, once every part is in
    }
}

//---------------------------------------------------------
//   fillMeasure
//   Fill the holes in a part's voices in a measure with rests, once all of its music is in.
//---------------------------------------------------------

void MnxImporter::fillMeasure(const Part* part, Measure* measure)
{
    for (const Staff* staff : part->staves()) {
        const staff_idx_t staffIdx = staff->idx();
        // A staff whose only sequences are lower voices has nothing in voice 1. MNX draws nothing
        // there, so fill it with a hidden full-measure rest rather than the visible one
        // checkMeasure would add. The exporter omits hidden full-measure rests, so this round-trips.
        const std::array<bool, VOICES> imported = muse::value(m_importedVoices, staffIdx);
        const Segment* startSegment = measure->findSegmentR(SegmentType::ChordRest, Fraction(0, 1));
        const bool voice1Occupied = startSegment && startSegment->element(staff2track(staffIdx));
        if (!imported[0] && !voice1Occupied && std::any_of(imported.begin(), imported.end(), [](bool v) { return v; })) {
            createHiddenMeasureRest(measure, staffIdx);
        }
        // The instrument may use fewer staves than the part has.
        measure->checkMeasure(staffIdx);
    }
}

//---------------------------------------------------------
//   createFullMeasureRest
//   Create a full-measure rest from an MNX one, with its enclosure and fermata.
//---------------------------------------------------------

Rest* MnxImporter::createFullMeasureRest(const mnx::sequence::FullMeasureRest& mnxFullMeasureRest, Measure* measure, track_idx_t track)
{
    Staff* staff = m_score->staff(track2staff(track));
    IF_ASSERT_FAILED(staff) {
        LOGE() << "Unable to resolve staff for full-measure rest at " << mnxFullMeasureRest.pointer().to_string();
        return nullptr;
    }
    Segment* segment = measure->getSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    Rest* rest = Factory::createRest(segment, TDuration(DurationType::V_MEASURE));
    rest->setDurationType(TDuration(DurationType::V_MEASURE));
    rest->setTrack(track);
    rest->setTicks(measure->stretchedLen(staff));
    segment->add(rest);
    importRestProperties(mnxFullMeasureRest, rest);
    if (mnxFullMeasureRest.fermata()) {
        importFermata(mnxFullMeasureRest.fermata().value(), rest);
    }
    return rest;
}

//---------------------------------------------------------
//   createHiddenMeasureRest
//   Put a hidden full-measure rest in voice 1.
//---------------------------------------------------------

void MnxImporter::createHiddenMeasureRest(Measure* measure, staff_idx_t staffIdx)
{
    Segment* segment = measure->getSegmentR(SegmentType::ChordRest, Fraction(0, 1));
    Rest* rest = Factory::createRest(segment, TDuration(DurationType::V_MEASURE));
    rest->setDurationType(TDuration(DurationType::V_MEASURE));
    rest->setTrack(staff2track(staffIdx));
    rest->setTicks(measure->stretchedLen(m_score->staff(staffIdx)));
    rest->setVisible(false);
    segment->add(rest);
}

// Recover the concrete type because dynamics arrays store base wrappers by value.
static std::optional<mnx::DynamicValue> dynamicValue(const mnx::part::DynamicGroupBase& dynamic)
{
    if (dynamic.type() == mnx::part::DynamicAccent::ContentTypeValue) {
        return dynamic.get<mnx::part::DynamicAccent>().value();
    }
    if (dynamic.type() == mnx::part::DynamicImmediate::ContentTypeValue) {
        return dynamic.get<mnx::part::DynamicImmediate>().value();
    }
    if (dynamic.type() == mnx::part::DynamicRelative::ContentTypeValue) {
        return dynamic.get<mnx::part::DynamicRelative>().value();
    }
    return dynamic.get<mnx::part::DynamicGradual>().value();
}

static bool calcHasImmediateText(const mnx::part::DynamicGroupBase& dynamic)
{
    if (dynamic.type() == mnx::part::DynamicGradual::ContentTypeValue) {
        return dynamic.get<mnx::part::DynamicGradual>().calcHasImmediateText();
    }
    return true;
}

// Describes an MNX dynamic in the terms toMuseScoreDynamicType() understands, so that a
// dynamic MuseScore's text parser did not recognize can still be classified from what MNX
// actually said about it.
static MnxDynamicMapping mnxDynamicMapping(const mnx::part::DynamicGroupBase& mnxDynamic,
                                           const std::optional<mnx::part::DynamicAccent>& mnxAccent)
{
    MnxDynamicMapping mapping;
    mapping.value = dynamicValue(mnxDynamic);
    if (mnxAccent) {
        mapping.isAccent = true;
        mapping.residualValue = mnxAccent->residualValue();
        mapping.accentPrefix = mnxAccent->accentPrefix();
        mapping.accentSuffix = mnxAccent->accentSuffix();
    }
    return mapping;
}

//---------------------------------------------------------
//   resolveAnchor
//   Resolve the staff, track, and voice assignment of a dynamic or positioned text.
//---------------------------------------------------------

template<typename MnxItem>
std::optional<MnxImporter::MnxAnchor> MnxImporter::resolveAnchor(const mnx::part::Measure& mnxMeasure, const mnx::Part& mnxPart,
                                                                 const MnxItem& mnxItem)
{
    MnxAnchor anchor;
    anchor.placement = mnxItem.placement();

    // Without an explicit staff the item applies to the whole part, but MuseScore still anchors
    // it to one staff. Placement decides which.
    const std::optional<int> explicitStaff = mnxItem.staff();
    const int staffNum = explicitStaff.value_or(anchor.placement == mnx::MultiStaffPlacement::Below ? mnxPart.staves() : 1);
    anchor.staffIdx = muse::value(m_mnxPartStaffToStaff, std::make_pair(mnxPart.calcArrayIndex(), staffNum), muse::nidx);
    if (anchor.staffIdx == muse::nidx) {
        LOGW() << "staff " << staffNum << " is out of range for " << mnxItem.pointer().to_string();
        return std::nullopt;
    }
    anchor.track = staff2track(anchor.staffIdx);

    if (const auto mnxVoiceId = mnxItem.voice()) {
        if (const auto resolvedTrack = resolveVoiceTrack(mnxMeasure, anchor.staffIdx, mnxVoiceId.value())) {
            anchor.track = resolvedTrack.value();
            anchor.voiceAssignment = VoiceAssignment::CURRENT_VOICE_ONLY;
            return anchor;
        }
        LOGI() << "voice \"" << mnxVoiceId.value() << "\" has no sequence on its staff: " << mnxItem.pointer().to_string();
    }
    anchor.voiceAssignment = explicitStaff ? VoiceAssignment::ALL_VOICE_IN_STAFF : VoiceAssignment::ALL_VOICE_IN_INSTRUMENT;
    return anchor;
}

//---------------------------------------------------------
//   applyAnchor
//   Apply the placement and voice assignment of a dynamic or positioned text.
//---------------------------------------------------------

void MnxImporter::applyAnchor(EngravingItem* item, const mnx::Part& mnxPart, const MnxAnchor& anchor)
{
    IF_ASSERT_FAILED(item) {
        return;
    }

    if (!item->hasVoiceAssignmentProperties()) {
        // Staff text belongs to one staff and voice, and is placed by placement rather than direction.
        switch (anchor.placement) {
        case mnx::MultiStaffPlacement::Above:
            setAndStyleProperty(item, Pid::PLACEMENT, PlacementV::ABOVE);
            break;
        case mnx::MultiStaffPlacement::Below:
            setAndStyleProperty(item, Pid::PLACEMENT, PlacementV::BELOW);
            break;
        case mnx::MultiStaffPlacement::Between:
            LOGI() << item->typeName() << " cannot be centered between staves; using its default placement.";
            break;
        case mnx::MultiStaffPlacement::Auto:
            break;
        }
        return;
    }

    // Layout derives these items' placement from their direction.
    switch (anchor.placement) {
    case mnx::MultiStaffPlacement::Above:
        setAndStyleProperty(item, Pid::DIRECTION, DirectionV::UP);
        setAndStyleProperty(item, Pid::CENTER_BETWEEN_STAVES, AutoOnOff::OFF);
        break;
    case mnx::MultiStaffPlacement::Below:
        setAndStyleProperty(item, Pid::DIRECTION, DirectionV::DOWN);
        setAndStyleProperty(item, Pid::CENTER_BETWEEN_STAVES, AutoOnOff::OFF);
        break;
    case mnx::MultiStaffPlacement::Between:
        setAndStyleProperty(item, Pid::DIRECTION, DirectionV::AUTO);
        if (mnxPart.staves() > 1) {
            setAndStyleProperty(item, Pid::CENTER_BETWEEN_STAVES, AutoOnOff::ON);
        }
        break;
    case mnx::MultiStaffPlacement::Auto:
        break;
    }
    item->setProperty(Pid::VOICE_ASSIGNMENT, anchor.voiceAssignment);
}

void MnxImporter::createDynamic(const mnx::part::DynamicGroupBase& mnxDynamic, Segment* segment, const mnx::Part& mnxPart,
                                const MnxAnchor& anchor)
{
    IF_ASSERT_FAILED(segment) {
        return;
    }

    Dynamic* dyn = Factory::createDynamic(segment);
    dyn->setTrack(anchor.track);

    // An accent spells itself out as accentPrefix + value + accentSuffix + residualValue.
    // Only DynamicAccent carries those, and iterating a dynamics array yields the base class
    // by value, so the concrete type has to be recovered before they can be read.
    const auto mnxAccent = mnxDynamic.type() == mnx::part::DynamicAccent::ContentTypeValue
                           ? std::make_optional(mnxDynamic.get<mnx::part::DynamicAccent>())
                           : std::nullopt;
    const std::optional<mnx::DynamicValue> residualValue = mnxAccent ? mnxAccent->residualValue() : std::nullopt;

    String dynamicText = String::fromStdString(mnxDynamic.prefix_or({}));
    auto appendGlyph = [&](const std::string& glyphName) {
        if (!glyphName.empty()) {
            dynamicText += u"<sym>" + String::fromStdString(glyphName) + u"</sym>";
        }
    };
    // Prefer glyphs over value. MNX can now spell out every dynamic MuseScore has a type for,
    // so glyphs no longer stand in for a value MNX cannot express, but they still describe the
    // exact representation the source document uses and override the default one derived from
    // the value. Only when they are absent do we spell the dynamic out ourselves.
    if (const auto glyphs = mnxDynamic.glyphs(); glyphs&& !glyphs->empty()) {
        if (!dynamicText.empty()) {
            dynamicText += u" ";
        }
        for (const auto& glyph : glyphs.value()) {
            appendGlyph(glyph);
        }
    } else if (dynamicValue(mnxDynamic) || residualValue) {
        if (!dynamicText.empty()) {
            dynamicText += u" ";
        }
        auto appendValueGlyphs = [&](std::optional<mnx::DynamicValue> val) {
            if (val) {
                for (const auto& glyphName : toMuseScoreDynamicGlyphNames(val.value())) {
                    appendGlyph(glyphName);
                }
            }
        };
        // Spelling the dynamic with SMuFL glyphs rather than letters lets MuseScore
        // recognize the combinations it knows (it compares against its own glyph strings),
        // and leaves recoverable glyphs behind for the ones it does not.
        if (mnxAccent) {
            appendGlyph(toMuseScoreDynamicGlyphName(mnxAccent->accentPrefix()));
        }
        appendValueGlyphs(dynamicValue(mnxDynamic));
        if (mnxAccent) {
            appendGlyph(toMuseScoreDynamicGlyphName(mnxAccent->accentSuffix()));
        }
        appendValueGlyphs(residualValue);
    }

    if (mnxDynamic.suffix()) {
        if (!dynamicText.empty()) {
            dynamicText += u" ";
        }
        dynamicText += String::fromStdString(mnxDynamic.suffix().value());
    }

    dyn->setDynamicType(dynamicText);
    /// @todo If mnx adds an "other" type, we should leave our type as other and remove
    /// this if statement.
    // MuseScore classifies by spelling, so a marking it renders but cannot name (a ligature
    // such as "pppp", say) arrives as OTHER. Reclassify from what MNX said about the dynamic,
    // but only when those components name a MuseScore type exactly. A spelling MuseScore has
    // no type for, such as "sfzp" or "ffz", stays OTHER rather than being filed under a type
    // that drops half of it.
    if (dyn->dynamicType() == DynamicType::OTHER) {
        if (const auto type = toMuseScoreDynamicType(mnxDynamicMapping(mnxDynamic, mnxAccent))) {
            dyn->setDynamicType(type.value());
        }
    }
    applyAnchor(dyn, mnxPart, anchor);
    segment->add(dyn);
}

void MnxImporter::createHairpin(const mnx::part::DynamicGradual& mnxHairpin, Segment* segment, const mnx::Part& mnxPart,
                                const MnxAnchor& anchor)
{
    if (!segment) {
        return;
    }

    const auto endMeasure = mnxDocument().getEntityMap().tryGet<mnx::global::Measure>(mnxHairpin.end().measure());
    if (!endMeasure.has_value()) {
        LOGW() << "hairpin end measure not found for " << mnxHairpin.pointer().to_string();
        return;
    }
    Measure* targetMeasure = tryMnxMeasureToMeasure(endMeasure->calcArrayIndex());
    if (!targetMeasure) {
        LOGW() << "hairpin end measure could not be resolved to a MuseScore measure for "
               << mnxHairpin.pointer().to_string();
        return;
    }

    Fraction endTick = positionToTick(targetMeasure, mnxHairpin.end().position().fraction());
    // A hairpin never reaches into the music of the next instrument.
    const InstrumentRun* run = instrumentRunAt(mnxPart, segment->tick());
    if (run && run->to && endTick > run->to.value()) {
        endTick = run->to.value();
    }
    if (endTick <= segment->tick()) {
        LOGW() << "hairpin end tick is not after start tick for " << mnxHairpin.pointer().to_string();
        return;
    }

    // A hairpin may finish on a different staff of the same part than it started on.
    const track_idx_t curTrackIdx = anchor.track;
    track_idx_t endTrackIdx = curTrackIdx;
    if (const auto staffEnd = mnxHairpin.staffEnd()) {
        if (staffEnd.value() >= 1 && staffEnd.value() <= mnxPart.staves()) {
            endTrackIdx = staff2track(mnxPartStaffToStaffIdx(mnxPart, staffEnd.value()), curTrackIdx % VOICES);
        } else {
            LOGW() << "hairpin staffEnd " << staffEnd.value() << " is out of range for "
                   << mnxHairpin.pointer().to_string();
        }
    }

    Hairpin* hairpin = Factory::createHairpin(m_score->dummy());
    hairpin->setHairpinType(mnxHairpin.wedgeType() == mnx::DynamicWedgeType::Increasing
                            ? HairpinType::CRESC_HAIRPIN
                            : HairpinType::DIM_HAIRPIN);
    hairpin->setTrack(curTrackIdx);
    hairpin->setTrack2(endTrackIdx);
    hairpin->setTick(segment->tick());
    hairpin->setTick2(endTick);

    applyAnchor(hairpin, mnxPart, anchor);

    m_score->addElement(hairpin);
}

std::optional<track_idx_t> MnxImporter::resolveVoiceTrack(const mnx::part::Measure& mnxMeasure,
                                                          staff_idx_t staffIdx,
                                                          const std::string& mnxVoiceId)
{
    const auto measureIt = m_partMeasureSequenceTracks.find(mnxMeasure.pointer().to_string());
    if (measureIt == m_partMeasureSequenceTracks.end()) {
        return std::nullopt;
    }

    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();
    IF_ASSERT_FAILED(part) {
        LOGE() << "part not found for measure " << mnxMeasure.pointer().to_string();
        return std::nullopt;
    }

    for (const auto& sequence : mnxMeasure.sequences()) {
        if (mnxPartStaffToStaffIdx(part.value(), sequence.staff()) != staffIdx) {
            continue;
        }

        const auto sequenceVoice = sequence.voice();
        if (!sequenceVoice || sequenceVoice.value() != mnxVoiceId) {
            continue;
        }

        const auto sequenceIt = measureIt->second.find(sequence.pointer().to_string());
        if (sequenceIt != measureIt->second.end()) {
            return sequenceIt->second;
        }
        break;
    }

    return std::nullopt;
}

//---------------------------------------------------------
//   positionToTick
//   Convert a position in a measure to an absolute tick, using an existing segment where there is one.
//---------------------------------------------------------

Fraction MnxImporter::positionToTick(const Measure* measure, const mnx::FractionValue& position)
{
    const Fraction rTick = toMuseScoreFraction(position);
    // Segment lengths are exact fractions, but some code converts them to integer ticks with Fraction::ticks(), which
    // rounds to the nearest tick. There are 480 ticks per quarter note (Constants::DIVISION). Where the distance between
    // two positions converts to 0 ticks (less than half a tick), a segment at each would leave the first one with no
    // length in that code.
    Fraction result = rTick;
    std::optional<Fraction> closest;
    const auto consider = [&](const Fraction& candidate) {
        const Fraction distance = (rTick - candidate).absValue();
        if (distance.ticks() == 0 && (!closest || distance < closest.value())) {
            closest = distance;
            result = candidate;
        }
    };
    for (const Segment* segment = measure->first(SegmentType::Duration); segment; segment = segment->next(SegmentType::Duration)) {
        consider(segment->rtick());
    }
    consider(measure->ticks());
    return measure->tick() + result;
}

//---------------------------------------------------------
//   createDynamics
//   Create MuseScore dynamics from MNX part-measure dynamics.
//---------------------------------------------------------

void MnxImporter::createDynamics(const mnx::part::Measure& mnxMeasure, Measure* measure)
{
    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();
    if (const auto mnxDynamics = mnxMeasure.dynamics()) {
        for (const auto& mnxDynamic : mnxDynamics.value()) {
            const auto anchor = resolveAnchor(mnxMeasure, part.value(), mnxDynamic);
            if (!anchor) {
                continue;
            }

            const Fraction tick = positionToTick(measure, mnxDynamic.position().fraction());
            if (!checkPlaying(part.value(), tick, mnxDynamic)) {
                continue;
            }
            Segment* s = measure->getChordRestOrTimeTickSegment(tick);

            if (calcHasImmediateText(mnxDynamic)) {
                createDynamic(mnxDynamic, s, part.value(), anchor.value());
            }

            if (mnxDynamic.type() == mnx::part::DynamicGradual::ContentTypeValue) {
                const auto mnxHairpin = mnxDynamic.get<mnx::part::DynamicGradual>();
                createHairpin(mnxHairpin, s, part.value(), anchor.value());
            }
        }
    }
}

//---------------------------------------------------------
//   createPositionedTexts
//   Create MuseScore staff text and expressions from MNX positioned text.
//---------------------------------------------------------

void MnxImporter::createPositionedTexts(const mnx::part::Measure& mnxMeasure, Measure* measure)
{
    const auto mnxTexts = mnxMeasure.text();
    if (!mnxTexts) {
        return;
    }
    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();
    IF_ASSERT_FAILED(part) {
        LOGE() << "part not found for measure " << mnxMeasure.pointer().to_string();
        return;
    }

    for (const auto& mnxText : mnxTexts.value()) {
        const MnxTextChunks chunks = readMnxFormattedText(mnxText.text());
        if (chunks.empty()) {
            LOGI() << "text has no content that can be imported: " << mnxText.pointer().to_string();
            continue;
        }
        const auto anchor = resolveAnchor(mnxMeasure, part.value(), mnxText);
        if (!anchor) {
            continue;
        }

        const Fraction tick = mnxText.position() ? positionToTick(measure, mnxText.position()->fraction()) : measure->tick();
        if (!checkPlaying(part.value(), tick, mnxText)) {
            continue;
        }
        if (mnxText.type() == mnx::TextType::General) {
            // Text just where an instrument change is, such as "To Piccolo", belongs to the change.
            InstrumentRun* run = instrumentRunAt(part.value(), tick);
            if (run && run->textlessChange && run->from == tick) {
                InstrumentChange* change = run->textlessChange;
                run->textlessChange = nullptr;
                change->setTrack(anchor->track);
                change->setXmlText(mnxTextChunksToXmlText(chunks));
                change->setVisible(true);
                applyAnchor(change, part.value(), anchor.value());
                continue;
            }
        }
        Segment* segment = measure->getChordRestOrTimeTickSegment(tick);

        TextBase* text = nullptr;
        switch (mnxText.type()) {
        case mnx::TextType::General:
            text = Factory::createStaffText(segment);
            break;
        case mnx::TextType::Expression:
            text = Factory::createExpression(segment);
            break;
        }
        if (!text) {
            LOGW() << "unsupported text type for " << mnxText.pointer().to_string();
            continue;
        }

        text->setTrack(anchor->track);
        text->setXmlText(mnxTextChunksToXmlText(chunks));
        applyAnchor(text, part.value(), anchor.value());
        segment->add(text);
    }
}

//---------------------------------------------------------
//   createOttavas
//   Create MuseScore ottava spanners from MNX ottavas.
//---------------------------------------------------------

void MnxImporter::createOttavas(const mnx::part::Measure& mnxMeasure, Measure* measure)
{
    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();
    if (const auto mnxOttavas = mnxMeasure.ottavas()) {
        for (const auto& mnxOttava : mnxOttavas.value()) {
            staff_idx_t staffIdx = muse::value(m_mnxPartStaffToStaff,
                                               std::make_pair(part->calcArrayIndex(), mnxOttava.staff()),
                                               muse::nidx);
            IF_ASSERT_FAILED(staffIdx != muse::nidx) {
                LOGE() << "staff idx not found for part " << part->pointer().to_string();
                continue;
            }
            const Fraction startTick = positionToTick(measure, mnxOttava.position().fraction());
            if (!checkPlaying(part.value(), startTick, mnxOttava)) {
                continue;
            }
            const auto mnxEndMeasure = mnxDocument().getEntityMap().get<mnx::global::Measure>(mnxOttava.end().measure());
            Measure* endMeasure = mnxMeasureToMeasure(mnxEndMeasure.calcArrayIndex());
            Fraction endTick = positionToTick(endMeasure, mnxOttava.end().position().fraction());
            // An ottava never reaches into the music of the next instrument.
            const std::optional<Fraction> instrumentEnd = instrumentRunAt(part.value(), startTick)->to;
            const bool endsWithInstrument = instrumentEnd && endTick >= instrumentEnd.value();
            if (endsWithInstrument) {
                if (endTick > instrumentEnd.value()) {
                    LOGW() << "Ottava runs past an instrument change and is cut there: " << mnxOttava.pointer().to_string();
                }
                endTick = instrumentEnd.value();
            }
            bool endsOnBarline = false;
            if (Measure* endPlus1 = endMeasure->nextMeasure()) {
                endsOnBarline = endPlus1->tick() == endTick;
            }
            /// @todo map ottava.voice() to a relative track other than 0, if MuseScore decides to implements it.
            track_idx_t curTrackIdx = staff2track(staffIdx);

            Ottava* ottava = Factory::createOttava(m_score->dummy());
            ottava->setTrack(curTrackIdx);
            ottava->setTrack2(curTrackIdx);
            ottava->setTick(startTick);
            ottava->setTick2(endTick);
            const OttavaType ottavaType = toMuseScoreOttavaType(mnxOttava.value());
            setAndStyleProperty(ottava, Pid::OTTAVA_TYPE, int(ottavaType));
            if (!endsOnBarline && !endsWithInstrument) {
                // ottavas in MNX include any event that starts on the endTick
                ChordRest* endCr = nullptr;
                for (track_idx_t voiceIdx = 0; voiceIdx < VOICES; voiceIdx++) {
                    ChordRest* cr = m_score->findCR(endTick, curTrackIdx + voiceIdx);
                    if (!cr) {
                        continue;
                    }
                    if (!endCr) {
                        endCr = cr;
                    } else if (endCr->endTick() > cr->endTick()) {
                        endCr = cr;
                    }
                }
                if (endCr) {
                    ottava->setEndElement(endCr);
                    ottava->setTick2(endCr->endTick());
                }
            }
            m_score->addElement(ottava);
        }
    }
}

//---------------------------------------------------------
//   createBeams
//   Apply MuseScore beam modes based on MNX beam definitions.
//---------------------------------------------------------

void MnxImporter::createBeams(const mnx::part::Measure& mnxMeasure)
{
    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();
    const bool combined = part && isCombined(part.value());
    if (const auto beams = mnxMeasure.beams()) {
        for (const auto& beam : beams.value()) {
            const auto events = beam.events();
            if (combined && std::any_of(events.begin(), events.end(), [this](const auto& id) { return !mnxEventIdToCR(id); })) {
                LOGW() << "Skipping a beam with events that were not imported: " << beam.pointer().to_string();
                continue;
            }
            std::vector<ChordRest*> beamElements;
            DirectionV beamDirection = DirectionV::AUTO;
            for (size_t x = 0; x < events.size(); x++) {
                const auto& eventId = events[x];
                const auto mnxEvent = mnxDocument().getEntityMap().tryGet<mnx::sequence::Event>(eventId);
                if (beamDirection == DirectionV::AUTO && mnxEvent) {
                    if (const auto stemDir = mnxEvent->stemDirection()) {
                        beamDirection = stemDir.value() == mnx::StemDirection::Up ? DirectionV::UP : DirectionV::DOWN;
                    }
                }
                ChordRest* cr = mnxEventIdToCR(eventId);
                IF_ASSERT_FAILED(cr) {
                    LOGE() << "encountered unmapped event " << eventId << " in beam " << beam.pointer().to_string();
                    LOGE() << beam.dump(2);
                    continue;
                }
                beamElements.push_back(cr);
                if (beamDirection == DirectionV::AUTO && cr->isChord()) {
                    beamDirection = toChord(cr)->stemDirection();
                }
                if (events.size() == 1) {
                    cr->setBeamMode(BeamMode::NONE); // MuseScore does not have singleton beams
                } else if (x == 0) {
                    cr->setBeamMode(BeamMode::BEGIN);
                } else if (x == events.size() - 1) {
                    cr->setBeamMode(BeamMode::END);
                } else {
                    const auto mode = toMuseScoreBeamMode(mnxDocument().getEntityMap().getBeamStartLevel(eventId));
                    cr->setBeamMode(mode);
                }
            }
            if (beamElements.size() > 1) {
                Beam* msBeam = Factory::createBeam(m_score);
                msBeam->setTrack(beamElements.front()->track());
                msBeam->setDirection(beamDirection);
                for (ChordRest* cr : beamElements) {
                    msBeam->add(cr);
                }
            }
        }
    }
}

//---------------------------------------------------------
//   createArpeggios
//   Create MuseScore arepeggio markings from MNX arpeggios and nonArpeggios.
//---------------------------------------------------------

void MnxImporter::createArpeggios(const mnx::part::Measure& mnxMeasure)
{
    const auto part = mnxMeasure.getEnclosingElement<mnx::Part>();

    auto processArpeggio = [&](const auto& mnxArpeggio) -> void {
        using MnxArpeggioType = std::decay_t<decltype(mnxArpeggio)>;
        static_assert(std::is_base_of_v<mnx::part::ArpeggioBase, MnxArpeggioType>,
                      "arpeggio must derive from mnx::part::ArpeggioBase");

        const mnx::part::ArpeggioBase& arpBase = mnxArpeggio;
        Note* noteStart = mnxNoteIdToNote(arpBase.span().start());
        Note* noteEnd =  mnxNoteIdToNote(arpBase.span().end());
        if ((!noteStart || !noteEnd) && isCombined(part.value())) {
            LOGW() << "Skipping an arpeggio with notes that were not imported: " << arpBase.pointer().to_string();
            return;
        }
        IF_ASSERT_FAILED(noteStart && noteEnd) {
            LOGE() << "Start note " << arpBase.span().start()
                   << " or end note " << arpBase.span().end() << " not mapped.";
            return;
        }
        const auto isInPart = [&](const Note* note) {
            return mnxPartIdxAt(track2staff(note->track()), note->tick()) == part->calcArrayIndex();
        };
        if (!isInPart(noteStart) || !isInPart(noteEnd)) {
            LOGW() << "skipping arpeggio span " << arpBase.span().start() << " to " << arpBase.span().end()
                   << " because MNX arpeggios cannot cross part boundaries.";
            return;
        }
        if (noteStart->tick() != noteEnd->tick()) {
            LOGW() << "Start note " << arpBase.span().start()
                   << " or end note " << arpBase.span().end() << " are not vertically aligned.";
            return;
        }

        Chord* chordTop{};
        Chord* chordBot{};
        if (noteEnd->track() <= noteStart->track()) {
            chordTop = noteEnd->chord();
            chordBot = noteStart->chord();
        } else {
            chordTop = noteStart->chord();
            chordBot = noteEnd->chord();
        }
        IF_ASSERT_FAILED(chordTop && chordBot) {
            LOGE() << "failed to determining top/bottom notes for arpeggio";
            return;
        }

        const bool graceArpeggio = chordTop->isGrace() || chordBot->isGrace();
        if (graceArpeggio) {
            /// @note hopefully we can lift this requirement someday
            LOGW() << "skipping arpeggio on grace note (not supported by MuseScore)";
            return;
        }
        // leave the graceArpeggio check here in case we support grace arpeggios in the future
        if (graceArpeggio && chordTop != chordBot) {
            LOGW() << "skipping arpeggio spanning multiple grace chords at " << chordTop->tick().toString();
            return;
        }

        // MNX targets individual notes, but MuseScore must target entire chords

        const Note* chordTopNote = chordTop->upNote();
        const Note* chordBotNote = chordBot->downNote();
        const bool targetsChordExtremes = (noteStart == chordTopNote && noteEnd == chordBotNote)
                                          || (noteEnd == chordTopNote && noteStart == chordBotNote);
        if (!targetsChordExtremes) {
            LOGW() << "arpeggio span " << arpBase.span().start() << " to " << arpBase.span().end()
                   << " does not target the top and bottom notes of its chord span at " << chordTop->tick().toString();
        }
        if (chordTop->arpeggio()) {
            LOGW() << "arpeggio already exists on top chord";
            return;
        }

        Arpeggio* arpeggio = Factory::createArpeggio(chordTop);
        arpeggio->setTrack(chordTop->track());
        if constexpr (std::is_same_v<MnxArpeggioType, mnx::part::NonArpeggio>) {
            arpeggio->setArpeggioType(ArpeggioType::BRACKET);
        } else {
            arpeggio->setArpeggioType(ArpeggioType::NORMAL);
            if (mnxArpeggio.arrow()) {
                switch (mnxArpeggio.direction()) {
                case mnx::MarkingUpDownAuto::Down:
                    arpeggio->setArpeggioType(ArpeggioType::DOWN);
                    break;
                case mnx::MarkingUpDownAuto::Up:
                    arpeggio->setArpeggioType(ArpeggioType::UP);
                    break;
                case mnx::MarkingUpDownAuto::Auto:
                    break;
                }
            }
        }
        if (graceArpeggio) {
            arpeggio->setSpan(1);
        } else {
            arpeggio->setSpan(int(chordBot->track() + 1 - chordTop->track()));
            Segment* s = chordTop->segment();
            for (track_idx_t track = chordTop->track(); track <= chordBot->track(); ++track) {
                EngravingItem* item = s->element(track);
                if (item && item->isChord()) {
                    toChord(item)->setSpanArpeggio(arpeggio);
                }
            }
        }
        chordTop->setArpeggio(arpeggio);
    };

    if (const auto mnxArpeggios = mnxMeasure.arpeggios()) {
        for (const auto& arpeggio : mnxArpeggios.value()) {
            processArpeggio(arpeggio);
        }
    }
    if (const auto mnxNonArpeggios = mnxMeasure.nonArpeggios()) {
        for (const auto& nonArpeggio : mnxNonArpeggios.value()) {
            processArpeggio(nonArpeggio);
        }
    }
}

//---------------------------------------------------------
//   processSequencePass2
//   Second pass over a sequence for lyrics, accidentals, slurs, ties, and rest positions.
//---------------------------------------------------------

void MnxImporter::processSequencePass2(const mnx::Sequence& sequence, Measure* measure)
{
    const auto part = sequence.getEnclosingElement<mnx::Part>();
    const bool combined = part && isCombined(part.value());
    mnx::util::SequenceWalkHooks hooks;
    hooks.onEvent = [&](const mnx::sequence::Event& event,
                        const mnx::FractionValue&,
                        const mnx::FractionValue&, mnx::util::SequenceWalkContext& ctx) {
        ChordRest* cr = muse::value(m_mnxEventToCR, event.pointer().to_string());
        if (!cr && combined) {
            return true; // not played, or already reported
        }
        if (!cr) {
            LOGW() << "event " << event.pointer().to_string()
                   << " is not mapped, possibly due to too many sequences in measure.";
            return true;
        }
        if (!ctx.inGrace) {
            createLyrics(event, cr);
        }
        if (const auto rest = event.rest(); rest && cr->isRest()) {
            importRestProperties(rest.value(), toRest(cr));
        }
        if (const auto slurs = event.slurs()) {
            for (const auto& slur : slurs.value()) {
                createSlur(slur, cr);
            }
        }
        if (const auto notes = event.notes()) {
            for (const auto& mnxNote : notes.value()) {
                Note* note = muse::value(m_mnxNoteToNote, mnxNote.pointer().to_string());
                IF_ASSERT_FAILED(note) {
                    LOGE() << "note is not mapped: " << mnxNote.pointer().to_string();
                    LOGE() << mnxNote.dump(2);
                    continue;
                }
                createAccidentals(mnxNote, note, measure);
                importNotehead(mnxNote, note);
                importEnclosure(mnxNote, note);
                if (const auto ties = mnxNote.ties()) {
                    createTies(ties.value(), note);
                }
            }
        }
        if (const auto kitNotes = event.kitNotes()) {
            for (const auto& kitNote : kitNotes.value()) {
                Note* note = muse::value(m_mnxNoteToNote, kitNote.pointer().to_string());
                IF_ASSERT_FAILED(note) {
                    LOGE() << "kit note is not mapped: " << kitNote.pointer().to_string();
                    LOGE() << kitNote.dump(2);
                    continue;
                }
                if (const auto ties = kitNote.ties()) {
                    createTies(ties.value(), note);
                }
                importNotehead(kitNote, note);
                importEnclosure(kitNote, note);
            }
        }
        return true;
    };

    mnx::util::walkSequenceContent(sequence, hooks);
}

//---------------------------------------------------------
//   createMeasureRepeats
//   Create MuseScore measure repeats from MNX measure repeats.
//---------------------------------------------------------

void MnxImporter::createMeasureRepeats(const mnx::Part& mnxPart)
{
    /// @todo Import MeasureRepeat counter, displayNumber, and staffPosition, none of which
    /// has a per-element home in MuseScore. counter is the iteration the player is on, which
    /// MuseScore derives from the repeat's place in the run under score-wide styles.
    /// displayNumber asks whether `number` itself is drawn above the glyph; MuseScore always
    /// draws it for 2- and 4-bar repeats and gates 1-bar repeats on the score-wide
    /// Sid::oneMeasureRepeatShow1. staffPosition is computed from the staff's middle line.
    for (const auto& partMeasure : mnxPart.measures()) {
        const auto mnxMeasureRepeat = partMeasure.measureRepeat();
        if (!mnxMeasureRepeat) {
            continue;
        }

        const int numMeasures = mnxMeasureRepeat->number();
        // MuseScore only draws a glyph for 1, 2, and 4 measure repeats.
        if (numMeasures != 1 && numMeasures != 2 && numMeasures != 4) {
            LOGW() << "Skipping measure repeat of " << numMeasures << " measures at "
                   << mnxMeasureRepeat->pointer().to_string() << "; MuseScore supports 1, 2, or 4.";
            continue;
        }

        const size_t measureIndex = partMeasure.calcArrayIndex();
        if (isCombined(mnxPart)) {
            const Fraction end = muse::value(m_mnxMeasToTick, measureIndex + numMeasures, m_scoreEndTick);
            if (!isPlaying(mnxPart, muse::value(m_mnxMeasToTick, measureIndex, m_scoreEndTick), end)) {
                LOGW() << "Skipping measure repeat where its performer plays another part: "
                       << mnxMeasureRepeat->pointer().to_string();
                continue;
            }
        }

        // MuseScore anchors the element in the center measure of an odd-numbered group, or
        // the last measure of the first half of an even-numbered one.
        const int anchorOffset = (numMeasures % 2) ? numMeasures / 2 : numMeasures / 2 - 1;

        for (int offset = 0; offset < numMeasures; offset++) {
            Measure* measure = tryMnxMeasureToMeasure(measureIndex + offset);
            if (!measure) {
                LOGW() << "Measure repeat at " << mnxMeasureRepeat->pointer().to_string()
                       << " extends past the end of the score.";
                break;
            }

            for (int staffNum = 1; staffNum <= mnxPart.staves(); staffNum++) {
                const staff_idx_t staffIdx = mnxPartStaffToStaffIdx(mnxPart, staffNum);
                const track_idx_t track = staff2track(staffIdx);

                // Clear the rests pass1 left behind before taking over the measure.
                m_score->makeGap(measure->first(SegmentType::ChordRest), track,
                                 measure->stretchedLen(m_score->staff(staffIdx)), 0);

                if (offset == anchorOffset) {
                    EditMeasureRepeat::addMeasureRepeat(m_score->transactionManager()->currentOrDummyTransaction(),
                                                        m_score, measure->tick(), track, numMeasures);
                } else {
                    // The rest of the group carries undisplayed full-measure rests.
                    m_score->addRest(measure->tick(), track, TDuration(DurationType::V_MEASURE), 0);
                }
                measure->setMeasureRepeatCount(offset + 1, staffIdx);
            }
        }
    }
}

//---------------------------------------------------------
//   importPartMeasures
//   Import all part measures with two-pass processing.
//---------------------------------------------------------

void MnxImporter::importPartMeasures()
{
    m_lyricLineUsage.clear();
    m_partMeasureSequenceTracks.clear();
    // pass1: create ChordRests and clefs
    for (const ImportedPart& importedPart : m_importedParts) {
        size_t measureCount = 0;
        for (const size_t mnxPartIdx : importedPart.mnxPartIndices) {
            measureCount = std::max(measureCount, mnxDocument().parts()[mnxPartIdx].measures().size());
        }
        for (size_t measureIndex = 0; measureIndex < measureCount; ++measureIndex) {
            Measure* measure = mnxMeasureToMeasure(measureIndex);
            m_crossingRests.clear();
            m_importedVoices.clear();
            // The MNX parts played in the measure. One that comes back within the measure is listed once.
            std::vector<size_t> played;
            for (const InstrumentRun& run : importedPart.runs) {
                if (run.from < measure->endTick() && (!run.to || run.to.value() > measure->tick())
                    && std::find(played.begin(), played.end(), run.mnxPartIdx) == played.end()) {
                    played.push_back(run.mnxPartIdx);
                }
            }
            for (const size_t mnxPartIdx : played) {
                const mnx::Part mnxPart = mnxDocument().parts()[mnxPartIdx];
                if (measureIndex >= mnxPart.measures().size()) {
                    continue;
                }
                const auto partMeasure = mnxPart.measures()[measureIndex];
                importSequences(mnxPart, partMeasure, measure);
                if (const auto mnxClefs = partMeasure.clefs()) {
                    createClefs(mnxPart, mnxClefs.value(), measure);
                }
            }
            if (played.size() > 1) {
                importCrossingRests(measure);
                fillMeasure(importedPart.part, measure);
            }
            createInstrumentChangeClefs(importedPart, measure);
        }
    }
    buildLyricLineVerseMap();
    // Measure repeats replace the content pass1 created, so they must follow it.
    for (const auto& mnxPart : mnxDocument().parts()) {
        createMeasureRepeats(mnxPart);
    }
    // pass2: add accidentals, beams, dynamics, ottavas, text, slurs, and ties
    for (const auto& mnxPart : mnxDocument().parts()) {
        for (const auto& partMeasure : mnxPart.measures()) {
            Measure* measure = mnxMeasureToMeasure(partMeasure.calcArrayIndex());
            createArpeggios(partMeasure);
            createDynamics(partMeasure, measure);
            createOttavas(partMeasure, measure);
            createPositionedTexts(partMeasure, measure);
            createBeams(partMeasure);
            for (const auto& sequence : partMeasure.sequences()) {
                processSequencePass2(sequence, measure);
            }
        }
    }
}
} // namespace mu::iex::mnxio
