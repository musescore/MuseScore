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

#include <gtest/gtest.h>

#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "global/io/dir.h"
#include "global/io/file.h"
#include "global/serialization/json.h"

#include "engraving/rw/xmlreader.h"
#include "engraving/style/defaultstyle.h"
#include "engraving/style/style.h"
#include "engraving/types/constants.h"

using namespace muse;
using namespace mu::engraving;

//---------------------------------------------------------
// The templates in share/templates only store deliberate differences from the
// default style, each with a reason in deviations.json. The style files in
// share/styles store all styles, but not the page setup without a reason.
// share/templates/update_templates.py brings them up to date.
//---------------------------------------------------------

static const std::string TEMPLATES_DIR = std::string(engraving_tests_DATA_ROOT) + "/../../../share/templates";
static const std::string STYLES_DIR = std::string(engraving_tests_DATA_ROOT) + "/../../../share/styles";

// Used to list the tests, before the file system service is available
static JsonDocument readJson(const std::string& fileName)
{
    std::ifstream file(TEMPLATES_DIR + "/" + fileName, std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return JsonDocument::fromJson(ByteArray(data.c_str(), data.size()));
}

// The templates shown in the New Score dialog, e.g. "01-General/01-Treble_Clef/01-Treble_Clef.mscx"
static std::vector<std::string> templatePaths()
{
    std::vector<std::string> paths;
    const JsonArray categories = readJson("categories.json").rootArray();
    for (size_t i = 0; i < categories.size(); ++i) {
        const JsonArray files = categories.at(i).toObject().value("files").toArray();
        for (size_t j = 0; j < files.size(); ++j) {
            paths.push_back(files.at(j).toStdString());
        }
    }
    return paths;
}

static std::string templateName(const std::string& path)
{
    const size_t start = path.find_last_of('/') + 1;
    return path.substr(start, path.find_last_of('.') - start);
}

// The names under "templates" or "styleFiles" in a group of deviations.json, which can have either or both
static std::vector<std::string> groupNames(const JsonObject& group, const std::string& key)
{
    std::vector<std::string> names;
    if (group.contains(key)) {
        const JsonArray array = group.value(key).toArray();
        for (size_t i = 0; i < array.size(); ++i) {
            names.push_back(array.at(i).toStdString());
        }
    }
    return names;
}

// Template name or style file -> the styles that deviations.json gives a reason for
static std::map<std::string, std::set<std::string> > documentedStyles()
{
    std::map<std::string, std::set<std::string> > result;
    const JsonArray groups = readJson("deviations.json").rootObject().value("style").toArray();
    for (size_t i = 0; i < groups.size(); ++i) {
        const JsonObject group = groups.at(i).toObject();
        if (group.value("reason").toStdString().empty()) {
            continue;
        }
        const JsonArray styles = group.value("styles").toArray();
        for (const char* key : { "templates", "styleFiles" }) {
            for (const std::string& name : groupNames(group, key)) {
                for (size_t s = 0; s < styles.size(); ++s) {
                    result[name].insert(styles.at(s).toStdString());
                }
            }
        }
    }
    return result;
}

// The style files in deviations.json, e.g. "MuseJazz.mss"
static std::vector<std::string> styleFiles()
{
    std::set<std::string> files;
    const JsonArray groups = readJson("deviations.json").rootObject().value("style").toArray();
    for (size_t i = 0; i < groups.size(); ++i) {
        for (const std::string& name : groupNames(groups.at(i).toObject(), "styleFiles")) {
            files.insert(name);
        }
    }
    return std::vector<std::string>(files.begin(), files.end());
}

static std::string version(const std::string& filePath)
{
    io::File file(filePath);
    if (!file.open(io::IODevice::ReadOnly)) {
        return std::string();
    }
    XmlReader xml(&file);
    return xml.readNextStartElement() ? xml.attribute("version").toStdString() : std::string();
}

static MStyle readStyle(const std::string& filePath)
{
    MStyle style = DefaultStyle::baseStyle();
    io::File file(filePath);
    EXPECT_TRUE(file.open(io::IODevice::ReadOnly));
    EXPECT_TRUE(style.read(&file));
    return style;
}

static std::set<std::string> readStoredStyles(const std::string& filePath)
{
    std::set<std::string> tags;
    io::File file(filePath);
    EXPECT_TRUE(file.open(io::IODevice::ReadOnly));
    XmlReader xml(&file);
    xml.readNextStartElement(); // museScore
    xml.readNextStartElement(); // Style
    while (xml.readNextStartElement()) {
        tags.insert(xml.name().ascii());
        xml.skipCurrentElement();
    }
    return tags;
}

// The styles that this file sets to something other than the default
static std::set<std::string> readDeviatingStyles(const std::string& filePath)
{
    const MStyle style = readStyle(filePath);
    std::set<std::string> result;
    for (const std::string& tag : readStoredStyles(filePath)) {
        const Sid sid = MStyle::styleIdx(String::fromStdString(tag));
        if (sid != Sid::NOSTYLE && style.value(sid) != DefaultStyle::baseStyle().value(sid)) {
            result.insert(tag);
        }
    }
    return result;
}

// Test names can only have letters, digits and underscores
static std::string testName(std::string name)
{
    for (char& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) {
            c = '_';
        }
    }
    return name;
}

class Engraving_TemplatesTests : public ::testing::TestWithParam<std::string>
{
protected:
    void SetUp() override
    {
        m_filePath = TEMPLATES_DIR + "/" + GetParam();
        m_dirPath = m_filePath.substr(0, m_filePath.find_last_of('/'));
    }

    // Templates without styles of their own have no style file
    bool hasStyleFile() const
    {
        return io::File::exists(m_dirPath + "/score_style.mss");
    }

    std::set<std::string> storedStyles() const
    {
        return hasStyleFile() ? readStoredStyles(m_dirPath + "/score_style.mss") : std::set<std::string>();
    }

    std::set<std::string> deviatingStyles() const
    {
        return hasStyleFile() ? readDeviatingStyles(m_dirPath + "/score_style.mss") : std::set<std::string>();
    }

    std::string m_filePath;
    std::string m_dirPath;
};

TEST_P(Engraving_TemplatesTests, savedInCurrentVersion)
{
    EXPECT_EQ(version(m_filePath), Constants::MSC_VERSION_STR);
    if (hasStyleFile()) {
        EXPECT_EQ(version(m_dirPath + "/score_style.mss"), Constants::MSC_VERSION_STR);
    }
}

TEST_P(Engraving_TemplatesTests, onlyStoresStylesWithReason)
{
    const std::set<std::string> documented = documentedStyles()[templateName(GetParam())];

    for (const std::string& tag : storedStyles()) {
        EXPECT_TRUE(documented.count(tag)) << tag << " is stored without a reason in deviations.json";
    }
}

TEST_P(Engraving_TemplatesTests, documentedStylesDifferFromDefault)
{
    const std::set<std::string> documented = documentedStyles()[templateName(GetParam())];
    const std::set<std::string> deviating = deviatingStyles();

    for (const std::string& tag : documented) {
        EXPECT_TRUE(deviating.count(tag)) << tag << " is in deviations.json, but the template uses the default";
    }
}

TEST_P(Engraving_TemplatesTests, containsNoUnneededFiles)
{
    // This one would make new scores ignore the user's default sound profile
    EXPECT_FALSE(io::File::exists(m_dirPath + "/audiosettings.json"));

    EXPECT_FALSE(io::File::exists(m_dirPath + "/automation.json"));
    EXPECT_FALSE(io::File::exists(m_dirPath + "/viewsettings.json"));
    EXPECT_FALSE(io::File::exists(m_dirPath + "/Thumbnails/thumbnail.png"));

    EXPECT_EQ(hasStyleFile(), !storedStyles().empty());
}

INSTANTIATE_TEST_SUITE_P(Templates, Engraving_TemplatesTests, ::testing::ValuesIn(templatePaths()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
    return testName(info.param.substr(0, info.param.find_last_of('/')));
});

class Engraving_StyleFilesTests : public ::testing::TestWithParam<std::string>
{
protected:
    void SetUp() override
    {
        m_filePath = STYLES_DIR + "/" + GetParam();
    }

    std::string m_filePath;
};

TEST_P(Engraving_StyleFilesTests, savedInCurrentVersion)
{
    EXPECT_EQ(version(m_filePath), Constants::MSC_VERSION_STR);
}

TEST_P(Engraving_StyleFilesTests, onlyStoresPageSetupWithReason)
{
    const std::set<std::string> documented = documentedStyles()[GetParam()];
    const std::set<std::string> stored = readStoredStyles(m_filePath);

    for (const char* tag : { "pageWidth", "pageHeight", "pagePrintableWidth", "pageEvenLeftMargin", "pageOddLeftMargin",
                             "pageEvenTopMargin", "pageEvenBottomMargin", "pageOddTopMargin", "pageOddBottomMargin",
                             "pageTwosided" }) {
        EXPECT_TRUE(!stored.count(tag) || documented.count(tag)) << tag << " is stored without a reason in deviations.json";
    }
}

// Checks some styles that would otherwise be left from a style that was loaded before.
// New styles are only added when update_templates.py is run, so don't check them all.
TEST_P(Engraving_StyleFilesTests, storesDefaultsToo)
{
    const std::set<std::string> stored = readStoredStyles(m_filePath);

    for (const char* tag : { "musicalSymbolFont", "musicalTextFont", "chordStyle", "chordDescriptionFile", "spatium",
                             "concertPitch", "createMultiMeasureRests" }) {
        EXPECT_TRUE(stored.count(tag)) << tag << " is missing: run update_templates.py";
    }
}

TEST_P(Engraving_StyleFilesTests, documentedStylesDifferFromDefault)
{
    // The defaults of these depend on the user's region
    static const std::set<std::string> PAGE_STYLES { "pageWidth", "pageHeight", "pagePrintableWidth" };

    const std::set<std::string> documented = documentedStyles()[GetParam()];
    const std::set<std::string> deviating = readDeviatingStyles(m_filePath);

    for (const std::string& tag : documented) {
        EXPECT_TRUE(deviating.count(tag) || PAGE_STYLES.count(tag))
            << tag << " is in deviations.json, but the style file uses the default";
    }
}

INSTANTIATE_TEST_SUITE_P(StyleFiles, Engraving_StyleFilesTests, ::testing::ValuesIn(styleFiles()),
                         [](const ::testing::TestParamInfo<std::string>& info) {
    return testName(info.param.substr(0, info.param.find_last_of('.')));
});

TEST(Engraving_TemplatesDeviationsTests, allStyleFilesAreDocumented)
{
    const std::vector<std::string> documented = styleFiles();
    const RetVal<io::paths_t> files = io::Dir::scanFiles(STYLES_DIR, { "*.mss" });
    ASSERT_TRUE(files.ret);

    EXPECT_EQ(files.val.size(), documented.size()) << "Every file in share/styles needs its styles in deviations.json";
}

// The jazz templates and MuseJazz.mss have the same look
TEST(Engraving_TemplatesDeviationsTests, jazzTemplatesMatchMuseJazz)
{
    const MStyle museJazz = readStyle(STYLES_DIR + "/MuseJazz.mss");
    const std::set<std::string> documented = documentedStyles()["MuseJazz.mss"];

    for (const char* name : { "01-Jazz_Lead_Sheet", "02-Big_Band", "03-Jazz_Combo" }) {
        const MStyle style = readStyle(TEMPLATES_DIR + "/05-Jazz/" + name + "/score_style.mss");
        for (const std::string& tag : documented) {
            const Sid sid = MStyle::styleIdx(String::fromStdString(tag));
            EXPECT_EQ(style.value(sid), museJazz.value(sid)) << tag << " in " << name << " differs from MuseJazz.mss";
        }
    }
}

TEST(Engraving_TemplatesDeviationsTests, documentedNamesExist)
{
    std::set<std::string> names;
    for (const std::string& path : templatePaths()) {
        names.insert(templateName(path));
    }
    for (const std::string& file : styleFiles()) {
        if (io::File::exists(STYLES_DIR + "/" + file)) {
            names.insert(file);
        }
    }

    for (const auto& [name, styles] : documentedStyles()) {
        EXPECT_TRUE(names.count(name)) << name << " is in deviations.json, but there is no such template or style file";
    }
}
