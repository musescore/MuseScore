/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#include <cfloat>
#include <map>
#include <set>

#include "chordlayout.h"

#include "containers.h"

#include "dom/accidental.h"
#include "dom/arpeggio.h"
#include "dom/chordbracket.h"
#include "dom/beam.h"
#include "dom/chord.h"
#include "dom/clef.h"
#include "dom/factory.h"
#include "dom/fingering.h"
#include "dom/glissando.h"
#include "dom/guitarbend.h"
#include "dom/hook.h"
#include "dom/jianpudurationline.h"
#include "dom/jianpuoctavedot.h"
#include "dom/ledgerline.h"
#include "dom/lyrics.h"
#include "dom/measure.h"
#include "dom/note.h"
#include "dom/ornament.h"
#include "dom/page.h"
#include "dom/parenthesis.h"
#include "dom/part.h"
#include "dom/pitchspelling.h"
#include "dom/rest.h"
#include "dom/score.h"
#include "dom/segment.h"
#include "dom/slur.h"
#include "dom/staff.h"
#include "dom/stem.h"
#include "dom/stemslash.h"
#include "dom/system.h"
#include "dom/tie.h"
#include "dom/tremolosinglechord.h"
#include "dom/tremolotwochord.h"
#include "dom/utils.h"
#include "editing/editparentheses.h"
#include "editing/navigation.h"

#include "accidentalslayout.h"
#include "arpeggiolayout.h"
#include "autoplace.h"
#include "beamlayout.h"
#include "beamtremololayout.h"
#include "horizontalspacing.h"
#include "parenthesislayout.h"
#include "restlayout.h"
#include "slurtielayout.h"
#include "stemlayout.h"
#include "systemlayout.h"
#include "tlayout.h"
#include "tremololayout.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::engraving::rendering::score;

static constexpr Spatium STAFFTYPE_TAB_DEFAULTDOTDIST_X = 0.75_sp;

static double jianpuBeamOffset(const Chord* chord, PlacementV placement, const LayoutContext& ctx)
{
    const Beam* beam = chord->beam();
    if (!beam || ctx.conf().styleV(Sid::jianpuDiminutionBeamPlacement).value<PlacementV>() != placement) {
        return 0.0;
    }

    const int lines = BeamTremoloLayout::strokeCount(beam->ldata(), chord);
    const double distance = ctx.conf().styleAbsolute(Sid::jianpuDiminutionBeamDistance);
    return (distance * lines) * chord->magS();
}

static bool isSingleChordMeasureNoteParenGroup(const Chord* chord, const ParenthesisGroup* group)
{
    if (!chord || !group || group->empty()) {
        return false;
    }
    if (group->anyParen() && group->anyParen()->spanStaff()) {
        return false;
    }
    for (const EngravingItem* el : group->elements()) {
        if (!el || !el->isNote() || toNote(el)->chord() != chord) {
            return false;
        }
    }
    return true;
}

static void layoutSingleChordMeasureNoteParenGroups(const Chord* chord, const LayoutContext& ctx)
{
    const Measure* measure = chord ? chord->findMeasure() : nullptr;
    if (!measure || !measure->parenthesisGroups()) {
        return;
    }
    for (const ParenthesisGroup* group : *measure->parenthesisGroups()) {
        if (isSingleChordMeasureNoteParenGroup(chord, group)) {
            ParenthesisLayout::layoutParenthesisGroup(measure, group, ctx);
        }
    }
}

void ChordLayout::layout(Chord* item, LayoutContext& ctx)
{
    if (item->notes().empty()) {
        return;
    }
    if (item->onTabStaff()) {
        layoutTablature(item, ctx);
    } else {
        layoutPitched(item, ctx);
    }
}

void ChordLayout::layoutPitched(Chord* item, LayoutContext& ctx)
{
    for (Chord* c : item->graceNotes()) {
        layoutPitched(c, ctx);
    }

    double mag_             = item->staff() ? item->staff()->staffMag(item) : 1.0;      // palette elements do not have a staff
    double dotNoteDistance  = ctx.conf().styleAbsolute(Sid::dotNoteDistance) * mag_;

    double chordX           = (item->noteType() == NoteType::NORMAL) ? item->ldata()->pos().x() : 0.0;

    double lll    = 0.0;           // space to leave at left of chord
    double rrr    = 0.0;           // space to leave at right of chord
    double lhead  = 0.0;           // amount of notehead to left of chord origin
    Note* upnote = item->upNote();
    Note* downnote = item->downNote();
    Note* leftNote = nullptr;

    delete item->tabDur();     // no TAB? no duration symbol! (may happen when converting a TAB into PITCHED)
    item->setTabDur(nullptr);

    //-----------------------------------------
    //  process notes
    //-----------------------------------------

    // Keeps track if there are any accidentals in this chord.
    // Used to remove excess space in front of arpeggios.
    // See GitHub issue #8970 for more details.
    // https://github.com/musescore/MuseScore/issues/8970
    std::vector<Accidental*> chordAccidentals;

    const bool isJianpuStaff = item->onJianpuStaff();

    std::vector<Note*> notes = item->notes();
    if (isJianpuStaff) {
        std::reverse(notes.begin(), notes.end()); // highest pitch on top
    }

    // Jianpu Y origin is at the center of the number.
    // It always starts half a spatium above, aligned with the middle of the measure line.
    double jianpuOffsetY = upnote ? -upnote->spatium() * .5 * mag_ : 0.0;

    // Grace notes are placed above the main notehead, so start with an offset.
    if (item->isGrace() && item->staff()) {
        // Use the staff scale (mag_) rather than the grace-note scale (item->mag()) so the
        // offset matches the normal note's box height, keeping the gap consistent.
        jianpuOffsetY -= item->staff()->staffTypeForElement(item)->jianpuBoxH() * mag_;
    }

    const double itemMag = item->mag();
    for (Note* note : notes) {
        Note::LayoutData* ldata = note->mutldata();
        TLayout::layoutNote(note, ldata);

        if (isJianpuStaff) {
            const std::vector<JianpuOctaveDot*>& dots = note->jianpuOctaveDots();
            // Jianpu spacing rules for octave dots, beams, and notes:
            // - Dot-to-note uses dot centerline to note boundary distance.
            // - Beam-to-note uses beam centerline to note boundary distance.
            // - Dot-to-dot and beam-to-dot/beam use centerline-to-centerline distance.
            const double dotDistance = ctx.conf().styleAbsolute(Sid::jianpuOctaveDotDistance) * itemMag;

            // Move the current note down if it is has octave dots above it
            if (note != upnote && !dots.empty() && dots.back()->ldata()->above) {
                jianpuOffsetY += dots.size() * dotDistance;
            }

            // Jianpu digits in same chord will be vertically stacked
            ldata->moveY(jianpuOffsetY);

            // Move the next note down if current note has octave dots in below
            if (!dots.empty() && !dots.back()->ldata()->above) {
                jianpuOffsetY += dots.size() * dotDistance;
            }

            // Add extra offset for beam if it is upnote
            if (note == upnote) {
                jianpuOffsetY += jianpuBeamOffset(item, PlacementV::BELOW, ctx);
            }

            jianpuOffsetY += ldata->bbox().height();
            jianpuOffsetY += ctx.conf().styleAbsolute(Sid::jianpuNumberVerticalDistance) * itemMag;
        }

        double x1 = note->pos().x() + chordX;
        double x2 = x1 + note->headWidth();
        lll      = std::max(lll, -x1);
        rrr      = std::max(rrr, x2);
        // track amount of space due to notehead only
        lhead    = std::max(lhead, -x1);
        if (!leftNote || note->x() < leftNote->x()) {
            leftNote = note;
        }

        Accidental* accidental = note->accidental();
        if (accidental && accidental->visible()) {
            chordAccidentals.push_back(accidental);
        }
        if (accidental && accidental->addToSkyline() && !note->fixed()) {
            // convert x position of accidental to segment coordinate system
            double x = accidental->pos().x() + note->pos().x() + chordX;
            // distance from accidental to note already taken into account
            // but here perhaps we create more padding in *front* of accidental?
            x -= ctx.conf().styleAbsolute(Sid::accidentalDistance) * mag_;
            lll = std::max(lll, -x);
        }

        // clear layout for note-based fingerings
        for (EngravingItem* e : note->el()) {
            if (e->isFingering()) {
                Fingering* f = toFingering(e);
                if (f->layoutType() == ElementType::NOTE) {
                    f->setPos(PointF());
                    f->setbbox(RectF());
                }
            }
        }
    }

    // Account for left note parentheses before positioning arpeggios so arpeggios stay clear of '('
    if (const Measure* measure = item->findMeasure(); measure&& measure->parenthesisGroups()) {
        bool hasSingleChordNoteParen = false;
        for (const ParenthesisGroup* group : *measure->parenthesisGroups()) {
            if (isSingleChordMeasureNoteParenGroup(item, group)) {
                hasSingleChordNoteParen = true;
                break;
            }
        }
        if (hasSingleChordNoteParen) {
            fillShape(item, item->mutldata(), ctx.conf());
            layoutSingleChordMeasureNoteParenGroups(item, ctx);
            for (const ParenthesisGroup* group : *measure->parenthesisGroups()) {
                if (!isSingleChordMeasureNoteParenGroup(item, group)) {
                    continue;
                }
                if (const Parenthesis* lp
                        =group->leftParen(); lp && lp->addToSkyline() && !lp->ldata()->isSkipDraw() && !lp->shape().empty()) {
                    const double lpLeft = lp->ldata()->bbox().left() + (lp->pos().x() - lp->ldata()->anchorOriginInMeasure.x()) + chordX;
                    lll = std::max(lll, -lpLeft);
                }
            }
        }
    }

    // A chord can have its own arpeggio and also be part of another arpeggio's span.  We need to lay out both of these arpeggios properly
    Arpeggio* oldSpanArp = item->spanArpeggio();
    Arpeggio* newSpanArp = nullptr;

    // If item has an arpeggio: mark chords which are part of the arpeggio
    if (item->arpeggio()) {
        item->arpeggio()->findAndAttachToChords();
        item->arpeggio()->mutldata()->maxChordPad = 0.0;
        item->arpeggio()->mutldata()->minChordX = DBL_MAX;
        TLayout::layoutItem(item->arpeggio(), ctx);
    }

    if (item->spanArpeggio() != oldSpanArp) {
        newSpanArp = item->spanArpeggio();
    }
    // If item is within arpeggio span, keep track of largest space needed between glissando and chord across staves
    double lllMax = lll;
    for (Arpeggio* spanArp : { oldSpanArp, newSpanArp }) {
        if (!spanArp || !spanArp->chord()) {
            continue;
        }

        Arpeggio::LayoutData* arpldata = spanArp->mutldata();

        const Segment* seg = spanArp->chord()->segment();
        const EngravingItem* endItem = seg->element(spanArp->endTrack());
        const Chord* endChord = item;
        if (endItem && endItem->isChord()) {
            endChord = toChord(endItem);
        }

        // If a note is covered in the voice span but located outside the visual span of the arpeggio calculate accidental offset later
        bool aboveStart
            = std::make_pair(item->vStaffIdx(), item->downLine()) < std::make_pair(spanArp->vStaffIdx(), spanArp->chord()->upLine());
        bool belowEnd = std::make_pair(item->vStaffIdx(), item->upLine()) > std::make_pair(endChord->vStaffIdx(), endChord->downLine());

        if (!(aboveStart || belowEnd)) {
            ElementType elType = spanArp->type();
            const PaddingTable& paddingTable = item->score()->paddingTables().horizontalPaddingTable();
            double arpeggioNoteDistance = paddingTable.at(elType).at(ElementType::NOTE) * mag_;
            double arpeggioLedgerDistance = paddingTable.at(elType).at(ElementType::LEDGER_LINE) * mag_;
            int firstLedgerBelow = item->staff()->lines(item->downNote()->tick()) * 2 - 1;
            int firstLedgerAbove = -1;

            double gapSize = arpeggioNoteDistance;

            if (leftNote && muse::RealIsNull(leftNote->x())) {
                if (downnote->line() > firstLedgerBelow || upnote->line() < firstLedgerAbove) {
                    gapSize = arpeggioLedgerDistance + ctx.conf().styleS(Sid::ledgerLineLength).val() * item->spatium();
                }
            } else if (leftNote && (leftNote->line() > firstLedgerBelow || leftNote->line() < firstLedgerAbove)) {
                gapSize = arpeggioLedgerDistance + ctx.conf().styleS(Sid::ledgerLineLength).val() * item->spatium();
            }

            double arpChordX = std::min(chordX, 0.0);

            if (!chordAccidentals.empty()) {
                double arpeggioAccidentalDistance = paddingTable.at(elType).at(ElementType::ACCIDENTAL) * mag_;
                double accidentalDistance = ctx.conf().styleAbsolute(Sid::accidentalDistance) * mag_;
                gapSize = arpeggioAccidentalDistance - accidentalDistance;
                gapSize -= ArpeggioLayout::insetDistance(spanArp, ctx, mag_, item, chordAccidentals);
            }

            const RectF arpBounds = spanArp->shape().empty() ? spanArp->ldata()->bbox() : spanArp->shape().bbox();
            const double rightOverhang = std::max(0.0, arpBounds.right() - spanArp->ldata()->bbox().right());
            double extraX = spanArp->width() + rightOverhang + gapSize;

            // Track leftmost chord position, as we we always want the arpeggio to be to the left of this
            arpldata->minChordX = std::min(arpldata->minChordX, arpChordX);

            // Save this to arpeggio if largest
            arpldata->maxChordPad = std::max(arpldata->maxChordPad, lll + extraX);

            // If first chord in arpeggio set y
            if (item->arpeggio() && item->arpeggio() == spanArp) {
                double y1 = upnote->pos().y() - upnote->headHeight() * .5;
                item->arpeggio()->mutldata()->setPosY(y1);
            }

            Note* endDownNote = endChord->downNote();

            // If last chord in arpeggio, set x
            if (endDownNote->track() == item->track()) {
                // Amount to move arpeggio from it's parent chord to factor in chords further to the left
                double firstChordX = spanArp->chord()->ldata()->pos().x();
                double xDiff = firstChordX - arpldata->minChordX;

                double offset = -(xDiff + arpldata->maxChordPad);
                spanArp->mutldata()->setPosX(offset);
                if (spanArp->visible()) {
                    lllMax = std::max(lllMax, offset);
                }

                // Refresh earlier spanned chords whose shapes were built before spanArp->pos().x() was finalized
                if (const Segment* chordSeg = item->segment()) {
                    const track_idx_t startTrk = spanArp->track();
                    const track_idx_t endTrk = spanArp->endTrack();
                    for (track_idx_t trk = startTrk; trk < endTrk; ++trk) {
                        EngravingItem* el = chordSeg->element(trk);
                        if (el && el != item && el->isChord()) {
                            Chord* c = toChord(el);
                            if (c->arpeggio() == spanArp || c->spanArpeggio() == spanArp) {
                                fillShape(c, c->mutldata(), ctx.conf());
                            }
                        }
                    }
                }
            }
        }
    }

    lll = lllMax;

    if (item->dots()) {
        double x = item->dotPosX() + dotNoteDistance
                   + double(item->dots() - 1) * ctx.conf().styleAbsolute(Sid::dotDotDistance) * mag_;
        x += item->symWidth(SymId::augmentationDot);
        rrr = std::max(rrr, x);
    }

    if (item->hook()) {
        if (item->beam()) {
            ctx.mutDom().undoRemoveElement(item->hook());
        } else {
            TLayout::layoutHook(item->hook(), item->hook()->mutldata());
            if (item->up() && item->stem()) {
                // hook position is not set yet
                double x = item->hook()->ldata()->bbox().right() + item->stem()->flagPosition().x() + chordX;
                rrr = std::max(rrr, x);
            }
        }
    }

    item->setSpaceLw(lll);
    item->setSpaceRw(rrr);

    for (Note* note : item->notes()) {
        layoutNote2(note, ctx);
    }

    for (EngravingItem* e : item->el()) {
        // Cannot layout slurs as chord positions are not fixed
        // Chord brackets should be the outermost element
        if (e->isSlur() || e->isChordBracket()) {
            continue;
        }
        TLayout::layoutItem(e, ctx);
        if (e->isChordLine()) {
            RectF tbbox = e->ldata()->bbox().translated(e->pos());
            double lx = tbbox.left() + chordX;
            double rx = tbbox.right() + chordX;
            if (-lx > item->spaceLw()) {
                item->setSpaceLw(item->spaceLw() - lx);
            }
            if (rx > item->spaceRw()) {
                item->setSpaceRw(rx);
            }
        }
    }

    // align note-based fingerings
    std::vector<Fingering*> alignNote;
    double xNote = DBL_MAX;
    for (Note* note : item->notes()) {
        bool leftFound = false;
        for (EngravingItem* e : note->el()) {
            if (e->isFingering() && e->autoplace()) {
                Fingering* f = toFingering(e);
                if (f->layoutType() == ElementType::NOTE && f->textStyleType() == TextStyleType::LH_GUITAR_FINGERING) {
                    alignNote.push_back(f);
                    if (!leftFound) {
                        leftFound = true;
                        double xf = f->ldata()->pos().x();
                        xNote = std::min(xNote, xf);
                    }
                }
            }
        }
    }
    for (Fingering* f : alignNote) {
        f->mutldata()->setPosX(xNote);
    }

    if (TremoloSingleChord* tremolo = item->tremoloSingleChord()) {
        TremoloLayout::layout(tremolo, tremolo->mutldata(), ctx);
    }

    layoutLvArticulation(item, ctx);

    syncGeneratedNoteParenGroups(item);
    if (Stem* stem = item->stem(); stem && (stem->leftParen() || stem->rightParen())) {
        ParenthesisLayout::layoutParentheses(stem, ctx);
    }
    ParenthesisLayout::layoutChordParentheses(item, ctx);

    fillShape(item, item->mutldata(), ctx.conf());
    layoutSingleChordMeasureNoteParenGroups(item, ctx);
    fillShape(item, item->mutldata(), ctx.conf());
}

void ChordLayout::layoutTablature(Chord* item, LayoutContext& ctx)
{
    double _spatium          = item->spatium();
    double mag_ = item->staff() ? item->staff()->staffMag(item) : 1.0;    // palette elements do not have a staff
    double dotNoteDistance = ctx.conf().styleAbsolute(Sid::dotNoteDistance) * mag_;
    double minNoteDistance = ctx.conf().styleAbsolute(Sid::minNoteDistance) * mag_;
    double minTieLength = ctx.conf().styleAbsolute(Sid::minTieLength) * mag_;

    for (Chord* c : item->graceNotes()) {
        layoutTablature(c, ctx);
    }

    double lll         = 0.0;                    // space to leave at left of chord
    double rrr         = 0.0;                    // space to leave at right of chord
    Note* upnote       = item->upNote();
    double headWidth   = item->symWidth(SymId::noteheadBlack);
    const Staff* st    = item->staff();
    const StaffType* tab = st->staffTypeForElement(item);
    double lineDist    = tab->lineDistance().val() * _spatium;
    double stemX       = 0.5 * headWidth;
    int ledgerLines = 0;
    double llY         = 0.0;

    size_t numOfNotes  = item->notes().size();
    double minY        = 1000.0;                 // just a very large value
    for (size_t i = 0; i < numOfNotes; ++i) {
        Note* note = item->notes().at(i);
        note->updateFrettingForTiesAndBends();
        ChordLayout::setDotRelativeLine(note, 0, ctx);
        TLayout::layoutNote(note, note->mutldata());
        // set headWidth to max fret text width
        double fretWidth = note->ldata()->bbox().width();
        if (headWidth < fretWidth) {
            headWidth = fretWidth;
        }
        // centre fret string on stem
        double x = stemX - fretWidth * 0.5;
        double y = note->fixed() ? note->line() * lineDist / 2 : tab->physStringToYOffset(note->string()).toAbsolute(_spatium);
        note->setPos(x, y);
        if (y < minY) {
            minY  = y;
        }
        int currLedgerLines   = tab->numOfTabLedgerLines(note->string());
        if (currLedgerLines > ledgerLines) {
            ledgerLines = currLedgerLines;
            llY         = y;
        }

        // allow extra space for shortened ties; this code must be kept synchronized
        // with the tie positioning code in Tie::slurPos()
        // but the allocation of space needs to be performed here
        Tie* tie;
        tie = note->tieBack();
        if (tie && tie->addToSkyline()) {
            SlurTieLayout::calculateDirection(tie);
            double overlap = 0.0;                // how much tie can overlap start and end notes
            bool shortStart = false;            // whether tie should clear start note or not
            Note* startNote = tie->startNote();
            Chord* startChord = startNote ? startNote->chord() : nullptr;
            if (startChord && startChord->measure() == item->measure() && startChord == Navigation::prevChordRest(item)) {
                double startNoteWidth = startNote->width();
                // overlap into start chord?
                // if in start chord, there are several notes or stem and tie in same direction
                if (startChord->notes().size() > 1 || (startChord->stem() && startChord->up() == tie->up())) {
                    // clear start note (1/8 of fret mark width)
                    shortStart = true;
                    overlap -= startNoteWidth * 0.125;
                } else {            // overlap start note (by ca. 1/3 of fret mark width)
                    overlap += startNoteWidth * 0.35;
                }
                // overlap into end chord (this)?
                // if several notes or neither stem or tie are up
                if (item->notes().size() > 1 || (item->stem() && !item->up() && !tie->up())) {
                    // for positive offset:
                    //    use available space
                    // for negative x offset:
                    //    space is allocated elsewhere, so don't re-allocate here
                    if (!RealIsNull(note->ldata()->pos().x())) {                      // this probably does not work for TAB, as
                        overlap += std::abs(note->ldata()->pos().x());              // _pos is used to centre the fret on the stem
                    } else {
                        overlap -= fretWidth * 0.125;
                    }
                } else {
                    if (shortStart) {
                        overlap += fretWidth * 0.15;
                    } else {
                        overlap += fretWidth * 0.35;
                    }
                }
                double d = std::max(minTieLength - overlap, 0.0);
                lll = std::max(lll, d);
            }
        }
    }

    // create ledger lines, if required (in some historic styles)
    if (ledgerLines > 0) {
        item->resizeLedgerLinesTo(ledgerLines);
        double extraLen    = 0;
        double llX         = stemX - (headWidth + extraLen) * 0.5;
        for (int i = 0; i < ledgerLines; i++) {
            LedgerLine* ldgLin = item->ledgerLines()[i];
            ldgLin->setTrack(item->track());
            ldgLin->setVisible(item->visible());
            ldgLin->setLen(headWidth + extraLen);
            ldgLin->setPos(llX, llY);
            TLayout::layoutLedgerLine(ldgLin, ctx);
            llY += lineDist / ledgerLines;
        }
        headWidth += extraLen;            // include ledger lines extra width in chord width
    }

    // horiz. spacing: leave half width at each side of the (potential) stem
    double halfHeadWidth = headWidth * 0.5;
    if (lll < stemX - halfHeadWidth) {
        lll = stemX - halfHeadWidth;
    }
    if (rrr < stemX + halfHeadWidth) {
        rrr = stemX + halfHeadWidth;
    }
    // align dots to the widest fret mark (not needed in all TAB styles, but harmless anyway)
    item->setDotPosX(headWidth);

    if (item->shouldHaveStem()) {
        // if stem is required but missing, add it;
        // set stem position (stem length is set in Chord:layoutStem() )
        if (!item->stem()) {
            Stem* stem = Factory::createStem(item);
            stem->setGenerated(true);
            ctx.mutDom().addElement(stem);
        }
        item->stem()->setPos(StemLayout::tabStemPos(item, tab) * _spatium);
        if (item->hook()) {
            if (item->beam()) {
                ctx.mutDom().undoRemoveElement(item->hook());
            } else {
                if (rrr < stemX + item->hook()->width()) {
                    rrr = stemX + item->hook()->width();
                }

                item->hook()->setPos(item->stem()->flagPosition());
            }
        }
    } else {
        if (item->stem()) {
            ctx.mutDom().doUndoRemoveElement(item->stem());
            item->remove(item->stem());
        }
        if (item->hook()) {
            ctx.mutDom().doUndoRemoveElement(item->hook());
            item->remove(item->hook());
        }
        if (item->beam()) {
            ctx.mutDom().doUndoRemoveElement(item->beam());
            item->remove(item->beam());
        }
    }

    if (!tab->genDurations()                           // if tab is not set for duration symbols
        || track2voice(item->track())                        // or not in first voice
        || (item->isGrace()                                  // no tab duration symbols if grace notes
            && item->beamMode() == BeamMode::AUTO)) {      // and beammode == AUTO
        //
        delete item->tabDur();       // delete an existing duration symbol
        item->setTabDur(nullptr);
    } else {
        //
        // tab duration symbols
        //
        // if no previous CR
        // OR symbol repeat set to ALWAYS
        // OR symbol repeat condition is triggered
        // OR duration type and/or number of dots is different from current CR
        // OR chord beam mode not AUTO
        // OR previous CR is a rest
        // AND no not-stem
        // set a duration symbol (trying to re-use existing symbols where existing to minimize
        // symbol creation and deletion)
        bool needTabDur = false;
        bool repeat = false;
        if (!item->noStem()) {
            // check duration of prev. CR segm
            ChordRest* prevCR = Navigation::prevChordRest(item);
            if (prevCR == 0) {
                needTabDur = true;
            } else if (item->beamMode() != BeamMode::AUTO
                       || prevCR->durationType().type() != item->durationType().type()
                       || prevCR->dots() != item->dots()
                       || prevCR->tuplet() != item->tuplet()
                       || prevCR->isRest()) {
                needTabDur = true;
            } else if (tab->symRepeat() == TablatureSymbolRepeat::ALWAYS
                       || ((tab->symRepeat() == TablatureSymbolRepeat::MEASURE
                            || tab->symRepeat() == TablatureSymbolRepeat::SYSTEM)
                           && item->measure() != prevCR->measure())) {
                needTabDur = true;
                repeat = true;
            }
        }
        if (needTabDur) {
            // symbol needed; if not exist, create; if exists, update duration
            if (!item->tabDur()) {
                item->setTabDur(new TabDurationSymbol(item, tab, item->durationType().type(), item->dots()));
            } else {
                item->tabDur()->setDuration(item->durationType().type(), item->dots(), tab);
            }
            item->tabDur()->setRepeat(repeat);
//                  _tabDur->setMag(mag());           // useless to set grace mag: graces have no dur. symbol
            TLayout::layoutTabDurationSymbol(item->tabDur(), item->tabDur()->mutldata());
            if (minY < 0) {                           // if some fret extends above tab body (like bass strings)
                TabDurationSymbol::LayoutData* tdladata = item->tabDur()->mutldata();
                tdladata->moveY(minY);             // raise duration symbol
                tdladata->setBbox(tdladata->bbox().translated(0, minY));
            }
        } else {                                // symbol not needed: if exists, delete
            delete item->tabDur();
            item->setTabDur(nullptr);
        }
    }                                     // end of if(duration_symbols)

    if (item->arpeggio()) {
        item->arpeggio()->findAndAttachToChords();
        double y = upnote->pos().y() - upnote->headHeight() * .5;
        TLayout::layoutArpeggio(item->arpeggio(), item->arpeggio()->mutldata(), ctx.conf());
        const RectF arpBounds = item->arpeggio()->shape().empty() ? item->arpeggio()->ldata()->bbox() : item->arpeggio()->shape().bbox();
        const double rightOverhang = std::max(0.0, arpBounds.right() - item->arpeggio()->ldata()->bbox().right());
        lll += item->arpeggio()->width() + rightOverhang + _spatium * .5;
        item->arpeggio()->setPos(-lll, y);

        // handle the special case of _arpeggio->span() > 1
        // in layoutArpeggio2() after page layout has done so we
        // know the y position of the next staves
    }

    // allocate enough room for glissandi
    if (item->endsNoteAnchoredLine()) {
        if (!item->rtick().isZero()) {                          // if not at beginning of measure
            lll += _spatium * 0.5 + minTieLength;
        }
        // special case of system-initial glissando final note is handled in Glissando::layout() itself
    }

    if (item->hook()) {
        if (item->beam()) {
            ctx.mutDom().undoRemoveElement(item->hook());
        } else if (tab == 0) {
            TLayout::layoutHook(item->hook(), item->hook()->mutldata());
            if (item->up()) {
                // hook position is not set yet
                double x = item->hook()->ldata()->bbox().right() + item->stem()->flagPosition().x();
                rrr = std::max(rrr, x);
            }
        }
    }

    if (item->dots()) {
        double x = 0.0;
        // if stems are beside staff, dots are placed near to stem
        if (!tab->stemThrough()) {
            // if there is an unbeamed hook, dots should start after the hook
            if (item->hook() && !item->beam()) {
                x = item->hook()->width() + dotNoteDistance;
            }
            // if not, dots should start at a fixed distance right after the stem
            else {
                x = STAFFTYPE_TAB_DEFAULTDOTDIST_X.toAbsolute(_spatium);
            }
            item->setDotPosX(x);
        }
        // if stems are through staff, use dot position computed above on fret mark widths
        else {
            x = item->dotPosX() + dotNoteDistance
                + (item->dots() - 1) * ctx.conf().styleS(Sid::dotDotDistance).val() * _spatium;
        }
        x += item->symWidth(SymId::augmentationDot);
        rrr = std::max(rrr, x);
    }

    item->setSpaceLw(lll);
    item->setSpaceRw(rrr);

    double graceMag = ctx.conf().styleD(Sid::graceNoteMag);

    std::vector<Chord*> graceNotesBefore = item->Chord::graceNotesBefore();
    size_t nb = graceNotesBefore.size();
    if (nb) {
        double xl = -(item->spaceLw() + minNoteDistance);
        for (int i = static_cast<int>(nb) - 1; i >= 0; --i) {
            Chord* c = graceNotesBefore.at(i);
            xl -= c->spaceRw() /* * 1.2*/;
            c->setPos(xl, 0);
            xl -= c->spaceLw() + minNoteDistance * graceMag;
        }
        if (-xl > item->spaceLw()) {
            item->setSpaceLw(item->spaceLw() - xl);
        }
    }
    std::vector<Chord*> gna = item->graceNotesAfter();
    size_t na = gna.size();
    if (na) {
        // get factor for start distance after main note. Values found by testing.
        double fc;
        switch (item->durationType().type()) {
        case DurationType::V_LONG:    fc = 3.8;
            break;
        case DurationType::V_BREVE:   fc = 3.8;
            break;
        case DurationType::V_WHOLE:   fc = 3.8;
            break;
        case DurationType::V_HALF:    fc = 3.6;
            break;
        case DurationType::V_QUARTER: fc = 2.1;
            break;
        case DurationType::V_EIGHTH:  fc = 1.4;
            break;
        case DurationType::V_16TH:    fc = 1.2;
            break;
        default: fc = 1;
        }
        double xr = fc * (item->spaceRw() + minNoteDistance);
        for (int i = 0; i <= static_cast<int>(na) - 1; i++) {
            Chord* c = gna.at(i);
            xr += c->spaceLw() * (i == 0 ? 1.3 : 1);
            c->setPos(xr, 0);
            xr += c->spaceRw() + minNoteDistance * graceMag;
        }
        if (xr > item->spaceRw()) {
            item->setSpaceRw(xr);
        }
    }
    for (EngravingItem* e : item->el()) {
        TLayout::layoutItem(e, ctx);
        if (e->isChordLine()) {
            RectF tbbox = e->ldata()->bbox().translated(e->pos());
            double lx = tbbox.left();
            double rx = tbbox.right();
            if (-lx > item->spaceLw()) {
                item->setSpaceLw(item->spaceLw() - lx);
            }
            if (rx > item->spaceRw()) {
                item->setSpaceRw(rx);
            }
        }
    }

    for (size_t i = 0; i < numOfNotes; ++i) {
        layoutNote2(item->notes().at(i), ctx);
    }

    if (item->stemSlash()) {
        TLayout::layoutStemSlash(item->stemSlash(), item->stemSlash()->mutldata(), ctx.conf());
    }

    if (TremoloSingleChord* tremolo = item->tremoloSingleChord()) {
        TremoloLayout::layout(tremolo, tremolo->mutldata(), ctx);
    }

    layoutLvArticulation(item, ctx);

    syncGeneratedNoteParenGroups(item);
    if (Stem* stem = item->stem(); stem && (stem->leftParen() || stem->rightParen())) {
        ParenthesisLayout::layoutParentheses(stem, ctx);
    }
    ParenthesisLayout::layoutChordParentheses(item, ctx);

    fillShape(item, item->mutldata(), ctx.conf());
    layoutSingleChordMeasureNoteParenGroups(item, ctx);
    fillShape(item, item->mutldata(), ctx.conf());
}

void ChordLayout::layoutLvArticulation(Chord* item, LayoutContext& ctx)
{
    // Laissez vib ties must be layed out with the rest of the note, as they need to be taken into account for horizontal spacing
    for (Articulation* a : item->articulations()) {
        if (a->isLaissezVib()) {
            // Must set direction before laying out
            if (item->measure()->hasVoices(a->staffIdx(), item->tick(), item->actualTicks()) && a->anchor() == ArticulationAnchor::AUTO) {
                a->setUp(item->up());         // if there are voices place articulation at stem
            } else if (a->anchor() == ArticulationAnchor::AUTO) {
                a->setUp(!item->up());         // place articulation at note head
            } else {
                a->setUp(a->anchor() == ArticulationAnchor::TOP);
            }

            TLayout::layoutItem(a, ctx);

            const Articulation::LayoutData* ldata = a->ldata();
            const double sp = a->spatium();
            const Note* note = ldata->up() ? item->upNote() : item->downNote();
            const int upDir = ldata->up() ? -1 : 1;
            const double noteHeight = note->height();

            PointF result = note->pos() + item->pos();
            double center = SlurTieLayout::noteOpticalCenterForTie(note, ldata->up);
            Spatium visualInsetSp = 0.0_sp;
            if (note->headGroup() == NoteHeadGroup::HEAD_SLASH || note->shouldHideFret()) {
                visualInsetSp = 0.2_sp;
            } else if (item->up() && ldata->up) {
                visualInsetSp = 0.7_sp;
            } else {
                visualInsetSp = 0.1_sp;
            }
            double visualInset = visualInsetSp.toAbsolute(sp);

            result.rx() += center + visualInset - ldata->bbox().left();
            result.ry() += (noteHeight / 2 + 0.2 * sp) * upDir;

            a->setPos(result);
            if (a->leftParen() || a->rightParen()) {
                ParenthesisLayout::layoutParentheses(a, ctx);
            }
        }
    }

    if (const ParenthesisGroupList* groups = item->parenthesisGroups()) {
        for (const ParenthesisGroup* group : *groups) {
            if (!group || group->empty()) {
                continue;
            }
            const bool hasLv = std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationFamily() && toArticulation(el)->isLaissezVib();
            });
            if (hasLv) {
                ParenthesisLayout::layoutParenthesisGroup(item, group, ctx);
            }
        }
    }
}

//---------------------------------------------------------
//   layoutNotesSpanners
//---------------------------------------------------------

void ChordLayout::layoutSpanners(Chord* item, LayoutContext& ctx)
{
    for (const Note* n : item->notes()) {
        Tie* tie = n->tieFor();
        if (tie) {
            TLayout::layoutTie(tie, ctx);
        }
        for (Spanner* sp : n->spannerBack()) {
            TLayout::layoutSpanner(sp, ctx);
        }
        for (Spanner* sp : n->spannerFor()) {
            if ((sp->isGlissando() || sp->isGuitarBend()) && sp->tick2() >= ctx.state().page()->endTick()) {
                TLayout::layoutSpanner(sp, ctx);
            }
        }
    }
}

//---------------------------------------------------------
//   layoutArticulations
//    layout tenuto, staccato and parentheses
//    called before layouting slurs
//---------------------------------------------------------

void ChordLayout::layoutArticulations(Chord* item, LayoutContext& ctx)
{
    for (Chord* gc : item->graceNotes()) {
        layoutArticulations(gc, ctx);
    }

    if (item->articulations().empty()) {
        return;
    }
    const Staff* st = item->staff();
    const StaffType* staffType = st->staffTypeForElement(item);
    double mag            = (staffType->isSmall() ? ctx.conf().styleD(Sid::smallStaffMag) : 1.0) * staffType->userMag();
    double _spatium       = ctx.conf().spatium() * mag;
    double _lineDist       = _spatium * staffType->lineDistance().val() / 2;
    const double minDist = ctx.conf().styleAbsolute(Sid::articulationMinDistance) * mag;
    const ArticulationStemSideAlign articulationHAlign = ctx.conf().styleV(Sid::articulationStemHAlign).value<ArticulationStemSideAlign>();
    const bool keepArticsTogether = ctx.conf().styleB(Sid::articulationKeepTogether);
    const double stemSideDistance = ctx.conf().styleAbsolute(Sid::propertyDistanceStem) * mag;
    const double headSideDistance = ctx.conf().styleAbsolute(Sid::propertyDistanceHead) * mag;
    const double tenutoAdditionalTieDistance = 0.6 * _spatium;
    const double staccatoAdditionalTieDistance = 0.4 * _spatium;

    int numCloseArtics = 0;
    bool hasStaffArticsUp = false;
    bool hasStaffArticsDown = false;
    if (keepArticsTogether) {
        // find out how many close-to-note artics there are, and whether there is a staff-anchored artic to align to
        for (Articulation* a : item->articulations()) {
            if (!a->visible()) {
                continue;
            }
            if (a->layoutCloseToNote()) {
                ++numCloseArtics;
            } else {
                if (a->up()) {
                    hasStaffArticsUp = true;
                } else {
                    hasStaffArticsDown = true;
                }
                if (hasStaffArticsDown && hasStaffArticsUp) {
                    break;           // nothing more to be learned now
                }
            }
        }
    }

    //
    //    determine direction
    //    place tenuto and staccato
    //

    Articulation* prevVisibleArticulation = nullptr;
    for (Articulation* a : item->articulations()) {
        if (item->measure()->hasVoices(a->staffIdx(), item->tick(), item->actualTicks()) && a->anchor() == ArticulationAnchor::AUTO) {
            a->setUp(item->up());         // if there are voices place articulation at stem
        } else if (a->anchor() == ArticulationAnchor::AUTO) {
            if (a->isOrnament()) {
                bool oddVoice = item->track() % 2;
                a->setUp(!oddVoice);
            } else if (a->symId() >= SymId::articMarcatoAbove && a->symId() <= SymId::articMarcatoTenutoBelow) {
                a->setUp(true);         // Gould, p. 117: strong accents above staff
            } else {
                a->setUp(!item->up());         // place articulation at note head
            }
        } else {
            a->setUp(a->anchor() == ArticulationAnchor::TOP);
        }

        if (!a->layoutCloseToNote()) {
            continue;
        }

        bool bottom = !a->up();      // true: articulation is below chord;  false: articulation is above chord
        TLayout::layoutItem(a, ctx);     // must be done after assigning direction, or else symId is not reliable
        bool leaveTieSpace = leaveSpaceForTie(a);

        bool headSide = bottom == item->up();
        double y = 0.0;
        double x;
        if ((!headSide || !a->isBasicArticulation()) && item->stem()) {
            switch (articulationHAlign) {
            case ArticulationStemSideAlign::STEM:
                x = item->stem()->width() * .5;
                break;
            case ArticulationStemSideAlign::NOTEHEAD:
                x = item->up() ? item->downNote()->noteheadCenterX() : centerX(item);
                break;
            case ArticulationStemSideAlign::AVERAGE:
            default:
                x = item->up() ? (item->stem()->width() * .5 + item->downNote()->noteheadCenterX()) * .5
                    : (item->stem()->width() * .5 + centerX(item)) * .5;
                break;
            }
            if (item->up()) {
                x = item->downNote()->pos().x() + item->downNote()->bboxRightPos() - x;
            }
        } else {
            x = centerX(item);
        }

        if (bottom) {
            if (!headSide && item->stem()) {
                double stemBottom = item->stem()->ldata()->bbox().translated(item->stem()->pos()).bottom();
                // Check if there's a hook, because the tip of the hook always extends slightly past the end of the stem
                if (item->hook()) {
                    y = item->hook()->ldata()->bbox().translated(item->hook()->pos()).bottom();
                } else {
                    y = item->stem()->ldata()->bbox().translated(item->stem()->pos()).bottom();
                }
                int line   = round((y + _lineDist) / _lineDist);
                int lines = 2 * (staffType->lines() - 1);
                if (line < lines && !(line % 2)) {
                    line += 1;
                }
                double dist = (line * _lineDist) - stemBottom;
                bool hasBeam = item->beam() || (item->tremoloTwoChord());
                if (line < lines && hasBeam && dist < stemSideDistance) {
                    // beams can give stems weird unpredictable lengths, so we should enforce min
                    // distance even inside the staff

                    // adjust downwards a space but stop at the bottom of the staff
                    line = std::min(line + 2, lines);
                }
                if (line < lines) {        // align between staff lines
                    y = line * _lineDist;
                    y -= a->height() * .5;
                } else if (line == lines) {
                    y = stemSideDistance + (lines * _lineDist);
                } else {
                    y += stemSideDistance;
                }
            } else {
                x = centerX(item);
                int lines = (staffType->lines() - 1) * 2;
                int line = std::max(item->downLine(), -1);
                bool adjustArtic = (a->up() && hasStaffArticsUp) || (!a->up() && hasStaffArticsDown);
                if (keepArticsTogether && adjustArtic && numCloseArtics > 0) {
                    line = std::max(line, lines - (1 + (numCloseArtics * 2)));
                }
                if (line < lines - 1) {
                    if (leaveTieSpace && line % 2) {
                        line += 1;
                    }
                    y = ((line & ~1) + 3) * _lineDist;
                    y -= a->height() * .5;
                } else {
                    y = item->downPos() + 0.5 * item->downNote()->headHeight() + headSideDistance;
                    if (leaveTieSpace) {
                        y += a->isStaccato() ? staccatoAdditionalTieDistance : tenutoAdditionalTieDistance;
                    }
                }
            }
            if (prevVisibleArticulation && (prevVisibleArticulation->up() == a->up())) {
                int staffBottom = (staffType->lines() - 2) * 2;
                if ((headSide && item->downLine() < staffBottom)
                    || (!headSide && !muse::RealIsEqualOrMore(y, (staffBottom + 1) * _lineDist))) {
                    y += _spatium;
                } else {
                    y += prevVisibleArticulation->height() + minDist;
                }
            }
            // center symbol
        } else { // topside
            if (!headSide && item->stem()) {
                double stemTop = item->stem()->ldata()->bbox().translated(item->stem()->pos()).top();
                // Check if there's a hook, because the tip of the hook always extends slightly past the end of the stem
                if (item->hook()) {
                    y = item->hook()->ldata()->bbox().translated(item->hook()->pos()).top();
                } else {
                    y = item->stem()->ldata()->bbox().translated(item->stem()->pos()).top();
                }
                int line = round((y - _lineDist) / _lineDist);
                if (line > 0 && !(line % 2)) {
                    line -= 1;
                }
                double dist = stemTop - (line * _lineDist);
                bool hasBeam = item->beam() || item->tremoloTwoChord();
                if (line > 0 && hasBeam && dist < stemSideDistance) {
                    // beams can give stems weird unpredictable lengths, so we should enforce min
                    // distance even inside the staff

                    // adjust upwards a space but stop at the top of the staff
                    line = std::max(line - 2, 0);
                }

                if (line > 0) {        // align between staff lines
                    y = line * _lineDist;
                    y += a->height() * .5;
                } else if (line == 0) {
                    y = -stemSideDistance;
                } else {
                    y -= stemSideDistance;
                }
            } else {
                x = centerX(item);
                int lines = (staffType->lines() - 1) * 2;
                int line = std::min(item->upLine(), lines + 1);
                bool adjustArtic = (a->up() && hasStaffArticsUp) || (!a->up() && hasStaffArticsDown);
                if (keepArticsTogether && adjustArtic && numCloseArtics > 0) {
                    line = std::min(line, 1 + (numCloseArtics * 2));
                }
                if (line > 1) {
                    if (leaveTieSpace && line % 2) {
                        line -= 1;
                    }
                    y = (((line + 1) & ~1) - 3) * _lineDist;
                    y += a->height() * .5;
                } else {
                    y = item->upPos() - 0.5 * item->downNote()->headHeight() - headSideDistance;
                    if (leaveTieSpace) {
                        y -= a->isStaccato() ? staccatoAdditionalTieDistance : tenutoAdditionalTieDistance;
                    }
                }
            }
            if (prevVisibleArticulation && (prevVisibleArticulation->up() == a->up())) {
                if ((headSide && item->upLine() > 2) || (!headSide && !muse::RealIsEqualOrLess(y, 0.0))) {
                    y -= item->spatium();
                } else {
                    y -= prevVisibleArticulation->height() + minDist;
                }
            }
        }
        x -= a->ldata()->opticalCenter();
        a->setPos(x, y);
        if (a->leftParen() || a->rightParen()) {
            ParenthesisLayout::layoutParentheses(a, ctx);
        }
        if (a->visible()) {
            prevVisibleArticulation = a;
        }
//            measure()->system()->staff(a->staffIdx())->skyline().add(a->shape().translated(a->pos() + segment()->pos() + measure()->pos()));
    }
}

//---------------------------------------------------------
//   Articulation parenthesis groups
//---------------------------------------------------------

static bool isChordGroupAbove(const ParenthesisGroup* group, const Chord* chord)
{
    if (group) {
        for (const EngravingItem* el : group->elements()) {
            if (el && el->isArticulationFamily() && !el->ldata()->isSkipDraw()) {
                return toArticulation(el)->up();
            }
        }
        for (const EngravingItem* el : group->elements()) {
            if (el && el->isArticulationFamily()) {
                return toArticulation(el)->up();
            }
        }
    }
    return chord ? !chord->up() : true;
}

static const Articulation* firstActiveArticulationInGroup(const ParenthesisGroup* group, bool layoutOnCrossBeamSide)
{
    if (!group) {
        return nullptr;
    }
    for (const EngravingItem* el : group->elements()) {
        if (!el || !el->isArticulationFamily()) {
            continue;
        }
        const Articulation* a = toArticulation(el);
        if (a->isLaissezVib() || (layoutOnCrossBeamSide && !a->isOnCrossBeamSide())) {
            continue;
        }
        if (a->visible() && !a->ldata()->isSkipDraw()) {
            return a;
        }
    }
    return nullptr;
}

static const Articulation* lastActiveArticulationInGroup(const ParenthesisGroup* group, bool layoutOnCrossBeamSide)
{
    if (!group) {
        return nullptr;
    }
    const Articulation* lastNonSkipped = nullptr;
    const Articulation* lastVisible = nullptr;
    for (const EngravingItem* el : group->elements()) {
        if (!el || !el->isArticulationFamily()) {
            continue;
        }
        const Articulation* a = toArticulation(el);
        if (a->isLaissezVib() || (layoutOnCrossBeamSide && !a->isOnCrossBeamSide())) {
            continue;
        }
        if (!a->ldata()->isSkipDraw()) {
            lastNonSkipped = a;
            if (a->visible()) {
                lastVisible = a;
            }
        }
    }
    return lastVisible ? lastVisible : lastNonSkipped;
}

static void addChordGroupParensToSkylineAndShape(const Chord* chord, const ParenthesisGroup* group)
{
    if (!chord || !group) {
        return;
    }
    Measure* meas = chord->measure();
    System* sys = meas ? meas->system() : nullptr;
    Segment* seg = chord->segment();
    const staff_idx_t vStaffIdx = chord->vStaffIdx();
    const bool groupAbove = isChordGroupAbove(group, chord);

    for (Parenthesis* paren : { group->leftParen(), group->rightParen() }) {
        if (!paren || !paren->addToSkyline()) {
            continue;
        }
        if (sys && vStaffIdx < sys->staves().size()) {
            Shape sysShape = paren->shape().translate(paren->systemPos() + chord->staffOffset());
            SkylineLine& skylineLine = groupAbove ? sys->staff(vStaffIdx)->skyline().north()
                                       : sys->staff(vStaffIdx)->skyline().south();
            skylineLine.add(sysShape);
        }
        if (seg) {
            Shape& staffShape = seg->staffShape(vStaffIdx);
            staffShape.remove_if([paren](ShapeElement& sh) {
                return sh.item() == paren;
            });
            staffShape.add(paren->shape().translated(paren->pos() + chord->pos() + chord->staffOffset()));
        }
    }
}

static void updateChordGroupParensAfterShift(const Chord* chord, const ParenthesisGroup* group, System* system, Segment* segment,
                                             const LayoutContext& ctx)
{
    if (!chord || !group) {
        return;
    }
    const staff_idx_t vStaffIdx = chord->vStaffIdx();
    for (Parenthesis* paren : { group->leftParen(), group->rightParen() }) {
        if (!paren) {
            continue;
        }
        if (segment) {
            segment->staffShape(vStaffIdx).remove_if([paren](ShapeElement& sh) {
                return sh.item() == paren;
            });
        }
        if (system && vStaffIdx < system->staves().size()) {
            Skyline& skyline = system->staff(vStaffIdx)->skyline();
            skyline.north().remove_if([paren](ShapeElement& sh) {
                return sh.item() == paren;
            });
            skyline.south().remove_if([paren](ShapeElement& sh) {
                return sh.item() == paren;
            });
        }
    }

    ParenthesisLayout::layoutParenthesisGroup(chord, group, ctx);
    addChordGroupParensToSkylineAndShape(chord, group);
}

//---------------------------------------------------------
//   layoutArticulations2
//    Called after layouting systems
//    Tentatively layout all articulations
//    To be finished after laying out slurs
//---------------------------------------------------------

void ChordLayout::layoutArticulations2(Chord* item, LayoutContext& ctx, bool layoutOnCrossBeamSide)
{
    ArticulationStemSideAlign articulationHAlign = ctx.conf().styleV(Sid::articulationStemHAlign).value<ArticulationStemSideAlign>();
    for (Chord* gc : item->graceNotes()) {
        layoutArticulations2(gc, ctx);
    }

    if (item->articulations().empty()) {
        return;
    }
    double headSideX = centerX(item);
    double stemSideX = headSideX;
    if (item->stem()) {
        switch (articulationHAlign) {
        case ArticulationStemSideAlign::STEM:
            stemSideX = item->stem()->width() * .5;
            break;
        case ArticulationStemSideAlign::NOTEHEAD:
            stemSideX = item->up() ? item->downNote()->noteheadCenterX() : centerX(item);
            break;
        case ArticulationStemSideAlign::AVERAGE:
        default:
            stemSideX = item->up() ? (item->stem()->width() * .5 + item->downNote()->noteheadCenterX()) * .5
                        : (item->stem()->width() * .5 + centerX(item)) * .5;
            break;
        }
        if (item->up()) {
            stemSideX = item->downNote()->pos().x() + item->downNote()->bboxRightPos() - stemSideX;
        }
    }

    double stacAccentKern = 0.2 * item->spatium();
    double mag = item->mag();
    double minDist = ctx.conf().styleAbsolute(Sid::articulationMinDistance) * mag;
    double staffDist = ctx.conf().styleAbsolute(Sid::propertyDistance) * mag;
    double stemDist = ctx.conf().styleAbsolute(Sid::propertyDistanceStem) * mag;
    double noteDist = ctx.conf().styleAbsolute(Sid::propertyDistanceHead) * mag;
    double yOffset = item->staffOffsetY();

    double chordTopY = item->upPos() - 0.5 * item->upNote()->headHeight() + yOffset;       // note position of highest note
    double chordBotY = item->downPos() + 0.5 * item->upNote()->headHeight() + yOffset;     // note position of lowest note

    double staffTopY = -staffDist + yOffset;
    double staffBotY = item->staff()->staffHeight(item->tick()) + staffDist + yOffset;

    // avoid collisions of staff articulations with chord notes:
    // gap between note and staff articulation is distance0 + 0.5 spatium

    if (item->stem()) {
        // Check if there's a hook, because the tip of the hook always extends slightly past the end of the stem
        if (item->up()) {
            double tip = item->hook()
                         ? item->hook()->ldata()->bbox().translated(item->hook()->pos()).top()
                         : item->stem()->ldata()->bbox().translated(item->stem()->pos()).top();

            chordTopY = tip + yOffset;
        } else {
            double tip = item->hook()
                         ? item->hook()->ldata()->bbox().translated(item->hook()->pos()).bottom()
                         : item->stem()->ldata()->bbox().translated(item->stem()->pos()).bottom();

            chordBotY = tip + yOffset;
        }
    }

    //
    //    place all articulations with anchor at chord/rest
    //
    chordTopY -= item->up() ? stemDist : noteDist;
    chordBotY += item->up() ? noteDist : stemDist;
    bool hasPrevVisibleUp = false;
    bool hasPrevVisibleDown = false;
    // add space for staccato and tenuto marks which may have been previously laid out
    for (Articulation* a : item->articulations()) {
        ArticulationAnchor aa = a->anchor();
        if (a->layoutCloseToNote() && a->visible() && aa == ArticulationAnchor::AUTO) {
            if (a->up()) {
                chordTopY = a->y() - a->height() - minDist + yOffset;
            } else {
                chordBotY = a->y() + a->height() + minDist + yOffset;
            }
        }
    }

    for (Articulation* a : item->articulations()) {
        if (layoutOnCrossBeamSide && !a->isOnCrossBeamSide()) {
            continue;
        }
        if (!a->layoutCloseToNote()) {
            continue;
        }
        if (a->up()) {
            if (a->visible()) {
                chordTopY = a->y() - a->height() - minDist + yOffset;
            }
        } else {
            if (a->visible()) {
                chordBotY = a->y() + a->height() + minDist + yOffset;
            }
        }
    }
    //
    //    now place all articulations with staff top or bottom anchor, or chord anchor for artics that don't layout close to note
    //
    staffTopY = std::min(staffTopY, chordTopY);
    staffBotY = std::max(staffBotY, chordBotY);
    std::set<const ParenthesisGroup*> laidOutGroups;
    Articulation* stacc = nullptr;
    for (Articulation* a : item->articulations()) {
        double kearnHeight = 0.0;
        if ((layoutOnCrossBeamSide && !a->isOnCrossBeamSide()) || a->isLaissezVib()) {
            continue;
        }

        const ParenthesisGroup* aGroup = item->findParenthesisGroupForItem(a);

        if (a->isStaccato()) {
            stacc = a;
        } else if (stacc && a->isAccent() && stacc->up() == a->up()
                   && item->findParenthesisGroupForItem(stacc) == aGroup
                   && (muse::RealIsEqualOrLess(stacc->ldata()->pos().y(), 0.0)
                       || muse::RealIsEqualOrMore(stacc->ldata()->pos().y(), item->staff()->staffHeight(item->tick())))) {
            // obviously, the accent doesn't have a cutout, so this value just artificially moves the stacc
            // and accent closer to each other to simulate some kind of kerning. Looks great using all musescore fonts,
            // though there is a possibility that a different font which has vertically-asymmetrical accents
            // could make this look bad.
            kearnHeight = stacAccentKern;
            stacc = nullptr;
        } else {
            stacc = nullptr;
        }

        if (!a->layoutCloseToNote()) {
            TLayout::layoutItem(a, ctx);
            // Leave room for the group parenthesis's inner overhang
            double extraGroupClearance = 0.0;
            if (aGroup && firstActiveArticulationInGroup(aGroup, layoutOnCrossBeamSide) == a
                && (a->up() ? hasPrevVisibleUp : hasPrevVisibleDown)) {
                extraGroupClearance = ctx.conf().styleAbsolute(Sid::parenthesisVerticalExtension) * item->intrinsicMag();
            }
            if (a->up()) {
                a->setPos(!item->up() || !a->isBasicArticulation() ? headSideX : stemSideX,
                          staffTopY + kearnHeight - extraGroupClearance - yOffset);
            } else {
                a->setPos(item->up() || !a->isBasicArticulation() ? headSideX : stemSideX,
                          staffBotY - kearnHeight + extraGroupClearance - yOffset);
            }
            a->mutldata()->moveX(-a->ldata()->opticalCenter());
            if (a->leftParen() || a->rightParen()) {
                ParenthesisLayout::layoutParentheses(a, ctx);
            }
        }

        if (!a->isOnCrossBeamSide()) {
            if (a->layoutCloseToNote()) {
                Measure* meas = a->measure();
                System* sys = meas->system();
                if (sys) {
                    sys->staff(a->vStaffIdx())->skyline().add(a->shape().translate(a->systemPos() + item->staffOffset()));
                }
            } else {
                Autoplace::autoplaceSegmentElement(a, a->mutldata(), a->up(), true);
            }
            if (a->addToSkyline()) {
                a->segment()->staffShape(a->vStaffIdx()).add(a->shape().translated(a->pos() + item->pos() + item->staffOffset()));
            }
        }

        if (a->visible() && !a->ldata()->isSkipDraw()) {
            if (a->up()) {
                hasPrevVisibleUp = true;
                if (!a->layoutCloseToNote()) {
                    staffTopY = a->y() - a->height() - minDist + yOffset;
                }
            } else {
                hasPrevVisibleDown = true;
                if (!a->layoutCloseToNote()) {
                    staffBotY = a->y() + a->height() + minDist + yOffset;
                }
            }
        }

        if (aGroup && !laidOutGroups.count(aGroup) && lastActiveArticulationInGroup(aGroup, layoutOnCrossBeamSide) == a) {
            ParenthesisLayout::layoutParenthesisGroup(item, aGroup, ctx);
            laidOutGroups.insert(aGroup);

            if (!a->isOnCrossBeamSide()) {
                addChordGroupParensToSkylineAndShape(item, aGroup);
            }

            for (const Parenthesis* paren : { aGroup->leftParen(), aGroup->rightParen() }) {
                if (!paren || !paren->visible() || paren->ldata()->isSkipDraw()) {
                    continue;
                }
                const RectF parenRect = paren->ldata()->bbox().translated(paren->pos());
                if (a->up()) {
                    staffTopY = std::min(staffTopY, parenRect.top() - minDist + yOffset);
                } else {
                    staffBotY = std::max(staffBotY, parenRect.bottom() + minDist + yOffset);
                }
            }
        }
    }

    // Fallback for groups whose articulations are all hidden
    if (const ParenthesisGroupList* groups = item->parenthesisGroups()) {
        for (const ParenthesisGroup* group : *groups) {
            if (!group || group->empty() || laidOutGroups.count(group)) {
                continue;
            }
            const bool hasNonLvArticulation = std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationFamily() && !toArticulation(el)->isLaissezVib();
            });
            if (!hasNonLvArticulation) {
                continue;
            }
            const bool groupOnCrossBeamSide = std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationFamily() && toArticulation(el)->isOnCrossBeamSide();
            });
            if (layoutOnCrossBeamSide && !groupOnCrossBeamSide) {
                continue;
            }
            ParenthesisLayout::layoutParenthesisGroup(item, group, ctx);
            if (!groupOnCrossBeamSide) {
                addChordGroupParensToSkylineAndShape(item, group);
            }
        }
    }
}

//---------------------------------------------------------
//   layoutArticulations3
//    Called after layouting slurs
//    Fix up articulations that need to go outside the slur
//---------------------------------------------------------

void ChordLayout::layoutArticulations3(Chord* item, Slur* slur, LayoutContext& ctx)
{
    SlurSegment* ss;
    if (item == slur->startCR()) {
        ss = slur->frontSegment();
    } else if (item == slur->endCR()) {
        ss = slur->backSegment();
    } else {
        return;
    }
    Segment* s = item->segment();
    Measure* m = item->measure();
    SysStaff* itemStaff = m->system() ? m->system()->staff(item->vStaffIdx()) : nullptr;
    SysStaff* slurStaff = m->system() ? m->system()->staff(ss->vStaffIdx()) : nullptr;
    PointF itemStaffPos = itemStaff ? PointF(0.0, itemStaff->y()) : PointF();
    PointF slurStaffPos = itemStaff ? PointF(0.0, slurStaff->y()) : PointF();
    for (auto iter = item->articulations().begin(); iter != item->articulations().end(); ++iter) {
        Articulation* a = *iter;
        if (a->layoutCloseToNote() || !a->autoplace() || !slur->addToSkyline()) {
            continue;
        }
        const PointF itemSysStaffOffset = item->pos() + s->pos() + m->pos() + item->staffOffset() + itemStaffPos;
        Shape aShape = a->shape().translate(a->pos() + itemSysStaffOffset);
        if (const ParenthesisGroup* aGroup = item->findParenthesisGroupForItem(a)) {
            const bool groupEntirelyOutsideSlur = std::none_of(aGroup->elements().begin(), aGroup->elements().end(),
                                                               [item, iter](const EngravingItem* el) {
                if (!el || !el->isArticulationFamily() || el->ldata()->isSkipDraw() || !el->visible()) {
                    return false;
                }
                const Articulation* ga = toArticulation(el);
                if (ga->layoutCloseToNote()) {
                    return true;
                }
                auto pos = std::find(item->articulations().begin(), iter, const_cast<Articulation*>(ga));
                return pos != iter;
            });
            if (groupEntirelyOutsideSlur) {
                for (const Parenthesis* paren : { aGroup->leftParen(), aGroup->rightParen() }) {
                    if (paren && paren->addToSkyline()) {
                        aShape.add(paren->shape().translate(paren->pos() + itemSysStaffOffset));
                    }
                }
            }
        }
        Shape sShape = ss->shape().translate(ss->pos() + slurStaffPos);
        sShape.removeTypes({ ElementType::HAMMER_ON_PULL_OFF_TEXT });
        double minDist = ctx.conf().styleAbsolute(Sid::articulationMinDistance);
        bool slurBelowArticulation = a->up() && !(ss->vStaffIdx() < item->vStaffIdx());
        double vertClearance = slurBelowArticulation ? aShape.verticalClearance(sShape) : sShape.verticalClearance(aShape);
        if (vertClearance < minDist) {
            minDist += slur->up()
                       ? std::max(aShape.minVerticalDistance(sShape), 0.0)
                       : std::max(sShape.minVerticalDistance(aShape), 0.0);
            minDist *= slur->up() ? -1 : 1;
            std::set<const ParenthesisGroup*> affectedGroups;
            for (auto iter2 = iter; iter2 != item->articulations().end(); ++iter2) {
                Articulation* aa = *iter2;
                aa->mutldata()->moveY(minDist);
                if (itemStaff && aa->addToSkyline()) {
                    SystemLayout::updateSkylineForElement(aa, m->system(), minDist);
                    for (ShapeElement& sh : s->staffShape(item->vStaffIdx()).elements()) {
                        if (sh.item() == aa) {
                            sh.translate(0.0, minDist);
                        }
                    }
                }
                if (const ParenthesisGroup* group = item->findParenthesisGroupForItem(aa)) {
                    affectedGroups.insert(group);
                }
            }
            for (const ParenthesisGroup* group : affectedGroups) {
                updateChordGroupParensAfterShift(item, group, m->system(), s, ctx);
            }
        }
    }
}

//! May be called again when the chord is added to or removed from a beam.
void ChordLayout::layoutStem(Chord* item, const LayoutContext& ctx)
{
    TRACEFUNC;

    LAYOUT_CALL() << "chord: " << item->eid();

    // Stem needs to know hook's bbox and SMuFL anchors.
    // This is done before calcDefaultStemLength because the presence or absence of a hook affects stem length
    if (item->hook()) {
        item->hook()->setHookType(item->up() ? item->durationType().hooks() : -item->durationType().hooks());
        TLayout::layoutHook(item->hook(), item->hook()->mutldata());
    }

    // we should calculate default stem length for this chord even if it doesn't have a stem
    // because this length is used for tremolos or other things that attach to where the stem WOULD be
    item->setDefaultStemLength(StemLayout::calcDefaultStemLength(item, ctx));

    if (!item->stem()) {
        return;
    }

    item->stem()->mutldata()->setPosX(StemLayout::stemPosX(item));

    item->stem()->setBaseLength(Spatium::fromAbsolute(item->defaultStemLength(), item->spatium()));
    TLayout::layoutStem(item->stem(), item->stem()->mutldata(), ctx.conf());

    // And now we need to set the position of the flag.
    if (item->hook()) {
        item->hook()->setPos(item->stem()->flagPosition());
    }

    // Add Stem slash
    if ((item->showStemSlash()) && !(item->beam() && item->beam()->elements().front() != item)) {
        if (!item->stemSlash()) {
            item->add(Factory::createStemSlash(item));
        }
        TLayout::layoutStemSlash(item->stemSlash(), item->stemSlash()->mutldata(), ctx.conf());
    } else if (item->stemSlash()) {
        item->remove(item->stemSlash());
    }
}

bool ChordLayout::computeUpBeamCase(const Chord* item, Beam* beam)
{
    if (beam->cross()) {
        return item->isBelowCrossBeam(beam);
    } else if (beam->userModified()) {
        return isChordPosBelowBeam(item, beam);
    }

    return beam->up();
}

void ChordLayout::updateLedgerLines(Chord* item, LayoutContext& ctx)
{
    // initialize for palette
    track_idx_t track = 0;                     // the track lines belong to
    // the line pos corresponding to the bottom line of the staff
    int lineBelow      = 8;                     // assuming 5-lined "staff"
    double lineDistance = 1;
    bool staffVisible  = true;
    int stepOffset = 0;                         // for staff type changes with a step offset
    bool isJianpu = false;

    Segment* segment = item->segment();

    if (segment) {   //not palette
        Fraction tick = segment->tick();
        staff_idx_t idx = item->staffIdx() + item->staffMove();
        track         = staff2track(idx);
        const Staff* st     = ctx.dom().staff(idx);
        lineBelow     = (st->lines(tick) - 1) * 2;
        lineDistance  = st->lineDistance(tick);
        staffVisible  = !st->isLinesInvisible(tick);
        stepOffset = st->staffType(tick)->stepOffset();
        isJianpu = st->isJianpuStaff(tick);
    }

    // need ledger lines?
    if (isJianpu || (item->downLine() + stepOffset <= lineBelow + 1 && item->upLine() + stepOffset >= -1)) {
        muse::DeleteAll(item->ledgerLines());
        item->ledgerLines().clear();
        return;
    }

    // the extra length of a ledger line to be added on each side of the notehead
    const double extraLen = ctx.conf().style().styleAbsolute(Sid::ledgerLineLength);

    bool visible = false;

    struct LedgerLineData {
        int line;
        double minX, maxX;
        bool visible;
        bool accidental;
    };
    std::vector<LedgerLineData> ledgerLineData;

    // scan chord notes, collecting visibility and x and y extrema
    // NOTE: notes are sorted from bottom to top (line no. decreasing)
    // notes are scanned twice from outside (bottom or top) toward the staff
    // each pass stops at the first note without ledger lines
    int n = static_cast<int>(item->notes().size());

    for (const bool topToBottom : { false, true }) {
        const int from = topToBottom ? n - 1 : 0;
        const int delta = topToBottom ? -1 : 1;
        std::vector<LedgerLineData> vecLines;
        double hw = 0.0;
        double minX = std::numeric_limits<double>::max();
        double maxX = std::numeric_limits<double>::min();
        int minLine = 0;
        int maxLine = lineBelow;

        for (int i = from; i < n && i >= 0; i += delta) {
            const Note* note = item->notes().at(i);
            int l = note->line() + stepOffset;

            // if 1st pass and note not below staff or 2nd pass and note not above staff
            if ((!topToBottom && l <= lineBelow + 1)
                || (topToBottom && l >= -1)) {
                break; // stop this pass
            }
            // round line number to even number toward 0
            if (l < 0) {
                l = (l + 1) & ~1;
            } else {
                l = l & ~1;
            }

            if (note->visible()) { // if one note is visible,
                visible = true;    // all lines between it and the staff are visible
            }
            hw = std::max(hw, note->headWidth());

            // Experimental:
            // shorten ledger line to avoid collisions with accidentals
            // TODO: do something with the following `accid` flag
            //
            // bool accid = (note->accidental() && note->line() >= (l-1) && note->line() <= (l+1) );

            // ledger lines need the leftmost point of the notehead with a respect of bbox
            const double x = note->pos().x() + note->bboxXShift();
            if (x - extraLen * note->mag() < minX) {
                minX = x - extraLen * note->mag();
                // increase width of all lines between this one and the staff
                for (auto& d : vecLines) {
                    if (!d.accidental && ((l < 0 && d.line >= l) || (l > 0 && d.line <= l))) {
                        d.minX = minX;
                    }
                }
            }
            // same for left side
            if (x + hw + extraLen * note->mag() > maxX) {
                maxX = x + hw + extraLen * note->mag();
                for (auto& d : vecLines) {
                    if ((l < 0 && d.line >= l) || (l > 0 && d.line <= l)) {
                        d.maxX = maxX;
                    }
                }
            }

            // check if note vert. pos. is outside current range
            // and, if so, add data for new line(s)
            if (l < minLine) {
                for (int i1 = l; i1 < minLine; i1 += 2) {
                    vecLines.emplace_back(LedgerLineData {
                        /*line=*/ i1,
                        /*minX=*/ minX,
                        /*maxX=*/ maxX,
                        /*visible=*/ visible,
                        /*accidental=*/ false
                    });
                }
                minLine = l;
            }
            if (l > maxLine) {
                for (int i1 = maxLine + 2; i1 <= l; i1 += 2) {
                    vecLines.emplace_back(LedgerLineData {
                        /*line=*/ i1,
                        /*minX=*/ minX,
                        /*maxX=*/ maxX,
                        /*visible=*/ visible,
                        /*accidental=*/ false
                    });
                }
                maxLine = l;
            }
        }
        if (minLine < 0 || maxLine > lineBelow) {
            ledgerLineData.insert(ledgerLineData.end(), vecLines.begin(), vecLines.end());
        }
    }

    double _spatium = item->spatium();
    double stepDistance = lineDistance * 0.5;
    item->resizeLedgerLinesTo(ledgerLineData.size());
    for (size_t i = 0; i < ledgerLineData.size(); ++i) {
        LedgerLineData lld = ledgerLineData[i];
        LedgerLine* h = item->ledgerLines()[i];
        h->setTrack(track);
        h->setVisible(lld.visible && staffVisible);
        h->setLen(lld.maxX - lld.minX);
        h->setPos(lld.minX, lld.line * _spatium * stepDistance);
    }

    for (LedgerLine* ll : item->ledgerLines()) {
        TLayout::layoutLedgerLine(ll, ctx);
    }
}

bool ChordLayout::isChordPosBelowBeam(const Chord* item, Beam* beam)
{
    assert(!beam->beamFragments().empty());

    Note* baseNote = item->up() ? item->downNote() : item->upNote();
    double noteY = baseNote->pagePos().y();

    PointF startAnchor = beam->startAnchor();
    PointF endAnchor = beam->endAnchor();

    if (startAnchor.isNull() || endAnchor.isNull()) {
        return beam->cross() ? item->isBelowCrossBeam(beam) : beam->up();
    }

    if (item == beam->elements().front()) {
        return noteY > startAnchor.y();
    }

    if (item == beam->elements().back()) {
        return noteY > endAnchor.y();
    }

    PointF noteAnchor = BeamLayout::chordBeamAnchor(beam, item, ChordBeamAnchorType::Middle);
    double noteX = noteAnchor.x();

    double proportionAlongX
        = muse::RealIsEqual(startAnchor.x(), endAnchor.x()) ? 0.0 : (noteX - startAnchor.x()) / (endAnchor.x() - startAnchor.x());
    double desiredY = proportionAlongX * (endAnchor.y() - startAnchor.y()) + startAnchor.y();
    return noteY > desiredY;
}

bool ChordLayout::isChordPosBelowTrem(const Chord* item, TremoloTwoChord* trem)
{
    if (!item || !trem || !trem->ldata()->isValid()) {
        return true;
    }
    Note* baseNote = item->up() ? item->downNote() : item->upNote();
    double noteY = baseNote->pagePos().y();

    PointF startAnchor = trem->startAnchor();
    PointF endAnchor = trem->endAnchor();

    if (startAnchor.isNull() || endAnchor.isNull()) {
        return trem->crossStaffBeamBetween() ? item->isBelowCrossBeam(trem) : trem->up();
    }

    if (item == trem->chord1()) {
        return noteY > startAnchor.y();
    }

    return noteY > endAnchor.y();
}

bool ChordLayout::computeUpTremoloCase(const Chord* item, TremoloTwoChord* tremolo, const LayoutContext& ctx)
{
    const Chord* c1 = tremolo->chord1();
    const Chord* c2 = tremolo->chord2();
    if (!c1 || !c2) {
        return true;
    }
    bool cross = c1->staffMove() != c2->staffMove();
    if (item == c1) {
        // we have to lay out the tremolo because it hasn't been laid out at all yet, and we need its direction
        TremoloLayout::layout(tremolo, ctx);
    }

    const Measure* measure = item->findMeasure();
    if (!cross && !tremolo->userModified()) {
        return tremolo->up();
    }

    if (!measure->system()) {
        // this method will be called later (from Measure::layoutCrossStaff) after the
        // system is completely laid out.
        // this is necessary because otherwise there's no way to deal with cross-staff beams
        // because we don't know how far apart the staves actually are
        return item->ldata()->up;
    }

    if (tremolo->userModified()) {
        return ChordLayout::isChordPosBelowTrem(item, tremolo);
    }

    // unmodified cross-staff trem, should be one note per staff
    if (item->staffMove() != 0) {
        return item->staffMove() > 0;
    }

    int otherStaffMove = item->staffMove() == c1->staffMove() ? c2->staffMove() : c1->staffMove();
    return otherStaffMove < 0;
}

void ChordLayout::computeUp(const Chord* item, Chord::LayoutData* ldata, const LayoutContext& ctx)
{
    LAYOUT_CALL() << LAYOUT_ITEM_INFO(item);

    assert(!item->notes().empty());

    // Beams with one chord will be removed later, ignore
    const bool hasBeam = item->beam() && item->beam()->elements().size() > 1;

    const StaffType* tab = item->staff() ? item->staff()->staffTypeForElement(item) : 0;
    bool isTabStaff = tab && tab->isTabStaff();
    if (isTabStaff) {
        if (tab->stemless()) {
            ldata->up = false;
            return;
        }
        if (!tab->stemThrough()) {
            bool staffHasMultipleVoices = item->measure()->hasVoices(item->staffIdx(), item->tick(), item->actualTicks());
            if (staffHasMultipleVoices) {
                bool isTrackEven = item->track() % 2 == 0;
                ldata->up = isTrackEven;
                return;
            }
            ldata->up = !tab->stemsDown();
            return;
        }
    }

    if (item->stemDirection() != DirectionV::AUTO
        && !hasBeam
        && !item->tremoloTwoChord()) {
        ldata->up = item->stemDirection() == DirectionV::UP;
        return;
    }

    if (item->isUiItem()) {
        ldata->up = true;
        return;
    }

    if (hasBeam) {
        ldata->up = computeUpBeamCase(item, item->beam());
        return;
    } else if (item->tremoloTwoChord()) {
        ldata->up = computeUpTremoloCase(item, item->tremoloTwoChord(), ctx);
        return;
    }

    bool staffHasMultipleVoices = item->measure()->hasVoices(item->staffIdx(), item->tick(), item->actualTicks());
    if (staffHasMultipleVoices) {
        bool isTrackEven = item->track() % 2 == 0;
        ldata->up = isTrackEven;
        return;
    }

    bool isGraceNote = item->noteType() != NoteType::NORMAL;
    if (isGraceNote) {
        ldata->up = true;
        return;
    }

    bool chordIsCrossStaff = item->staffMove() != 0;
    if (chordIsCrossStaff) {
        ldata->up = item->staffMove() > 0;
        return;
    }

    std::vector<int> distances = item->noteDistances();
    int direction = ChordLayout::computeAutoStemDirection(distances);
    ldata->up = direction > 0;
}

void ChordLayout::computeUp(ChordRest* item, const LayoutContext& ctx)
{
    if (item->isChord()) {
        Chord* ch = item_cast<Chord*>(item);
        computeUp(ch, ch->mutldata(), ctx);
    } else {
        // base ChordRest
        // Beams with one chord will be removed later, ignore
        const bool hasBeam = item->beam() && item->beam()->elements().size() > 1;
        if (hasBeam) {
            item->mutldata()->up = item->beam()->up();
        } else {
            item->mutldata()->up = true;
        }
    }
}

// return 1 means up, 0 means in the middle, -1 means down
int ChordLayout::computeAutoStemDirection(const std::vector<int>& noteDistances)
{
    int left = 0;
    int right = static_cast<int>(noteDistances.size()) - 1;

    while (left <= right) {
        int leftNote = noteDistances.at(left);
        int rightNote = noteDistances.at(right);
        int netDirecting = leftNote + rightNote;
        if (netDirecting == 0) {
            left++;
            right--;
            continue;
        }
        return netDirecting > 0 ? 1 : -1;
    }
    return 0;
}

void ChordLayout::layoutJianpuDurationLines(Chord* item, LayoutContext& ctx)
{
    Segment* segment = item->segment();
    if (!segment) {
        return; // no segment, nothing to do
    }
    Fraction tick = segment->tick();
    staff_idx_t idx = item->staffIdx() + item->staffMove();
    track_idx_t track = staff2track(idx);
    const Staff* staff = ctx.dom().staff(idx);
    bool staffVisible = !staff->isLinesInvisible(tick);
    bool isJianpu = staff->isJianpuStaff(tick);

    if (!isJianpu) {
        muse::DeleteAll(item->jianpuDurationLines());
        item->jianpuDurationLines().clear();
        return;
    }

    int lines = jianpuAugmentationLinesForDuration(item->durationType());
    if (lines == 0) {
        muse::DeleteAll(item->jianpuDurationLines());
        item->jianpuDurationLines().clear();
        return;
    }

    item->setJianpuDurationLineCount(lines);

    const Note* note = item->upNote();
    if (!note) {
        return;
    }

    double hw = note->headWidth();
    double hx = note->pos().x() + note->bboxXShift();
    double lengtheningY = note->pos().y();
    for (int i = 0; i < lines; ++i) {
        JianpuDurationLine* dl = item->jianpuDurationLines()[i];
        dl->setOwnershipParent(item);
        dl->setTrack(track);
        dl->setVisible(staffVisible);
        dl->mutldata()->len = hw;
        dl->setPos(hx + hw * 1.2 * (i + 1), lengtheningY);
    }

    for (JianpuDurationLine* dl : item->jianpuDurationLines()) {
        TLayout::layoutJianpuDurationLine(dl, ctx);
    }
}

void ChordLayout::layoutJianpuOctaveDots(Chord* item, LayoutContext& ctx)
{
    Segment* segment = item->segment();
    if (!segment) {
        return; // no segment, nothing to do
    }
    Fraction tick = segment->tick();
    staff_idx_t idx = item->staffIdx() + item->staffMove();
    track_idx_t track = staff2track(idx);
    const Staff* staff = ctx.dom().staff(idx);
    bool staffVisible = !staff->isLinesInvisible(tick);
    bool isJianpu = staff->isJianpuStaff(tick);
    if (!isJianpu) {
        for (Note* note : item->notes()) {
            note->setJianpuOctaveDotCount(0);
        }
        return;
    }

    const StaffType* st = staff->staffTypeForElement(item);
    double height = st->jianpuBoxH() * item->magS();
    KeySigEvent ks = staff->keySigEvent(tick);
    KeyMode mode;
    int tonicTpc;
    jianpuKeyMapping(ks, mode, tonicTpc);
    const int referenceOctaveOffset = ClefInfo::octaveOffset(staff->clef(tick));

    for (Note* note : item->notes()) {
        const double distance = ctx.conf().styleAbsolute(Sid::jianpuOctaveDotDistance) * item->magS();
        const int octave = pitch2JianpuOctave(note->epitch(), note->tpc(), tonicTpc, mode, referenceOctaveOffset);
        const int dots = abs(octave);
        double offsetY = 0;
        if (octave > 0) {
            offsetY = -(height * .5 + dots * distance);
        } else if (octave < 0) {
            offsetY = height * .5 + distance;
            if (note == item->upNote()) {
                // The octave dot should be under the jianpu beam
                offsetY += jianpuBeamOffset(item, PlacementV::BELOW, ctx);
            }
        } else {
            note->setJianpuOctaveDotCount(0);
            continue;
        }

        double hw = note->headWidth();
        double minX = note->bboxXShift();
        double maxX = minX + hw;

        note->setJianpuOctaveDotCount(dots);
        for (int i = 0; i < dots; ++i) {
            JianpuOctaveDot* dot = note->jianpuOctaveDots()[i];
            dot->setOwnershipParent(note);
            dot->setTrack(track);
            dot->setVisible(staffVisible);
            dot->mutldata()->above = octave > 0;
            dot->mutldata()->len = maxX - minX;
            dot->setPos(minX, offsetY + i * distance);
        }

        for (JianpuOctaveDot* od : note->jianpuOctaveDots()) {
            TLayout::layoutJianpuOctaveDot(od, ctx);
        }
    }
}

//---------------------------------------------------------
//   layoutVoiceOffsets
//    Stacks each voice's jianpu number column into its own vertical band (voice 1 on top),
//    since jianpu doesn't use stem direction to separate voices. No-op for other staff types.
//    Scoped to the whole system so band height stays consistent across the line.
//---------------------------------------------------------

void ChordLayout::layoutVoiceOffsets(System* system, staff_idx_t staffIdx, LayoutContext& ctx)
{
    const Staff* staff = ctx.dom().staff(staffIdx);
    if (!staff || !staff->show()) {
        return;
    }
    const Measure* firstMeasure = system ? system->firstMeasure() : nullptr;
    if (!firstMeasure || !staff->isJianpuStaff(firstMeasure->tick())) {
        return;
    }

    // the note's own position, ignoring octave dots/beams - this is what every chord in a
    // voice must be aligned to, so dots on some notes but not others don't throw off the line
    auto itemBaselineTop = [](EngravingItem* e) -> double {
        if (e->isChord()) {
            Note* upNote = toChord(e)->upNote();
            return upNote->ldata()->pos().y();
        }
        return e->ldata()->pos().y();
    };
    // slurs are laid out after this pass, so estimate their reach (mirrors slurPos/computeShoulderHeight)
    auto crSystemX = [system](const ChordRest* cr, bool isStart) -> double {
        if (cr->measure()->system() != system) {
            return isStart ? 0.0 : system->width();
        }
        return cr->x() + cr->segment()->x() + cr->measure()->x();
    };
    auto includeSlurExtents = [&ctx, &crSystemX](Chord* chord, double& top, double& bottom) {
        std::set<Slur*> slurs;
        for (Spanner* spanner : chord->startingSpanners()) {
            if (spanner->isSlur()) {
                slurs.insert(toSlur(spanner));
            }
        }
        for (Spanner* spanner : chord->endingSpanners()) {
            if (spanner->isSlur()) {
                slurs.insert(toSlur(spanner));
            }
        }

        const double sp = chord->spatium();
        for (Slur* slur : slurs) {
            if (!slur->startCR() || !slur->endCR() || !slur->addToSkyline()) {
                continue;
            }
            SlurTieLayout::computeUp(slur, ctx);
            const double length = std::max(crSystemX(slur->endCR(), false) - crSystemX(slur->startCR(), true), 0.0);
            const double arc = 0.75 * std::sqrt(length / sp / 4.0) * sp;
            const double reach = 0.9 * sp * chord->intrinsicMag() + arc + ctx.conf().styleAbsolute(Sid::slurMidWidth);
            if (slur->up()) {
                top -= reach;
            } else {
                bottom += reach;
            }
        }
    };
    auto itemExtentTop = [&ctx, &includeSlurExtents](EngravingItem* e) -> double {
        if (e->isChord()) {
            Chord* chord = toChord(e);
            double top = DBL_MAX;
            double bottom = -DBL_MAX;
            for (Note* note : chord->notes()) {
                const double y = note->ldata()->pos().y();
                top = std::min(top, y + note->ldata()->bbox().top());
                for (JianpuOctaveDot* dot : note->jianpuOctaveDots()) {
                    if (dot->ldata()->above) {
                        top = std::min(top, y + dot->ldata()->pos().y() + dot->ldata()->bbox().top());
                    }
                }
            }
            includeSlurExtents(chord, top, bottom);
            top -= jianpuBeamOffset(chord, PlacementV::ABOVE, ctx);
            return top;
        }
        return e->ldata()->pos().y() + e->ldata()->bbox().top();
    };
    auto itemExtentBottom = [&ctx, &includeSlurExtents](EngravingItem* e) -> double {
        if (e->isChord()) {
            Chord* chord = toChord(e);
            double bottom = -DBL_MAX;
            double top = DBL_MAX;
            bool upNoteHasBelowDot = false;
            for (Note* note : chord->notes()) {
                const double y = note->ldata()->pos().y();
                bottom = std::max(bottom, y + note->ldata()->bbox().bottom());
                for (JianpuOctaveDot* dot : note->jianpuOctaveDots()) {
                    if (!dot->ldata()->above) {
                        bottom = std::max(bottom, y + dot->ldata()->pos().y() + dot->ldata()->bbox().bottom());
                        if (note == chord->upNote()) {
                            upNoteHasBelowDot = true;
                        }
                    }
                }
            }
            includeSlurExtents(chord, top, bottom);
            // a diminution beam placed below the chord needs extra clearance beneath it, unless
            // the upnote's below-dot is already positioned under the beam (see layoutJianpuOctaveDots)
            if (!upNoteHasBelowDot) {
                bottom += jianpuBeamOffset(chord, PlacementV::BELOW, ctx);
            }
            return bottom;
        }
        return e->ldata()->pos().y() + e->ldata()->bbox().bottom();
    };
    std::set<SpannerSegment*> shiftedSlurSegments;
    auto shiftChordSlurs = [&system, &shiftedSlurSegments](Chord* chord, double dy) {
        for (const std::set<Spanner*>& spanners : { chord->startingSpanners(), chord->endingSpanners() }) {
            for (Spanner* spanner : spanners) {
                if (!spanner->isSlur()) {
                    continue;
                }
                for (SpannerSegment* segment : toSlur(spanner)->spannerSegments()) {
                    if (segment->system() == system && shiftedSlurSegments.insert(segment).second) {
                        segment->move(PointF(0.0, dy));
                    }
                }
            }
        }
    };
    auto shiftItem = [&shiftChordSlurs](EngravingItem* e, double dy) {
        if (e->isChord()) {
            Chord* chord = toChord(e);
            for (Note* note : chord->notes()) {
                note->mutldata()->moveY(dy);
            }
            shiftChordSlurs(chord, dy);
            for (Chord* grace : chord->graceNotes()) {
                for (Note* note : grace->notes()) {
                    note->mutldata()->moveY(dy);
                }
                shiftChordSlurs(grace, dy);
                // chord bbox is derived from its shape; slurPos() reads it later
                fillShape(grace, grace->mutldata());
            }
            // duration lines are positioned relative to the chord, not the note, so they
            // don't follow the note shift above and need to be moved explicitly
            for (JianpuDurationLine* dl : chord->jianpuDurationLines()) {
                dl->mutldata()->moveY(dy);
            }
            fillShape(chord, chord->mutldata());
        } else if (e->isRest()) {
            Rest* rest = toRest(e);
            rest->mutldata()->moveY(dy);
            for (JianpuDurationLine* dl : rest->jianpuDurationLines()) {
                dl->mutldata()->moveY(dy);
            }
        }
    };

    // chord-rests belonging to a given voice, grouped by the segment they occur in
    std::map<voice_idx_t, std::vector<std::vector<EngravingItem*> > > groupsByVoice;
    // how far each voice's content can extend above/below its own baseline (octave dots, beams)
    std::map<voice_idx_t, double> maxAbove;
    std::map<voice_idx_t, double> maxBelow;

    for (MeasureBase* mb : system->measures()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& segment : toMeasure(mb)->segments()) {
            if (!segment.isChordRestType()) {
                continue;
            }

            std::map<voice_idx_t, std::vector<EngravingItem*> > itemsByVoiceHere;
            for (EngravingItem* e : segment.elist()) {
                if (e && e->isChordRest() && e->vStaffIdx() == staffIdx) {
                    itemsByVoiceHere[e->voice()].push_back(e);
                }
            }

            for (auto& pair : itemsByVoiceHere) {
                double baseline = DBL_MAX;
                double extentTop = DBL_MAX;
                double extentBottom = -DBL_MAX;
                for (EngravingItem* e : pair.second) {
                    baseline = std::min(baseline, itemBaselineTop(e));
                    extentTop = std::min(extentTop, itemExtentTop(e));
                    extentBottom = std::max(extentBottom, itemExtentBottom(e));
                }
                if (baseline == DBL_MAX) {
                    continue;
                }
                maxAbove[pair.first] = std::max(maxAbove[pair.first], baseline - extentTop);
                maxBelow[pair.first] = std::max(maxBelow[pair.first], extentBottom - baseline);
                groupsByVoice[pair.first].push_back(std::move(pair.second));
            }
        }
    }

    if (groupsByVoice.size() < 2) {
        return;
    }

    // anchor absolute band positions to the topmost voice's natural (unshifted) baseline
    double referenceTop = DBL_MAX;
    for (EngravingItem* e : groupsByVoice.begin()->second.front()) {
        referenceTop = std::min(referenceTop, itemBaselineTop(e));
    }
    if (referenceTop == DBL_MAX) {
        return;
    }

    const double voiceDist = ctx.conf().styleAbsolute(Sid::jianpuVoiceVerticalDistance);

    // each voice's baseline sits far enough below the previous one to clear both the previous
    // voice's downward extent (dots/beam below) and this voice's own upward extent (dots above)
    std::map<voice_idx_t, double> bandTargetTop;
    double nextBaseline = referenceTop;
    double prevBelow = 0.0;
    bool firstVoice = true;
    for (auto& pair : maxAbove) {
        const voice_idx_t voice = pair.first;
        if (!firstVoice) {
            nextBaseline += prevBelow + voiceDist + pair.second;
        }
        bandTargetTop[voice] = nextBaseline;
        prevBelow = maxBelow.at(voice);
        firstVoice = false;
    }

    std::set<Segment*> shiftedSegments;
    for (auto& pair : groupsByVoice) {
        const double targetTop = bandTargetTop.at(pair.first);
        for (const std::vector<EngravingItem*>& segmentItems : pair.second) {
            double top = DBL_MAX;
            for (EngravingItem* e : segmentItems) {
                top = std::min(top, itemBaselineTop(e));
            }
            if (top == DBL_MAX) {
                continue;
            }
            const double dy = targetTop - top;
            if (muse::RealIsNull(dy)) {
                continue;
            }
            for (EngravingItem* e : segmentItems) {
                shiftItem(e, dy);
                shiftedSegments.insert(toChordRest(e)->segment());
            }
        }
    }

    // slur collision avoidance and skylines read the segment staff shape
    for (Segment* segment : shiftedSegments) {
        segment->createShape(staffIdx);
    }
}

//---------------------------------------------------------
//   layoutSegmentElements
//---------------------------------------------------------

static void layoutSegmentElements(Segment* segment, track_idx_t startTrack, track_idx_t endTrack, staff_idx_t staffIdx, LayoutContext& ctx)
{
    for (track_idx_t track = startTrack; track < endTrack; ++track) {
        if (EngravingItem* e = segment->element(track)) {
            if (e->vStaffIdx() == staffIdx) {
                TLayout::layoutItem(e, ctx);
            }
        }
    }
}

void ChordLayout::skipAccidentals(Segment* segment, track_idx_t startTrack, track_idx_t endTrack)
{
    for (track_idx_t track = startTrack; track < endTrack; ++track) {
        EngravingItem* item = segment->element(track);
        if (item && item->isChord()) {
            for (Note* note : toChord(item)->notes()) {
                Accidental* acc = note->accidental();
                if (acc) {
                    acc->mutldata()->setIsSkipDraw(true);
                }
            }
        }
    }
}

ChordPosInfo ChordLayout::calculateChordPosInfo(Segment* segment, staff_idx_t staffIdx, track_idx_t partStartTrack,
                                                track_idx_t partEndTrack, LayoutContext& ctx)
{
    const Staff* staff = ctx.dom().staff(staffIdx);

    ChordPosInfo posInfo = ChordPosInfo();

    for (track_idx_t track = partStartTrack; track < partEndTrack; ++track) {
        EngravingItem* e = segment->element(track);
        const bool calcChordPos = e && e->isChord() && toChord(e)->vStaffIdx() == staffIdx;
        if (!calcChordPos) {
            continue;
        }

        Chord* chord = toChord(e);
        posInfo.chords.push_back(chord);
        bool hasGraceBefore = false;
        for (Chord* c : chord->graceNotes()) {
            if (c->isGraceBefore()) {
                hasGraceBefore = true;
            }
            layoutChords2(c->notes(), c->up(), ctx);     // layout grace note noteheads
            layoutChords3({ c }, c->notes(), staff, ctx);     // layout grace note chords
        }
        if (chord->up()) {
            ++posInfo.upVoices;
            posInfo.upStemNotes.insert(posInfo.upStemNotes.end(), chord->notes().begin(), chord->notes().end());
            posInfo.upDots   = std::max(posInfo.upDots, chord->dots());
            posInfo.maxUpMag = std::max(posInfo.maxUpMag, chord->mag());
            if (!posInfo.upHooks && !chord->beam()) {
                posInfo.upHooks = chord->hook();
            }
            if (hasGraceBefore) {
                posInfo.upGrace = true;
            }
        } else {
            ++posInfo.downVoices;
            posInfo.downStemNotes.insert(posInfo.downStemNotes.end(), chord->notes().begin(), chord->notes().end());
            posInfo.downDots = std::max(posInfo.downDots, chord->dots());
            posInfo.maxDownMag = std::max(posInfo.maxDownMag, chord->mag());
            if (!posInfo.downHooks && !chord->beam()) {
                posInfo.downHooks = chord->hook();
            }
            if (hasGraceBefore) {
                posInfo.downGrace = true;
            }
        }
    }

    return posInfo;
}

void ChordLayout::calculateMaxNoteWidths(ChordPosInfo& posInfo, const Fraction& tick, const Staff* staff, LayoutContext& ctx)
{
    double nominalWidth  = ctx.conf().noteHeadWidth() * staff->staffMag(tick);
    posInfo.maxUpWidth   = nominalWidth * posInfo.maxUpMag;
    posInfo.maxDownWidth = nominalWidth * posInfo.maxDownMag;

    // layout upstem noteheads
    if (posInfo.upVoices > 1) {
        std::sort(posInfo.upStemNotes.begin(), posInfo.upStemNotes.end(),
                  [](Note* n1, const Note* n2) ->bool { return n1->stringOrLine() > n2->stringOrLine(); });
    }
    if (posInfo.upVoices) {
        double hw = layoutChords2(posInfo.upStemNotes, true, ctx);
        posInfo.maxUpWidth = std::max(posInfo.maxUpWidth, hw);
    }

    // layout downstem noteheads
    if (posInfo.downVoices > 1) {
        std::sort(posInfo.downStemNotes.begin(), posInfo.downStemNotes.end(),
                  [](Note* n1, const Note* n2) ->bool { return n1->stringOrLine() > n2->stringOrLine(); });
    }
    if (posInfo.downVoices) {
        double hw = layoutChords2(posInfo.downStemNotes, false, ctx);
        posInfo.maxDownWidth = std::max(posInfo.maxDownWidth, hw);
    }
}

void ChordLayout::applyChordOffsets(Segment* segment, staff_idx_t staffIdx, track_idx_t partStartTrack, track_idx_t partEndTrack,
                                    OffsetInfo& offsetInfo, const ChordPosInfo& posInfo, LayoutContext& ctx)
{
    const Staff* staff = ctx.dom().staff(staffIdx);
    const bool isTab = staff->isTabStaff(segment->tick());

    // apply chord offsets
    for (track_idx_t track = partStartTrack; track < partEndTrack; ++track) {
        EngravingItem* e = segment->element(track);
        const bool layoutChord = e && e->isChord() && toChord(e)->vStaffIdx() == staffIdx;
        if (!layoutChord) {
            continue;
        }
        Chord* chord = toChord(e);
        Chord::LayoutData* chordLdata = chord->mutldata();
        // only centre chords if we are separating voices and this voice has no collision
        const bool combineVoices = chord->shouldCombineVoice();
        if (!combineVoices && !muse::contains(offsetInfo.tracksToAdjust, track)) {
            if (chord->up()) {
                chordLdata->moveX(offsetInfo.centerUp);
            } else {
                chordLdata->moveX(offsetInfo.centerDown);
            }
            continue;
        }

        if (chord->up()) {
            if (!muse::RealIsNull(offsetInfo.upOffset)) {
                offsetInfo.oversizeUp = isTab ? offsetInfo.oversizeUp / 2 : offsetInfo.oversizeUp;
                chordLdata->moveX(offsetInfo.upOffset + offsetInfo.centerAdjustUp + offsetInfo.oversizeUp);
                if (posInfo.downDots && !posInfo.upDots) {
                    chordLdata->moveX(offsetInfo.dotAdjust);
                }
            } else {
                chordLdata->moveX(offsetInfo.centerUp);
            }
        } else {
            if (!muse::RealIsNull(offsetInfo.downOffset)) {
                chordLdata->moveX(offsetInfo.downOffset + offsetInfo.centerAdjustDown);
                if (posInfo.upDots && !posInfo.downDots) {
                    chordLdata->moveX(offsetInfo.dotAdjust);
                }
            } else {
                chordLdata->moveX(offsetInfo.centerDown);
            }
        }
    }

    // layout chords
    std::vector<Note*> notes;
    if (posInfo.upVoices) {
        notes.insert(notes.end(), posInfo.upStemNotes.begin(), posInfo.upStemNotes.end());
    }
    if (posInfo.downVoices) {
        notes.insert(notes.end(), posInfo.downStemNotes.begin(), posInfo.downStemNotes.end());
    }
    if (posInfo.upVoices + posInfo.downVoices > 1) {
        std::sort(notes.begin(), notes.end(),
                  [](Note* n1, const Note* n2) ->bool { return n1->stringOrLine() > n2->stringOrLine(); });
    }
    layoutChords3(posInfo.chords, notes, staff, ctx);
}

OffsetInfo ChordLayout::centreChords(const Segment* segment, ChordPosInfo& posInfo, staff_idx_t staffIdx,
                                     const Fraction& tick, LayoutContext& ctx)
{
    const Staff* staff = ctx.dom().staff(staffIdx);
    const bool isTab = staff->isTabStaff(segment->tick());

    OffsetInfo offsetInfo = OffsetInfo();
    // only center chords on standard staves.  This is a simpler process for TAB and done elsewhere
    if (isTab) {
        return offsetInfo;
    }

    double sp = staff->spatium(tick);
    double nominalWidth = ctx.conf().noteHeadWidth() * staff->staffMag(tick);

    // only center chords if they differ from nominal by at least this amount
    // this avoids unnecessary centering on differences due only to floating point roundoff
    // it also allows for the possibility of disabling centering
    // for notes only "slightly" larger than nominal, like half notes
    // but this will result in them not being aligned with each other between voices
    // unless you change to left alignment as described in the comments below
    double centerThreshold = 0.01 * sp;

    // amount by which actual width exceeds nominal, adjusted for staff mag() only
    double headDiff = posInfo.maxUpWidth - nominalWidth;
    // amount by which actual width exceeds nominal, adjusted for staff & chord/note mag()
    double headDiff2 = posInfo.maxUpWidth - nominalWidth * (posInfo.maxUpMag / staff->staffMag(tick));
    if (headDiff > centerThreshold && !isTab) {
        // larger than nominal
        offsetInfo.centerUp = headDiff * -0.5;
        // maxUpWidth is true width, but we no longer will care about that
        // instead, we care only about portion to right of origin
        posInfo.maxUpWidth += offsetInfo.centerUp;
        // to left align rather than center, delete both of the above
        if (headDiff2 > centerThreshold) {
            // if max notehead is wider than nominal with chord/note mag() applied
            // then noteheads extend to left of origin
            // because stemPosX() is based on nominal width
            // so we need to correct for that too
            offsetInfo.centerUp += headDiff2;
            offsetInfo.oversizeUp = headDiff2;
        }
    } else if (-headDiff > centerThreshold) {
        // smaller than nominal
        offsetInfo.centerUp = -headDiff * 0.5;
        if (headDiff2 > centerThreshold) {
            // max notehead is wider than nominal with chord/note mag() applied
            // perform same adjustment as above
            offsetInfo.centerUp += headDiff2;
            offsetInfo.oversizeUp = headDiff2;
        }
        offsetInfo.centerAdjustDown = offsetInfo.centerUp;
    }

    headDiff = posInfo.maxDownWidth - nominalWidth;
    if (headDiff > centerThreshold) {
        // larger than nominal
        offsetInfo.centerDown = headDiff * -0.5;
        // to left align rather than center, change the above to
        //centerAdjustUp = headDiff;
        posInfo.maxDownWidth = nominalWidth - offsetInfo.centerDown;
    } else if (-headDiff > centerThreshold && !isTab) {
        // smaller than nominal
        offsetInfo.centerDown = -headDiff * 0.5;
        offsetInfo.centerAdjustUp = offsetInfo.centerDown;
    }

    return offsetInfo;
}

void ChordLayout::calculateChordOffsets(Segment* segment, staff_idx_t staffIdx, const Fraction& tick,
                                        OffsetInfo& offsetInfo, ChordPosInfo& posInfo, LayoutContext& ctx)
{
    // handle conflict between upstem and downstem chords
    if (!posInfo.upVoices || !posInfo.downVoices) {
        return;
    }
    const Staff* staff = ctx.dom().staff(staffIdx);
    double sp = staff->spatium(tick);
    const bool isTab = staff->isTabStaff(segment->tick());

    Note* bottomUpNote = posInfo.upStemNotes.front();
    Note* topDownNote  = posInfo.downStemNotes.back();
    int separation = topDownNote->stringOrLine() - bottomUpNote->stringOrLine();

    std::vector<Note*> overlapNotes;
    overlapNotes.reserve(8);

    if (separation == 1) {
        // second
        if (posInfo.upDots && !posInfo.downDots) {
            offsetInfo.upOffset = posInfo.maxDownWidth + 0.1 * sp;
            offsetInfo.tracksToAdjust.insert(bottomUpNote->track());
        } else {
            offsetInfo.downOffset = posInfo.maxUpWidth;
            // align stems if present
            if (topDownNote->chord()->stem() && bottomUpNote->chord()->stem()) {
                const Stem* topDownStem = topDownNote->chord()->stem();
                offsetInfo.downOffset -= topDownStem->lineWidthMag();
            } else if (topDownNote->chord()->durationType().headType() != NoteHeadType::HEAD_BREVIS
                       && bottomUpNote->chord()->durationType().headType() != NoteHeadType::HEAD_BREVIS) {
                // stemless notes should be aligned as is they were stemmed
                // (except in case of brevis, cause the notehead has the side bars)
                offsetInfo.downOffset -= ctx.conf().styleAbsolute(Sid::stemWidth) * topDownNote->chord()->mag();
            }
            offsetInfo.tracksToAdjust.insert(topDownNote->track());
        }
    } else if (separation < 1) {
        // overlap (possibly unison)

        // build list of overlapping notes
        for (size_t i = 0, n = posInfo.upStemNotes.size(); i < n; ++i) {
            if (posInfo.upStemNotes[i]->stringOrLine() >= topDownNote->stringOrLine() - 1) {
                overlapNotes.push_back(posInfo.upStemNotes[i]);
            } else {
                break;
            }
        }
        for (size_t i = posInfo.downStemNotes.size(); i > 0; --i) {             // loop most probably needs to be in this reverse order
            if (posInfo.downStemNotes[i - 1]->stringOrLine() <= bottomUpNote->stringOrLine() + 1) {
                overlapNotes.push_back(posInfo.downStemNotes[i - 1]);
            } else {
                break;
            }
        }
        std::sort(overlapNotes.begin(), overlapNotes.end(),
                  [](Note* n1, const Note* n2) ->bool { return n1->stringOrLine() > n2->stringOrLine(); });

        // determine nature of overlap
        bool shareHeads = true;                   // can all overlapping notes share heads?
        bool matchPending = false;                // looking for a unison match
        bool conflictUnison = false;              // unison found
        bool conflictSecondUpHigher = false;                  // second found
        bool conflictSecondDownHigher = false;                // second found
        int lastLine = 1000;
        track_idx_t lastTrack = muse::nidx;
        Note* p = overlapNotes[0];
        for (size_t i = 0, count = overlapNotes.size(); i < count; ++i) {
            Note* n = overlapNotes[i];
            NoteHeadType nHeadType;
            NoteHeadType pHeadType;
            Chord* nchord = n->chord();
            Chord* pchord = p->chord();
            if (n->ldata()->mirror()) {
                if (separation < 0) {
                    // don't try to share heads if there is any mirroring
                    shareHeads = false;
                    // don't worry about conflicts involving mirrored notes
                    continue;
                }
            }
            track_idx_t track = n->track();
            int line = n->stringOrLine();
            int d = lastLine - line;
            switch (d) {
            case 0:
                // unison
                conflictUnison = true;
                matchPending = false;
                nHeadType = (n->headType() == NoteHeadType::HEAD_AUTO) ? n->chord()->durationType().headType() : n->headType();
                pHeadType = (p->headType() == NoteHeadType::HEAD_AUTO) ? p->chord()->durationType().headType() : p->headType();
                // the most important rules for sharing noteheads on unisons between voices are
                // that notes must be one same line with same tpc
                // noteheads must be unmirrored and of same group
                // and chords must be same size if notehead is anything other than HEAD_QUARTER
                if (n->headGroup() != p->headGroup() || n->tpc() != p->tpc() || n->ldata()->mirror()
                    || p->ldata()->mirror()
                    || (nchord->isSmall() != pchord->isSmall()
                        && (nHeadType != NoteHeadType::HEAD_QUARTER || pHeadType != NoteHeadType::HEAD_QUARTER))) {
                    shareHeads = false;
                } else {
                    // noteheads are potentially shareable
                    // it is more subjective at this point
                    // current default is to require *either* of the following:
                    //    1) both chords have same number of dots, both have stems, and both noteheads are same type and are full size (automatic match)
                    // or 2) one or more of the noteheads is not of type AUTO, but is explicitly set to match the other (user-forced match)
                    // or 3) exactly one of the noteheads is invisible (user-forced match)
                    // thus user can force notes to be shared despite differing number of dots or either being stemless
                    // by setting one of the notehead types to match the other or by making one notehead invisible
                    // TODO: consider adding a style option, staff properties, or note property to control sharing
                    if ((nchord->dots() != pchord->dots() || !nchord->stem() || !pchord->stem() || nHeadType != pHeadType
                         || n->isSmall() || p->isSmall())
                        && ((n->headType() == NoteHeadType::HEAD_AUTO && p->headType() == NoteHeadType::HEAD_AUTO)
                            || nHeadType != pHeadType)
                        && (n->visible() == p->visible())) {
                        shareHeads = false;
                    }
                }

                break;
            case 1:
                // second
                // trust that this won't be a problem for single unison
                if (separation < 0) {
                    if (n->chord()->up()) {
                        conflictSecondUpHigher = true;
                    } else {
                        conflictSecondDownHigher = true;
                    }
                    shareHeads = false;
                }
                break;
            default:
                // no conflict
                if (matchPending) {
                    shareHeads = false;
                }
                matchPending = true;
            }
            if (!shareHeads) {
                offsetInfo.tracksToAdjust.insert({ track, lastTrack });
            }
            p = n;
            lastLine = line;
            lastTrack = track;
        }
        if (matchPending) {
            shareHeads = false;
        }

        bool conflict = conflictUnison || conflictSecondDownHigher || conflictSecondUpHigher;
        bool ledgerOverlapAbove = false;
        bool ledgerOverlapBelow = false;

        double ledgerGap = 0.15 * sp;
        double ledgerLen = ctx.conf().styleS(Sid::ledgerLineLength).val() * sp;
        int firstLedgerBelow = staff->lines(bottomUpNote->tick()) * 2;
        int topDownStemLen = 0;
        if (!conflictUnison && topDownNote->chord()->stem()) {
            topDownStemLen = std::round(topDownNote->chord()->stem()->ldata()->bbox().height() / sp * 2);
            if (bottomUpNote->stringOrLine() > firstLedgerBelow - 1 && topDownNote->stringOrLine() < bottomUpNote->stringOrLine()
                && topDownNote->stringOrLine() + topDownStemLen >= firstLedgerBelow) {
                ledgerOverlapBelow = true;
            }
        }

        int firstLedgerAbove = -2;
        int bottomUpStemLen = 0;
        if (!conflictUnison && bottomUpNote->chord()->stem()) {
            bottomUpStemLen = std::round(bottomUpNote->chord()->stem()->ldata()->bbox().height() / sp * 2);
            if (topDownNote->stringOrLine() < -1 && topDownNote->stringOrLine() < bottomUpNote->stringOrLine()
                && bottomUpNote->stringOrLine() - bottomUpStemLen <= firstLedgerAbove) {
                ledgerOverlapAbove = true;
            }
        }

        // calculate offsets
        if (shareHeads) {
            for (int i = static_cast<int>(overlapNotes.size()) - 1; i >= 1; i -= 2) {
                Note* previousNote = overlapNotes[i - 1];
                Note* n = overlapNotes[i];
                const bool skipNote = previousNote->chord()->isNudged() || n->chord()->isNudged();
                if (skipNote) {
                    continue;
                }
                const bool prevChordSmall = previousNote->chord()->isSmall();
                const bool nChordSmall = n->chord()->isSmall();
                if (previousNote->chord()->dots() == n->chord()->dots()) {
                    // hide one set of dots
                    // Hide the small augmentation dot if present
                    bool onLine = !(previousNote->line() & 1);
                    if (prevChordSmall) {
                        previousNote->setDotsHidden(true);
                    } else if (nChordSmall) {
                        n->setDotsHidden(true);
                    } else if (onLine) {
                        // hide dots for lower voice
                        if (previousNote->voice() & 1) {
                            previousNote->setDotsHidden(true);
                        } else {
                            n->setDotsHidden(true);
                        }
                    } else {
                        // hide dots for upper voice
                        if (!(previousNote->voice() & 1)) {
                            previousNote->setDotsHidden(true);
                        } else {
                            n->setDotsHidden(true);
                        }
                    }
                }
                // If either chord is small, adjust offset
                Chord* smallChord = prevChordSmall ? previousNote->chord() : nullptr;
                smallChord = nChordSmall ? n->chord() : smallChord;
                if (smallChord && !(prevChordSmall && nChordSmall)) {
                    if (smallChord->up()) {
                        offsetInfo.centerUp *= 2;
                    } else {
                        offsetInfo.centerDown = 0;
                    }
                }
                // formerly we hid noteheads in an effort to fix playback
                // but this doesn't work for cases where noteheads cannot be shared
                // so better to solve the problem elsewhere
            }
        } else if (conflict && (posInfo.upDots && !posInfo.downDots)) {
            offsetInfo.upOffset = posInfo.maxDownWidth + 0.1 * sp;
        } else if (conflictUnison && separation == 0 && (!posInfo.downGrace || posInfo.upGrace)) {
            offsetInfo.downOffset = posInfo.maxUpWidth + 0.15 * sp;
        } else if (conflictUnison) {
            offsetInfo.upOffset = posInfo.maxDownWidth + 0.15 * sp;
        } else if (conflictSecondUpHigher) {
            offsetInfo.upOffset = posInfo.maxDownWidth + 0.15 * sp;
        } else if ((posInfo.downHooks && !posInfo.upHooks) && !(posInfo.upDots && !posInfo.downDots)) {
            // Shift by ledger line length if ledger line conflict or just 0.3sp if no ledger lines
            double adjSpace = (ledgerOverlapAbove || ledgerOverlapBelow) ? ledgerGap + ledgerLen : 0.3 * sp;
            offsetInfo.downOffset = posInfo.maxUpWidth + adjSpace;
        } else if (conflictSecondDownHigher) {
            if (posInfo.downDots && !posInfo.upDots) {
                double adjSpace = (ledgerOverlapAbove || ledgerOverlapBelow) ? ledgerGap + ledgerLen : 0.2 * sp;
                offsetInfo.downOffset = posInfo.maxUpWidth + adjSpace;
            } else {
                // Prevent ledger line & notehead collision
                double adjSpace
                    = (topDownNote->stringOrLine() <= firstLedgerAbove
                       || bottomUpNote->stringOrLine() >= firstLedgerBelow) ? ledgerLen - ledgerGap - 0.2 * sp : -0.2 * sp;
                offsetInfo.upOffset = posInfo.maxDownWidth + adjSpace;
                if (posInfo.downHooks) {
                    bool needsHookSpace = (ledgerOverlapBelow || ledgerOverlapAbove);
                    Hook* hook = topDownNote->chord()->hook();
                    double hookSpace = hook ? hook->width() : 0.0;
                    offsetInfo.upOffset = needsHookSpace ? hookSpace + ledgerLen + ledgerGap : offsetInfo.upOffset + 0.3 * sp;
                }
            }
        } else {
            // no direct conflict, so parts can overlap (downstem on left)
            // just be sure that stems clear opposing noteheads and ledger lines
            // Stems are in the middle of fret marks on TAB staves
            double clearLeft = isTab ? StemLayout::stemPosX(bottomUpNote->chord()) : 0.0;
            double clearRight = isTab ? StemLayout::stemPosX(bottomUpNote->chord()) : 0.0;
            double overlapPadding = (isTab ? 0 : 0.3) * sp;
            if (const Stem* topDownStem = topDownNote->chord()->stem()) {
                if (ledgerOverlapBelow) {
                    // Create space between stem and ledger line below staff
                    clearLeft += ledgerLen + ledgerGap + topDownStem->lineWidthMag();
                } else {
                    clearLeft += topDownStem->lineWidthMag() + overlapPadding;
                }
            }
            if (const Stem* bottomUpStem = bottomUpNote->chord()->stem()) {
                if (ledgerOverlapAbove) {
                    // Create space between stem and ledger line above staff
                    clearRight += posInfo.maxDownWidth + ledgerLen + ledgerGap - posInfo.maxUpWidth
                                  + bottomUpStem->lineWidthMag();
                } else {
                    clearRight += bottomUpStem->lineWidthMag()
                                  + std::max(posInfo.maxDownWidth - posInfo.maxUpWidth, 0.0) + overlapPadding;
                }
            } else {
                posInfo.downDots = 0;                 // no need to adjust for dots in this case
            }
            offsetInfo.upOffset = std::max(clearLeft, clearRight);
            // Check if there's enough space to tuck under a flag
            Note* topUpNote = posInfo.upStemNotes.back();
            // Move notes out of the way of straight flags
            int pad = ctx.conf().styleB(Sid::useStraightNoteFlags) ? 2 : 1;
            bool overlapsFlag = topDownNote->stringOrLine() + topDownStemLen + pad > topUpNote->stringOrLine();
            if (posInfo.downHooks && (ledgerOverlapBelow || overlapsFlag)) {
                // we will need more space to avoid collision with hook
                // but we won't need as much dot adjustment
                Hook* hook = topDownNote->chord()->hook();
                double hookWidth = hook ? hook->width() : 0.0;
                if (ledgerOverlapBelow) {
                    offsetInfo.upOffset = hookWidth + ledgerLen + ledgerGap;
                }
                if (isTab) {
                    offsetInfo.upOffset = hookWidth + posInfo.maxDownWidth;
                }
                offsetInfo.upOffset = std::max(offsetInfo.upOffset, posInfo.maxDownWidth + 0.1 * sp);
                offsetInfo.dotAdjustThreshold = posInfo.maxUpWidth - 0.3 * sp;
            }
            // if downstem chord is small, don't center
            // and we might not need as much dot adjustment either
            if (offsetInfo.centerDown > 0.0) {
                offsetInfo.centerDown = 0.0;
                offsetInfo.centerAdjustUp = 0.0;
                offsetInfo.dotAdjustThreshold = (offsetInfo.upOffset - posInfo.maxDownWidth) + posInfo.maxUpWidth - 0.3 * sp;
            }
        }
    }

    // adjust for dots
    if ((posInfo.upDots && !posInfo.downDots) || (posInfo.downDots && !posInfo.upDots)) {
        // only one sets of dots
        // place between chords
        int dots;
        double mag;
        if (posInfo.upDots) {
            dots = posInfo.upDots;
            mag = posInfo.maxUpMag;
        } else {
            dots = posInfo.downDots;
            mag = posInfo.maxDownMag;
        }
        double dotWidth = segment->symWidth(SymId::augmentationDot);
        // first dot
        offsetInfo.dotAdjust = ctx.conf().styleAbsolute(Sid::dotNoteDistance) + dotWidth;
        // additional dots
        if (dots > 1) {
            offsetInfo.dotAdjust += ctx.conf().styleAbsolute(Sid::dotDotDistance) * (dots - 1);
        }
        offsetInfo.dotAdjust *= mag;
        // only by amount over threshold
        offsetInfo.dotAdjust = std::max(offsetInfo.dotAdjust - offsetInfo.dotAdjustThreshold, 0.0);
    }
    if (separation == 1) {
        offsetInfo.dotAdjust += 0.1 * sp;
    }
}

//---------------------------------------------------------
//   layoutChords1
//    - layout upstem and downstem chords
//    - offset as necessary to avoid conflict
//---------------------------------------------------------

void ChordLayout::layoutChords1(LayoutContext& ctx, Segment* segment, staff_idx_t staffIdx)
{
    TRACEFUNC;
    LAYOUT_CALL() << LAYOUT_ITEM_INFO(segment);

    const Staff* staff = ctx.dom().staff(staffIdx);
    const bool isTab = staff->isTabStaff(segment->tick());
    const bool isJianpu = staff->isJianpuStaff(segment->tick());
    const track_idx_t startTrack = staffIdx * VOICES;
    const track_idx_t endTrack   = startTrack + VOICES;
    const Fraction tick = segment->tick();
    const StaffType* staffType = staff->staffType(segment->tick());

    // we need to check all the notes in all the staves of the part so that we don't get weird collisions
    // between accidentals etc with moved notes
    const Part* part = staff->part();
    const TrackRange partTrackRangeOrDefault = part ? part->trackRange() : TrackRange { startTrack, endTrack };
    const track_idx_t partStartTrack = partTrackRangeOrDefault.startTrack;
    const track_idx_t partEndTrack = partTrackRangeOrDefault.endTrack;

    if (isTab || isJianpu) {
        // Jianpu notes show their accidentals as part of the digit label instead
        // of the standard Accidental glyph, so skip drawing the latter.
        skipAccidentals(segment, startTrack, endTrack);
    }

    const bool isSimpleTab = !staff->staffType() || (!staff->staffType()->stemThrough() && !staff->staffType()->isCommonTabStaff());
    if (staff && staff->isTabStaff(tick) && isSimpleTab) {
        // Positions of notes should be reset in case we are changing from common or full tab with offsets to simple which should have none
        for (track_idx_t track = partStartTrack; track < partEndTrack; ++track) {
            EngravingItem* e = segment->element(track);
            if (e && e->isChord() && toChord(e)->vStaffIdx() == staffIdx) {
                Chord* chord = toChord(e);
                Chord::LayoutData* chordLdata = chord->mutldata();
                chordLdata->setPosX(0.0);
            }
        }

        layoutSegmentElements(segment, startTrack, endTrack, staffIdx, ctx);
        return;
    }

    ChordPosInfo posInfo = calculateChordPosInfo(segment, staffIdx, partStartTrack, partEndTrack, ctx);

    if (posInfo.upVoices + posInfo.downVoices && (staffType->stemThrough() || staffType->isCommonTabStaff())) {
        // TODO: use track as secondary sort criteria?
        // otherwise there might be issues with unisons between voices
        // in some corner cases

        calculateMaxNoteWidths(posInfo, tick, staff, ctx);

        OffsetInfo offsetInfo = centreChords(segment, posInfo, staffIdx, tick, ctx);

        calculateChordOffsets(segment, staffIdx, tick, offsetInfo, posInfo, ctx);

        applyChordOffsets(segment, staffIdx, partStartTrack, partEndTrack, offsetInfo, posInfo, ctx);
    }

    if (!isTab) {
        layoutLedgerLines(posInfo.chords, ctx);
        AccidentalsLayout::layoutAccidentals(posInfo.chords, ctx);
        for (Chord* chord : posInfo.chords) {
            for (Chord* grace : chord->graceNotes()) {
                AccidentalsLayout::layoutAccidentals({ grace }, ctx);
                ChordLayout::layoutJianpuOctaveDots(grace, ctx);
            }
            ChordLayout::layoutJianpuDurationLines(chord, ctx);
            ChordLayout::layoutJianpuOctaveDots(chord, ctx);
        }
    }

    layoutSegmentElements(segment, partStartTrack, partEndTrack, staffIdx, ctx);

    for (Chord* chord : posInfo.chords) {
        Ornament* ornament = chord->findOrnament();
        if (ornament && ornament->showCueNote()) {
            TLayout::layoutOrnamentCueNote(ornament, ctx);
        }
    }
}

//---------------------------------------------------------
//   layoutChords2
//    - determine which notes need mirroring
//    - this is called once for each stem direction
//      eg, once for voices 1&3, once for 2&4
//      with all notes combined and sorted to resemble one chord
//    - return maximum non-mirrored notehead width
//---------------------------------------------------------

double ChordLayout::layoutChords2(std::vector<Note*>& notes, bool up, LayoutContext& ctx)
{
    int startIdx, endIdx, incIdx;
    double maxWidth = 0.0;

    // loop in correct direction so that first encountered notehead wins conflict
    if (up) {
        // loop bottom up
        startIdx = 0;
        endIdx = int(notes.size());
        incIdx = 1;
    } else {
        // loop top down
        startIdx = int(notes.size()) - 1;
        endIdx = -1;
        incIdx = -1;
    }

    int prevLine = 1000;            // line of previous notehead
                                    // hack: start high so first note won't show as conflict
    bool prevVisible = false;       // was last note visible?
    bool mirror = false;            // should current notehead be mirrored?
                                    // value is retained and may be used on next iteration
                                    // to track mirror status of previous note
    bool isLeft   = notes[startIdx]->chord()->up();               // is notehead on left?
    Chord* prevChord = notes[startIdx]->chord();
    staff_idx_t prevStaffIdx = prevChord->vStaffIdx();        // staff of last note (including staffMove)
    track_idx_t prevTrackIdx = prevChord->track();

    for (int idx = startIdx; idx != endIdx; idx += incIdx) {
        Note* note    = notes[idx];                         // current note
        const int line      = note->stringOrLine();                       // line of current note
        Chord* chord  = note->chord();

        const staff_idx_t staffIdx  = chord->vStaffIdx();                 // staff of current note
        const track_idx_t trackIdx = chord->track();
        const Staff* st = note->staff();
        const StaffType* tab = st->staffTypeForElement(note);
        const bool isTab = note->staff() && note->staff()->isTabStaff(note->chord()->tick());

        if (isTab) {
            // TAB notes need to be laid out to set the fret string so we can calulate their width
            // Standard staves can get this information from the notehead symbol, so no need to lay out
            TLayout::layoutNote(note, note->mutldata());
        }

        // there is a conflict
        // if this is same or adjacent line as previous note (and chords are on same staff!)
        // but no need to do anything about it if either note is invisible
        bool sameTrack = trackIdx == prevTrackIdx;

        bool conflict = (std::abs(prevLine - line) < 2) && (prevStaffIdx == staffIdx) && note->visible() && prevVisible
                        && (sameTrack || Chord::combineVoice(chord, prevChord));

        // this note is on opposite side of stem as previous note
        // if there is a conflict
        // or if this the first note *after* a conflict
        if (conflict || (chord->up() != isLeft)) {
            isLeft = !isLeft;
        }

        // determine if we would need to mirror current note
        // to get it to the correct side
        // this would be needed to get a note to left or downstem or right of upstem
        // whether or not we actually do this is determined later (based on user mirror property)
        bool nmirror = (chord->up() != isLeft);

        // by default, notes and dots are not hidden
        // this may be changed later to allow unisons to share noteheads
        note->setHidden(false);
        note->setDotsHidden(false);

        // be sure chord position is initialized
        // chord may be moved to the right later
        // if there are conflicts between voices
        if (!chord->isGrace()) {
            chord->mutldata()->setPosX(0.0);
        }

        // let user mirror property override the default we calculated
        if (note->userMirror() == DirectionH::AUTO) {
            mirror = nmirror;
        } else {
            mirror = note->chord()->up();
            if (note->userMirror() == DirectionH::LEFT) {
                mirror = !mirror;
            }
        }
        note->mutldata()->mirror.set_value(mirror);
        if (chord->stem()) {
            chord->stem()->mutldata()->setPosX(StemLayout::stemPosX(chord));
            TLayout::layoutStem(chord->stem(), chord->stem()->mutldata(), ctx.conf()); // needed because mirroring can cause stem position to change
        }

        // accumulate return value
        if (!mirror) {
            const double fretBackground = ctx.conf().styleS(Sid::tabFretPadding).val() * note->spatium();
            const double noteWidth = isTab ? note->tabHeadWidth(tab) + 2 * fretBackground : note->bboxRightPos();
            maxWidth = std::max(maxWidth, noteWidth);
        }

        // prepare for next iteration
        prevChord = chord;
        prevVisible = note->visible();
        prevStaffIdx = staffIdx;
        prevTrackIdx = trackIdx;
        prevLine = line;
    }

    return maxWidth;
}

bool ChordLayout::chordHasDotsAllInvisible(Chord* chord)
{
    if (!chord->dots()) {
        return false;
    }

    for (Note* note : chord->notes()) {
        for (NoteDot* dot : note->dots()) {
            if (dot->visible()) {
                return false;
            }
        }
    }

    return true;
}

//---------------------------------------------------------
//   centerX
//    return x position for attributes
//---------------------------------------------------------

double ChordLayout::centerX(const Chord* chord)
{
    // TAB 'notes' are always centered on the stem
    const Staff* st = chord->staff();
    const StaffType* stt = st->staffTypeForElement(chord);
    if (stt->isTabStaff()) {
        return rendering::score::StemLayout::tabStemPosX() * chord->spatium();
    }

    const Note* note = chord->up() ? chord->downNote() : chord->upNote();
    double x = note->pos().x() + note->noteheadCenterX();
    return x;
}

//---------------------------------------------------------
//   placeDots
//---------------------------------------------------------

void ChordLayout::placeDots(const std::vector<Chord*>& chords, const std::vector<Note*>& notes, LayoutContext& ctx)
{
    Chord* chord = nullptr;
    for (Chord* c : chords) {
        if (c->dots() > 0) {
            chord = c;
            break;
        } else {
            for (Note* note : c->notes()) {
                ChordLayout::setDotRelativeLine(note, 0, ctx); // this manages the deletion of dots
            }
        }
    }

    Staff* staff = chord ? chord->staff() : nullptr;
    if (!staff || (staff->isTabStaff(chord->tick()) && !staff->staffType(chord->tick())->stemThrough())) {
        return;
    }
    std::vector<Note*> topDownNotes;
    std::vector<Note*> bottomUpNotes;
    std::vector<int> anchoredDots;
    // construct combined chords using the notes from overlapping chords
    getNoteListForDots(chord, topDownNotes, bottomUpNotes, anchoredDots);

    for (Note* note : notes) {
        bool onLine = !(note->line() & 1) && !staff->isJianpuStaff(chord->tick());
        if (onLine) {
            std::unordered_map<int, Note*> alreadyAdded;
            bool finished = false;
            for (Note* otherNote : bottomUpNotes) {
                // Make sure invisible dots have no effect on visible dots, but are still layed out sensibly
                if (otherNote->visible() != note->visible()) {
                    continue;
                }
                int dotMove = otherNote->dotPosition() == DirectionV::UP ? -1 : 1;
                int otherDotLoc = otherNote->line() + dotMove;
                bool added = alreadyAdded.count(otherDotLoc);
                if (!added && muse::contains(anchoredDots, otherDotLoc)) {
                    dotMove = -dotMove; // if the desired space is taken, adjust opposite
                } else if (added && alreadyAdded[otherDotLoc] != otherNote) {
                    dotMove = -dotMove;
                }
                // set y for this note
                if (note == otherNote) {
                    ChordLayout::setDotRelativeLine(note, dotMove, ctx);
                    finished = true;
                    anchoredDots.push_back(note->line() + dotMove);
                    alreadyAdded[otherNote->line() + dotMove] = otherNote;
                    break;
                }
            }
            if (!finished) {
                alreadyAdded.clear();
                for (Note* otherNote : topDownNotes) {
                    if (otherNote->visible() != note->visible()) {
                        continue;
                    }
                    int dotMove = otherNote->dotPosition() == DirectionV::DOWN ? 1 : -1;
                    int otherDotLoc = otherNote->line() + dotMove;
                    bool added = alreadyAdded.count(otherDotLoc);
                    if (!added && muse::contains(anchoredDots, otherDotLoc)) {
                        dotMove = -dotMove;
                    } else if (added && alreadyAdded[otherDotLoc] != otherNote) {
                        dotMove = -dotMove;
                    }
                    // set y for this note
                    if (note == otherNote) {
                        ChordLayout::setDotRelativeLine(note, dotMove, ctx);
                        finished = true;
                        anchoredDots.push_back(note->line() + dotMove);
                        break;
                    }
                    if (!added) {
                        alreadyAdded[otherNote->line() + dotMove] = otherNote;
                    }
                }
            }
            IF_ASSERT_FAILED(finished) {
                // this should never happen
                // the note is on a line and topDownNotes and bottomUpNotes are all of the lined notes
                ChordLayout::setDotRelativeLine(note, 0, ctx);
            }
        } else {
            // on a space; usually this means the dot is on this same line, but there is an exception
            // for a unison within the same chord.
            for (Note* otherNote : note->chord()->notes()) {
                if (note == otherNote) {
                    ChordLayout::setDotRelativeLine(note, 0, ctx); // same space as notehead
                    break;
                }
                if (note->line() == otherNote->line()) {
                    bool adjustDown = (note->chord()->voice() & 1) && !note->chord()->up();
                    ChordLayout::setDotRelativeLine(note, adjustDown ? 2 : -2, ctx);
                    break;
                }
            }
        }
    }
}

void ChordLayout::setDotRelativeLine(Note* note, int dotMove, LayoutContext& ctx)
{
    double y = dotMove / 2.0;
    if (note->staff()->isTabStaff(note->chord()->tick())) {
        // with TAB's, dotPosX is not set:
        // get dot X from width of fret text and use TAB default spacing
        const Staff* st = note->staff();
        const StaffType* tab = st->staffTypeForElement(note);
        if (tab->stemThrough()) {
            // if fret mark on lines, use standard processing
            if (!tab->onLines()) {
                // if fret marks above lines, raise the dots by half line distance
                y = -0.5;
            } else if (dotMove == 0) {
                bool oddVoice = note->voice() & 1;
                y = oddVoice ? 0.5 : -0.5;
            } else {
                y = 0.5;
            }
        }
        // if stems beside staff, do nothing
        else {
            return;
        }
    }
    y *= note->spatium() * note->staff()->lineDistance(note->tick());

    // apply to dots

    int cdots = static_cast<int>(note->chord()->dots());
    int ndots = static_cast<int>(note->dots().size());

    // remove dots for jianpu which already convert to lengthen duration lines
    int ddots = 0;
    if (note->staff()->isJianpuStaff(note->chord()->tick())) {
        if (note->chord()->upNote() == note) {
            TDuration durationType = note->chord()->durationType();
            if (durationType == DurationType::V_LONG) {
                ddots = 4;
            } else if (durationType == DurationType::V_BREVE) {
                ddots = 3;
            } else if (durationType == DurationType::V_WHOLE) {
                ddots = 2;
            } else if (durationType == DurationType::V_HALF) {
                ddots = 1;
            }
        } else {
            cdots = 0; // only show dots for up note in jianpu
        }
    }
    cdots = std::max(0, cdots - ddots);

    int n = cdots - ndots;
    for (int i = 0; i < n; ++i) {
        NoteDot* dot = Factory::createNoteDot(note);
        dot->setTrack(note->track());      // needed to know the staff it belongs to (and detect tablature)
        dot->setVisible(note->visible());
        ctx.mutDom().undoAddElement(dot);
    }
    if (n < 0) {
        for (int i = 0; i < -n; ++i) {
            ctx.mutDom().undoRemoveElement(note->dots().back());
        }
    }

    for (NoteDot* dot : note->dots()) {
        TLayout::layoutNoteDot(dot, dot->mutldata());
        dot->mutldata()->setPosY(y);
    }
}

void ChordLayout::setDotX(const std::vector<Chord*>& chords, const std::array<double, 3 * VOICES>& dotPos, const Staff* staff,
                          const double upDotPosX, const double downDotPosX)
{
    // Look for conflicts in up-stem and down-stemmed chords. If conflicts, all dots are aligned
    // to the same vertical line. If no conflicts, each chords aligns the dots individually.
    // Also check for conflicts between similarly stemmed voices where at least one voice is laid out independently
    std::set<track_idx_t> combineChordConflicts;
    std::set<track_idx_t> separateChordConflicts;
    for (Chord* chord1 : chords) {
        for (Chord* chord2 : chords) {
            if ((chord1 != chord2)
                && ((chord1->up() && !chord2->up() && chord2->upNote()->line() - chord1->downNote()->line() < 2)
                    || (!chord1->up() && chord2->up() && chord1->upNote()->line() - chord2->downNote()->line() < 2))
                && Chord::combineVoice(chord1, chord2)) {
                combineChordConflicts.insert({ chord1->track(), chord2->track() });
            } else if ((chord1 != chord2)
                       && ((chord1->up() && chord2->up() && chord1->upNote()->line() - chord2->downNote()->line() < 2)
                           || (!chord1->up() && !chord2->up() && chord1->upNote()->line() - chord2->downNote()->line() < 2))
                       && !Chord::combineVoice(chord1, chord2)) {
                separateChordConflicts.insert({ chord1->track(), chord2->track() });
            }
        }
    }

    const double maxPosX = std::max(upDotPosX, downDotPosX);
    for (Chord* chord : chords) {
        if (chordHasDotsAllInvisible(chord)) {
            continue;
        }
        const bool combineVoices = chord->shouldCombineVoice();
        const size_t idx = (VOICES * (chord->staffIdx() - staff->idx() + 1)) + chord->voice();
        if (!combineChordConflicts.empty()) {
            // There are conflicts
            if (muse::contains(combineChordConflicts, chord->track())) {
                // In this voice
                chord->setDotPosX(maxPosX);
            } else {
                // Elsewhere
                // If combining voices, set to max pos, if separating set to own dot pos
                chord->setDotPosX(combineVoices ? maxPosX : dotPos.at(idx));
            }
        } else {
            // There are no conflicts
            if (combineVoices) {
                if (muse::contains(separateChordConflicts, chord->track())) {
                    // Set to own dot pos if this is conflicting with a chord set to lay out independently
                    chord->setDotPosX(dotPos.at(idx));
                } else {
                    // Combine with other voices
                    if (chord->up()) {
                        chord->setDotPosX(upDotPosX);
                    } else {
                        chord->setDotPosX(downDotPosX);
                    }
                }
            } else {
                // Separate
                chord->setDotPosX(dotPos.at(idx));
            }
        }
    }
}

//---------------------------------------------------------
//   layoutChords3
//    - calculate positions of dots
//---------------------------------------------------------

void ChordLayout::layoutChords3(const std::vector<Chord*>& chords,
                                const std::vector<Note*>& notes, const Staff* staff, LayoutContext& ctx)
{
    Fraction tick      =  notes.front()->chord()->segment()->tick();
    const MStyle& style = ctx.conf().style();
    double sp           = staff->spatium(tick);
    double stepDistance = sp * staff->lineDistance(tick) * .5;
    int stepOffset     = staff->staffType(tick)->stepOffset();

    double upDotPosX    = 0.0;
    double downDotPosX  = 0.0;
    // Track dot position of voices on this stave and possible cross voices from above & below
    std::array<double, 3 * VOICES> dotPos{};

    bool isJianpu = staff->isJianpuStaff(tick);

    int nNotes = int(notes.size());

    for (int i = nNotes - 1; i >= 0; --i) {
        Note* note     = notes[i];
        DirectionV dotPosition = note->userDotPosition();
        const Chord* chord = note->chord();
        if (chord->dots()) {
            if (dotPosition == DirectionV::AUTO && nNotes > 1 && note->visible() && !note->dotsHidden()) {
                // resolve dot conflicts
                int line = isJianpu ? 0 : note->line();
                Note* above = (i < nNotes - 1) ? notes[i + 1] : nullptr;
                if (above
                    && (!above->visible() || above->dotsHidden() || above->chord()->dots() == 0
                        || !Chord::combineVoice(chord, above->chord()))) {
                    above = nullptr;
                }
                int intervalAbove = above ? line - above->line() : 1000;
                Note* below = (i > 0) ? notes[i - 1] : nullptr;
                if (below
                    && (!below->visible() || below->dotsHidden() || below->chord()->dots() == 0
                        || !Chord::combineVoice(chord, below->chord()))) {
                    below = nullptr;
                }
                int intervalBelow = below ? below->line() - line : 1000;
                if ((line & 1) == 0) {
                    // line
                    if (intervalAbove == 1 && intervalBelow != 1) {
                        dotPosition = DirectionV::DOWN;
                    } else if (intervalBelow == 1 && intervalAbove != 1) {
                        dotPosition = DirectionV::UP;
                    } else if (intervalAbove == 0 || intervalBelow == 0) {
                        // unison
                        dotPosition = DirectionV::AUTO; // unison conflicts taken care of later
                    }
                } else {
                    // space
                    if (intervalAbove == 0 && above->chord()->dots()) {
                        // unison
                        if (!(note->voice() & 1)) {
                            dotPosition = DirectionV::UP; // space, doesn't matter
                        } else {
                            if (!(above->voice() & 1)) {
                                above->setDotPosition(DirectionV::UP);
                            } else {
                                dotPosition = DirectionV::DOWN;
                            }
                        }
                    }
                }
            }
        }
        if (dotPosition == DirectionV::AUTO) {
            dotPosition = note->voice() & 1 ? DirectionV::DOWN : DirectionV::UP;
        }
        note->setDotPosition(dotPosition);
    }

    // Now, we can resolve note conflicts as a superchord
    placeDots(chords, notes, ctx);

    // Calculate the chords' dotPosX, and find the leftmost point for accidental layout
    for (Chord* chord : chords) {
        bool _up = chord->up();

        if (chord->stemSlash()) {
            TLayout::layoutStemSlash(chord->stemSlash(), chord->stemSlash()->mutldata(), ctx.conf());
        }

        double overlapMirror;
        Stem* stem = chord->stem();
        if (stem) {
            overlapMirror = stem->lineWidthMag();
        } else if (chord->durationType().headType() == NoteHeadType::HEAD_WHOLE) {
            overlapMirror = style.styleAbsolute(Sid::stemWidth) * chord->mag();
        } else {
            overlapMirror = 0.0;
        }

        double minDotPosX = 0.0;

        std::vector<Note*> chordNotes = chord->notes();
        std::sort(chordNotes.begin(), chordNotes.end(),
                  [](Note* n1, const Note* n2) ->bool { return n1->line() < n2->line(); });
        for (Note* note : chordNotes) {
            double noteX = 0.0;
            if (!isJianpu) {
                if (note->ldata()->mirror()) {
                    if (_up) {
                        noteX = StemLayout::stemPosX(chord) - overlapMirror;
                    } else {
                        noteX = -note->headBodyWidth() + overlapMirror;
                    }
                } else if (_up) {
                    noteX = chord->noteHeadWidth() - note->headBodyWidth();
                }
            }

            double ny = (isJianpu ? 0 : note->line() + stepOffset) * stepDistance;
            if (note->ldata()->pos().y() != ny) {
                note->mutldata()->setPosY(ny);
                if (stem) {
                    TLayout::layoutStem(chord->stem(), chord->stem()->mutldata(), ctx.conf());
                    if (chord->hook()) {
                        chord->hook()->mutldata()->setPosY(chord->stem()->flagPosition().y());
                    }
                }
            }

            const double dotX = noteX + note->headBodyWidth() + chord->pos().x();
            if (chord->dots()) {
                const size_t idx = (VOICES * (chord->staffIdx() - staff->idx() + 1)) + chord->voice();
                dotPos.at(idx) = std::max(dotPos.at(idx), dotX);
            }

            note->mutldata()->setPosX(noteX);
            minDotPosX = std::max(minDotPosX, dotX);
        }

        //---------------------------------------------------
        //    layout dots simply
        //     we will check for conflicts after all the notes have been processed
        //---------------------------------------------------

        if (chord->dots()) {
            if (chordHasDotsAllInvisible(chord)) {
                chord->setDotPosX(minDotPosX);
            } else if (chord->up()) {
                upDotPosX = std::max(upDotPosX, minDotPosX);
            } else {
                downDotPosX = std::max(downDotPosX, minDotPosX);
            }
        }
    }

    setDotX(chords, dotPos, staff, upDotPosX, downDotPosX);
}

void ChordLayout::layoutLedgerLines(const std::vector<Chord*>& chords, LayoutContext& ctx)
{
    for (Chord* item : chords) {
        updateLedgerLines(item, ctx);
        for (Chord* grace : item->graceNotes()) {
            updateLedgerLines(grace, ctx);
        }
    }
}

//---------------------------------------------------------
//   getNoteListForDots
//      This method populates three lists: one for chord notes that need to be checked from the top down,
//      one for chords from the bottom up, and one for spaces (where the dot will be in that space)
//---------------------------------------------------------

void ChordLayout::getNoteListForDots(Chord* c, std::vector<Note*>& topDownNotes, std::vector<Note*>& bottomUpNotes,
                                     std::vector<int>& anchoredDots)
{
    Measure* measure = c->measure();
    bool hasVoices = measure->hasVoices(c->vStaffIdx(), c->tick(), c->ticks(), true);
    bool hasUpperCrossNotes = false;
    bool hasLowerCrossNotes = false;
    const TrackRange partTrackRange = c->part()->trackRange();
    staff_idx_t partTopStaff = track2staff(partTrackRange.startTrack);
    staff_idx_t partBottomStaff = track2staff(partTrackRange.endTrack);
    track_idx_t startVoice = c->track() - c->voice();
    // Get the last track we need to check for cross staff notes.
    // Either 1 stave away from the stave we are laying out or the bottom staff of the part
    track_idx_t lastVoice = std::min(c->vStaffIdx() + 2, partBottomStaff) * VOICES;

    // Check for cross staff notes on staff above without dots
    if (partTopStaff != c->vStaffIdx()) {
        for (size_t i = partTopStaff * VOICES; i < (partTopStaff + 1) * VOICES; ++i) {
            if (Chord* voiceChord = measure->findChord(c->tick(), i)) {
                if (voiceChord->vStaffIdx() == c->vStaffIdx()) {
                    hasUpperCrossNotes = true;
                    startVoice = i;
                    break;
                }
            }
        }
    }

    // Check for cross staff notes on stave below
    if (partBottomStaff != c->vStaffIdx()) {
        for (size_t i = (c->vStaffIdx() + 1) * VOICES; i < lastVoice; ++i) {
            if (Chord* voiceChord = measure->findChord(c->tick(), i)) {
                if (voiceChord->vStaffIdx() == c->vStaffIdx()) {
                    hasLowerCrossNotes = true;
                    break;
                }
            }
        }
    }

    if (!hasVoices && !(hasUpperCrossNotes || hasLowerCrossNotes)) {
        // only this voice, so topDownNotes is just the notes in the chord
        for (Note* note : c->notes()) {
            if (note->line() & 1) {
                int newOffset = 0;
                bool adjustDown = (c->voice() & 1) && !c->up();
                if (!anchoredDots.empty() && anchoredDots.back() == note->line()) {
                    if (anchoredDots.size() >= 2 && anchoredDots[anchoredDots.size() - 2] == note->line() + (adjustDown ? 2 : -2)) {
                        newOffset = adjustDown ? -2 : 2;
                    } else {
                        newOffset = adjustDown ? 2 : -2;
                    }
                }
                anchoredDots.push_back(note->line() + newOffset);
            } else {
                topDownNotes.push_back(note);
            }
        }
    } else {
        // Get a list of notes in this staff that adjust dots from top down,
        // bottom up, and also start our locked-in dot list by adding all lines where dots are
        // guaranteed
        lastVoice = hasLowerCrossNotes ? lastVoice : (c->vStaffIdx() + 1) * VOICES;
        // Check staves above and below for moved chords (If staff below is available)
        for (size_t i = startVoice; i < lastVoice; ++i) {
            if (Chord* voiceChord = measure->findChord(c->tick(), i)) {
                // Skip chords on adjacent staves which have not been moved to this staff
                if (voiceChord->vStaffIdx() != c->vStaffIdx()) {
                    continue;
                }
                bool startFromTop = !((voiceChord->voice() & 1) && !voiceChord->up()) && voiceChord->staffMove() != -1;
                if (startFromTop) {
                    for (Note* note : voiceChord->notes()) {
                        if (note->line() & 1) {
                            anchoredDots.push_back(note->line());
                        } else {
                            topDownNotes.push_back(note);
                        }
                    }
                } else {
                    for (Note* note : voiceChord->notes()) {
                        if (note->line() & 1) {
                            anchoredDots.push_back(note->line());
                        } else {
                            bottomUpNotes.push_back(note);
                        }
                    }
                }
            }
        }
    }
    // our two lists now contain only notes that are on lines
    std::sort(topDownNotes.begin(), topDownNotes.end(),
              [](Note* n1, Note* n2) { return n1->line() < n2->line(); });
    std::sort(bottomUpNotes.begin(), bottomUpNotes.end(),
              [](Note* n1, Note* n2) { return n1->line() > n2->line(); });
}

void ChordLayout::appendGraceNotes(Chord* chord)
{
    Segment* segment = chord->segment();
    Measure* measure = chord->measure();
    track_idx_t track = chord->track();
    staff_idx_t staffIdx = chord->staffIdx();
    GraceNotesGroup& gnb = chord->graceNotesBefore();
    GraceNotesGroup& gna = chord->graceNotesAfter();

    //Attach graceNotesBefore of this chord to *this* segment
    if (!gnb.empty()) {
        // If this segment already contains grace notes in the same voice (could happen if a
        // previous chord has appended grace-notes-after here) put them in the same vector.
        EngravingItem* item = segment->preAppendedItem(track);
        if (item && item->isGraceNotesGroup()) {
            GraceNotesGroup* gng = toGraceNotesGroup(item);
            gng->insert(gng->end(), gnb.begin(), gnb.end());
        } else {
            gnb.setAppendedSegment(segment);
            segment->preAppend(&gnb, track);
        }
    }

    //Attach graceNotesAfter of this chord to the *following* segment
    if (!gna.empty()) {
        Segment* followingSeg = measure->tick2segment(chord->endTick(), SegmentType::All);
        while (followingSeg
               && (!followingSeg->hasElements(staff2track(staffIdx), staff2track(staffIdx + 1) - 1) || followingSeg->isTimeTickType())) {
            // If there is nothing on this staff, go to next segment
            followingSeg = followingSeg->next();
        }
        if (followingSeg) {
            gna.setAppendedSegment(followingSeg);
            followingSeg->preAppend(&gna, track);
        }
    }
}

/* Grace-notes-after have the special property of belonging to
*  a segment but being pre-appended to another. This repositioning
*  is needed and must be called AFTER horizontal spacing is calculated. */
void ChordLayout::repositionGraceNotesAfter(Segment* segment, size_t tracks)
{
    for (track_idx_t track = 0; track < tracks; track++) {
        EngravingItem* item = segment->preAppendedItem(track);
        if (!item || !item->isGraceNotesGroup()) {
            continue;
        }
        GraceNotesGroup* gng = toGraceNotesGroup(item);
        for (Chord* chord : *gng) {
            double offset = segment->ldata()->pos().x() - chord->layoutParent()->layoutParent()->ldata()->pos().x();
            // Difference between the segment they "belong" and the segment they are "appended" to.
            chord->setPos(chord->ldata()->pos().x() + offset, 0.0);
        }
    }
}

void ChordLayout::clearLineAttachPoints(Measure* measure)
{
    for (Segment& s : measure->segments()) {
        if (!s.isChordRestType()) {
            continue;
        }
        for (EngravingItem* e : s.elist()) {
            if (!e || !e->isChord()) {
                continue;
            }
            Chord* c = toChord(e);
            for (Note* n : c->notes()) {
                n->lineAttachPoints().clear();
            }
            for (Chord* ch : c->graceNotes()) {
                for (Note* n : ch->notes()) {
                    n->lineAttachPoints().clear();
                }
            }
        }
    }
}

/* We perform a pre-layout of ties and glissandi to obtain the attach points and attach them to
 * the notes of the chord. Will be needed for spacing calculation, particularly to
 * enforce minTieLength. The true layout of ties and glissandi is done much later. */
void ChordLayout::updateLineAttachPoints(Chord* chord, bool isFirstInMeasure, LayoutContext& ctx)
{
    if (chord->endsNoteAnchoredLine()) {
        for (Note* note : chord->notes()) {
            for (Spanner* sp : note->spannerBack()) {
                if (sp->isGlissando()) {
                    TLayout::layoutGlissando(toGlissando(sp), ctx);
                } else if (sp->isGuitarBend()) {
                    const StaffType* staffType = chord->staffType();
                    bool isDiveOnTab = toGuitarBend(sp)->isDive() && staffType && staffType->isTabStaff();
                    if (!isDiveOnTab) {
                        TLayout::layoutGuitarBend(toGuitarBend(sp), ctx);
                    }
                } else if (sp->isNoteLine()) {
                    TLayout::layoutNoteLine(toNoteLine(sp), ctx);
                }
            }
        }
    }
    if (isFirstInMeasure) {
        for (Note* note : chord->notes()) {
            Tie* tieBack = note->tieBack();
            if (tieBack && (note->incomingPartialTie() || tieBack->startNote()->findMeasure() != note->findMeasure())) {
                SlurTieLayout::layoutTieBack(tieBack, note->findMeasure()->system(), ctx);
            }
        }
    }
    for (Note* note : chord->notes()) {
        Tie* tie = note->tieFor();
        if (tie) {
            if (tie->isPartialTie()) {
                SlurTieLayout::layoutTieFor(tie, note->findMeasure()->system());  // line attach points are updated here
            }

            Note* endNote = tie->endNote();
            if (!endNote) {
                continue;
            }
            const Measure* endNoteMeasure = endNote->findMeasure();
            const Measure* noteMeasure = note->findMeasure();
            if (endNoteMeasure == noteMeasure || endNoteMeasure->system() != noteMeasure->system()) {
                SlurTieLayout::layoutTieFor(tie, note->findMeasure()->system());  // line attach points are updated here
            }
        }
    }

    SlurTieLayout::layoutLaissezVibChord(chord, ctx);
}

void ChordLayout::layoutChordBaseFingering(Chord* chord, System* system, LayoutContext&)
{
    std::set<staff_idx_t> shapesToRecreate;
    std::vector<Note*> notes;
    Segment* segment = chord->segment();
    for (auto gc : chord->graceNotes()) {
        for (auto n : gc->notes()) {
            notes.push_back(n);
        }
    }
    for (auto n : chord->notes()) {
        notes.push_back(n);
    }
    std::vector<Fingering*> fingerings;
    for (Note* note : notes) {
        for (EngravingItem* el : note->el()) {
            if (el->isFingering()) {
                Fingering* f = toFingering(el);
                if (f->layoutType() == ElementType::CHORD && !f->isOnCrossBeamSide()) {
                    // Fingering on top of cross-staff beams must be laid out later
                    if (f->placeAbove()) {
                        fingerings.push_back(f);
                    } else {
                        fingerings.insert(fingerings.begin(), f);
                    }
                }
            }
        }
    }
    for (Fingering* f : fingerings) {
        TLayout::layoutFingering(f, f->mutldata());
        if (f->addToSkyline()) {
            Note* n = f->note();
            RectF r
                = f->ldata()->bbox().translated(f->pos() + n->pos() + n->chord()->pos() + segment->pos() + segment->measure()->pos());
            system->staff(f->note()->chord()->vStaffIdx())->skyline().add(r, f);
        }
        shapesToRecreate.insert(f->staffIdx());
    }
    for (staff_idx_t staffIdx : shapesToRecreate) {
        segment->createShape(staffIdx);
    }
}

void ChordLayout::crossMeasureSetup(Chord* chord, bool on, LayoutContext& ctx)
{
    if (!on) {
        if (chord->crossMeasure() != CrossMeasure::UNKNOWN) {
            chord->setCrossMeasure(CrossMeasure::UNKNOWN);
            layoutStem(chord, ctx);
        }
        return;
    }
    if (chord->crossMeasure() == CrossMeasure::UNKNOWN) {
        CrossMeasure tempCross = CrossMeasure::NONE;      // assume no cross-measure modification
        // if chord has only one note and note is tied forward
        if (chord->notes().size() == 1 && chord->notes().at(0)->tieFor()) {
            Chord* tiedChord = chord->notes().at(0)->tieFor()->endNote()->chord();
            // if tied note belongs to another measure and to a single-note chord
            if (tiedChord->measure() != chord->measure() && tiedChord->notes().size() == 1) {
                // get total duration
                std::vector<TDuration> durList = toDurationList(
                    chord->actualDurationType().fraction()
                    + tiedChord->actualDurationType().fraction(), true);
                // if duration can be expressed as a single duration
                // apply cross-measure modification
                if (durList.size() == 1) {
                    tempCross = CrossMeasure::FIRST;
                    chord->setCrossMeasure(tempCross);
                    chord->setCrossMeasureDurationType(durList[0]);
                    layoutStem(chord, ctx);
                }
            }
            chord->setCrossMeasure(tempCross);
            tiedChord->setCrossMeasure(tempCross == CrossMeasure::FIRST
                                       ? CrossMeasure::SECOND : CrossMeasure::NONE);
        }
    }
}

// called after final position of note is set
void ChordLayout::layoutNote2(Note* item, LayoutContext& ctx)
{
    Chord* chord = item->chord();
    const Staff* staff = item->staff();
    if (!staff) {
        return;
    }

    Note::LayoutData* ldata = item->mutldata();
    const StaffType* staffType = staff->staffTypeForElement(item);
    // for standard staves this is done in Score::layoutChords3()
    // so that the results are available there
    const bool isTabStaff = staffType && staffType->isTabStaff();
    // First, for tab staves that have show back-tied fret marks option, we add parentheses to the tied note if
    // the tie spans a system boundary. This can't be done in layout as the system of each note is not decided yet
    const ShowTiedFret showTiedFret = item->style().value(Sid::tabShowTiedFret).value<ShowTiedFret>();
    const bool tieBackParen = isTabStaff && !item->fixed() && item->tieBack()
                              && (showTiedFret != ShowTiedFret::TIE_AND_FRET || item->isContinuationOfBend()) && !item->shouldHideFret();
    bool useParens =  (tieBackParen || item->ghost()) && !item->hideGeneratedParens();

    if (item->harmonic() && item->displayFret() != Note::DisplayFretOption::NaturalHarmonic) {
        useParens = false;
    }

    if (useParens) {
        ldata->hasGeneratedParens = true;
    } else if (!item->ghost() || item->shouldHideFret() || item->hideGeneratedParens()) {
        ldata->hasGeneratedParens = false;
    }

    int dots = chord->dots();
    if (dots && !item->dots().empty()) {
        if (chord->slash() && !item->visible()) {
            item->setDotsHidden(true);
        }
        // if chords have notes with different mag, dots must still  align
        double correctMag = chord->notes().size() > 1 ? chord->mag() : item->mag();
        double d  = ctx.conf().point(ctx.conf().styleS(Sid::dotNoteDistance)) * correctMag;
        double dd = ctx.conf().point(ctx.conf().styleS(Sid::dotDotDistance)) * correctMag;
        double x  = isTabStaff ? chord->dotPosX() - item->pos().x() : chord->dotPosX() - item->pos().x() - chord->pos().x();
        // in case of dots with different size, center-align them
        if (item->mag() != chord->mag() && chord->notes().size() > 1) {
            double relativeMag = item->mag() / chord->mag();
            double centerAlignOffset = item->dot(0)->width() * (1 / relativeMag - 1) / 2;
            x += centerAlignOffset;
        }
        // adjust dot distance for hooks
        Hook* hook = chord->hook();
        if (chord->up() && hook && hook->visible()) {
            double hookRight = hook->width() + hook->x() + chord->pos().x();
            double hookBottom = hook->height() + hook->y() + chord->pos().y()
                                + (0.25 * item->spatium());
            // the top dot in the chord, not the dot for this particular note:
            double dotY = chord->notes().back()->y() + chord->notes().back()->dots().front()->pos().y();
            if (chord->dotPosX() < hookRight && dotY < hookBottom) {
                d = hook->width();
            }
        }
        // if TAB and stems through staff
        if (isTabStaff && staffType->stemThrough()) {
            // with TAB's, dot Y is not calculated during layoutChords3(),
            // as layoutChords3() is not even called for TAB's;
            // setDotRelativeLine() actually also manages creation/deletion of NoteDot's
            ChordLayout::setDotRelativeLine(item, 0, ctx);

            // use TAB default note-to-dot spacing
            dd = STAFFTYPE_TAB_DEFAULTDOTDIST_X.toAbsolute(item->spatium());
            d = dd * 0.5;
        }

        // apply to dots
        // Invisible dots are laid out separately,
        // with a distance of 0.1sp to distinguish from visible ones
        double visibleX = x + d;
        double invisibleX = x;

        for (NoteDot* dot : item->dots()) {
            double leftParenOverhang = 0.0;
            double rightParenOverhang = 0.0;
            if (dot->leftParen() || dot->rightParen()) {
                ParenthesisLayout::layoutParentheses(dot, ctx);
                if (Parenthesis* lp = dot->leftParen(); lp && !lp->ldata()->isSkipDraw()) {
                    leftParenOverhang = std::max(0.0, -(lp->ldata()->bbox().left() + lp->pos().x()));
                }
                if (Parenthesis* rp = dot->rightParen(); rp && !rp->ldata()->isSkipDraw()) {
                    rightParenOverhang = std::max(0.0, (rp->ldata()->bbox().right() + rp->pos().x()) - dot->ldata()->bbox().right());
                }
            }
            if (dot->visible()) {
                visibleX += leftParenOverhang;
                dot->mutldata()->setPosX(visibleX);
                visibleX += dd + rightParenOverhang;
            } else {
                invisibleX += (0.1 * item->spatium()) + leftParenOverhang;
                dot->mutldata()->setPosX(invisibleX);
                invisibleX += item->symWidth(SymId::augmentationDot) * dot->mag() + rightParenOverhang;
            }
        }
    }

    // layout elements attached to note
    for (EngravingItem* e : item->el()) {
        if (e->isSymbol()) {
            e->mutldata()->setMag(item->mag());
            TLayout::layoutItem(e, ctx);
        } else if (e->isFingering()) {
            // don't set mag; fingerings should not scale with note
            Fingering* f = toFingering(e);
            if (f->propertyFlags(Pid::PLACEMENT) == PropertyFlags::STYLED) {
                f->setPlacement(f->calculateDefaultPlacement());
            }
            // layout fingerings that are placed relative to notehead
            // fingerings placed relative to chord will be laid out later
            if (f->layoutType() == ElementType::NOTE) {
                TLayout::layoutFingering(f, f->mutldata());
            }
        } else {
            e->mutldata()->setMag(item->mag());
            TLayout::layoutItem(e, ctx);
        }
    }

    TLayout::fillNoteShape(item, ldata);
}

void ChordLayout::syncGeneratedNoteParenGroups(Chord* chord)
{
    Measure* measure = chord ? chord->findMeasure() : nullptr;
    if (!measure) {
        return;
    }

    std::vector<EngravingItem*> wantedGenerated;
    std::vector<EngravingItem*> staleGenerated;

    for (Note* note : chord->notes()) {
        const ParenthesisGroup* group = measure->findParenthesisGroupForItem(note);
        const Parenthesis* anyParen = group ? group->anyParen() : nullptr;
        const bool hasGenerated = anyParen && anyParen->generated();
        const bool hasUser = anyParen && !anyParen->generated();
        const bool wantGenerated = note->ldata()->hasGeneratedParens() || (note->isTrillCueNote() && !note->hideGeneratedParens());
        if (wantGenerated) {
            if (!hasUser) {
                wantedGenerated.push_back(note);
            }
        } else if (hasGenerated) {
            staleGenerated.push_back(note);
        }
    }

    if (!staleGenerated.empty()) {
        EditParentheses::removeElementsFromParenthesisGroup(measure, std::move(staleGenerated), /*removeFromLinked*/ false,
                                                            /*generated*/ true);
    }

    if (wantedGenerated.empty()) {
        return;
    }

    std::sort(wantedGenerated.begin(), wantedGenerated.end(), ParenthesisGroup::elementIsBefore);
    const ParenthesisGroup* existing = measure->findParenthesisGroupForItem(wantedGenerated.front());
    if (existing && existing->anyParen() && existing->anyParen()->generated() && existing->elements() == wantedGenerated) {
        return;
    }

    EditParentheses::removeElementsFromParenthesisGroup(measure, wantedGenerated, /*removeFromLinked*/ false, /*generated*/ true);
    EditParentheses::addParenthesisGroup(measure, std::move(wantedGenerated), /*addToLinked*/ false, /*generated*/ true);
}

void ChordLayout::checkStartEndSlurs(Chord* chord, LayoutContext& ctx)
{
    chord->startEndSlurs().reset();
    for (Spanner* spanner : chord->startingSpanners()) {
        if (!spanner->isSlur()) {
            continue;
        }
        Slur* slur = toSlur(spanner);
        SlurTieLayout::computeUp(slur, ctx);
        if (slur->up()) {
            chord->startEndSlurs().startUp = true;
        } else {
            chord->startEndSlurs().startDown = true;
        }
        // Check if end chord has been connected to this slur. If not, connect it.
        if (!slur->endChord()) {
            continue;
        }
        slur->endChord()->addEndingSpanner(slur);
    }
    for (Spanner* spanner : chord->endingSpanners()) {
        if (!spanner->isSlur()) {
            continue;
        }
        if (toSlur(spanner)->up()) {
            chord->startEndSlurs().endUp = true;
        } else {
            chord->startEndSlurs().endDown = true;
        }
    }
}

void ChordLayout::checkAndFillShape(const ChordRest* item, ChordRest::LayoutData* ldata, const LayoutConfiguration& conf)
{
#ifdef MUE_ENABLE_ENGRAVING_LD_ACCESS
    Shape origin = ldata->shape(LD_ACCESS::PASS);
#endif

    fillShape(item, ldata, conf);

#ifdef MUE_ENABLE_ENGRAVING_LD_ACCESS
    Shape fixed = ldata->shape(LD_ACCESS::PASS);
    if (!origin.equal(fixed)) {
        LOGE() << "Shape not actual for item: " << item->typeName();
    }
#endif
}

void ChordLayout::fillShape(const ChordRest* item, Chord::LayoutData* ldata, const LayoutConfiguration& conf)
{
    switch (item->type()) {
    case ElementType::CHORD:
        fillShape(toChord(item), static_cast<Chord::LayoutData*>(ldata));
        break;
    case ElementType::MEASURE_REPEAT:
        fillShape(toMeasureRepeat(item), static_cast<MeasureRepeat::LayoutData*>(ldata), conf);
        break;
    default:
        RestLayout::fillShape(toRest(item), static_cast<Rest::LayoutData*>(ldata), conf);
        break;
    }
}

Shape ChordLayout::chordRestShape(const ChordRest* item)
{
    Shape shape;
    {
        for (Lyrics* l : item->lyrics()) {
            if (!l || l->xmlText().empty()) {
                continue;
            }
            RectF bbox = l->ldata()->bbox().translated(l->pos());
            shape.addHorizontalSpacing(l, bbox.left(), bbox.right());
        }
    }

    return shape;
}

bool ChordLayout::leaveSpaceForTie(const Articulation* item)
{
    if (!item->ownershipParent() || !item->ownershipParent()->isChord()) {
        return false;
    }

    Chord* chord = toChord(item->chordRest());
    bool up = item->ldata()->up;
    Note* note = up ? chord->upNote() : chord->downNote();
    Tie* tieFor = note->tieFor();
    Tie* tieBack = note->tieBack();

    if (!tieFor && !tieBack) {
        return false;
    }

    bool leaveSpace = (tieFor && tieFor->up() == up && tieFor->isOuterTieOfChord(Grip::START))
                      || (tieBack && tieBack->up() == up && tieBack->isOuterTieOfChord(Grip::END));

    return leaveSpace;
}

void ChordLayout::fillShape(const Chord* item, ChordRest::LayoutData* ldata)
{
    Shape shape(Shape::Type::Composite);

    Hook* hook = item->hook();
    if (hook) {
        LD_CONDITION(hook->ldata()->isSetShape());
    }

    Stem* stem = item->stem();
    if (stem) {
        LD_CONDITION(stem->ldata()->isSetShape());
    }

    StemSlash* stemSlash = item->stemSlash();
    if (stemSlash) {
        LD_CONDITION(stemSlash->ldata()->isSetShape());
    }

    TremoloSingleChord* tremolo = item->tremoloSingleChord();
    if (tremolo) {
        LD_CONDITION(tremolo->ldata()->isSetShape());
    }

    Arpeggio* arpeggio = item->arpeggio();
    if (arpeggio) {
        LD_CONDITION(arpeggio->ldata()->isSetShape());
    }

    Arpeggio* spanArpeggio = item->spanArpeggio();
    if (spanArpeggio) {
        LD_CONDITION(spanArpeggio->ldata()->isSetShape());
    }

    BeamSegment* beamlet = item->beamlet();

    if (hook && hook->addToSkyline()) {
        shape.add(hook->shape().translate(hook->pos()));
    }

    if (stem && stem->addToSkyline()) {
        shape.add(stem->shape().translate(stem->pos()));
        if (Parenthesis* p = stem->leftParen(); p && p->addToSkyline()) {
            shape.add(p->shape().translate(p->pos() + stem->pos()));
        }
        if (Parenthesis* p = stem->rightParen(); p && p->addToSkyline()) {
            shape.add(p->shape().translate(p->pos() + stem->pos()));
        }
    }

    if (stemSlash && stemSlash->addToSkyline()) {
        shape.add(stemSlash->shape().translate(stemSlash->pos()));
    }

    if (tremolo && tremolo->addToSkyline()) {
        shape.add(tremolo->shape().translate(tremolo->pos()));
    }

    if (arpeggio && arpeggio->addToSkyline()) {
        shape.add(arpeggio->shape().translate(arpeggio->pos()));
    }

    if (spanArpeggio && !arpeggio && spanArpeggio->vStaffIdx() != item->vStaffIdx() && spanArpeggio->addToSkyline()) {
        PointF spanArpPos = spanArpeggio->pos() - (item->pagePos() - spanArpeggio->chord()->pagePos());
        shape.add(spanArpeggio->shape().translate(spanArpPos));
    }

    for (Note* note : item->notes()) {
        shape.add(note->shape().translate(note->pos()));
    }

    if (item->tabDur() && item->tabDur()->addToSkyline()) {
        shape.add(item->tabDur()->shape().translate(item->tabDur()->pos()));
    }

    if (const ParenthesisGroupList* groups = item->parenthesisGroups()) {
        for (const ParenthesisGroup* group : *groups) {
            if (!group || group->empty()) {
                continue;
            }
            // Articulation group parentheses are added after system layout in addChordGroupParensToSkylineAndShape
            const bool hasNonLvArticulation = std::any_of(group->elements().begin(), group->elements().end(), [](const EngravingItem* el) {
                return el && el->isArticulationFamily() && !toArticulation(el)->isLaissezVib();
            });
            if (hasNonLvArticulation) {
                continue;
            }
            if (Parenthesis* leftParen = group->leftParen(); leftParen && leftParen->addToSkyline()) {
                shape.add(leftParen->shape().translate(leftParen->pos()));
            }
            if (Parenthesis* rightParen = group->rightParen(); rightParen && rightParen->addToSkyline()) {
                shape.add(rightParen->shape().translate(rightParen->pos()));
            }
        }
    }

    if (const Measure* measure = item->findMeasure(); measure && measure->parenthesisGroups()) {
        for (const ParenthesisGroup* group : *measure->parenthesisGroups()) {
            if (!isSingleChordMeasureNoteParenGroup(item, group)) {
                continue;
            }
            for (const Parenthesis* paren : { group->leftParen(), group->rightParen() }) {
                if (paren && paren->addToSkyline() && !paren->ldata()->isSkipDraw() && !paren->shape().empty()) {
                    shape.add(paren->shape().translated(paren->pos() - paren->ldata()->anchorOriginInMeasure));
                }
            }
        }
    }

    for (EngravingItem* e : item->el()) {
        if (e->addToSkyline()) {
            shape.add(e->shape().translate(e->pos()));
        }
    }

    shape.add(chordRestShape(item));      // add lyrics

    for (const LedgerLine* l : item->ledgerLines()) {
        shape.add(l->shape().translate(l->pos()));
    }

    for (const JianpuDurationLine* line : item->jianpuDurationLines()) {
        shape.add(line->shape().translate(line->pos()));
    }

    if (beamlet && stem) {
        double xPos = beamlet->line.p1().x() - stem->ldata()->pos().x();
        if (beamlet->isBefore && !item->up()) {
            xPos -= stem->width();
        } else if (!beamlet->isBefore && item->up()) {
            xPos += stem->width();
        }
        shape.add(beamlet->shape().translate(PointF(-xPos, 0.0)));
    }

    for (const Articulation* a : item->articulations()) {
        // Only add lv to shape
        if (a->isLaissezVib()) {
            shape.add(a->shape().translate(a->pos()));
        }
    }

    const Parenthesis* leftParen = item->leftParen();
    if (leftParen && leftParen->addToSkyline()) {
        shape.add(leftParen->ldata()->shape().translated(leftParen->pos()));
    }
    const Parenthesis* rightParen = item->rightParen();
    if (rightParen && rightParen->addToSkyline()) {
        shape.add(rightParen->ldata()->shape().translated(rightParen->pos()));
    }

    ldata->setShape(shape);
}

void ChordLayout::fillShape(const MeasureRepeat* item, MeasureRepeat::LayoutData* ldata, const LayoutConfiguration&)
{
    Shape shape(Shape::Type::Composite);

    shape.add(item->numberRect(), item);
    shape.add(item->symBbox(ldata->symId), item);

    ldata->setShape(shape);
}

void ChordLayout::addLineAttachPoints(Spanner* spanner)
{
    assert(spanner->anchor() == Spanner::Anchor::NOTE);

    const SpannerSegment* frontSeg = toSpannerSegment(spanner->frontSegment());
    const SpannerSegment* backSeg = toSpannerSegment(spanner->backSegment());
    Note* startNote = nullptr;
    Note* endNote = nullptr;

    EngravingItem* startElement = spanner->startElement();
    EngravingItem* endElement = spanner->endElement();
    if (startElement && startElement->isNote()) {
        startNote = toNote(startElement);
    }
    if (endElement && endElement->isNote()) {
        endNote = toNote(endElement);
    }
    if (!frontSeg || !backSeg || !startNote || !endNote) {
        return;
    }
    double startX = frontSeg->ldata()->pos().x();
    double endX = backSeg->pos2().x() + backSeg->ldata()->pos().x(); // because pos2 is relative to ipos
    // Here we don't pass y() because its value is unreliable during the first stages of layout.
    // The y() is irrelevant anyway for horizontal spacing.
    startNote->addStartLineAttachPoint(PointF(startX, 0.0), spanner);
    endNote->addEndLineAttachPoint(PointF(endX, 0.0), spanner);
}
