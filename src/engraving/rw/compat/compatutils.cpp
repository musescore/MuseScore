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

#include "compatutils.h"

#include "dom/articulation.h"
#include "dom/capo.h"
#include "dom/chord.h"
#include "dom/chordline.h"
#include "dom/dynamic.h"
#include "dom/excerpt.h"
#include "dom/expression.h"
#include "dom/factory.h"
#include "dom/harmony.h"
#include "dom/image.h"
#include "dom/instrchange.h"
#include "dom/key.h"
#include "dom/keylist.h"
#include "dom/laissezvib.h"
#include "dom/linkedobjects.h"
#include "dom/masterscore.h"
#include "dom/measure.h"
#include "dom/note.h"
#include "dom/noteline.h"
#include "dom/ornament.h"
#include "dom/part.h"
#include "dom/playtechannotation.h"
#include "dom/rest.h"
#include "dom/score.h"
#include "dom/staff.h"
#include "dom/staffstate.h"
#include "dom/stafftext.h"
#include "dom/stafftextbase.h"
#include "dom/stem.h"
#include "dom/symbol.h"
#include "dom/tempotext.h"
#include "dom/textline.h"

#include "editing/editchord.h"
#include "editing/editkeysig.h"
#include "editing/transaction/transaction.h"
#include "editing/transpose.h"

#include "iengravingfont.h"
#include "infrastructure/smufl.h"

#include "style/defaultstyle.h"
#include "style/styledef.h"
#include "style/textstyle.h"

#include "../xmlreader.h"

#include "types/string.h"

#include "log.h"

using namespace mu::engraving;
using namespace mu::engraving::compat;

const std::set<SymId> CompatUtils::ORNAMENT_IDS {
    SymId::ornamentTurn,
    SymId::ornamentTurnInverted,
    SymId::ornamentTurnSlash,
    SymId::ornamentTrill,
    SymId::brassMuteClosed,
    SymId::ornamentMordent,
    SymId::ornamentShortTrill,
    SymId::ornamentTremblement,
    SymId::ornamentPrallMordent,
    SymId::ornamentLinePrall,
    SymId::ornamentUpPrall,
    SymId::ornamentUpMordent,
    SymId::ornamentPrecompMordentUpperPrefix,
    SymId::ornamentDownMordent,
    SymId::ornamentPrallUp,
    SymId::ornamentPrallDown,
    SymId::ornamentPrecompSlide,
    SymId::ornamentShake3,
    SymId::ornamentShakeMuffat1,
    SymId::ornamentTremblementCouperin,
    SymId::ornamentPinceCouperin
};

const std::map<Sid, Sid> CompatUtils::ALIGN_VALS_TO_CONVERT {
    { Sid::defaultAlign, Sid::defaultPosition },
    { Sid::titleAlign, Sid::titlePosition },
    { Sid::subTitleAlign, Sid::subTitlePosition },
    { Sid::composerAlign, Sid::composerPosition },
    { Sid::lyricistAlign, Sid::lyricistPosition },
    { Sid::lyricsEvenAlign, Sid::lyricsEvenPosition },
    { Sid::lyricsOddAlign, Sid::lyricsOddPosition },
    { Sid::fingeringAlign, Sid::fingeringPosition },
    { Sid::lhGuitarFingeringAlign, Sid::lhGuitarFingeringPosition },
    { Sid::rhGuitarFingeringAlign, Sid::rhGuitarFingeringPosition },
    { Sid::hammerOnPullOffTappingAlign, Sid::hammerOnPullOffTappingPosition },
    { Sid::stringNumberAlign, Sid::stringNumberPosition },
    { Sid::staffTextAlign, Sid::staffTextPosition },
    { Sid::fretDiagramFingeringAlign, Sid::fretDiagramFingeringPosition },
    { Sid::fretDiagramFretNumberAlign, Sid::fretDiagramFretNumberPosition },
    { Sid::harpPedalDiagramAlign, Sid::harpPedalDiagramPosition },
    { Sid::harpPedalTextDiagramAlign, Sid::harpPedalTextDiagramPosition },
    { Sid::longInstrumentAlign, Sid::longInstrumentPosition },
    { Sid::shortInstrumentAlign, Sid::shortInstrumentPosition },
    { Sid::partInstrumentAlign, Sid::partInstrumentPosition },
    { Sid::dynamicsAlign, Sid::dynamicsPosition },
    { Sid::expressionAlign, Sid::expressionPosition },
    { Sid::tempoAlign, Sid::tempoPosition },
    { Sid::tempoChangeAlign, Sid::tempoChangePosition },
    { Sid::metronomeAlign, Sid::metronomePosition },
    { Sid::measureNumberAlign, Sid::measureNumberPosition },
    { Sid::mmRestRangeAlign, Sid::mmRestRangePosition },
    { Sid::translatorAlign, Sid::translatorPosition },
    { Sid::tupletAlign, Sid::tupletPosition },
    { Sid::systemTextAlign, Sid::systemTextPosition },
    { Sid::chordSymbolAAlign, Sid::chordSymPosition },
    { Sid::repeatLeftAlign, Sid::repeatLeftPosition },
    { Sid::repeatRightAlign, Sid::repeatRightPosition },
    { Sid::frameAlign, Sid::framePosition },
    { Sid::textLineTextAlign, Sid::textLinePosition },
    { Sid::noteLineAlign, Sid::noteLinePosition },
    { Sid::glissandoAlign, Sid::glissandoPosition },
    { Sid::ottavaTextAlignAbove, Sid::ottavaPosition },
    { Sid::voltaAlign, Sid::voltaPosition },
    { Sid::pedalTextAlign, Sid::pedalPosition },
    { Sid::letRingTextAlign, Sid::letRingPosition },
    { Sid::palmMuteTextAlign, Sid::palmMutePosition },
    { Sid::hairpinTextAlign, Sid::hairpinPosition },
    { Sid::bendAlign, Sid::bendPosition },
    { Sid::headerAlign, Sid::headerPosition },
    { Sid::footerAlign, Sid::footerPosition },
    { Sid::copyrightAlign, Sid::copyrightPosition },
    { Sid::pageNumberAlign, Sid::pageNumberPosition },
    { Sid::instrumentChangeAlign, Sid::instrumentChangePosition },
    { Sid::stickingAlign, Sid::stickingPosition },
    { Sid::user1Align, Sid::user1Position },
    { Sid::user2Align, Sid::user2Position },
    { Sid::user3Align, Sid::user3Position },
    { Sid::user4Align, Sid::user4Position },
    { Sid::user5Align, Sid::user5Position },
    { Sid::user6Align, Sid::user6Position },
    { Sid::user7Align, Sid::user7Position },
    { Sid::user8Align, Sid::user8Position },
    { Sid::user9Align, Sid::user9Position },
    { Sid::user10Align, Sid::user10Position },
    { Sid::user11Align, Sid::user11Position },
    { Sid::user12Align, Sid::user12Position },
};

void CompatUtils::doCompatibilityConversions(MasterScore* masterScore)
{
    TRACEFUNC;

    if (!masterScore) {
        return;
    }

    // TODO: collect all compatibility conversions here
    if (masterScore->mscVersion() < 400) {
        replaceStaffTextWithPlayTechniqueAnnotation(masterScore);
    }
    if (masterScore->mscVersion() < 410) {
        reconstructTypeOfCustomDynamics(masterScore);
        replaceOldWithNewExpressions(masterScore);
        replaceOldWithNewOrnaments(masterScore);
        resetRestVerticalOffset(masterScore);
        splitArticulations(masterScore);
        resetArticulationOffsets(masterScore);
        resetStemLengthsForTwoNoteTrems(masterScore);
        replaceStaffTextWithCapo(masterScore);
    }
    if (masterScore->mscVersion() < 420) {
        addMissingInitKeyForTransposingInstrument(masterScore);
        resetFramesExclusionFromParts(masterScore);
    }
    if (masterScore->mscVersion() < 440) {
        mapHeaderFooterStyles(masterScore);
    }

    if (masterScore->mscVersion() < 450) {
        convertTextLineToNoteAnchoredLine(masterScore);
        convertLaissezVibArticToTie(masterScore);
    }

    if (masterScore->mscVersion() < 500) {
        removeMMRestElements(masterScore);
        createUninitExcerptsForParts(masterScore);
    }
}

void CompatUtils::replaceStaffTextWithPlayTechniqueAnnotation(MasterScore* score)
{
    TRACEFUNC;

    //! NOTE: Before MU4, they were available in the Staff Text Properties dialog (Change Channel page)
    static const std::unordered_map<muse::String, PlayingTechniqueType> textToPlayTechniqueType {
        { u"natural", PlayingTechniqueType::Natural },
        { u"normal", PlayingTechniqueType::Natural },

        { u"open", PlayingTechniqueType::Open },
        { u"mute", PlayingTechniqueType::Mute },

        { u"distortion", PlayingTechniqueType::Distortion },
        { u"overdriven", PlayingTechniqueType::Overdrive },
        { u"harmonics", PlayingTechniqueType::Harmonics },
        { u"jazz", PlayingTechniqueType::JazzTone },

        { u"arco", PlayingTechniqueType::Natural },
        { u"pizzicato", PlayingTechniqueType::Pizzicato },
        { u"tremolo", PlayingTechniqueType::Tremolo },
    };

    std::map<StaffTextBase*, PlayingTechniqueType> oldPlayTechniquesAndNewTypes;

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment* segment = measure->first(); segment; segment = segment->next()) {
            std::vector<EngravingItem*> annotations = segment->annotations();

            for (EngravingItem* annotation : annotations) {
                if (!annotation || !annotation->isStaffTextBase()) {
                    continue;
                }

                StaffTextBase* text = toStaffTextBase(annotation);
                PlayingTechniqueType type
                    = muse::value(textToPlayTechniqueType, text->plainText().toLower(), PlayingTechniqueType::Undefined);

                if (type == PlayingTechniqueType::Undefined) {
                    muse::String channelName = text->channelName(0).toLower();

                    if (!channelName.isEmpty()) {
                        type = muse::value(textToPlayTechniqueType, channelName, PlayingTechniqueType::Undefined);
                    }
                }

                if (type == PlayingTechniqueType::Undefined) {
                    continue;
                }

                oldPlayTechniquesAndNewTypes.emplace(text, type);
                LinkedObjects* links = text->links();
                if (!links || links->empty()) {
                    continue;
                }
                for (EngravingObject* linked : *links) {
                    if (linked != text) {
                        oldPlayTechniquesAndNewTypes.emplace(toStaffTextBase(linked), type);
                    }
                }
            }
        }
    }

    for (auto& pair : oldPlayTechniquesAndNewTypes) {
        StaffTextBase* oldPlayTech = pair.first;
        PlayingTechniqueType type = pair.second;
        Segment* parentSegment = oldPlayTech->segment();

        PlayTechAnnotation* newPlayTech = Factory::createPlayTechAnnotation(parentSegment, type, oldPlayTech->textStyleType());
        newPlayTech->setXmlText(oldPlayTech->xmlText());
        newPlayTech->setTrack(oldPlayTech->track());

        LinkedObjects* links = oldPlayTech->links();
        newPlayTech->setLinks(links);
        if (links) {
            links->push_back(newPlayTech);
        }
        parentSegment->add(newPlayTech);
        parentSegment->removeAnnotation(oldPlayTech);

        delete oldPlayTech;
    }
}

void CompatUtils::assignInitialPartToExcerpts(const std::vector<Excerpt*>& excerpts)
{
    TRACEFUNC;

    std::set<ID> assignedPartIdSet;

    auto assignInitialPartId = [&assignedPartIdSet](Excerpt* excerpt, const ID& initialPartId) {
        excerpt->setInitialPartId(initialPartId);
        assignedPartIdSet.insert(initialPartId);
    };

    for (Excerpt* excerpt : excerpts) {
        for (const Part* part : excerpt->excerptScore()->parts()) {
            if (excerpt->name() == part->partName()) {
                assignInitialPartId(excerpt, part->id());
                break;
            }
        }
    }

    for (Excerpt* excerpt : excerpts) {
        if (excerpt->initialPartId().isValid()) {
            continue;
        }

        for (Part* part : excerpt->excerptScore()->parts()) {
            if (muse::contains(assignedPartIdSet, part->id())) {
                continue;
            }

            if (excerpt->name().contains(part->partName())) {
                assignInitialPartId(excerpt, part->id());
                break;
            }
        }
    }
}

void CompatUtils::replaceOldWithNewOrnaments(MasterScore* score)
{
    std::set<Articulation*> oldOrnaments;     // ornaments used to be articulations

    for (Measure* meas = score->firstMeasure(); meas; meas = meas->nextMeasure()) {
        for (Segment& seg : meas->segments()) {
            if (!seg.isChordRestType()) {
                continue;
            }
            for (EngravingItem* item : seg.elist()) {
                if (!item || !item->isChord()) {
                    continue;
                }
                for (Articulation* articulation : toChord(item)->articulations()) {
                    if (articulation->isOrnament()) {
                        continue;
                    }
                    if (ORNAMENT_IDS.find(articulation->symId()) != ORNAMENT_IDS.end()) {
                        oldOrnaments.insert(articulation);
                        LinkedObjects* links = articulation->links();
                        if (!links || links->empty()) {
                            continue;
                        }
                        for (EngravingObject* linked : *links) {
                            if (linked != articulation) {
                                oldOrnaments.insert(toArticulation(linked));
                            }
                        }
                    }
                }
            }
        }
    }

    for (Articulation* oldOrnament : oldOrnaments) {
        Chord* parentChord = toChord(oldOrnament->chordRest());

        Ornament* newOrnament = Factory::createOrnament(parentChord);
        newOrnament->setTrack(oldOrnament->track());
        newOrnament->setSymId(oldOrnament->symId());
        newOrnament->setPos(oldOrnament->pos());
        newOrnament->setOrnamentStyle(oldOrnament->ornamentStyle());
        newOrnament->setDirection(oldOrnament->direction());
        newOrnament->setAutoplace(oldOrnament->autoplace());
        newOrnament->setPlayArticulation(oldOrnament->playArticulation());

        LinkedObjects* links = oldOrnament->links();
        newOrnament->setLinks(links);
        if (links) {
            links->push_back(newOrnament);
        }
        parentChord->add(newOrnament);
        parentChord->remove(oldOrnament);
        delete oldOrnament;
    }
}

void CompatUtils::replaceOldWithNewExpressions(MasterScore* score)
{
    std::set<StaffText*> oldExpressions; // Expressions used to be staff text

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment& seg : measure->segments()) {
            for (EngravingItem* item : seg.annotations()) {
                if (item && item->isStaffText() && toStaffText(item)->textStyleType() == TextStyleType::EXPRESSION) {
                    oldExpressions.insert(toStaffText(item));
                    LinkedObjects* links = item->links();
                    if (!links || links->empty()) {
                        continue;
                    }
                    for (EngravingObject* linkedItem : *links) {
                        if (linkedItem != item) {
                            oldExpressions.insert(toStaffText(linkedItem));
                        }
                    }
                }
            }
        }
    }

    for (StaffText* oldExpression : oldExpressions) {
        Segment* parentSegment = oldExpression->segment();

        Expression* newExpression = Factory::createExpression(parentSegment);
        newExpression->setTrack(oldExpression->track());
        newExpression->setXmlText(oldExpression->xmlText());
        newExpression->mapPropertiesFromOldExpressions(oldExpression);

        LinkedObjects* links = oldExpression->links();
        newExpression->setLinks(links);
        if (links) {
            links->push_back(newExpression);
        }

        parentSegment->add(newExpression);
        parentSegment->removeAnnotation(oldExpression);
        delete oldExpression;
    }
}

void CompatUtils::reconstructTypeOfCustomDynamics(MasterScore* score)
{
    // Before version 4.1, Dynamics containing custom text were saved as type "other"
    // We check the string to see if we can reconstruct their true type.
    std::set<Dynamic*> otherTypeDynamic;

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment& seg : measure->segments()) {
            for (EngravingItem* item : seg.annotations()) {
                if (item && item->isDynamic() && toDynamic(item)->dynamicType() == DynamicType::OTHER) {
                    otherTypeDynamic.insert(toDynamic(item));
                    LinkedObjects* links = item->links();
                    if (!links || links->empty()) {
                        continue;
                    }
                    for (EngravingObject* linkedItem : *links) {
                        if (linkedItem != item) {
                            otherTypeDynamic.insert(toDynamic(linkedItem));
                        }
                    }
                }
            }
        }
    }

    for (Dynamic* dynamic : otherTypeDynamic) {
        DynamicType dynType = reconstructDynamicTypeFromString(dynamic);
        dynamic->setDynamicType(dynType);
    }
}

void CompatUtils::splitArticulations(MasterScore* masterScore)
{
    std::set<Articulation*> toRemove;
    for (Measure* meas = masterScore->firstMeasure(); meas; meas = meas->nextMeasure()) {
        for (Segment& seg : meas->segments()) {
            if (!seg.isChordRestType()) {
                continue;
            }
            for (EngravingItem* item : seg.elist()) {
                if (!item || !item->isChord()) {
                    continue;
                }
                Chord* chord = toChord(item);
                for (Articulation* a : chord->articulations()) {
                    if (a->isLinked()) {
                        continue; // only worry about main artics, links will be done later
                    }
                    std::set<SymId> ids = mu::engraving::splitArticulations({ a->symId() });
                    if (ids.size() <= 1) {
                        continue;
                    }
                    toRemove.insert(a);
                }
            }
        }
    }
    // separate into individual articulations
    for (Articulation* combinedArtic : toRemove) {
        auto components = mu::engraving::splitArticulations({ combinedArtic->symId() });
        Chord* parentChord = toChord(combinedArtic->chordRest());
        for (SymId id : components) {
            Articulation* newArtic = Factory::createArticulation(parentChord);
            newArtic->setSymId(id);
            if (parentChord->hasArticulation(newArtic)) {
                delete newArtic;
                continue;
            }
            newArtic->setTrack(combinedArtic->track());
            newArtic->setPos(combinedArtic->pos());
            newArtic->setDirection(combinedArtic->direction());
            newArtic->setAnchor(combinedArtic->anchor());
            newArtic->setColor(combinedArtic->color());
            newArtic->setPlayArticulation(combinedArtic->playArticulation());
            newArtic->setVisible(combinedArtic->visible());
            newArtic->setOrnamentStyle(combinedArtic->ornamentStyle());
            LinkedObjects* links = new LinkedObjects();
            links->push_back(newArtic);
            newArtic->setLinks(links);
            parentChord->add(newArtic);

            // newArtic is the main articulation
            LinkedObjects* oldLinks = combinedArtic->links();
            if (!oldLinks || oldLinks->empty()) {
                continue;
            }
            for (EngravingObject* linkedItem : *oldLinks) {
                IF_ASSERT_FAILED(linkedItem && linkedItem->isArticulation()) {
                    continue;
                }
                if (linkedItem == combinedArtic) {
                    continue;
                }
                Articulation* oldArtic = toArticulation(linkedItem);
                Chord* oldParent = toChord(oldArtic->chordRest());
                oldParent->add(newArtic->linkedClone());
            }
        }
    }
    // finally, remove the combined articulations
    for (Articulation* combinedArtic : toRemove) {
        LinkedObjects* links = combinedArtic->links();
        if (!links || links->empty()) {
            Chord* parentChord = toChord(combinedArtic->chordRest());
            parentChord->remove(combinedArtic);
            delete combinedArtic;
            continue;
        }
        std::set<Articulation*> removeLinks;
        for (auto linked : *links) {
            IF_ASSERT_FAILED(linked && linked->isArticulation()) {
                continue;
            }
            removeLinks.insert(toArticulation(linked));
        }
        for (Articulation* linkedArtic : removeLinks) {
            if (linkedArtic != combinedArtic) {
                Chord* linkedParent = toChord(linkedArtic->chordRest());
                linkedParent->remove(linkedArtic);
                delete linkedArtic;
            }
        }
        Chord* parentChord = toChord(combinedArtic->chordRest());
        parentChord->remove(combinedArtic);
        delete combinedArtic;
    }
}

DynamicType CompatUtils::reconstructDynamicTypeFromString(Dynamic* dynamic)
{
    static std::vector<Dyn> sortedDynList; // copy of dynList sorted by string length

    if (sortedDynList.empty()) {
        sortedDynList = Dynamic::dynamicList();
        std::sort(sortedDynList.begin(), sortedDynList.end(), [](const Dyn& a, const Dyn& b) {
            String stringA = String::fromUtf8(a.text);
            String stringB = String::fromUtf8(b.text);
            return stringA.size() > stringB.size();
        });
    }

    for (Dyn dyn : sortedDynList) {
        String dynText = String::fromUtf8(dyn.text);
        if (dynText.size() == 0) {
            return DynamicType::OTHER;
        }
        if (dynamic->xmlText().contains(dynText)) {
            return dyn.type;
        }
    }
    return DynamicType::OTHER;
}

ArticulationAnchor CompatUtils::translateToNewArticulationAnchor(int anchor)
{
    switch (anchor) {
    case 0: // ArticulationAnchor::TOP_STAFF
    case 3: // ArticulationAnchor::TOP_CHORD
        return ArticulationAnchor::TOP;
        break;
    case 1: // ArticulationAnchor::BOTTOM_STAFF
    case 4: // ArticulationAnchor::BOTTOM_CHORD
        return ArticulationAnchor::BOTTOM;
        break;
    case 2: // ArticulationAnchor::CHORD
    default:
        return ArticulationAnchor::AUTO;
        break;
    }
}

double CompatUtils::convertChordExtModUnits(double val)
{
    // Pre 4.6 this value was in 1/5 of a spatium
    // After 4.6 this is in % of root cap height
    // The best we can do for conversion of old files is to assume a default spatium of 1.75mm and a default font size of 10pt
    // The height value is calculated from Edwin at 10pt using FontMetrics::capHeight
    const double DEFAULT_SPATIUM = StyleDef::styleValues[static_cast<size_t>(Sid::spatium)].defaultValue.toDouble();
    const double DEFAULT_FONT_CAP_HEIGHT = 121; // Edwin at 10pt

    return ((val / 5) * DEFAULT_SPATIUM) / DEFAULT_FONT_CAP_HEIGHT;
}

void CompatUtils::resetRestVerticalOffset(MasterScore* masterScore)
{
    for (Score* score : masterScore->scoreList()) {
        for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
            for (Segment& segment : measure->segments()) {
                if (!segment.isChordRestType()) {
                    continue;
                }
                for (EngravingItem* item : segment.elist()) {
                    if (!item || !item->isRest()) {
                        continue;
                    }
                    Rest* rest = toRest(item);
                    if (rest->offset().y() != 0) {
                        PointF newOffset = PointF(rest->offset().x(), 0.0);
                        rest->setProperty(Pid::OFFSET, newOffset);
                    }
                }
            }
        }
    }
}

void CompatUtils::resetArticulationOffsets(MasterScore* masterScore)
{
    for (Score* score : masterScore->scoreList()) {
        for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
            for (Segment& segment : measure->segments()) {
                if (!segment.isChordRestType()) {
                    continue;
                }
                for (EngravingItem* item : segment.elist()) {
                    if (!item || !item->isChord()) {
                        continue;
                    }
                    Chord* chord = toChord(item);
                    for (Articulation* artic : chord->articulations()) {
                        if (!artic) {
                            continue;
                        }
                        artic->setProperty(Pid::OFFSET, PointF());
                    }
                }
            }
        }
    }
}

void CompatUtils::resetStemLengthsForTwoNoteTrems(MasterScore* masterScore)
{
    for (Score* score : masterScore->scoreList()) {
        for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
            for (Segment& segment : measure->segments()) {
                if (!segment.isChordRestType()) {
                    continue;
                }
                for (EngravingItem* item : segment.elist()) {
                    if (!item || !item->isChord()) {
                        continue;
                    }
                    Chord* chord = toChord(item);
                    TremoloTwoChord* trem = chord->tremoloTwoChord();
                    Stem* stem = chord->stem();
                    if (stem && trem) {
                        if (!stem->userLength().isZero()) {
                            stem->setUserLength(0_sp);
                        }
                    }
                }
            }
        }
    }
}

void CompatUtils::replaceStaffTextWithCapo(MasterScore* score)
{
    TRACEFUNC;

    std::set<StaffTextBase*> oldCapoSet;

    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment* segment = measure->first(); segment; segment = segment->next()) {
            for (EngravingItem* annotation : segment->annotations()) {
                if (!annotation || !annotation->isStaffTextBase()) {
                    continue;
                }

                StaffTextBase* text = toStaffTextBase(annotation);

                if (text->capo() > 0) {
                    oldCapoSet.insert(text);
                } else {
                    continue;
                }

                LinkedObjects* links = text->links();
                if (!links || links->empty()) {
                    continue;
                }

                for (EngravingObject* linked : *links) {
                    if (linked != text && linked && linked->isStaffTextBase()) {
                        oldCapoSet.insert(toStaffTextBase(linked));
                    }
                }
            }
        }
    }

    for (StaffTextBase* oldCapo : oldCapoSet) {
        Segment* parentSegment = oldCapo->segment();
        Capo* newCapo = Factory::createCapo(parentSegment);

        int capoFretPosition = oldCapo->capo() - 1;

        CapoParams params;
        params.active = capoFretPosition > 0;
        params.fretPosition = capoFretPosition;

        newCapo->setTrack(oldCapo->track());
        newCapo->setParams(params);
        newCapo->setProperty(Pid::PLACEMENT, oldCapo->placement());

        LinkedObjects* links = oldCapo->links();
        newCapo->setLinks(links);
        if (links) {
            links->push_back(newCapo);
        }

        parentSegment->add(newCapo);
        parentSegment->removeAnnotation(oldCapo);

        delete oldCapo;
    }
}

void CompatUtils::addMissingInitKeyForTransposingInstrument(MasterScore* score)
{
    TRACEFUNC;

    for (Part* part : score->parts()) {
        Instrument* instrument = part->instrument();
        Interval v = instrument->transpose();
        if (v.chromatic % 12) {
            for (Staff* staff : part->staves()) {
                const KeyList& keys = staff->keyList();
                if (keys.find(0) == keys.end()) {
                    KeySigEvent kse;
                    Key key = Key::C;
                    Key cKey = key;
                    if (!score->style().styleB(Sid::concertPitch)) {
                        cKey = Transpose::transposeKey(key, v);
                    }
                    kse.setConcertKey(cKey);
                    kse.setKey(key);
                    EditKeySig::undoChangeKeySig(score->transactionManager()->currentOrDummyTransaction(), score, staff,
                                                 Fraction(0, 1), kse);
                }
            }
        }
    }
}

void CompatUtils::resetFramesExclusionFromParts(MasterScore* masterScore)
{
    for (Score* score : masterScore->scoreList()) {
        for (MeasureBase* measureBase = score->first(); measureBase; measureBase = measureBase->next()) {
            if (!measureBase->isMeasure()) {
                measureBase->setExcludeFromOtherParts(false);
            }
        }
    }
}

void CompatUtils::mapHeaderFooterStyles(MasterScore* score)
{
    // Copyright and page numbers used header/footer styling before 4.4 - after 4.4 these have their own styles. To ensure nothing
    // changes visually when loading a pre-4.4 score for the first time, we must search the header/footer strings for copyright/page
    // number macros and set the "defaults" for copyright/page number styles based on where the macros were inserted...
    const auto doMap = [score](const TextStyleType type, const std::vector<Sid>& headerFooterStringSids) {
        const TextStyle* headerFooterTextStyle = textStyle(type);
        const TextStyle* copyrightTextStyle = textStyle(TextStyleType::COPYRIGHT);
        const TextStyle* pageNumberTextStyle = textStyle(TextStyleType::PAGE_NUMBER);

        //! NOTE: Keep in sync with Page::replaceTextMacros
        const std::wregex copyrightSearch(LR"(\$[cC])");
        const std::wregex pageNumberSearch(LR"(\$[pPnN])");

        bool haveMappedCopyright = false;
        bool haveMappedPageNumber = false;
        for (const Sid sid : headerFooterStringSids) {
            const String s = score->style().styleSt(sid);
            if (!haveMappedCopyright && s.contains(copyrightSearch)) {
                for (size_t i = 0; i < TEXT_STYLE_SIZE; ++i) {
                    const Sid headerFooterSid = headerFooterTextStyle->at(i).sid;
                    const PropertyValue pv = score->style().styleV(headerFooterSid);
                    const Sid copyrightSid = copyrightTextStyle->at(i).sid;
                    score->style().set(copyrightSid, pv);
                }
                haveMappedCopyright = true;
            }
            if (!haveMappedPageNumber && s.contains(pageNumberSearch)) {
                for (size_t i = 0; i < TEXT_STYLE_SIZE; ++i) {
                    const Sid headerFooterSid = headerFooterTextStyle->at(i).sid;
                    const Sid pageNumberSid = pageNumberTextStyle->at(i).sid;
                    const PropertyValue pv = score->style().styleV(headerFooterSid);
                    score->style().set(pageNumberSid, pv);
                }
                haveMappedPageNumber = true;
            }
        }
    };

    doMap(TextStyleType::HEADER, { Sid::oddHeaderL,  Sid::oddHeaderC,  Sid::oddHeaderR,
                                   Sid::evenHeaderL, Sid::evenHeaderC, Sid::evenHeaderR });
    doMap(TextStyleType::FOOTER, { Sid::oddFooterL,  Sid::oddFooterC,  Sid::oddFooterR,
                                   Sid::evenFooterL, Sid::evenFooterC, Sid::evenFooterR });
}

NoteLine* CompatUtils::createNoteLineFromTextLine(TextLine* textLine)
{
    IF_ASSERT_FAILED((textLine->startElement() && textLine->startElement()->isNote())
                     && (textLine->endElement() && textLine->endElement()->isNote())) {
        LOGW("Skipping textline with non note endpoints");
        return nullptr;
    }
    Note* startNote = toNote(textLine->startElement());
    Note* endNote = toNote(textLine->endElement());

    NoteLine* noteLine = Factory::createNoteLine(startNote);
    noteLine->setStartElement(startNote);
    noteLine->setTrack(textLine->track());
    noteLine->setTick(textLine->tick());
    noteLine->setEndElement(endNote);
    noteLine->setTick2(textLine->tick2());
    noteLine->setVisible(textLine->visible());

    // Preserve old layout style
    noteLine->setLineEndPlacement(NoteLineEndPlacement::LEFT_EDGE);

    for (Pid pid : textLine->textLineBasePropertyIds()) {
        noteLine->setProperty(pid, textLine->getProperty(pid));
    }

    for (const SpannerSegment* oldSeg : textLine->spannerSegments()) {
        LineSegment* newSeg = noteLine->createLineSegment();
        newSeg->setOffset(oldSeg->offset());
        newSeg->setUserOff2(oldSeg->userOff2());

        noteLine->add(newSeg);
    }

    LinkedObjects* links = textLine->links();
    noteLine->setLinks(links);
    if (links) {
        links->push_back(noteLine);
    }

    return noteLine;
}

void CompatUtils::convertTextLineToNoteAnchoredLine(MasterScore* masterScore)
{
    std::set<TextLine*> oldLines; // NoteLines used to be TextLines

    for (Measure* measure = masterScore->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment& segment : measure->segments()) {
            if (!segment.isChordRestType()) {
                continue;
            }
            for (track_idx_t track = 0; track <= masterScore->ntracks(); track++) {
                EngravingItem* el = segment.element(track);
                if (!el || !el->isChord()) {
                    continue;
                }
                Chord* chord = toChord(el);
                for (Note* note : chord->notes()) {
                    for (Spanner* spanner : note->spannerFor()) {
                        if (!spanner->isTextLine()) {
                            continue;
                        }

                        oldLines.insert(toTextLine(spanner));

                        LinkedObjects* links = spanner->links();
                        if (!links || links->empty()) {
                            continue;
                        }

                        for (EngravingObject* linked : *links) {
                            if (linked != spanner && linked && linked->isTextLine()) {
                                oldLines.insert(toTextLine(linked));
                            }
                        }
                    }
                }
            }
        }
    }

    for (TextLine* oldLine : oldLines) {
        NoteLine* newLine = createNoteLineFromTextLine(oldLine);
        if (!newLine) {
            oldLine->ownershipParentItem()->remove(oldLine);
            delete oldLine;
            continue;
        }
        EngravingItem* parent = newLine->ownershipParentItem();

        parent->remove(oldLine);
        parent->add(newLine);

        delete oldLine;
    }
}

void CompatUtils::convertLaissezVibArticToTie(MasterScore* masterScore)
{
    std::set<Articulation*> oldArtics; // NoteLines used to be TextLines

    for (Measure* meas = masterScore->firstMeasure(); meas; meas = meas->nextMeasure()) {
        for (Segment& seg : meas->segments()) {
            if (!seg.isChordRestType()) {
                continue;
            }
            for (EngravingItem* item : seg.elist()) {
                if (!item || !item->isChord()) {
                    continue;
                }
                Chord* chord = toChord(item);
                for (Articulation* a : chord->articulations()) {
                    if (!a->isLaissezVib()) {
                        continue;
                    }
                    oldArtics.insert(a);

                    LinkedObjects* links = a->links();
                    if (!links || links->empty()) {
                        continue;
                    }

                    for (EngravingObject* linked : *links) {
                        if (linked != a && linked && linked->isLaissezVib()) {
                            oldArtics.insert(toArticulation(linked));
                        }
                    }
                }
            }
        }
    }

    for (Articulation* oldArtic : oldArtics) {
        Chord* parentChord = toChord(oldArtic->chordRest());
        Note* parentNote = oldArtic->up() ? parentChord->upNote() : parentChord->downNote();

        parentChord->remove(oldArtic);

        LaissezVib* lv = Factory::createLaissezVib(parentNote);
        parentNote->add(lv);

        delete oldArtic;
    }
}

void CompatUtils::setHarmonyRootTpcFromFunction(HarmonyInfo* info, const Harmony* h, const muse::String& s)
{
    Key key = Key::INVALID;
    const Staff* st = h->staff();
    key = st ? st->key(h->tick()) : Key::INVALID;
    info->setRootTpc(function2Tpc(s, key));
}

Sid CompatUtils::positionStyleFromAlign(Sid align)
{
    return muse::value(ALIGN_VALS_TO_CONVERT, align, Sid::NOSTYLE);
}

void CompatUtils::setPositionStylesFromAlign(MStyle* style, std::vector<Sid> ignoreSids)
{
    // Make sure new position styles are initially the same as align values
    for (const StyleDef::StyleValue& st : StyleDef::styleValues) {
        if (muse::contains(ignoreSids, st.sid)) {
            continue;
        }
        Sid positionSid = CompatUtils::positionStyleFromAlign(st.sid);
        if (positionSid == Sid::NOSTYLE) {
            continue;
        }
        AlignH val = style->value(st.sid).value<Align>().horizontal;
        style->set(positionSid, val);
    }
}

void CompatUtils::setTextLineTextPositionFromAlign(TextLineBase* tl)
{
    tl->setBeginTextPosition(tl->beginTextAlign().horizontal);
    if (tl->beginTextPosition() != tl->propertyDefault(Pid::BEGIN_TEXT_POSITION).value<AlignH>()) {
        tl->setPropertyFlags(Pid::BEGIN_TEXT_POSITION, PropertyFlags::UNSTYLED);
    }
    tl->setContinueTextPosition(tl->continueTextAlign().horizontal);
    if (tl->continueTextPosition() != tl->propertyDefault(Pid::CONTINUE_TEXT_POSITION).value<AlignH>()) {
        tl->setPropertyFlags(Pid::CONTINUE_TEXT_POSITION, PropertyFlags::UNSTYLED);
    }
    tl->setEndTextPosition(tl->endTextAlign().horizontal);
    if (tl->endTextPosition() != tl->propertyDefault(Pid::END_TEXT_POSITION).value<AlignH>()) {
        tl->setPropertyFlags(Pid::END_TEXT_POSITION, PropertyFlags::UNSTYLED);
    }
}

void CompatUtils::resetHookHeightSign(TextLineBase* tl)
{
    if (!tl->placeBelow()) {
        return;
    }

    if (!tl->isStyled(Pid::BEGIN_HOOK_HEIGHT)) {
        Spatium beginHookHeight = tl->getProperty(Pid::BEGIN_HOOK_HEIGHT).value<Spatium>();
        tl->setProperty(Pid::BEGIN_HOOK_HEIGHT, -beginHookHeight);
    }
    if (!tl->isStyled(Pid::END_HOOK_HEIGHT)) {
        Spatium endHookHeight = tl->getProperty(Pid::END_HOOK_HEIGHT).value<Spatium>();
        tl->setProperty(Pid::END_HOOK_HEIGHT, -endHookHeight);
    }
}

void CompatUtils::setMusicSymbolSize470(MStyle& style)
{
    // Music symbols have their own point size in 4.7
    // Initialize this to the text type's default font size
    for (TextStyleType textStyleType : allTextStyles()) {
        if (textStyleType == TextStyleType::REPEAT_LEFT || textStyleType == TextStyleType::REPEAT_RIGHT) {
            continue;
        }

        const TextStyle* ts = textStyle(textStyleType);
        Sid musicSymbolSizeSid = Sid::NOSTYLE;
        Sid fontSizeSid = Sid::NOSTYLE;

        for (size_t i = 0; i < TEXT_STYLE_SIZE; ++i) {
            if (ts->at(i).pid == Pid::MUSIC_SYMBOL_SIZE) {
                musicSymbolSizeSid = ts->at(i).sid;
            }

            if (ts->at(i).pid == Pid::FONT_SIZE) {
                fontSizeSid = ts->at(i).sid;
            }
        }

        if (musicSymbolSizeSid == Sid::NOSTYLE || fontSizeSid == Sid::NOSTYLE) {
            continue;
        }

        double size = style.value(fontSizeSid).toDouble();
        if (textStyleType == TextStyleType::TEMPO) {
            size *= TempoText::DEFAULT_SYM_SIZE_RATIO;
        }

        style.set(musicSymbolSizeSid, size);
    }
}

void CompatUtils::setOversizedNoteheads500(MStyle& style)
{
    // Before 4.8, fonts with oversized noteheads always used them
    const IEngravingFontPtr font = engravingFonts()->fontByName(style.styleSt(Sid::musicalSymbolFont).toStdString());
    if (font && font->hasOversizedNoteheadsSupport()) {
        style.set(Sid::oversizedNoteheads, true);
    }
}

void CompatUtils::doMigrateNoteParens(EngravingItem* item)
{
    if (!item->isNote()) {
        return;
    }
    Note* note = toNote(item);
    if (!note->leftParen() && !note->rightParen()) {
        return;
    }

    if (note->leftParen()) {
        note->remove(note->leftParen());
    }

    if (note->rightParen()) {
        note->remove(note->rightParen());
    }

    Chord* chord = note->chord();

    EditChord::addChordParentheses(chord, { note });
}

static constexpr double PRE_470_DPI = 360;

Spatium CompatUtils::convertPre470FrameRadius(double frameRadius)
{
    // The frame radius used to be expressed in raster units and divided by 2 at drawing. Since 4.7 it is expressed in spatium.
    return Spatium(frameRadius * (DPI / PRE_470_DPI) / DefaultStyle::baseStyle().value(Sid::spatium).toDouble()) / 2;
}

void CompatUtils::convertPre470ImageSize(Image* image)
{
    if (image->size().isNull() && image->score()->mscVersion() < 470) {
        image->init();
        image->setSize(image->size() * (DPI / PRE_470_DPI));
    }
}

PointF CompatUtils::getAdjustedOffset(EngravingItem* item, PointF offset)
{
    PointF defaultOffset = item->defaultPos();
    return offset - defaultOffset;
}

void CompatUtils::migrateOffset500(EngravingItem* item, PropertyValue& offset)
{
    if (!item->isTextBase() && !item->isSpanner() && !item->isSpannerSegment()) {
        return;
    }

    // We need additional context for items with voice assignment properties
    // Migrate in EngravingCompat after layout
    if (item->hasVoiceAssignmentProperties()) {
        return;
    }

    offset = getAdjustedOffset(item, offset.value<PointF>());
}

void CompatUtils::migrateOffsetPre302(EngravingItem* item, int mscVersion)
{
    if (mscVersion > 301 || item->offset().isNull()) {
        return;
    }

    PropertyValue offset = item->getProperty(Pid::OFFSET);
    CompatUtils::migrateOffset500(item, offset);
    item->setProperty(Pid::OFFSET, offset);
}

static void reregisterInstrumentChanges(Score* score)
{
    /* When reading the <5.0 InstrumentChange MMRest copy, it has overwritten the Part's InstrumentList
     * entry for this segment's tick. Deleting the copies unregistered their Instruments from the
     * InstrumentList. So we need to restore the InstrumentList entries with the originals. */
    for (MeasureBase* mb = score->first(); mb; mb = mb->next()) {
        if (!mb->isMeasure()) {
            continue;
        }
        for (Segment& seg : toMeasure(mb)->segments()) {
            for (EngravingItem* annotation : seg.annotations()) {
                Instrument* instr = nullptr;
                if (annotation->isInstrumentChange()) {
                    instr = toInstrumentChange(annotation)->instrument();
                } else if (annotation->isStaffState() && toStaffState(annotation)->staffStateType() == StaffStateType::INSTRUMENT) {
                    instr = toStaffState(annotation)->instrument();
                }
                if (instr) {
                    annotation->part()->setInstrument(instr, seg.tick());
                }
            }
        }
    }
}

void CompatUtils::removeMMRestElements(MasterScore* masterScore)
{
    // <5.0 MMRests had copies of underlying elements. We now move the element when toggling the rests.
    // Remove redundant copies which are written to the file

    for (Score* score : masterScore->scoreList()) {
        bool removedInstrumentChange = false;

        for (MeasureBase* mb = score->first(); mb; mb = mb->next()) {
            if (!mb->isMeasure()) {
                continue;
            }
            Measure* m = toMeasure(mb);
            Measure* mmrest = m->mmRest();

            if (!mmrest) {
                continue;
            }

            // Remove jumps/markers/layout breaks
            std::vector<EngravingItem*> measureEls = mmrest->el();
            for (EngravingItem* el : measureEls) {
                el->unlink();
                score->removeElement(el);
                delete el;
            }

            // Remove annotations
            for (Segment& seg : mmrest->segments()) {
                std::vector<EngravingItem*> annotations = seg.annotations();
                for (EngravingItem* annotation : annotations) {
                    removedInstrumentChange |= annotation->isInstrumentChange()
                                               || (annotation->isStaffState()
                                                   && toStaffState(annotation)->staffStateType() == StaffStateType::INSTRUMENT);
                    annotation->unlink();
                    score->removeElement(annotation);
                    delete annotation;
                }
                if (seg.isChordRestType()) {
                    continue;
                }
                // Remove time sigs, key sigs, clefs, ambitus, breaths, barlines
                for (staff_idx_t staffIdx = 0; staffIdx < score->nstaves(); ++staffIdx) {
                    EngravingItem* el = seg.element(staff2track(staffIdx));
                    if (!el) {
                        continue;
                    }
                    el->unlink();
                    score->removeElement(el);
                    delete el;
                }
            }
        }
        if (removedInstrumentChange) {
            reregisterInstrumentChanges(score);
        }
    }
}

void CompatUtils::useOversizedNoteheadSymbol(Symbol* symbol)
{
    // Symbols without a font of their own follow the score's font and setting
    const IEngravingFontPtr font = symbol->scoreFont();
    if (!font || !font->hasOversizedNoteheadsSupport()) {
        return;
    }

    for (const auto& [regular, oversized] : Smufl::OVERSIZED_NOTEHEADS) {
        if (symbol->sym() == regular) {
            symbol->setSym(oversized);
            return;
        }
    }
}

void CompatUtils::readChordLinePath(ChordLine* chordLine, XmlReader& e)
{
    /* Before 5.0, a manually edited chord line stored its whole path.
     * Now only the offsets of its points from the default shape are stored. */

    std::vector<PointF> points;
    while (e.readNextStartElement()) {
        if (e.name() == "Element") {
            points.emplace_back(e.doubleAttribute("x"), e.doubleAttribute("y"));
            e.skipCurrentElement();
        } else {
            e.unknown();
        }
    }

    std::vector<ChordLine::Point> pointTypes;
    if (points.size() == 2) {
        pointTypes = { ChordLine::Point::START, ChordLine::Point::END };
    } else if (points.size() == size_t(ChordLine::Point::POINTS_COUNT)) {
        pointTypes = { ChordLine::Point::START, ChordLine::Point::BEZIER1, ChordLine::Point::BEZIER2, ChordLine::Point::END };
    } else {
        LOGW() << "Unexpected number of chord line path elements: " << points.size();
        return;
    }

    // The saved path was in spatium units of the chord's staff
    const EngravingObject* parent = chordLine->ownershipParent();
    const Chord* chord = parent && parent->isChord() ? toChord(parent) : nullptr;
    const double spatium = chord ? chord->spatium() : chordLine->spatium();
    const double mag = chord ? chord->intrinsicMag() : 1.0;
    const ChordLine::Points defaultPoints = chordLine->defaultPoints();

    for (size_t i = 0; i < points.size(); ++i) {
        // the old line was drawn at the saved point * spatium; layout will draw (default * spatium + offset) * mag
        const ChordLine::Point point = pointTypes.at(i);
        PointF offset = points.at(i) * spatium / mag - defaultPoints[size_t(point)] * spatium;
        // ignore rounding errors, so unedited points remain unedited:
        if (std::abs(offset.x()) < 0.001 * spatium) {
            offset.setX(0.0);
        }
        if (std::abs(offset.y()) < 0.001 * spatium) {
            offset.setY(0.0);
        }
        chordLine->setBezierOffset(point, offset);
    }
}

void CompatUtils::createUninitExcerptsForParts(MasterScore* masterScore)
{
    // Collect parts that already have an excerpt
    std::set<ID> coveredPartIds;
    for (const Excerpt* excerpt : masterScore->excerpts()) {
        for (const Part* part : excerpt->parts()) {
            coveredPartIds.insert(part->id());
        }
        if (excerpt->initialPartId().isValid()) {
            coveredPartIds.insert(excerpt->initialPartId());
        }
    }

    // Find parts without an excerpt. Shared parts never get one of their own.
    std::vector<Part*> partsWithoutExcerpt;
    for (Part* part : masterScore->parts()) {
        if (part->isSharedPart()) {
            continue;
        }
        if (coveredPartIds.find(part->id()) == coveredPartIds.end()) {
            partsWithoutExcerpt.push_back(part);
        }
    }

    if (partsWithoutExcerpt.empty()) {
        return;
    }

    // Create uninitialised excerpts (no excerptScore) for uncovered parts
    std::vector<Excerpt*> newExcerpts = Excerpt::createExcerptsFromParts(partsWithoutExcerpt, masterScore);
    for (Excerpt* excerpt : newExcerpts) {
        masterScore->addExcerpt(excerpt, muse::nidx, false);
    }
}
