#include "noteinput.h"
#include "dom/measure.h"
#include "dom/rest.h"
#include "dom/factory.h"
#include "dom/tie.h"
#include "dom/tuplet.h"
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

#include "midirecorder.h"
#include "dom/dynamic.h"
#include "dom/articulation.h"

#include <cmath>

#include "types/translatablestring.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/engravingobject.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"

namespace mu::engraving {
std::vector<QuantizedChord> MidiRecorder::analyzeAndQuantize(
    const std::vector<RecordedNote>& rawNotes,
    int gridTicks,
    int measureTicks,
    bool allowTriplets,
    VoiceSeparationMode voiceMode,
    bool isDrumStaff,
    bool deSwing)
{
    std::vector<QuantizedChord> result;
    if (rawNotes.empty() || gridTicks <= 0) {
        return result;
    }

    struct QuantizedSingleNote {
        int pitch;
        int velocity;
        int startTick;
        int durationTicks;
    };

    // Pre-cluster raw onset times within chord tolerance (45 ticks ~ 23 ms at 120 BPM)
    std::vector<RecordedNote> clusteredNotes = rawNotes;
    if (deSwing) {
        const int swingPeriod = 480; // Standard eighth-note swing matching MuseScore's Swing style
        const int halfPeriod = swingPeriod / 2;
        const int swingSplit = (swingPeriod * 2) / 3;
        auto unswingTick = [&](int t) -> int {
            if (t <= 0) {
                return 0;
            }
            int b = (t / swingPeriod) * swingPeriod;
            int off = t - b;
            return (off <= swingSplit)
                   ? b + static_cast<int>(std::round(static_cast<double>(off) * halfPeriod / swingSplit))
                   : b + halfPeriod
                   + static_cast<int>(std::round(static_cast<double>(off - swingSplit) * halfPeriod / (swingPeriod - swingSplit)));
        };
        for (auto& rn : clusteredNotes) {
            int s = unswingTick(rn.startTick);
            int e = unswingTick(rn.startTick + rn.durationTicks);
            rn.startTick = s;
            rn.durationTicks = std::max(gridTicks, e - s);
        }
    }
    std::sort(clusteredNotes.begin(), clusteredNotes.end(), [](const RecordedNote& a, const RecordedNote& b) {
        return a.startTick < b.startTick;
    });

    const int chordToleranceTicks = 15;
    for (size_t i = 1; i < clusteredNotes.size(); ++i) {
        if (clusteredNotes[i].startTick - clusteredNotes[i - 1].startTick <= chordToleranceTicks) {
            clusteredNotes[i].startTick = clusteredNotes[i - 1].startTick;
        }
    }

    std::vector<QuantizedSingleNote> qNotes;
    qNotes.reserve(clusteredNotes.size());

    // Clean durations: avoid double/triple-dotted values (e.g. 1800 ticks = half note with 3 dots)
    // while preserving 1/16 grid precision (120 ticks)
    auto cleanDuration = [](int ticks) -> int {
        // Snap only when a tiny trailing 1/16 rest (120 ticks) would remain at the end of a long note,
        // while keeping dotted quarter (720) and dotted eighth (360) intact!
        if (ticks >= 1800 && ticks < 1920) {
            return 1920;                                // whole note minus 1/16 -> whole note
        }
        if (ticks >= 840 && ticks < 960) {
            return 960;                                 // half note minus 1/16 -> half note (preserves 720 dotted quarter)
        }
        return ticks;
    };

    // Group raw note onsets by quarter-note beats (480 ticks = 100% beat)
    // and compare rhythmic ratios (triplet 33/33/33 vs 8+16+16 vs 16+16+8 vs 16+8+16)
    std::vector<bool> isTripletNote(clusteredNotes.size(), false);
    std::vector<int> forcedStart(clusteredNotes.size(), -1);
    std::vector<int> forcedDur(clusteredNotes.size(), -1);

    if (allowTriplets) {
        for (size_t i = 0; i < clusteredNotes.size();) {
            int beatIdx = (clusteredNotes[i].startTick + 75) / 480;
            int beatStart = beatIdx * 480;
            size_t j = i;
            int distinctOnsets = 0;
            int prevOnset = -1;
            while (j < clusteredNotes.size() && ((clusteredNotes[j].startTick + 75) / 480) == beatIdx) {
                if (clusteredNotes[j].startTick != prevOnset) {
                    if (distinctOnsets >= 3) {
                        break;
                    }
                    ++distinctOnsets;
                    prevOnset = clusteredNotes[j].startTick;
                }
                ++j;
            }

            // Collect unique onset timestamps within this beat
            std::vector<int> onsets;
            for (size_t k = i; k < j; ++k) {
                if (onsets.empty() || clusteredNotes[k].startTick != onsets.back()) {
                    onsets.push_back(clusteredNotes[k].startTick);
                }
            }

            if (onsets.size() == 3) {
                double d1 = (onsets.at(1) - onsets.at(0)) / 480.0;
                double d2 = (onsets.at(2) - onsets.at(0)) / 480.0;

                double errTriplet = std::abs(d1 - (1.0 / 3.0)) + std::abs(d2 - (2.0 / 3.0));
                double err8_16_16 = std::abs(d1 - 0.50) + std::abs(d2 - 0.75);
                double err16_16_8 = std::abs(d1 - 0.25) + std::abs(d2 - 0.50);
                double err16_8_16 = std::abs(d1 - 0.25) + std::abs(d2 - 0.75);

                double bestBinaryErr = std::min({ err8_16_16, err16_16_8, err16_8_16 });
                if (gridTicks >= 240 || errTriplet <= bestBinaryErr + 0.12) {
                    int currentSlot = 0;
                    int lastRawOnset = clusteredNotes.at(i).startTick;
                    for (size_t k = i; k < j; ++k) {
                        if (clusteredNotes.at(k).startTick != lastRawOnset) {
                            currentSlot = std::min(2, currentSlot + 1);
                            lastRawOnset = clusteredNotes.at(k).startTick;
                        }
                        isTripletNote.at(k) = true;
                        forcedStart.at(k) = beatStart + currentSlot * 160;
                        forcedDur.at(k) = 160;
                    }
                }
            } else if (onsets.size() == 2) {
                double d1 = (onsets.at(1) - onsets.at(0)) / 480.0;
                if (std::abs(d1 - (2.0 / 3.0)) <= 0.11) {
                    for (size_t k = i; k < j; ++k) {
                        int slot = (clusteredNotes.at(k).startTick == onsets.at(0)) ? 0 : 2;
                        isTripletNote.at(k) = true;
                        forcedStart.at(k) = beatStart + slot * 160;
                        forcedDur.at(k) = 160;
                    }
                }
            }
            i = j;
        }
    }

    for (size_t k = 0; k < clusteredNotes.size(); ++k) {
        const auto& rn = clusteredNotes[k];
        if (isTripletNote[k]) {
            qNotes.push_back({ rn.pitch, rn.velocity, forcedStart[k], forcedDur[k] });
        } else {
            int qStart = std::max(0, static_cast<int>(std::round(static_cast<double>(rn.startTick) / gridTicks)) * gridTicks);
            int qDur = std::max(gridTicks, static_cast<int>(std::round(static_cast<double>(rn.durationTicks) / gridTicks)) * gridTicks);
            qDur = cleanDuration(qDur);
            qNotes.push_back({ rn.pitch, rn.velocity, qStart, qDur });
        }
    }

    // Sort quantized notes by startTick, then durationTicks descending, then pitch
    std::sort(qNotes.begin(), qNotes.end(), [](const QuantizedSingleNote& a, const QuantizedSingleNote& b) {
        if (a.startTick != b.startTick) {
            return a.startTick < b.startTick;
        }
        if (a.durationTicks != b.durationTicks) {
            return a.durationTicks > b.durationTicks;
        }
        return a.pitch < b.pitch;
    });

    // 1. Smart chord grouping:
    // Notes starting at the same quantized tick in the same staff belong to ONE chord
    // UNLESS another note starts at least an 8th note (240 ticks) later while the longer note is still ringing.
    std::vector<QuantizedChord> groupedChords;
    for (size_t idx = 0; idx < qNotes.size();) {
        size_t endIdx = idx + 1;
        int onset = qNotes[idx].startTick;
        int maxDurAtOnset = qNotes[idx].durationTicks;
        while (endIdx < qNotes.size() && qNotes[endIdx].startTick == onset) {
            maxDurAtOnset = std::max(maxDurAtOnset, qNotes[endIdx].durationTicks);
            ++endIdx;
        }

        bool hasInnerMovingVoice = false;
        for (size_t check = endIdx; check < qNotes.size(); ++check) {
            if (qNotes[check].startTick >= onset + 240 && qNotes[check].startTick < onset + maxDurAtOnset) {
                hasInnerMovingVoice = true;
                break;
            }
        }

        // If the current bar already has two active polyphonic voices (e.g., melody + inner voice),
        // split a simultaneous 2-note interval to continue both voices instead of merging into one chord
        int mTicksCheck = (measureTicks > 0) ? measureTicks : 1920;
        int curBarStart = (onset / mTicksCheck) * mTicksCheck;
        bool barAlreadyPolyphonic = false;
        int activeBeforeOnset = 0;
        for (const auto& prevCh : groupedChords) {
            if (prevCh.startTick >= curBarStart && prevCh.startTick < onset && prevCh.endTick() > curBarStart + 120) {
                activeBeforeOnset++;
            }
        }
        if (activeBeforeOnset >= 3 && (endIdx - idx) == 2
            && std::abs(qNotes[idx + 1].pitch - qNotes[idx].pitch) >= 5) {
            barAlreadyPolyphonic = true;
        }

        if (!hasInnerMovingVoice && !barAlreadyPolyphonic) {
            QuantizedChord ch;
            ch.startTick = onset;
            ch.durationTicks = maxDurAtOnset;
            for (size_t k = idx; k < endIdx; ++k) {
                if (std::find(ch.pitches.begin(), ch.pitches.end(), qNotes[k].pitch) == ch.pitches.end()) {
                    ch.pitches.push_back(qNotes[k].pitch);
                    ch.velocities.push_back(qNotes[k].velocity);
                }
            }
            groupedChords.push_back(ch);
        } else {
            for (size_t k = idx; k < endIdx; ++k) {
                if (!groupedChords.empty()
                    && groupedChords.back().startTick == onset
                    && std::abs(groupedChords.back().durationTicks - qNotes[k].durationTicks) <= gridTicks) {
                    if (std::find(groupedChords.back().pitches.begin(), groupedChords.back().pitches.end(), qNotes[k].pitch)
                        == groupedChords.back().pitches.end()) {
                        groupedChords.back().pitches.push_back(qNotes[k].pitch);
                        groupedChords.back().velocities.push_back(qNotes[k].velocity);
                    }
                } else {
                    QuantizedChord ch;
                    ch.startTick = onset;
                    ch.durationTicks = qNotes[k].durationTicks;
                    ch.pitches.push_back(qNotes[k].pitch);
                    groupedChords.push_back(ch);
                }
            }
        }

        idx = endIdx;
    }

    // Snap long chord durations within +-140 ticks to clean musical note values
    // (eliminates 840-tick double-dotted quarters + 1/16 rest and 2040-tick trailing 1/16 ties)
    const int mTicks = (measureTicks > 0) ? measureTicks : 1920;
    const int cleanDurations[] = { 480, 960, 1440, 1920, 2400, 2880, 3360, 3840 };
    int snapTolerance = std::min(140, gridTicks / 2 + 20);
    for (auto& ch : groupedChords) {
        std::sort(ch.pitches.begin(), ch.pitches.end());
        if (allowTriplets && (ch.durationTicks % 160 == 0 || ch.durationTicks % 80 == 0) && (ch.durationTicks % 480 != 0)) {
            continue;
        }
        for (int targetDur : cleanDurations) {
            if (targetDur > mTicks && (targetDur % mTicks != 0)) {
                continue;
            }
            if (std::abs(ch.durationTicks - targetDur) <= snapTolerance) {
                ch.durationTicks = targetDur;
                break;
            }
        }
    }

    // 2. Allocate voices (0..3) for overlapping notes with different start/duration
    // Sorted by startTick ascending, then duration descending
    std::sort(groupedChords.begin(), groupedChords.end(), [](const QuantizedChord& a, const QuantizedChord& b) {
        if (a.startTick != b.startTick) {
            return a.startTick < b.startTick;
        }
        return a.durationTicks > b.durationTicks;
    });

    // 1b. Legato overlap trimming: if consecutive melodic notes overlap slightly
    // (<= 180 ticks, i.e., <= 1.5 sixteenth note), trim the earlier note to the onset
    // of the next note so smooth legato playing stays in a single voice, while genuine
    // polyphony (e.g., half-note bass under sixteenth notes) remains in two voices.
    const int maxLegatoOverlapTicks = 180;
    for (size_t i = 0; i + 1 < groupedChords.size(); ++i) {
        QuantizedChord& curr = groupedChords[i];
        const QuantizedChord& next = groupedChords[i + 1];
        if (curr.startTick < next.startTick) {
            int overlap = curr.endTick() - next.startTick;
            if (overlap > 0 && overlap <= maxLegatoOverlapTicks) {
                curr.durationTicks = next.startTick - curr.startTick;
            }
        }
    }

    int voiceEndTick[VOICES] = { 0, 0, 0, 0 };
    int voiceLastPitch[VOICES] = { -1, -1, -1, -1 };
    int voiceLastBar[VOICES] = { -1, -1, -1, -1 };

    for (auto& ch : groupedChords) {
        int chPitch = ch.pitches.empty() ? 60 : ch.pitches.back();
        int chBar = ch.startTick / mTicks;
        int bestVoice = -1;
        int bestScore = 1000000;

        for (int v = 0; v < static_cast<int>(VOICES); ++v) {
            if (voiceEndTick[v] <= ch.startTick) {
                // Prefer a voice already active in the same bar with the closest pitch
                // (prevents lower-voice 16th notes from jumping into the upper voice on repeated pitches)
                if (voiceLastBar[v] == chBar && voiceLastPitch[v] >= 0) {
                    int pitchDist = std::abs(voiceLastPitch[v] - chPitch);
                    int gapTicks = ch.startTick - voiceEndTick[v];
                    int score = pitchDist * 10 + (gapTicks / 60);
                    if (score < bestScore) {
                        bestScore = score;
                        bestVoice = v;
                    }
                } else if (bestVoice == -1) {
                    bestVoice = v;
                }
            }
        }

        if (bestVoice != -1) {
            ch.voice = bestVoice;
            voiceEndTick[bestVoice] = ch.endTick();
            voiceLastPitch[bestVoice] = chPitch;
            voiceLastBar[bestVoice] = chBar;
        } else {
            // All voices busy at ch.startTick; fallback to voice that frees up earliest
            int earliestVoice = 0;
            for (int v = 1; v < static_cast<int>(VOICES); ++v) {
                if (voiceEndTick[v] < voiceEndTick[earliestVoice]) {
                    earliestVoice = v;
                }
            }
            ch.voice = earliestVoice;
            voiceEndTick[earliestVoice] = ch.endTick();
            voiceLastPitch[earliestVoice] = chPitch;
            voiceLastBar[earliestVoice] = chBar;
        }
    }

    // 2b. Ensure higher pitch voice is Voice 0 (stems up) and lower bass voice is Voice 1 (stems down)
    int maxTick = 0;
    for (const auto& ch : groupedChords) {
        maxTick = std::max(maxTick, ch.endTick());
    }
    const int barTicks = (measureTicks > 0) ? measureTicks : 1920;
    for (int barStart = 0; barStart <= maxTick; barStart += barTicks) {
        int barEnd = barStart + barTicks;
        double sum0 = 0.0, sum1 = 0.0;
        int cnt0 = 0, cnt1 = 0;
        for (const auto& ch : groupedChords) {
            if (ch.startTick >= barStart && ch.startTick < barEnd) {
                for (int p : ch.pitches) {
                    if (ch.voice == 0) {
                        sum0 += p;
                        cnt0++;
                    } else if (ch.voice == 1) {
                        sum1 += p;
                        cnt1++;
                    }
                }
            }
        }
        if (cnt0 > 0 && cnt1 > 0 && (sum0 / cnt0) < (sum1 / cnt1)) {
            for (auto& ch : groupedChords) {
                if (ch.startTick >= barStart && ch.startTick < barEnd) {
                    if (ch.voice == 0) {
                        ch.voice = 1;
                    } else if (ch.voice == 1) {
                        ch.voice = 0;
                    }
                }
            }
        }
    }

    // 2c. Split 2-note simultaneous intervals into separate voices ONLY in bars where
    // genuine two-voice rhythm polyphony was already detected (barHasVoice1 == true).
    // If all notes in the bar share the same rhythm, everything stays untouched in Voice 0.
    for (int barStart = 0; barStart <= maxTick; barStart += barTicks) {
        int barEnd = barStart + barTicks;
        bool barHasVoice1 = false;
        for (const auto& ch : groupedChords) {
            if (ch.startTick >= barStart && ch.startTick < barEnd && ch.voice == 1) {
                barHasVoice1 = true;
                break;
            }
        }
        if (!barHasVoice1) {
            continue;
        }

        std::vector<QuantizedChord> extraChords;
        for (auto& ch : groupedChords) {
            if (ch.startTick >= barStart && ch.startTick < barEnd && ch.pitches.size() == 2) {
                int otherVoice = (ch.voice == 0) ? 1 : 0;
                bool otherBusy = false;
                for (const auto& other : groupedChords) {
                    if (&other != &ch && other.voice == otherVoice
                        && other.startTick < ch.endTick() && other.endTick() > ch.startTick) {
                        otherBusy = true;
                        break;
                    }
                }
                if (!otherBusy) {
                    std::sort(ch.pitches.begin(), ch.pitches.end());
                    QuantizedChord upperCh;
                    upperCh.startTick = ch.startTick;
                    upperCh.durationTicks = ch.durationTicks;
                    upperCh.voice = 0;
                    upperCh.pitches.push_back(ch.pitches[1]); // higher note -> Voice 0

                    ch.voice = 1;
                    ch.pitches.resize(1); // lower note -> Voice 1
                    extraChords.push_back(upperCh);
                }
            }
        }
        groupedChords.insert(groupedChords.end(), extraChords.begin(), extraChords.end());

        // Re-verify after splitting: ensure higher voice is always Voice 0 and lower is Voice 1
        double sum0 = 0.0, sum1 = 0.0;
        int cnt0 = 0, cnt1 = 0;
        for (const auto& ch : groupedChords) {
            if (ch.startTick >= barStart && ch.startTick < barEnd) {
                for (int p : ch.pitches) {
                    if (ch.voice == 0) {
                        sum0 += p;
                        cnt0++;
                    } else if (ch.voice == 1) {
                        sum1 += p;
                        cnt1++;
                    }
                }
            }
        }
        if (cnt0 > 0 && cnt1 > 0 && (sum0 / cnt0) < (sum1 / cnt1)) {
            for (auto& ch : groupedChords) {
                if (ch.startTick >= barStart && ch.startTick < barEnd) {
                    if (ch.voice == 0) {
                        ch.voice = 1;
                    } else if (ch.voice == 1) {
                        ch.voice = 0;
                    }
                }
            }
        }
    }

    // 2c-bis. Fix voice crossing where a high melody note (e.g., C5 in m.74/82)
    // fell into Voice 1 while Voice 0 was slightly held over (Bb4), causing Bb4 to become
    // a quarter note and G4 half-note to lose its tied eighth note.
    for (int barStart = 0; barStart <= maxTick; barStart += barTicks) {
        int barEnd = barStart + barTicks;
        for (size_t i = 0; i < groupedChords.size(); ++i) {
            QuantizedChord& v1Note = groupedChords[i];
            if (v1Note.voice != 1 || v1Note.startTick < barStart || v1Note.startTick >= barEnd) {
                continue;
            }
            if (v1Note.pitches.size() != 1) {
                continue;
            }
            int p1 = v1Note.pitches[0];

            // Check if Voice 0 has an overlapping note with LOWER pitch (voice crossing)
            for (size_t j = 0; j < groupedChords.size(); ++j) {
                if (i == j) {
                    continue;
                }
                QuantizedChord& v0Note = groupedChords[j];
                if (v0Note.voice != 0 || v0Note.pitches.size() != 1) {
                    continue;
                }
                int p0 = v0Note.pitches[0];

                if (v0Note.startTick < v1Note.startTick && v0Note.endTick() > v1Note.startTick && p1 > p0) {
                    // Trim the held Voice 0 note (Bb4 -> eighth) and move the higher note (C5) to Voice 0
                    v0Note.durationTicks = v1Note.startTick - v0Note.startTick;
                    v1Note.voice = 0;

                    // Extend the preceding Voice 1 note (G4 half -> tied eighth) up to the next Voice 1 note
                    int bestPrevV1 = -1;
                    for (size_t k = 0; k < groupedChords.size(); ++k) {
                        if (k == i) {
                            continue;
                        }
                        if (groupedChords[k].voice == 1 && groupedChords[k].endTick() <= v1Note.startTick
                            && groupedChords[k].startTick >= barStart) {
                            if (bestPrevV1 == -1 || groupedChords[k].startTick > groupedChords[bestPrevV1].startTick) {
                                bestPrevV1 = static_cast<int>(k);
                            }
                        }
                    }
                    if (bestPrevV1 != -1) {
                        groupedChords[bestPrevV1].durationTicks = v1Note.endTick() - groupedChords[bestPrevV1].startTick;
                    }
                    break;
                }
            }
        }
    }

    // 2d. Strict per-voice non-overlap enforcement:
    // Within a single voice, no note may ever overlap the start of the next note in that voice.
    for (int v = 0; v < static_cast<int>(VOICES); ++v) {
        std::vector<size_t> vIdx;
        for (size_t i = 0; i < groupedChords.size(); ++i) {
            if (groupedChords[i].voice == v) {
                vIdx.push_back(i);
            }
        }
        std::sort(vIdx.begin(), vIdx.end(), [&](size_t a, size_t b) {
            return groupedChords[a].startTick < groupedChords[b].startTick;
        });
        for (size_t k = 0; k + 1 < vIdx.size(); ++k) {
            QuantizedChord& curr = groupedChords[vIdx[k]];
            const QuantizedChord& next = groupedChords[vIdx[k + 1]];
            if (curr.endTick() > next.startTick) {
                curr.durationTicks = std::max(gridTicks, next.startTick - curr.startTick);
            }
        }
    }

    // 3. Auto-Legato / Fill small gaps (<= 240 ticks = 1/8 note) within each voice
    // Prevents unwanted 1/16 rests when lifting fingers between chord changes
    const int maxGapFillTicks = 240;
    for (int v = 0; v < static_cast<int>(VOICES); ++v) {
        std::vector<size_t> indices;
        for (size_t i = 0; i < groupedChords.size(); ++i) {
            if (groupedChords[i].voice == v) {
                indices.push_back(i);
            }
        }
        std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
            return groupedChords[a].startTick < groupedChords[b].startTick;
        });
        for (size_t k = 0; k + 1 < indices.size(); ++k) {
            QuantizedChord& curr = groupedChords[indices[k]];
            const QuantizedChord& next = groupedChords[indices[k + 1]];
            int gap = next.startTick - curr.endTick();
            if (gap > 0 && gap <= maxGapFillTicks) {
                int newDur = next.startTick - curr.startTick;
                if (newDur >= 1800 && newDur < 1920) {
                    newDur = 1920;
                } else if (newDur >= 840 && newDur < 960) {
                    newDur = 960;
                }
                curr.durationTicks = newDur;
            }
        }

        // 3b. Clean engraving rules before rests / phrase endings:
        // - Never write dotted-eighth (360) + 16th rest on a beat when no 16th note follows -> round to quarter (480)
        // - Never tie a stray trailing 16th (+120) onto a half/dotted-half note (>= 960) followed by a rest -> trim to beat
        for (size_t k = 0; k < indices.size(); ++k) {
            QuantizedChord& curr = groupedChords[indices[k]];
            bool hasNext = (k + 1 < indices.size());
            int nextStart = hasNext ? groupedChords[indices[k + 1]].startTick : -1;

            int barStartForCurr = (curr.startTick / mTicks) * mTicks;
            if ((curr.startTick == barStartForCurr) && (curr.durationTicks == mTicks - 120)) {
                if (!hasNext || nextStart >= barStartForCurr + mTicks) {
                    curr.durationTicks = mTicks;
                }
            } else if (curr.durationTicks == 360 && (curr.startTick % 480 == 0)) {
                if (!hasNext || nextStart >= curr.startTick + 480) {
                    curr.durationTicks = 480;
                }
            } else if (curr.durationTicks >= 600 && (curr.durationTicks % 480 == 120)) {
                if (!hasNext || nextStart >= curr.endTick() + 120) {
                    curr.durationTicks -= 120;
                }
            }
        }
    }

    // Dedicated 2-voice drumkit separation in AutoPolyphony:
    // Voice 0 (stems up): cymbals/hi-hats; Voice 1 (stems down): kick, snare, toms, pedal hi-hat
    if (isDrumStaff && voiceMode == VoiceSeparationMode::AutoPolyphony) {
        auto isDrumCymbal = [](int pitch) {
            return pitch == 42 || pitch == 46 || (pitch >= 49 && pitch <= 59);
        };
        std::vector<QuantizedChord> drumChords;
        bool hasCymbalVoice = false;
        for (const auto& ch : groupedChords) {
            std::vector<int> upperPitches;
            std::vector<int> lowerPitches;
            for (int p : ch.pitches) {
                if (isDrumCymbal(p)) {
                    upperPitches.push_back(p);
                } else {
                    lowerPitches.push_back(p);
                }
            }
            if (!upperPitches.empty()) {
                hasCymbalVoice = true;
                QuantizedChord c0 = ch;
                c0.voice = 0;
                c0.pitches = upperPitches;
                drumChords.push_back(c0);
            }
            if (!lowerPitches.empty()) {
                QuantizedChord c1 = ch;
                c1.voice = 1;
                c1.pitches = lowerPitches;
                drumChords.push_back(c1);
            }
        }
        if (!hasCymbalVoice) {
            for (auto& c : drumChords) {
                c.voice = 0;
            }
        }
        // Merge chords with identical startTick and voice, and trim overlaps within each voice
        std::sort(drumChords.begin(), drumChords.end(), [](const QuantizedChord& a, const QuantizedChord& b) {
            if (a.voice != b.voice) {
                return a.voice < b.voice;
            }
            return a.startTick < b.startTick;
        });
        std::vector<QuantizedChord> mergedDrums;
        for (const auto& ch : drumChords) {
            if (!mergedDrums.empty() && mergedDrums.back().voice == ch.voice && mergedDrums.back().startTick == ch.startTick) {
                for (int p : ch.pitches) {
                    if (std::find(mergedDrums.back().pitches.begin(), mergedDrums.back().pitches.end(),
                                  p) == mergedDrums.back().pitches.end()) {
                        mergedDrums.back().pitches.push_back(p);
                    }
                }
                mergedDrums.back().durationTicks = std::max(mergedDrums.back().durationTicks, ch.durationTicks);
            } else {
                mergedDrums.push_back(ch);
            }
        }
        // Percussion impulse-duration optimization:
        // Drum/cymbal hits are percussive impulses; extend short hits up to the next hit in the same voice
        // (up to a quarter note = 480 ticks) and ensure isolated hits are at least an eighth note (240 ticks)
        // so 16th note + 16th rest never appears.
        for (size_t k = 0; k < mergedDrums.size(); ++k) {
            int barEnd = ((mergedDrums[k].startTick / measureTicks) + 1) * measureTicks;
            int maxAllowedInBar = std::max(gridTicks, barEnd - mergedDrums[k].startTick);
            int gapToNext = maxAllowedInBar;
            if (k + 1 < mergedDrums.size() && mergedDrums[k].voice == mergedDrums[k + 1].voice) {
                gapToNext = std::min(maxAllowedInBar, std::max(gridTicks, mergedDrums[k + 1].startTick - mergedDrums[k].startTick));
            }
            // Only extend percussive hits to clean binary values (120, 240, 480) that align with the beat grid:
            // - Hits on quarter-note beats (startTick % 480 == 0): 480 if gap>=480, 240 if gap>=240, else 120
            // - Hits on eighth-note beats (startTick % 240 == 0): 240 if gap>=240, else 120
            // - Off-beat 16th hits (startTick % 240 != 0): always 120 so they resolve cleanly to the next eighth-note boundary
            if (mergedDrums[k].startTick % 160 == 0 && mergedDrums[k].startTick % 480 != 0) {
                mergedDrums[k].durationTicks = (gapToNext >= 320 && (mergedDrums[k].startTick % 480 == 160)) ? 320 : 160;
            } else if (mergedDrums[k].startTick % 480 == 0) {
                if (gapToNext == 160 || gapToNext == 320) {
                    mergedDrums[k].durationTicks = gapToNext;
                } else if (gapToNext >= 480) {
                    mergedDrums[k].durationTicks = 480;
                } else if (gapToNext >= 240) {
                    mergedDrums[k].durationTicks = 240;
                } else {
                    mergedDrums[k].durationTicks = 120;
                }
            } else if (mergedDrums[k].startTick % 240 == 0) {
                mergedDrums[k].durationTicks = (gapToNext >= 240) ? 240 : 120;
            } else {
                mergedDrums[k].durationTicks = 120;
            }
        }
        for (auto& ch : mergedDrums) {
            std::sort(ch.pitches.begin(), ch.pitches.end());
        }
        return mergedDrums;
    }

    // Apply explicit user VoiceSeparationMode override if not AutoPolyphony
    if (voiceMode != VoiceSeparationMode::AutoPolyphony) {
        int targetVoice = 0;
        if (voiceMode == VoiceSeparationMode::OverdubVoice2) {
            targetVoice = 1;
        } else if (voiceMode == VoiceSeparationMode::OverdubVoice3) {
            targetVoice = 2;
        }

        // Re-cluster notes by startTick into clean single-voice chords
        std::vector<QuantizedChord> flatChords;
        std::sort(groupedChords.begin(), groupedChords.end(), [](const QuantizedChord& a, const QuantizedChord& b) {
            return a.startTick < b.startTick;
        });
        for (const auto& ch : groupedChords) {
            if (!flatChords.empty() && flatChords.back().startTick == ch.startTick) {
                for (int p : ch.pitches) {
                    if (std::find(flatChords.back().pitches.begin(), flatChords.back().pitches.end(), p)
                        == flatChords.back().pitches.end()) {
                        flatChords.back().pitches.push_back(p);
                    }
                }
                flatChords.back().durationTicks = std::max(flatChords.back().durationTicks, ch.durationTicks);
            } else {
                QuantizedChord single = ch;
                single.voice = targetVoice;
                flatChords.push_back(single);
            }
        }
        // Strictly trim overlaps in targetVoice so consecutive chords never collide
        for (size_t k = 0; k + 1 < flatChords.size(); ++k) {
            if (flatChords[k].endTick() > flatChords[k + 1].startTick) {
                flatChords[k].durationTicks = std::max(gridTicks, flatChords[k + 1].startTick - flatChords[k].startTick);
            }
        }
        for (auto& ch : flatChords) {
            std::sort(ch.pitches.begin(), ch.pitches.end());
            ch.voice = targetVoice;
        }
        return flatChords;
    }

    return groupedChords;
}

void MidiRecorder::writeToScore(
    Score* score,
    staff_idx_t staffIdx,
    int recordingStartTick,
    const std::vector<QuantizedChord>& chords,
    bool isDrumStaff,
    bool preserveVelocity,
    bool generateDynamics)
{
    if (!score || chords.empty()) {
        return;
    }

    std::vector<QuantizedChord> voiceChords[VOICES];
    for (const auto& ch : chords) {
        if (ch.voice >= 0 && ch.voice < static_cast<int>(VOICES)) {
            voiceChords[ch.voice].push_back(ch);
        }
    }

    // Clear existing ChordRest (and Dynamic) elements across all voices of staffIdx
    // from recordingStartTick through the full end of the last touched measure,
    // unless recording strictly into an overdub voice (Voice 2/3 only).
    int maxChordEnd = recordingStartTick;
    for (const auto& ch : chords) {
        maxChordEnd = std::max(maxChordEnd, ch.endTick());
    }
    Measure* lastTouchedM = score->tick2measure(Fraction::fromTicks(std::max(recordingStartTick, maxChordEnd - 1)));
    int clearEndTick = lastTouchedM ? lastTouchedM->endTick().ticks() : maxChordEnd;

    std::vector<int> voicesToClear;
    if (!voiceChords[0].empty()) {
        for (int v = 0; v < static_cast<int>(VOICES); ++v) {
            voicesToClear.push_back(v);
        }
    } else {
        for (int v = 1; v < static_cast<int>(VOICES); ++v) {
            if (!voiceChords[v].empty()) {
                voicesToClear.push_back(v);
            }
        }
    }

    std::vector<EngravingItem*> itemsToRemove;
    for (Measure* m = score->tick2measure(Fraction::fromTicks(recordingStartTick)); m && m->tick().ticks() < clearEndTick;
         m = m->nextMeasure()) {
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            int sTick = s->tick().ticks();
            if (sTick < recordingStartTick || sTick >= clearEndTick) {
                continue;
            }
            for (int v : voicesToClear) {
                track_idx_t trk = staffIdx * VOICES + v;
                if (EngravingItem* el = s->element(trk)) {
                    itemsToRemove.push_back(el);
                }
            }
            if (!voiceChords[0].empty()) {
                for (EngravingItem* ann : s->annotations()) {
                    if (ann && ann->isDynamic() && ann->staffIdx() == staffIdx) {
                        itemsToRemove.push_back(ann);
                    }
                }
            }
        }
    }
    for (EngravingItem* el : itemsToRemove) {
        if (el) {
            score->undoRemoveElement(el);
        }
    }

    auto fillGapWithRests = [&](track_idx_t trk, int fromTick, int toTick) {
        int cur = fromTick;
        while (cur < toTick) {
            Measure* curM = score->tick2measure(Fraction::fromTicks(cur));
            if (!curM) {
                break;
            }
            int mStart = curM->tick().ticks();
            int mEnd = curM->endTick().ticks();
            int targetInM = std::min(toTick, mEnd);

            std::vector<EngravingItem*> oldRests;
            for (Segment* s = curM->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
                int sTick = s->tick().ticks();
                if (EngravingItem* el = s->element(trk); el && el->isRest()) {
                    Rest* r = toRest(el);
                    if (r->isFullMeasureRest() || r->durationType() == DurationType::V_MEASURE
                        || (sTick >= cur && sTick < targetInM)) {
                        oldRests.push_back(el);
                    }
                }
            }
            for (EngravingItem* oldEl : oldRests) {
                score->undoRemoveElement(oldEl);
            }

            int rem = targetInM - cur;
            if (rem > 0) {
                if (cur == mStart && targetInM == mEnd) {
                    if (Segment* rSeg = curM->getSegment(SegmentType::ChordRest, curM->tick())) {
                        Rest* r = Factory::createRest(rSeg, TDuration(DurationType::V_MEASURE));
                        r->setTicks(curM->ticks());
                        r->setTrack(trk);
                        score->undoAddElement(r);
                    }
                } else {
                    score->setRests(Fraction::fromTicks(cur), trk, Fraction::fromTicks(rem), false, nullptr, false);
                }
            }
            cur = targetInM;
        }
    };

    int maxRequiredTick = recordingStartTick;
    for (const auto& ch : chords) {
        maxRequiredTick = std::max(maxRequiredTick, ch.endTick());
    }
    if (Measure* lastM = score->lastMeasure()) {
        int curEnd = lastM->endTick().ticks();
        int mLen = lastM->ticks().ticks() > 0 ? lastM->ticks().ticks() : 1920;
        if (maxRequiredTick > curEnd) {
            score->appendMeasures((maxRequiredTick - curEnd + mLen - 1) / mLen);
        }
    }

    for (int v = 0; v < static_cast<int>(VOICES); ++v) {
        if (voiceChords[v].empty()) {
            continue;
        }

        // Sort chords in this voice by startTick
        std::sort(voiceChords[v].begin(), voiceChords[v].end(), [](const QuantizedChord& a, const QuantizedChord& b) {
            return a.startTick < b.startTick;
        });

        track_idx_t track = staffIdx * VOICES + v;
        int currentTick = recordingStartTick;
        if (v > 0 && !voiceChords[v].empty()) {
            Measure* firstVoiceMeasure = score->tick2measure(Fraction::fromTicks(voiceChords[v].front().startTick));
            if (firstVoiceMeasure) {
                currentTick = std::max(recordingStartTick, firstVoiceMeasure->tick().ticks());
            }
        }

        // Write quantized chords in this voice while keeping measure durations complete
        for (size_t idx = 0; idx < voiceChords[v].size(); ++idx) {
            const auto& ch = voiceChords[v][idx];
            if (ch.pitches.empty()) {
                continue;
            }

            // Fill any completed measures before ch.startTick according to each measure's time signature
            if (ch.startTick > currentTick) {
                Measure* curM = score->tick2measure(Fraction::fromTicks(currentTick));
                if (curM && ch.startTick >= curM->endTick().ticks()) {
                    Measure* targetM = score->tick2measure(Fraction::fromTicks(ch.startTick));
                    int limitTick = targetM ? targetM->tick().ticks() : ch.startTick;
                    if (limitTick > currentTick) {
                        fillGapWithRests(track, currentTick, limitTick);
                        currentTick = limitTick;
                    }
                }
            }

            // Check whether this note (or group of 2-3 notes in the same quarter beat) forms an eighth-note triplet (160/320 ticks)
            int beatStart = (ch.startTick / 480) * 480;
            size_t endGroup = idx;
            // Collect all notes whose onset (startTick) falls within [beatStart, beatStart + 480)
            while (endGroup + 1 < voiceChords[v].size()
                   && voiceChords[v][endGroup + 1].startTick >= beatStart
                   && voiceChords[v][endGroup + 1].startTick < beatStart + 480) {
                ++endGroup;
            }
            bool hasTripletOffset = false;
            for (size_t g = idx; g <= endGroup; ++g) {
                int off = voiceChords[v][g].startTick - beatStart;
                if (off == 160 || off == 320) {
                    hasTripletOffset = true;
                    break;
                }
            }
            bool isTripletBeat = hasTripletOffset;

            if (!isTripletBeat && ch.startTick > currentTick) {
                fillGapWithRests(track, currentTick, ch.startTick);
                currentTick = ch.startTick;
            }

            if (isTripletBeat && beatStart >= currentTick) {
                if (beatStart > currentTick) {
                    fillGapWithRests(track, currentTick, beatStart);
                    currentTick = beatStart;
                }

                if (Measure* tripM = score->tick2measure(Fraction::fromTicks(beatStart))) {
                    for (Segment* s = tripM->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
                        if (EngravingItem* oldEl = s->element(track); oldEl && oldEl->isRest()) {
                            Rest* r = toRest(oldEl);
                            if (r->isFullMeasureRest() || r->durationType() == DurationType::V_MEASURE) {
                                score->undoRemoveElement(oldEl);
                            }
                        }
                    }
                }
                Rest* qRest = score->setRest(Fraction::fromTicks(beatStart), track, Fraction(1, 4), false, nullptr, false);
                if (qRest) {
                    Tuplet* tuplet = score->addTuplet(qRest, Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                                                      TupletBracketType::AUTO_BRACKET);
                    if (tuplet) {
                        std::array<const QuantizedChord*, 3> slotChords = { nullptr, nullptr, nullptr };
                        size_t groupCount = endGroup - idx + 1;
                        if (groupCount == 3) {
                            for (int s = 0; s < 3; ++s) {
                                if (!voiceChords[v][idx + s].pitches.empty()) {
                                    slotChords[s] = &voiceChords[v][idx + s];
                                }
                            }
                        } else {
                            for (size_t g = idx; g <= endGroup; ++g) {
                                int s = (voiceChords[v][g].startTick - beatStart) / 160;
                                if (s >= 0 && s < 3 && !voiceChords[v][g].pitches.empty()) {
                                    slotChords[s] = &voiceChords[v][g];
                                }
                            }
                        }

                        // Populate occupied slots using official undo-aware setNoteRest / addNote
                        std::vector<DurationElement*> initEls = tuplet->elements();
                        for (int s = 0; s < 3 && s < static_cast<int>(initEls.size()); ++s) {
                            if (slotChords.at(s) && !slotChords.at(s)->pitches.empty() && initEls[s] && initEls[s]->isChordRest()) {
                                Segment* slotSeg = toChordRest(initEls[s])->segment();
                                if (!slotSeg) {
                                    continue;
                                }
                                NoteVal nv0 = NoteInput::noteVal(score, slotChords.at(s)->pitches[0], staffIdx, true);
                                score->setNoteRest(slotSeg, track, nv0, Fraction(1, 8), DirectionV::AUTO);
                                if (slotChords.at(s)->pitches.size() > 1) {
                                    if (EngravingItem* el = slotSeg->element(track); el && el->isChord()) {
                                        Chord* c = toChord(el);
                                        for (size_t pi = 1; pi < slotChords.at(s)->pitches.size(); ++pi) {
                                            NoteVal nv = NoteInput::noteVal(score, slotChords.at(s)->pitches[pi], staffIdx, true);
                                            {
                                                Note* n = Factory::createNote(c);
                                                n->setTrack(c->track());
                                                n->setNval(nv);
                                                score->undoAddElement(n);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                currentTick = beatStart + 480;
                idx = endGroup;
                continue;
            }

            // Zabezpieczenie: jesli pojedyncza nuta poza triola ma nietypowa dlugosc triolowa (np. 160),
            // zaokraglamy ja do najblizszej czystej wartosci binarnej (120/240), zeby uniknac lukow 1/32+1/64+1/128!
            int safeDuration = ch.durationTicks;
            if (safeDuration % 60 != 0) {
                safeDuration = std::max(120, static_cast<int>(std::round(static_cast<double>(safeDuration) / 120.0)) * 120);
            }

            // Fill gap before chord with rests if necessary
            if (ch.startTick > currentTick) {
                fillGapWithRests(track, currentTick, ch.startTick);
                currentTick = ch.startTick;
            }

            // Insert note/chord at exact ch.startTick segment in its measure (never overwrites previous 16ths after tuplets)
            Measure* noteM = score->tick2measure(Fraction::fromTicks(ch.startTick));
            Segment* seg = noteM ? noteM->getSegment(SegmentType::ChordRest, Fraction::fromTicks(ch.startTick)) : nullptr;
            if (!seg) {
                currentTick = ch.endTick();
                continue;
            }

            if (noteM) {
                for (Segment* s = noteM->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
                    int sTick = s->tick().ticks();
                    if (EngravingItem* oldEl = s->element(track); oldEl && oldEl->isRest()) {
                        Rest* r = toRest(oldEl);
                        bool isFullBarRest = r->isFullMeasureRest() || r->durationType() == DurationType::V_MEASURE;
                        if (isFullBarRest || (sTick >= ch.startTick && sTick < ch.startTick + safeDuration)) {
                            score->undoRemoveElement(oldEl);
                        }
                    }
                }
            }
            NoteVal nv0 = NoteInput::noteVal(score, ch.pitches[0], staffIdx, true);
            DirectionV stemDir = DirectionV::AUTO;
            if (isDrumStaff && !voiceChords[1].empty()) {
                stemDir = (v == 0) ? DirectionV::UP : DirectionV::DOWN;
            }
            score->setNoteRest(seg, track, nv0, Fraction::fromTicks(safeDuration), stemDir);
            if (noteM && ch.startTick + safeDuration > noteM->endTick().ticks()) {
                int remTicks = (ch.startTick + safeDuration) - noteM->endTick().ticks();
                Measure* nextM = noteM->nextMeasure();
                if (nextM && remTicks > 0) {
                    Segment* s2 = nextM->getSegment(SegmentType::ChordRest, nextM->tick());
                    if (s2 && (!s2->element(track) || !s2->element(track)->isChord())) {
                        if (EngravingItem* oldRest = s2->element(track)) {
                            score->undoRemoveElement(oldRest);
                        }
                        score->setNoteRest(s2, track, nv0, Fraction::fromTicks(remTicks), stemDir);
                    }
                    if (Segment* s1 = score->tick2segment(Fraction::fromTicks(ch.startTick), false, SegmentType::ChordRest)) {
                        EngravingItem* el1 = s1->element(track);
                        EngravingItem* el2 = s2 ? s2->element(track) : nullptr;
                        if (el1 && el1->isChord() && el2 && el2->isChord()) {
                            Note* n1 = toChord(el1)->upNote();
                            Note* n2 = toChord(el2)->upNote();
                            if (n1 && n2 && !n1->tieFor() && !n2->tieBack() && n2->pitch() == n1->pitch()) {
                                Tie* tie = Factory::createTie(n1);
                                tie->setStartNote(n1);
                                tie->setEndNote(n2);
                                tie->setTrack(track);
                                n1->setTieFor(tie);
                                n2->setTieBack(tie);
                                score->undoAddElement(tie);
                            }
                        }
                    }
                }
            }

            if (preserveVelocity && !ch.velocities.empty()) {
                if (Segment* baseSeg = score->tick2segment(Fraction::fromTicks(ch.startTick), false, SegmentType::ChordRest)) {
                    if (EngravingItem* baseEl = baseSeg->element(track); baseEl && baseEl->isChord()) {
                        Note* n0 = toChord(baseEl)->upNote();
                        int vel0 = std::clamp(ch.velocities[0], 1, 127);
                        while (n0) {
                            n0->setUserVelocity(vel0);
                            n0 = (n0->tieFor() && n0->tieFor()->endNote()) ? n0->tieFor()->endNote() : nullptr;
                        }
                    }
                }
            }
            // If chord has multiple notes, add remaining pitches to the created Chord element
            // AND propagate them across any tied chords spanning barlines!
            if (ch.pitches.size() > 1) {
                Segment* chordSeg = score->tick2segment(Fraction::fromTicks(ch.startTick), false, SegmentType::ChordRest);
                if (chordSeg) {
                    EngravingItem* item = chordSeg->element(track);
                    if (item && item->isChord()) {
                        Chord* firstChord = toChord(item);
                        std::vector<Chord*> tiedChords = { firstChord };
                        Note* baseNote = firstChord->upNote();
                        while (baseNote && baseNote->tieFor() && baseNote->tieFor()->endNote()) {
                            baseNote = baseNote->tieFor()->endNote();
                            if (baseNote && baseNote->chord()) {
                                tiedChords.push_back(baseNote->chord());
                            }
                        }

                        for (size_t i = 1; i < ch.pitches.size(); ++i) {
                            NoteVal nv = NoteInput::noteVal(score, ch.pitches[i], staffIdx, true);
                            Note* prevAddedNote = nullptr;
                            for (Chord* c : tiedChords) {
                                Note* added = Factory::createNote(c);
                                added->setTrack(c->track());
                                added->setNval(nv);
                                score->undoAddElement(added);
                                if (added && preserveVelocity && i < ch.velocities.size()) {
                                    added->setUserVelocity(std::clamp(ch.velocities[i], 1, 127));
                                }
                                if (prevAddedNote && added) {
                                    Tie* tie = Factory::createTie(prevAddedNote);
                                    tie->setStartNote(prevAddedNote);
                                    tie->setEndNote(added);
                                    tie->setTrack(track);
                                    prevAddedNote->setTieFor(tie);
                                    added->setTieBack(tie);
                                    score->undoAddElement(tie);
                                }
                                prevAddedNote = added;
                            }
                        }
                    }
                }
            }

            currentTick = ch.startTick + safeDuration;
        }

        // Pad the remainder of the final measure in each active voice up to its full time signature
        if (!voiceChords[v].empty()) {
            Measure* lastVoiceM = score->tick2measure(Fraction::fromTicks(std::max(recordingStartTick, currentTick - 1)));
            if (lastVoiceM && currentTick < lastVoiceM->endTick().ticks()) {
                fillGapWithRests(track, currentTick, lastVoiceM->endTick().ticks());
            }
        }
    }

    // Ensure no measure in the score has 0 duration in Voice 1
    const track_idx_t mainTrk = staffIdx * VOICES;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        bool hasAnyEl = false;
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            if (s->element(mainTrk)) {
                hasAnyEl = true;
                break;
            }
        }
        if (!hasAnyEl) {
            if (Segment* rSeg = m->getSegment(SegmentType::ChordRest, m->tick())) {
                Rest* r = Factory::createRest(rSeg, TDuration(DurationType::V_MEASURE));
                r->setTicks(m->ticks());
                r->setTrack(mainTrk);
                score->undoAddElement(r);
            }
        }
    }

    if (generateDynamics && !chords.empty()) {
        std::vector<QuantizedChord> sortedAll = chords;
        std::sort(sortedAll.begin(), sortedAll.end(), [](const QuantizedChord& a, const QuantizedChord& b) {
            return a.startTick < b.startTick;
        });
        std::vector<std::pair<int, int> > timelineVel;
        for (const auto& c : sortedAll) {
            if (c.velocities.empty()) {
                continue;
            }
            int maxV = *std::max_element(c.velocities.begin(), c.velocities.end());
            if (!timelineVel.empty() && timelineVel.back().first == c.startTick) {
                timelineVel.back().second = std::max(timelineVel.back().second, maxV);
            } else {
                timelineVel.push_back({ c.startTick, maxV });
            }
        }
        auto velToDyn = [](int v) -> DynamicType {
            if (v <= 58) {
                return DynamicType::P;
            }
            if (v <= 98) {
                return DynamicType::MF;
            }
            return DynamicType::F;
        };
        if (!timelineVel.empty()) {
            // Estimate initial phrase background level from the lower-middle of the first up to 4 notes
            // so an accented opening note(s) gets an accent (>) over the true phrase dynamic (e.g., p)
            std::vector<int> initVels;
            for (size_t k = 0; k < std::min<size_t>(4, timelineVel.size()); ++k) {
                initVels.push_back(timelineVel[k].second);
            }
            std::sort(initVels.begin(), initVels.end());
            int baselineVel = (initVels.size() >= 3) ? initVels[1] : initVels[0];
            DynamicType currentDyn = velToDyn(baselineVel);
            auto addDynAtTick = [&](int tick, DynamicType dt) {
                Segment* s = score->tick2segment(Fraction::fromTicks(tick), false, SegmentType::ChordRest);
                if (!s) {
                    return;
                }
                Dynamic* dyn = Factory::createDynamic(s);
                dyn->setDynamicType(dt);
                dyn->setXmlText(Dynamic::dynamicText(dt));
                dyn->setTrack(staffIdx * VOICES);
                score->undoAddElement(dyn);
            };
            auto addAccentAtTick = [&](int tick) {
                Segment* s = score->tick2segment(Fraction::fromTicks(tick), false, SegmentType::ChordRest);
                if (!s) {
                    return;
                }
                for (int vIdx = 0; vIdx < static_cast<int>(VOICES); ++vIdx) {
                    EngravingItem* el = s->element(staffIdx * VOICES + vIdx);
                    if (el && el->isChord()) {
                        Chord* cr = toChord(el);
                        Articulation* art = Factory::createArticulation(cr);
                        art->setSymId(SymId::articAccentAbove);
                        art->setTrack(cr->track());
                        score->undoAddElement(art);
                        break;
                    }
                }
            };
            addDynAtTick(timelineVel[0].first, currentDyn);
            for (size_t i = 0; i < timelineVel.size(); ++i) {
                int v = timelineVel[i].second;
                int diff = v - baselineVel;
                if (std::abs(diff) <= 28) {
                    continue;
                }
                DynamicType candidateDyn = velToDyn(v);
                // Require at least 3 consecutive notes in the new dynamic zone to change phrase dynamics;
                // otherwise treat isolated loud hits as accents (>) and ignore isolated ghost notes
                bool sustainedChange = (candidateDyn != currentDyn)
                                       && (i + 2 < timelineVel.size())
                                       && (velToDyn(timelineVel[i + 1].second) == candidateDyn)
                                       && (velToDyn(timelineVel[i + 2].second) == candidateDyn);
                if (sustainedChange) {
                    currentDyn = candidateDyn;
                    baselineVel = v;
                    addDynAtTick(timelineVel[i].first, currentDyn);
                } else if (diff > 28) {
                    addAccentAtTick(timelineVel[i].first);
                }
            }
        }
    }
}
} // namespace mu::engraving
