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

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include "engraving/dom/masterscore.h"
#include "engraving/dom/mscore.h"
#include "engraving/engravingerrors.h"
#include "engraving/types/typesconv.h"
#include "framework/global/modularity/ioc.h"
#include "logger.h"
#include "importexport/mnx/imnxconfiguration.h"
#include "log.h"

#include "engraving/tests/utils/scorerw.h"
#include "importexport/mnx/internal/notationmnxreader.h"
#include "importexport/mnx/internal/import/mnximporter.h"
#include "importexport/mnx/internal/export/mnxexporter.h"
#include "importexport/mnx/internal/shared/mnxtypesconv.h"

#include "io/dir.h"
#include "io/buffer.h"
#include "io/file.h"
#include "io/fileinfo.h"
#include "io/path.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/infrastructure/localfileinfoprovider.h"
#include "engraving/editing/transaction/transaction.h"
#include "types/bytearray.h"
#include "types/ret.h"
#include "engraving/rw/rwregister.h"

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif

using namespace mu::engraving;
using namespace mu::iex::mnxio;
using namespace muse;

namespace {
bool exportBeamsEnabledForW3c(const std::string& baseName)
{
    static const std::unordered_set<std::string> testsWithoutBeams {
        "dotted-notes",
        "grace-note",
        "rest-positions",
        "tie-target-type"
    };
    return testsWithoutBeams.count(baseName) == 0;
}

bool exportRestPositionsEnabledForW3c(const std::string& baseName)
{
    return baseName == "rest-positions";
}

class ScopedMnxBoolSetting
{
public:
    using Getter = bool (IMnxConfiguration::*)() const;
    using Setter = void (IMnxConfiguration::*)(bool);

    ScopedMnxBoolSetting(bool enabled, Getter getter, Setter setter)
        : m_getter(getter), m_setter(setter)
    {
        m_configuration = muse::modularity::globalIoc()->resolve<IMnxConfiguration>("iex_mnx");
        if (m_configuration) {
            m_previous = (m_configuration.get()->*m_getter)();
            (m_configuration.get()->*m_setter)(enabled);
        }
    }

    ~ScopedMnxBoolSetting()
    {
        if (m_configuration) {
            (m_configuration.get()->*m_setter)(m_previous);
        }
    }

private:
    std::shared_ptr<IMnxConfiguration> m_configuration;
    Getter m_getter = nullptr;
    Setter m_setter = nullptr;
    bool m_previous = true;
};

class ScopedLogCapture
{
public:
    ScopedLogCapture()
        : m_dest(std::make_unique<kors::logger::MemLogDest>(kors::logger::LogLayout("${type} | ${tag} | ${message}")))
    {
        // Additive capture: keep the console destination active and mirror logs into memory.
        muse::logger::Logger::instance()->addDest(m_dest.get());
    }

    ~ScopedLogCapture()
    {
        if (m_dest) {
            muse::logger::Logger::instance()->removeDest(m_dest.get());
        }
    }

    std::string content() const
    {
        return m_dest ? m_dest->content() : std::string();
    }

    bool contains(const std::string& needle) const
    {
        return content().find(needle) != std::string::npos;
    }

    bool hasWarnings() const
    {
        return !warnings().empty();
    }

    std::vector<std::string> warnings() const
    {
        std::vector<std::string> result;
        const std::string text = content();
        size_t start = 0;
        while (start <= text.size()) {
            const size_t end = text.find('\n', start);
            const size_t length = end == std::string::npos ? text.size() - start : end - start;
            std::string_view line(text.data() + start, length);
            if (line.rfind("WARN |", 0) == 0) {
                result.emplace_back(line);
            }
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        return result;
    }

private:
    std::unique_ptr<kors::logger::MemLogDest> m_dest;
};

static const std::unordered_map<std::string_view, std::vector<std::string_view> > MNX_ALLOWED_WARNINGS {
    { "project_enharmonics", { "mnxio::toMuseScoreNoteVal | Enharmonically transposing pitch with alteration value out of range" } },
    { "project_dynamicsKbdVoices", { "MnxImporter::importSequences | Part measure",  "MnxImporter::processSequencePass2 | event" } },
    { "project_key56Wrapped56Edited", { "mnxio::loadInstrument | MNX keyFifthsFlipAt value" } },
    { "project_graceArps", { "MnxImporter::createArpeggios | skipping arpeggio on grace note" } },
    { "w3c_organ_layout", { "MnxImporter::createTies" } }
};

static const std::vector<std::string_view>& allowedWarningsForTest(std::string_view testName)
{
    static const std::vector<std::string_view> noWarnings;
    const auto it = MNX_ALLOWED_WARNINGS.find(testName);
    if (it == MNX_ALLOWED_WARNINGS.end()) {
        return noWarnings;
    }
    return it->second;
}

static std::vector<std::string> unexpectedWarningsForTest(const ScopedLogCapture& capture, std::string_view testName)
{
    const std::vector<std::string_view>& allowedWarnings = allowedWarningsForTest(testName);
    std::vector<std::string> unexpected;
    for (const std::string& line : capture.warnings()) {
        const bool allowed = std::any_of(allowedWarnings.begin(), allowedWarnings.end(), [&line](std::string_view allowedWarning) {
            return line.find(allowedWarning) != std::string::npos;
        });
        if (!allowed) {
            unexpected.push_back(line);
        }
    }
    return unexpected;
}

static void expectNoWarnings(const ScopedLogCapture& capture, std::string_view testName)
{
    const std::vector<std::string> unexpectedWarnings = unexpectedWarningsForTest(capture, testName);
    EXPECT_TRUE(unexpectedWarnings.empty()) << "Unexpected warnings for " << testName << ":\n"
                                            << [&unexpectedWarnings]() {
        std::string out;
        for (const std::string& warning : unexpectedWarnings) {
            out += warning;
            out += '\n';
        }
        return out;
        } ();
}

class ScopedWarningExpectation
{
public:
    ScopedWarningExpectation(const ScopedLogCapture& capture, std::string testName)
        : m_capture(capture), m_testName(std::move(testName))
    {
    }

    ~ScopedWarningExpectation()
    {
        expectNoWarnings(m_capture, m_testName);
    }

private:
    const ScopedLogCapture& m_capture;
    std::string m_testName;
};
}

#define EXPECT_NO_WARNINGS(capture, testName) expectNoWarnings((capture), (testName))

static const muse::io::path_t MNX_DATA_DIR("data/project_examples/");
static const muse::io::path_t MSCX_REFERENCE_DIR("data/mscx_reference_examples/");
static const muse::io::path_t MSCX_PROJECT_REFERENCE_DIR("data/project_examples/");

#ifndef MNX_W3C_EXAMPLES_PATH
#error "MNX_W3C_EXAMPLES_PATH must be provided by mnxdom"
#endif

static std::string normalizeMscxText(const std::string& text, bool normalizeBeamMode, bool normalizeChordStemDirection);

static const std::unordered_set<std::string> MNX_NO_ROUNDTRIP {
    /// @note clarinet38MissingTime omits a time signature in MNX, so roundtrip inserts one and mismatches.
    "clarinet38MissingTime",
    /// @note multimeasure-rests has an explicit regular barline that is dropped on export, shifting eids.
    "multimeasure-rests",
    /// @note organ-layout is a W3C example missing clefs; we don't change the example, so skip roundtrip.
    "organ-layout",
    /// @note ottavas has overlapping ottavas, which are not exported in the same octave due to MuseScore
    /// playback only playing one ottava at a time.
    "ottavas"
};

class Mnx_Tests : public ::testing::Test
{
public:
    MasterScore* readMnxScore(const muse::io::path_t& path, bool isAbsolutePath = false);
    std::string exportMnxJson(Score* score);
    MasterScore* importMnxFromJson(const std::string& json, const muse::io::path_t& virtualPath);
    MasterScore* roundTripMnxScore(Score* sourceScore, const muse::io::path_t& exportedFile);

    bool compareWithMscxReference(Score* score, const muse::io::path_t& referencePath, const char* testName = nullptr,
                                  bool normalizeChordStemDirection = false);
    std::unique_ptr<MasterScore> importReferenceExample(const muse::io::path_t& baseName);
    void runProjectFileTest(const char* name);
    void runW3cExampleTest(const char* name);
};

//---------------------------------------------------------
//   fixupScore -- do required fixups after reading/importing score
//---------------------------------------------------------

static void fixupScore(MasterScore* score)
{
    score->connectTies();
    score->masterScore()->rebuildMidiMapping();
}

MasterScore* Mnx_Tests::readMnxScore(const muse::io::path_t& relOrAbsPath, bool isAbsolutePath)
{
    const muse::io::path_t path = isAbsolutePath ? relOrAbsPath : ScoreRW::rootPath().appendingComponent(relOrAbsPath);
    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(muse::modularity::globalCtx());
    score->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>(path));

    NotationMnxReader reader(muse::modularity::globalCtx());
    Ret ret = reader.read(score, path);
    if (!ret.success()) {
        const int code = ret.code();
        if (code >= static_cast<int>(Ret::Code::EngravingFirst)
            && code <= static_cast<int>(Ret::Code::EngravingLast)) {
            delete score;
            return nullptr;
        }

        if (code == static_cast<int>(Ret::Code::NotSupported)
            || code == static_cast<int>(Ret::Code::BadData)) {
            delete score;
            return nullptr;
        }

        delete score;
        return nullptr;
    }

    return score;
}

std::string Mnx_Tests::exportMnxJson(Score* score)
{
    auto mnxConfiguration = muse::modularity::globalIoc()->resolve<mu::iex::mnxio::IMnxConfiguration>("iex_mnx");
    const bool exportBeams = mnxConfiguration ? mnxConfiguration->mnxExportBeams() : true;
    const bool exportRestPositions = mnxConfiguration ? mnxConfiguration->mnxExportRestPositions() : false;
    LOGI() << "MNX export initiated; exportBeams=" << (exportBeams ? "true" : "false")
           << " exportRestPositions=" << (exportRestPositions ? "true" : "false");
    MnxExporter exporter(score, exportBeams, exportRestPositions);
    Ret ret = exporter.exportMnx();
    if (!ret.success()) {
        return {};
    }

    return exporter.mnxDocument().root()->dump(2);
}

MasterScore* Mnx_Tests::importMnxFromJson(const std::string& json, const muse::io::path_t& virtualPath)
{
    auto score = std::unique_ptr<MasterScore>(
        compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
    score->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>(virtualPath));

    try {
        auto doc = mnx::Document::create(json.data(), json.size());
        if (!mnx::validation::schemaValidate(doc)) {
            ADD_FAILURE() << "Roundtrip MNX is not valid: " << virtualPath.toStdString();
            return nullptr;
        }
        if (doc.global().measures().empty()) {
            ADD_FAILURE() << "Roundtrip MNX contains no measures: " << virtualPath.toStdString();
            return nullptr;
        }
        MnxImporter importer(score.get(), std::move(doc));
        importer.importMnx();
    } catch (const std::exception& ex) {
        ADD_FAILURE() << "Roundtrip MNX failed to parse: " << ex.what();
        return nullptr;
    }

    return score.release();
}

MasterScore* Mnx_Tests::roundTripMnxScore(Score* sourceScore, const muse::io::path_t& exportedFile)
{
    if (!sourceScore) {
        return nullptr;
    }

    const std::string json = exportMnxJson(sourceScore);
    if (json.empty()) {
        return nullptr;
    }

    MasterScore* roundTrip = importMnxFromJson(json, exportedFile);
    if (roundTrip) {
        roundTrip->transactionManager()->transaction(muse::TranslatableString::untranslatable("MNX test fixup"), [&](Transaction&) {
            fixupScore(roundTrip);
            roundTrip->doLayout();
        });
    }

    return roundTrip;
}

bool Mnx_Tests::compareWithMscxReference(Score* score, const muse::io::path_t& referencePath, const char* testName,
                                         bool normalizeChordStemDirection)
{
#if MUE_MNX_WRITE_REFS
    const muse::io::path_t referenceAbsPath = ScoreRW::rootPath().appendingComponent(referencePath);
    const io::path_t referenceDir = io::dirpath(referenceAbsPath);
    io::Dir dir(referenceDir);
    if (!dir.exists()) {
        io::Dir::mkpath(referenceDir);
    }
    return ScoreRW::saveScore(score, referenceAbsPath);
#else
    auto buffer = io::Buffer::opened(io::IODevice::WriteOnly);

    bool writeOk = false;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("MNX test compare"), [&](Transaction&) {
        writeOk = rw::RWRegister::writer()->writeScore(score, &buffer);
    });
    if (!writeOk) {
        ADD_FAILURE() << "Failed to serialize score to MSCX.";
        return false;
    }

    // Records needing to avoid BeamMode comparisons must go here.
    constexpr std::array<std::string_view, 1> normalizationTests{
        /// @note The exporter exports layout beams, which omits one of the beams-over-barline in the input
        "project_beamsOverBarlines"
    };
    constexpr std::array<std::string_view, 1> chordStemDirectionNormalizationTests{
        /// @note Beamed stem direction may round-trip as either chord or beam overrides.
        "project_beamsOverBarlines"
    };

    bool normalizeBeamMode = false;
    bool normalizeChordStemDirectionForTest = false;
    if (testName) {
        for (const std::string_view name : normalizationTests) {
            if (name == testName) {
                normalizeBeamMode = true;
                break;
            }
        }
        for (const std::string_view name : chordStemDirectionNormalizationTests) {
            if (name == testName) {
                normalizeChordStemDirectionForTest = true;
                break;
            }
        }
    }
    normalizeChordStemDirection = normalizeChordStemDirection && normalizeChordStemDirectionForTest;

    LOGI() << "BeamMode normalization " << (normalizeBeamMode ? "enabled" : "disabled") << " for "
           << (testName ? testName : "unnamed test");
    LOGI() << "Chord StemDirection normalization " << (normalizeChordStemDirection ? "enabled" : "disabled") << " for "
           << (testName ? testName : "unnamed test");

    const std::string outputText = normalizeMscxText(
        std::string(reinterpret_cast<const char*>(buffer.data().constData()), buffer.data().size()),
        normalizeBeamMode, normalizeChordStemDirection);

    ByteArray referenceData;
    const muse::io::path_t referenceAbsPath = ScoreRW::rootPath().appendingComponent(referencePath);
    Ret readRet = io::File::readFile(referenceAbsPath, referenceData);
    if (!readRet.success()) {
        ADD_FAILURE() << "Failed to read MSCX reference file: " << referenceAbsPath.toStdString()
                      << " (code " << readRet.code() << ")";
        return false;
    }

    const std::string referenceText = normalizeMscxText(
        std::string(referenceData.constChar(), referenceData.size()), normalizeBeamMode, normalizeChordStemDirection);

    if (referenceText == outputText) {
        return true;
    }

    const size_t maxLen = std::min(referenceText.size(), outputText.size());
    size_t mismatch = 0;
    while (mismatch < maxLen && referenceText[mismatch] == outputText[mismatch]) {
        ++mismatch;
    }

    const size_t context = 80;
    const size_t start = mismatch > context ? mismatch - context : 0;
    const size_t end = std::min(mismatch + context, maxLen);

    ADD_FAILURE() << "MSCX mismatch at index " << mismatch
                  << " (ref len " << referenceText.size()
                  << ", out len " << outputText.size() << ")";
    ADD_FAILURE() << "Reference snippet: " << referenceText.substr(start, end - start);
    ADD_FAILURE() << "Output snippet:    " << outputText.substr(start, end - start);

    const bool hasBeamMode = referenceText.find("BeamMode") != std::string::npos
                             || outputText.find("BeamMode") != std::string::npos;
    const bool hasStemDirection = referenceText.find("StemDirection") != std::string::npos
                                  || outputText.find("StemDirection") != std::string::npos;
    if (hasBeamMode || hasStemDirection) {
        ADD_FAILURE() << "Contains BeamMode=" << (hasBeamMode ? "yes" : "no")
                      << ", StemDirection=" << (hasStemDirection ? "yes" : "no");
    }

    return false;
#endif
}

static muse::io::path_t mnxBaseNameFromMacro(const char* name)
{
    std::string baseName = name;
    std::replace(baseName.begin(), baseName.end(), '_', '-');
    return baseName;
}

static muse::io::path_t mscxRefName(const muse::io::path_t& baseName)
{
    return baseName + "_ref.mscx";
}

static muse::io::path_t projectRefPath(const muse::io::path_t& baseName)
{
    return MSCX_PROJECT_REFERENCE_DIR + mscxRefName(baseName);
}

static muse::io::path_t w3cRefPath(const muse::io::path_t& baseName)
{
    return MSCX_REFERENCE_DIR + mscxRefName(baseName);
}

static muse::io::path_t w3cSourcePath(const muse::io::path_t& baseName)
{
    return muse::io::path_t(MNX_W3C_EXAMPLES_PATH).appendingComponent(baseName + ".json");
}

static muse::io::path_t tempRoundTripPath(const muse::io::path_t& baseName)
{
    return "<roundtrip>/" + baseName + ".mnx";
}

static std::string normalizeMscxText(const std::string& text, bool normalizeBeamMode, bool normalizeChordStemDirection)
{
    static const std::regex crlfRe("\r\n");
    static const std::regex tagWhitespaceRe(">\\s+<");
    // Part names get changed in round trip
    static const std::regex trackNameRe("<trackName>[\\s\\S]*?</trackName>");
    // Beam modes are different on round trip if inbound file doesn't set useBeams
    static const std::regex beamModeRe("<BeamMode>[\\s\\S]*?</BeamMode>");
    // Beamed stem directions may round-trip as either chord or beam overrides.
    static const std::regex chordStemDirectionRe(
        "(<Chord\\b[^>]*>(?:(?!</Chord>)[\\s\\S])*?)<StemDirection>[\\s\\S]*?</StemDirection>");
    // Explicit normal barlines are redundant and not preserved on export
    static const std::regex normalBarlineRe("<BarLine>(?:(?!<subtype>)[\\s\\S])*?</BarLine>");
    std::string out = std::regex_replace(text, crlfRe, "\n");
    out = std::regex_replace(out, trackNameRe, "");
    if (normalizeBeamMode) {
        out = std::regex_replace(out, beamModeRe, "");
    }
    if (normalizeChordStemDirection) {
        out = std::regex_replace(out, chordStemDirectionRe, "$1");
    }
    out = std::regex_replace(out, normalBarlineRe, "");
    return std::regex_replace(out, tagWhitespaceRe, "><");
}

std::unique_ptr<MasterScore> Mnx_Tests::importReferenceExample(const muse::io::path_t& baseName)
{
    const muse::io::path_t referencePath = w3cRefPath(baseName);
    const muse::io::path_t referenceAbsPath = ScoreRW::rootPath().appendingComponent(referencePath);
#if !MUE_MNX_WRITE_REFS
    if (!io::FileInfo::exists(referenceAbsPath)) {
        ADD_FAILURE() << "Missing MSCX reference file: " << referencePath.toStdString();
        return nullptr;
    }
#endif

    SCOPED_TRACE(baseName.toStdString());
    const muse::io::path_t sourcePath = w3cSourcePath(baseName);

    std::unique_ptr<MasterScore> score(readMnxScore(sourcePath, /*isAbsolutePath*/ true));
    if (!score) {
        ADD_FAILURE() << "Failed to import MNX reference file: " << sourcePath.toStdString();
        return nullptr;
    }

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("MNX test fixup"), [&](Transaction&) {
        fixupScore(score.get());
        score->doLayout();
    });

    return score;
}

void Mnx_Tests::runProjectFileTest(const char* name)
{
    ScopedMnxBoolSetting exactValidationGuard(true, &IMnxConfiguration::mnxRequireExactSchemaValidation,
                                              &IMnxConfiguration::setMnxRequireExactSchemaValidation);
    ScopedLogCapture logCapture;
    const std::string testName = std::string("project_") + name;
    ScopedWarningExpectation warningExpectation(logCapture, testName);
    const muse::io::path_t baseName(name);
    const muse::io::path_t sourcePath = MNX_DATA_DIR + baseName + ".mnx";

    std::unique_ptr<MasterScore> score(readMnxScore(sourcePath));
    ASSERT_TRUE(score);

    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("MNX test fixup"), [&](Transaction&) {
        fixupScore(score.get());
        score->doLayout();
    });

    const muse::io::path_t referencePath = projectRefPath(baseName);
    EXPECT_TRUE(compareWithMscxReference(score.get(), referencePath, testName.c_str()));

    if (MUE_MNX_WRITE_REFS) {
        return;
    }
    if (MNX_NO_ROUNDTRIP.count(baseName.toStdString()) > 0) {
        return;
    }

    const muse::io::path_t exportPath = tempRoundTripPath(baseName);
    std::unique_ptr<MasterScore> roundTrip(roundTripMnxScore(score.get(), exportPath));
    ASSERT_TRUE(roundTrip);

    EXPECT_TRUE(compareWithMscxReference(roundTrip.get(), referencePath, testName.c_str(),
                                         /*normalizeChordStemDirection*/ true));
}

void Mnx_Tests::runW3cExampleTest(const char* name)
{
    const muse::io::path_t baseName = mnxBaseNameFromMacro(name);
    const std::string baseNameUtf8 = baseName.toStdString();
    const std::string testName = std::string("w3c_") + name;
    const muse::io::path_t referencePath = w3cRefPath(baseName);
    ScopedMnxBoolSetting exactValidationGuard(true, &IMnxConfiguration::mnxRequireExactSchemaValidation,
                                              &IMnxConfiguration::setMnxRequireExactSchemaValidation);
    ScopedMnxBoolSetting exportBeamsGuard(exportBeamsEnabledForW3c(baseNameUtf8),
                                          &IMnxConfiguration::mnxExportBeams, &IMnxConfiguration::setMnxExportBeams);
    ScopedMnxBoolSetting exportRestPositionsGuard(exportRestPositionsEnabledForW3c(baseNameUtf8),
                                                  &IMnxConfiguration::mnxExportRestPositions,
                                                  &IMnxConfiguration::setMnxExportRestPositions);
    ScopedLogCapture logCapture;
    ScopedWarningExpectation warningExpectation(logCapture, testName);

    std::unique_ptr<MasterScore> score(importReferenceExample(baseName));
    if (!score) {
        return;
    }

    EXPECT_TRUE(compareWithMscxReference(score.get(), referencePath, testName.c_str()));

    if (MUE_MNX_WRITE_REFS) {
        return;
    }
    if (MNX_NO_ROUNDTRIP.count(baseName.toStdString()) > 0) {
        return;
    }

    const muse::io::path_t referenceAbsPath = ScoreRW::rootPath().appendingComponent(referencePath);
    if (!io::FileInfo::exists(referenceAbsPath)) {
        return;
    }

    const muse::io::path_t exportPath = tempRoundTripPath(baseName);
    std::unique_ptr<MasterScore> roundTrip(
        roundTripMnxScore(score.get(), exportPath));
    ASSERT_TRUE(roundTrip);

    EXPECT_TRUE(compareWithMscxReference(roundTrip.get(), referencePath, testName.c_str(),
                                         /*normalizeChordStemDirection*/ true));
}

#define MNX_PROJECT_FILE_TEST(name) \
    TEST_F(Mnx_Tests, project_##name) { runProjectFileTest(#name); }

#define MNX_PROJECT_FILE_TEST_DISABLED(name) \
    TEST_F(Mnx_Tests, DISABLED_project_##name) { runProjectFileTest(#name); }

#define MNX_W3C_EXAMPLE_TEST(name) \
    TEST_F(Mnx_Tests, w3c_##name) { runW3cExampleTest(#name); }

#define MNX_W3C_EXAMPLE_TEST_DISABLED(name) \
    TEST_F(Mnx_Tests, DISABLED_w3c_##name) { runW3cExampleTest(#name); }

MNX_PROJECT_FILE_TEST(altoFluteTrem)
MNX_PROJECT_FILE_TEST(altoFluteTremMissingKey)
MNX_PROJECT_FILE_TEST(arpeggios)
MNX_PROJECT_FILE_TEST_DISABLED(barlineTypesOriginal) // the original file is just for creating the edited file.
MNX_PROJECT_FILE_TEST(barlineTypesWithShort)
MNX_PROJECT_FILE_TEST(bcl)
MNX_PROJECT_FILE_TEST(beamsOverBarlines)
MNX_PROJECT_FILE_TEST(breathMark)
MNX_PROJECT_FILE_TEST(bowDirection)
MNX_PROJECT_FILE_TEST(clarinet38)
MNX_PROJECT_FILE_TEST(clarinet38MissingTime)
MNX_PROJECT_FILE_TEST(dynamicsHairpins)
MNX_PROJECT_FILE_TEST(dynamicsKbdVoices)
MNX_PROJECT_FILE_TEST(dynamicV1V2)
MNX_PROJECT_FILE_TEST(dynamicVoice)
MNX_PROJECT_FILE_TEST(enharmonicPart)
MNX_PROJECT_FILE_TEST(enharmonics)
MNX_PROJECT_FILE_TEST(fermata)
MNX_PROJECT_FILE_TEST(graceArps)
MNX_PROJECT_FILE_TEST(graceBeamed)
MNX_PROJECT_FILE_TEST(key56Wrapped56Edited)
MNX_PROJECT_FILE_TEST_DISABLED(key56Wrapped56Unedited) // the unedited file is just for creating the edited file.
MNX_PROJECT_FILE_TEST(key77)
MNX_PROJECT_FILE_TEST(key77Wrapped)
MNX_PROJECT_FILE_TEST(layoutBarlineStylesInstrument)
MNX_PROJECT_FILE_TEST(layoutBarlineStylesNested)
MNX_PROJECT_FILE_TEST(layoutBrackets)
MNX_PROJECT_FILE_TEST(measnumSequences)
MNX_PROJECT_FILE_TEST(multinoteTremolos)
MNX_PROJECT_FILE_TEST(multinoteTremolosAdv)
MNX_PROJECT_FILE_TEST(nonArpeggios)
MNX_PROJECT_FILE_TEST(ottavas)
MNX_PROJECT_FILE_TEST(percussionKit)
MNX_PROJECT_FILE_TEST(restPosition)
MNX_PROJECT_FILE_TEST(tupletHiddenRest)
MNX_PROJECT_FILE_TEST(tupletNested)
MNX_PROJECT_FILE_TEST(tupletSimple)

MNX_W3C_EXAMPLE_TEST(accidentals)
MNX_W3C_EXAMPLE_TEST(articulations)
MNX_W3C_EXAMPLE_TEST(beam_hooks)
MNX_W3C_EXAMPLE_TEST(beams_across_barlines)
MNX_W3C_EXAMPLE_TEST(beams_inner_grace_notes)
MNX_W3C_EXAMPLE_TEST(beams_secondary_beam_breaks_implied)
MNX_W3C_EXAMPLE_TEST(beams_secondary_beam_breaks)
MNX_W3C_EXAMPLE_TEST(beams)
MNX_W3C_EXAMPLE_TEST(clef_changes)
MNX_W3C_EXAMPLE_TEST(dotted_notes)
MNX_W3C_EXAMPLE_TEST(dynamics_accents)
MNX_W3C_EXAMPLE_TEST(dynamics)
MNX_W3C_EXAMPLE_TEST(grace_note)
MNX_W3C_EXAMPLE_TEST(grace_notes_beamed)
MNX_W3C_EXAMPLE_TEST(grand_staff)
MNX_W3C_EXAMPLE_TEST(hello_world)
MNX_W3C_EXAMPLE_TEST(jumps_dal_segno)
MNX_W3C_EXAMPLE_TEST(jumps_ds_al_fine)
MNX_W3C_EXAMPLE_TEST(key_signatures)
MNX_W3C_EXAMPLE_TEST(lyric_line_metadata)
MNX_W3C_EXAMPLE_TEST(lyrics_basic)
MNX_W3C_EXAMPLE_TEST(lyrics_multi_line)
MNX_W3C_EXAMPLE_TEST(measure_repeats_counter)
MNX_W3C_EXAMPLE_TEST(measure_repeats)
MNX_W3C_EXAMPLE_TEST(multi_note_tremolos)
MNX_W3C_EXAMPLE_TEST(full_measure_rests)
MNX_W3C_EXAMPLE_TEST(multimeasure_rests)
MNX_W3C_EXAMPLE_TEST(multiple_layouts)
MNX_W3C_EXAMPLE_TEST(multiple_voices)
MNX_W3C_EXAMPLE_TEST_DISABLED(orchestral_layout)
MNX_W3C_EXAMPLE_TEST(organ_layout)
MNX_W3C_EXAMPLE_TEST(ottavas_8va)
MNX_W3C_EXAMPLE_TEST(parts)
MNX_W3C_EXAMPLE_TEST(repeats_alternate_endings_advanced)
MNX_W3C_EXAMPLE_TEST(repeats_alternate_endings_simple)
MNX_W3C_EXAMPLE_TEST(repeats_implied_start_repeat)
MNX_W3C_EXAMPLE_TEST(repeats_more_once_repeated)
MNX_W3C_EXAMPLE_TEST(repeats)
MNX_W3C_EXAMPLE_TEST(rest_positions)
MNX_W3C_EXAMPLE_TEST(single_note_tremolos)
MNX_W3C_EXAMPLE_TEST(slurs_chords)
MNX_W3C_EXAMPLE_TEST(slurs_targeting_specific_notes)
MNX_W3C_EXAMPLE_TEST(slurs)
MNX_W3C_EXAMPLE_TEST_DISABLED(system_layouts)
MNX_W3C_EXAMPLE_TEST(tempo_markings)
MNX_W3C_EXAMPLE_TEST(three_note_chord_and_half_rest)
MNX_W3C_EXAMPLE_TEST(tie_target_type)
MNX_W3C_EXAMPLE_TEST(ties)
MNX_W3C_EXAMPLE_TEST(time_signature_glyphs)
MNX_W3C_EXAMPLE_TEST(time_signatures)
MNX_W3C_EXAMPLE_TEST(tuplets)
MNX_W3C_EXAMPLE_TEST(two_bar_c_major_scale)

#undef MNX_W3C_EXAMPLE_TEST_DISABLED
#undef MNX_W3C_EXAMPLE_TEST
#undef MNX_PROJECT_FILE_TEST_DISABLED
#undef MNX_PROJECT_FILE_TEST

//---------------------------------------------------------
//   dynamic spelling tests
//   toMnxDynamicFromLetters is how a dynamic MuseScore renders without a music font, and
//   therefore cannot classify, still reaches MNX. No score fixture spells a dynamic that
//   way -- they all carry glyphs -- so exercise the grammar directly.
//---------------------------------------------------------

namespace {
using DynPrefix = mnx::DynamicPrefix;
using DynSuffix = mnx::DynamicSuffix;
using DynValue = mnx::DynamicValue;

MnxDynamicMapping plainDynamic(DynValue value)
{
    MnxDynamicMapping mapping;
    mapping.value = value;
    return mapping;
}

MnxDynamicMapping accentDynamic(DynPrefix prefix, DynValue value, DynSuffix suffix,
                                std::optional<DynValue> residual = std::nullopt)
{
    MnxDynamicMapping mapping;
    mapping.isAccent = true;
    mapping.accentPrefix = prefix;
    mapping.accentSuffix = suffix;
    mapping.value = value;
    mapping.residualValue = residual;
    return mapping;
}

void expectDynamicLetters(const char* letters, const MnxDynamicMapping& expected)
{
    SCOPED_TRACE(letters);
    const auto actual = toMnxDynamicFromLetters(letters);
    ASSERT_TRUE(actual.has_value());
    EXPECT_EQ(actual->value, expected.value);
    EXPECT_EQ(actual->residualValue, expected.residualValue);
    EXPECT_EQ(actual->isAccent, expected.isAccent);
    EXPECT_EQ(actual->accentPrefix, expected.accentPrefix);
    EXPECT_EQ(actual->accentSuffix, expected.accentSuffix);
}
} // namespace

TEST_F(Mnx_Tests, dynamicValueSpellingsCarryNoAffixLetters)
{
    // toMnxDynamicFromLetters reads the accent affixes one character at a time, which is only
    // unambiguous because no DynamicValue spells itself with s, r, or z. That is a property of
    // mnxdom, not of this code, so assert it here rather than let a schema change silently
    // turn "sf" into a value lookup that swallows the prefix.
    for (const auto& [value, spelling] : mnx::EnumStringMapping<mnx::DynamicValue>::enumToString()) {
        SCOPED_TRACE(spelling);
        EXPECT_FALSE(spelling.empty());
        for (const char ch : spelling) {
            EXPECT_TRUE(ch == 'p' || ch == 'm' || ch == 'f' || ch == 'n')
                << "DynamicValue \"" << spelling << "\" contains '" << ch
                << "', which the letters grammar treats as an accent affix.";
        }
    }
}

TEST_F(Mnx_Tests, dynamicLettersAccepted)
{
    expectDynamicLetters("p", plainDynamic(DynValue::p));
    expectDynamicLetters("mf", plainDynamic(DynValue::mf));
    expectDynamicLetters("n", plainDynamic(DynValue::n));
    // A value is taken as far as it goes, so "fff" is one dynamic rather than f followed by a
    // residual ff. A residualValue here would make this an accent, which it is not.
    expectDynamicLetters("fff", plainDynamic(DynValue::fff));
    expectDynamicLetters("ffffff", plainDynamic(DynValue::ffffff));

    expectDynamicLetters("sf", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::None));
    expectDynamicLetters("sfz", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::z));
    expectDynamicLetters("rfz", accentDynamic(DynPrefix::r, DynValue::f, DynSuffix::z));
    expectDynamicLetters("fz", accentDynamic(DynPrefix::None, DynValue::f, DynSuffix::z));
    expectDynamicLetters("sfpp", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::None, DynValue::pp));

    // fp and pf carry no accent letters at all, but residualValue is accent-only in MNX.
    expectDynamicLetters("fp", accentDynamic(DynPrefix::None, DynValue::f, DynSuffix::None, DynValue::p));
    expectDynamicLetters("pf", accentDynamic(DynPrefix::None, DynValue::p, DynSuffix::None, DynValue::f));

    // Spellings MuseScore has no DynamicType for. These are the reason the fallback exists:
    // MNX builds a dynamic from parts, so it can say what MuseScore can only draw.
    expectDynamicLetters("sfzp", accentDynamic(DynPrefix::s, DynValue::f, DynSuffix::z, DynValue::p));
    expectDynamicLetters("ffz", accentDynamic(DynPrefix::None, DynValue::ff, DynSuffix::z));
}

TEST_F(Mnx_Tests, dynamicLettersRejected)
{
    // Anything that is not wholly a dynamic spelling has to be refused rather than guessed at,
    // since the caller hands us whatever text the user typed. Note that a bare affix is
    // rejected too: MNX has nothing to hang an accent on without a value.
    for (const char* letters : { "", "s", "r", "z", "sz",
                                 "sempre f", "f subito", "poco", "f-p",
                                 "SFZ", "Sfz",                          // spelling is case sensitive
                                 "fx", "fzz", "ffzz" }) {
        SCOPED_TRACE(letters);
        EXPECT_FALSE(toMnxDynamicFromLetters(letters).has_value());
    }
}

TEST_F(Mnx_Tests, dynamicLettersMatchDynamicTypeTable)
{
    for (int index = 0; index < int(DynamicType::LAST); index++) {
        const DynamicType type = DynamicType(index);
        const MnxDynamicMapping expected = toMnxDynamicType(type);
        if (!expected.value) {
            continue; // MNX cannot express this one
        }
        SCOPED_TRACE(TConv::toXml(type).ascii());

        // Every dynamic MNX can express must parse back from the letters MuseScore spells it
        // with, or the grammar and toMnxDynamicType have drifted apart.
        expectDynamicLetters(TConv::toXml(type).ascii(), expected);

        // toMuseScoreDynamicType returns the first table entry that matches, which is only
        // correct because no two types share a mapping. Check that they still do not.
        EXPECT_EQ(toMuseScoreDynamicType(expected), std::make_optional(type));
    }
}
