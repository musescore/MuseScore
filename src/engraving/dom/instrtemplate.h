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

#include <array>
#include <vector>

#include "io/path.h"

#include "clef.h"
#include "instrument.h"
#include "mscore.h"
#include "stringdata.h"

namespace mu::engraving {
class XmlWriter;
class XmlReader;
class Part;
class Staff;
class StaffType;
struct ScoreOrder;

//---------------------------------------------------------
//   InstrumentGenre
//---------------------------------------------------------

class InstrumentGenre
{
public:
    String id;
    String name;

    InstrumentGenre() {}
    void write(XmlWriter& xml) const;
    void read(XmlReader&);
};

//---------------------------------------------------------
//   InstrumentFamily
//---------------------------------------------------------

class InstrumentFamily
{
public:
    String id;
    String name;

    InstrumentFamily() {}
    void write(XmlWriter& xml) const;
    void read(XmlReader&);
};

//! How a new instrument that has a tablature version (e.g. a guitar) is added
enum class TablatureOption : signed char {
    Notation = 0,         // the instrument's own staves
    Tablature,            // its tablature version instead
    TablatureAndNotation  // its own staves, and a tablature staff linked to the first of them
};

//---------------------------------------------------------
//   applyTraitName
//---------------------------------------------------------

//! Sets the name of \a trait from the (translated) \a name. The name may contain markers:
//! '*' marks the default trait, and parentheses hide the trait on the score.
void applyTraitName(Trait& trait, String name);

//! Sets the markers of \a trait from the untranslated \a sourceName, and its name from \a translatedName.
//! (Translations do not always keep the markers, e.g. "Si♭" for "*B♭".)
void applyTraitName(Trait& trait, const String& sourceName, const String& translatedName);

//---------------------------------------------------------
//   InstrumentTemplate
//---------------------------------------------------------

class InstrumentTemplate
{
public:
    InstrumentTemplate();
    InstrumentTemplate(const InstrumentTemplate&);
    ~InstrumentTemplate();
    InstrumentTemplate& operator=(const InstrumentTemplate&);

    String id;
    String soundId;
    String trackName;
    InstrumentLabel instrumentName;
    String musicXmlId;          ///< used in MusicXML 3.0
    String description;         ///< a longer description of the instrument
    String initId;              ///< the template this one is based on (<init>), e.g. a guitar's, for its tablature version

    size_t staffCount = 0;
    int sequenceOrder = 0;

    Trait trait;

    //! The name strings exactly as written in instruments.xml, i.e. before translation.
    //! Kept so that the names can later be translated into a language other than the UI language.
    struct NameSources {
        String longName;
        String shortName;
        String traitName;
        String trackName;

        //! The ids of the templates the names belong to, which their translations are looked up with.
        //! A name copied from another template (<init>) keeps the id of that template.
        String longNameId;
        String shortNameId;
        String traitNameId;
        String trackNameId;
    };
    NameSources nameSources;

    int minPitchA = 0;           // pitch range playable by an amateur
    int maxPitchA = 0;
    int minPitchP = 0;           // pitch range playable by professional
    int maxPitchP = 0;

    Interval transpose;       // for transposing instruments

    StaffGroup staffGroup;
    const StaffType* staffTypePreset = nullptr;
    bool useDrumset = false;
    Drumset* drumset = nullptr;

    StringData stringData;

    std::vector<NamedEventList> midiActions;
    std::vector<MidiArticulation> midiArticulations;
    std::vector<InstrChannel> channel;
    std::vector<const InstrumentGenre*> genres; //; list of genres this instrument belongs to
    const InstrumentFamily* family = nullptr;   //; family the instrument belongs to

    ClefTypeList clefTypes[MAX_STAVES];
    int staffLines[MAX_STAVES];
    BracketType bracket[MAX_STAVES];              // bracket type (NO_BRACKET)
    int bracketSpan[MAX_STAVES];
    std::array<bool, MAX_STAVES> barlineSpan{};
    bool smallStaff[MAX_STAVES];

    bool extended = false;            // belongs to extended instrument set if true
    bool singleNoteDynamics = false;

    String groupId;

    GlissandoStyle glissandoStyle = GlissandoStyle::CHROMATIC;

    bool isValid() const;

    void write(XmlWriter& xml) const;
    void read(XmlReader&);
    ClefTypeList clefType(staff_idx_t staffIdx) const;
    String familyId() const;
    bool containsGenre(const String& genreId) const;

private:
    void init(const InstrumentTemplate&);
    void setPitchRange(const String& s, int& a, int& b) const;
    void linkGenre(const String&);
};

//---------------------------------------------------------
//   InstrumentGroup
//---------------------------------------------------------

struct InstrumentGroup {
    String id;
    String name;
    bool extended; // belongs to extended instruments set if true
    std::vector<const InstrumentTemplate*> instrumentTemplates;
    void read(XmlReader&);
    void clear();

    InstrumentGroup() { extended = false; }
};

//---------------------------------------------------------
//   InstrumentIndex
//---------------------------------------------------------

struct InstrumentIndex {
    int groupIndex = 0;
    int instrIndex = 0;
    size_t templateCount = 0;
    const InstrumentTemplate* instrTemplate = nullptr;

    InstrumentIndex(int g, int i, const InstrumentTemplate* it);
};

extern std::vector<const InstrumentGenre*> instrumentGenres;
extern std::vector<const InstrumentFamily*> instrumentFamilies;
extern std::vector<const InstrumentGroup*> instrumentGroups;
extern std::vector<MidiArticulation> midiArticulations;
extern std::vector<ScoreOrder> instrumentOrders;
extern void clearInstrumentTemplates();
extern bool loadInstrumentTemplates(const muse::io::path_t& instrTemplatesPath);
extern const InstrumentTemplate* combinedTemplateSearch(const Instrument& instrument);
extern InstrumentIndex searchTemplateIndexForTrackName(const String& trackName);
extern InstrumentIndex searchTemplateIndexForId(const String& id);
extern const InstrumentTemplate* searchTemplate(const String& name);
//! The tablature version of a template: one based on it (initId) with a tablature staff type
extern const InstrumentTemplate* searchTablatureTemplate(const String& templateId);
extern const InstrumentTemplate* searchTemplateForMusicXmlId(const String& mxmlId);
extern const InstrumentTemplate* searchTemplateForInstrNameList(const std::vector<String>& nameList, bool useDrumset = false,
                                                                bool caseSensitive = true);
extern const InstrumentTemplate* searchTemplateForMidiProgram(int bank, int program, bool useDrumset = false);
extern const InstrumentGenre* searchInstrumentGenre(const String& id);

extern void addTemplateToGroup(const InstrumentTemplate* templ, const String& groupId);

extern ClefType defaultClef(int patch);
} // namespace mu::engraving
