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
// default style, each with a reason in deviations.json.
// share/templates/update_templates.py brings the templates up to date.
//---------------------------------------------------------

static const std::string TEMPLATES_DIR = std::string(engraving_tests_DATA_ROOT) + "/../../../share/templates";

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

// Template name -> the styles that deviations.json gives a reason for
static std::map<std::string, std::set<std::string> > documentedStyles()
{
    std::map<std::string, std::set<std::string> > result;
    const JsonArray groups = readJson("deviations.json").rootObject().value("style").toArray();
    for (size_t i = 0; i < groups.size(); ++i) {
        const JsonObject group = groups.at(i).toObject();
        if (group.value("reason").toStdString().empty()) {
            continue;
        }
        const JsonArray templates = group.value("templates").toArray();
        const JsonArray styles = group.value("styles").toArray();
        for (size_t t = 0; t < templates.size(); ++t) {
            for (size_t s = 0; s < styles.size(); ++s) {
                result[templates.at(t).toStdString()].insert(styles.at(s).toStdString());
            }
        }
    }
    return result;
}

class Engraving_TemplatesTests : public ::testing::TestWithParam<std::string>
{
protected:
    void SetUp() override
    {
        m_filePath = TEMPLATES_DIR + "/" + GetParam();
        m_dirPath = m_filePath.substr(0, m_filePath.find_last_of('/'));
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

    // Templates without styles of their own have no style file
    bool hasStyleFile() const
    {
        return io::File::exists(m_dirPath + "/score_style.mss");
    }

    std::set<std::string> storedStyles() const
    {
        std::set<std::string> tags;
        if (!hasStyleFile()) {
            return tags;
        }

        io::File file(m_dirPath + "/score_style.mss");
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

    // The styles that this template sets to something other than the default
    std::set<std::string> deviatingStyles() const
    {
        if (!hasStyleFile()) {
            return {};
        }

        MStyle style = DefaultStyle::baseStyle();
        io::File file(m_dirPath + "/score_style.mss");
        EXPECT_TRUE(file.open(io::IODevice::ReadOnly));
        EXPECT_TRUE(style.read(&file));

        std::set<std::string> result;
        for (const std::string& tag : storedStyles()) {
            const Sid sid = MStyle::styleIdx(String::fromStdString(tag));
            if (sid != Sid::NOSTYLE && style.value(sid) != DefaultStyle::baseStyle().value(sid)) {
                result.insert(tag);
            }
        }
        return result;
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
    // Test names can only have letters, digits and underscores
    std::string name = info.param.substr(0, info.param.find_last_of('/'));
    for (char& c : name) {
        if (!std::isalnum(static_cast<unsigned char>(c))) {
            c = '_';
        }
    }
    return name;
});

TEST(Engraving_TemplatesDeviationsTests, documentedTemplatesExist)
{
    std::set<std::string> names;
    for (const std::string& path : templatePaths()) {
        names.insert(templateName(path));
    }

    for (const auto& [name, styles] : documentedStyles()) {
        EXPECT_TRUE(names.count(name)) << name << " is in deviations.json, but there is no such template";
    }
}
