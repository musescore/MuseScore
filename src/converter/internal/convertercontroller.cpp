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
#include "convertercontroller.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>

#include "global/defer.h"
#include "global/io/file.h"
#include "global/io/filestream.h"
#include "global/io/dir.h"

#include "engraving/dom/masterscore.h"
#include "engraving/infrastructure/mscio.h"

#include "notation/iexcerptnotation.h" // IWYU pragma: keep
#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationinteraction.h"
#include "notation/inotationselectionfilter.h" // IWYU pragma: keep

#include "project/iprojectaudiosettings.h" // IWYU pragma: keep

#include "convertercodes.h"
#include "compat/backendapi.h"
#include "compat/notationmeta.h"
#include "converterutils.h"

#include "log.h"

using namespace mu::converter;
using namespace mu::project;
using namespace mu::notation;
using namespace muse;
using namespace muse::io;

static const std::string PDF_SUFFIX = "pdf";
static const std::string PNG_SUFFIX = "png";
static const std::string SVG_SUFFIX = "svg";
static const std::string MP3_SUFFIX = "mp3";

//! NOTE: Returns the dirs of the path that don't exist yet, from the deepest one to the topmost one
static paths_t missingDirs(const path_t& dirPath)
{
    paths_t missing;
    path_t dir = dirPath;

    while (!dir.empty() && !Dir(dir).exists()) {
        missing.push_back(dir);

        const path_t parent = io::absoluteDirpath(dir);
        if (parent == dir) {
            break;
        }

        dir = parent;
    }

    return missing;
}

//! NOTE: Write directly to the file, some writers (e.g. video) write to the "file_path" themselves
Ret ConverterController::writeNotationToFile(INotationWriterPtr writer, INotationPtr notation, const path_t& filePath,
                                             const INotationWriter::Options& options, const path_t& dirPath) const
{
    const path_t outDir = io::absoluteDirpath(filePath);
    const paths_t createdDirs = missingDirs(outDir);

    Ret ret = Dir::mkpath(outDir);
    if (!ret) {
        LOGE() << "failed to create dir: " << outDir << ", err: " << ret.toString();
        return make_ret(Err::OutFileFailedOpen);
    }

    //! NOTE: Don't leave behind the dirs created for the output file if the convert fails.
    //!       Remove them bottom-up and only while they are empty, so that files written there by others are kept
    auto removeCreatedDirs = [this, &createdDirs]() {
        for (const path_t& dir : createdDirs) {
            if (!fileSystem()->remove(dir, /*onlyIfEmpty*/ true)) {
                break;
            }
        }
    };

    FileStream outFile(filePath);
    outFile.setMeta("file_path", filePath.toStdString());
    if (!dirPath.empty()) {
        outFile.setMeta("dir_path", dirPath.toStdString());
    }

    if (!outFile.open(IODevice::WriteOnly)) {
        LOGE() << "failed to open file: " << filePath;
        removeCreatedDirs();
        return make_ret(Err::OutFileFailedOpen);
    }

    ret = writer->writeSync(notation, outFile, options);
    outFile.close();

    if (!ret || outFile.hasError()) {
        LOGE() << "failed write, err: " << (ret ? outFile.errorString() : ret.toString()) << ", path: " << filePath;
        File::remove(filePath);
        removeCreatedDirs();
        return make_ret(Err::OutFileFailedWrite);
    }

    return make_ok();
}

Ret ConverterController::batchConvert(const path_t& batchJobFile, const OpenParams& openParams,
                                      const String& soundProfile, const UriQuery& extensionUri,
                                      ProgressPtr progress)
{
    TRACEFUNC;

    if (progress) {
        progress->start();
    }

    RetVal<BatchJob> batchJob = parseBatchJob(batchJobFile);
    if (!batchJob.ret) {
        LOGE() << "failed parse batch job file, err: " << batchJob.ret.toString();
        if (progress) {
            progress->finish(ProgressResult(batchJob.ret));
        }
        return batchJob.ret;
    }

    StringList errors;

    int64_t current = 0;
    int64_t total = batchJob.val.size();
    for (const Job& job : batchJob.val) {
        if (progress) {
            ++current;
            progress->progress(current, total, job.in.toStdString());
        }

        Ret ret = convertFile(job.in, job.out, openParams, soundProfile, job.tracksDiffPath, extensionUri, job.transposeOptions,
                              job.pageNum, job.visibleParts,
                              job.copyright);
        if (!ret) {
            errors.emplace_back(String(u"failed convert, err: %1, in: %2, out: %3")
                                .arg(String::fromStdString(ret.toString())).arg(job.in.toString()).arg(job.out.toString()));
        }
    }

    Ret ret;
    if (!errors.empty()) {
        ret = make_ret(Err::ConvertFailed, errors.join(u"\n").toStdString());
    } else {
        ret = make_ret(Ret::Code::Ok);
    }

    if (progress) {
        progress->finish(ProgressResult(ret));
    }

    return ret;
}

Ret ConverterController::fileConvert(const path_t& in, const path_t& out,
                                     const OpenParams& openParams,
                                     const String& soundProfile,
                                     const path_t& tracksDiffPath,
                                     const UriQuery& extensionUri,
                                     const std::string& transposeOptionsJson,
                                     const std::optional<ConvertTarget>& target)
{
    std::optional<TransposeOptions> transposeOptions;

    if (!transposeOptionsJson.empty()) {
        RetVal<TransposeOptions> transposeOptionsRet = ConverterUtils::parseTransposeOptions(transposeOptionsJson);
        if (!transposeOptionsRet.ret) {
            return transposeOptionsRet.ret;
        }

        transposeOptions = transposeOptionsRet.val;
    }

    return convertFile(in, out, openParams, soundProfile, tracksDiffPath, extensionUri, transposeOptions, target);
}

Ret ConverterController::convertFile(const muse::io::path_t& in, const muse::io::path_t& out,
                                     const OpenParams& openParams,
                                     const String& soundProfile,
                                     const path_t& tracksDiffPath,
                                     const muse::UriQuery& extensionUri,
                                     const std::optional<notation::TransposeOptions>& transposeOptions,
                                     const std::optional<ConvertTarget>& target,
                                     const std::vector<size_t>& visibleParts,
                                     const CopyrightInfo& copyright)
{
    TRACEFUNC;

    LOGI() << "in: " << in << ", out: " << out;

    std::string suffix = io::suffix(out);

    auto writer = writers()->writer(suffix);
    if (!writer) {
        return make_ret(Err::ConvertTypeUnknown);
    }

    auto notationProject = notationCreator()->newProject(iocContext());
    IF_ASSERT_FAILED(notationProject) {
        return make_ret(Err::UnknownError);
    }

    Ret ret = notationProject->load(in, openParams);
    if (!ret) {
        LOGE() << "failed load notation, err: " << ret.toString() << ", path: " << in;
        return make_ret(Err::InFileFailedLoad);
    }

    QJsonArray oldTracks;
    if (!tracksDiffPath.empty()) {
        oldTracks = NotationMeta::tracksJsonArray(notationProject->masterNotation()->notation());
    }

    if (!soundProfile.isEmpty()) {
        notationProject->audioSettings()->clearTrackInputParams();
        notationProject->audioSettings()->setActiveSoundProfile(soundProfile);
    }

    if (transposeOptions.has_value()) {
        ret = ConverterUtils::applyTranspose(notationProject->masterNotation()->notation(), transposeOptions.value());
        if (!ret) {
            LOGE() << "Failed to apply transposition, err: " << ret.toString();
            return ret;
        }
    }

    if (!visibleParts.empty()) {
        ConverterUtils::setVisibleParts(notationProject->masterNotation()->notation(), visibleParts);
    }

    if (!copyright.text.isEmpty()) {
        auto masterScore = notationProject->masterNotation()->masterScore();

        engraving::MStyle& style = masterScore->style();
        String footerOdd = style.value(engraving::Sid::oddFooterC).value<String>();
        String footerEven = style.value(engraving::Sid::evenFooterC).value<String>();
        footerOdd += copyright.text;
        footerEven += copyright.text;
        style.set(engraving::Sid::oddFooterC, footerOdd);
        style.set(engraving::Sid::evenFooterC, footerEven);

        masterScore->doLayout();
    }

    projectSession()->setProject(notationProject);

    DEFER {
        projectSession()->setProject(nullptr);
    };

    // Check if this is a part conversion job
    QString baseName = QString::fromStdString(io::completeBasename(out).toStdString());
    if (baseName.contains('*')) {
        return convertScoreParts(writer, notationProject->masterNotation(), out);
    }

    // use a extension for convert
    if (extensionUri.isValid()) {
        ret = convertByExtension(writer, notationProject->masterNotation()->notation(), out, extensionUri);
        if (!ret) {
            LOGE() << "Failed to convert by extension, err: " << ret.toString();
        }
    }
    // standart convert
    else {
        const bool pageNumIsSet = target.has_value() && std::holds_alternative<page_num_t>(target.value());
        const bool regionIsSet = target.has_value() && std::holds_alternative<ConvertRegionJson>(target.value());

        if (suffix == engraving::MSCZ || suffix == engraving::MSCX || suffix == engraving::MSCS) {
            if (pageNumIsSet) {
                return notationProject->savePage(out, std::get<page_num_t>(target.value()));
            } else if (regionIsSet) {
                return saveRegion(notationProject, std::get<ConvertRegionJson>(target.value()), out);
            }

            return notationProject->save(out);
        }

        if (pageNumIsSet || isConvertPageByPage(suffix)) {
            if (pageNumIsSet) {
                page_num_t pageNum = std::get<page_num_t>(target.value());
                ret = convertPage(writer, notationProject->masterNotation()->notation(), pageNum, out);
            } else {
                ret = convertPageByPage(writer, notationProject->masterNotation()->notation(), out);
            }

            if (!ret) {
                LOGE() << "Failed to convert page by page, err: " << ret.toString();
            }
        } else {
            ret = convertFullNotation(writer, notationProject->masterNotation()->notation(), out);
            if (!ret) {
                LOGE() << "Failed to convert full notation, err: " << ret.toString();
            }
        }
    }

    if (ret && !tracksDiffPath.empty()) {
        ret = writeTracksDiff(notationProject, oldTracks, tracksDiffPath);
    }

    return ret;
}

Ret ConverterController::convertScoreParts(const muse::io::path_t& in, const muse::io::path_t& out, const OpenParams& openParams)
{
    TRACEFUNC;

    auto notationProject = notationCreator()->newProject(iocContext());
    IF_ASSERT_FAILED(notationProject) {
        return make_ret(Err::UnknownError);
    }

    std::string suffix = io::suffix(out);
    auto writer = writers()->writer(suffix);
    if (!writer) {
        return make_ret(Err::ConvertTypeUnknown);
    }

    Ret ret = notationProject->load(in, openParams);
    if (!ret) {
        LOGE() << "failed load notation, err: " << ret.toString() << ", path: " << in;
        return make_ret(Err::InFileFailedLoad);
    }

    ret = convertScoreParts(writer, notationProject->masterNotation(), out);

    return ret;
}

Ret ConverterController::convertScoreParts(INotationWriterPtr writer, IMasterNotationPtr masterNotation, const muse::io::path_t& out)
{
    std::string suffix = io::suffix(out);

    if (suffix == PDF_SUFFIX) {
        return convertScorePartsToPdf(writer, masterNotation, out);
    } else if (suffix == PNG_SUFFIX) {
        return convertScorePartsToPngs(writer, masterNotation, out);
    } else if (suffix == MP3_SUFFIX) {
        return convertScorePartsToMp3(writer, masterNotation, out);
    }

    return make_ret(Ret::Code::NotSupported);
}

RetVal<ConverterController::BatchJob> ConverterController::parseBatchJob(const muse::io::path_t& batchJobFile) const
{
    TRACEFUNC;

    RetVal<BatchJob> rv;
    QFile file(batchJobFile.toQString());
    if (!file.open(QIODevice::ReadOnly)) {
        rv.ret = make_ret(Err::BatchJobFileFailedOpen, file.errorString().toStdString());
        return rv;
    }

    const QByteArray data = file.readAll();

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isArray()) {
        rv.ret = make_ret(Err::BatchJobFileFailedParse, err.errorString().toStdString());
        return rv;
    }

    const QJsonArray arr = doc.array();

    auto correctUserInputPath = [](const QString& path) -> QString {
        return io::Dir::fromNativeSeparators(path).toQString();
    };

    for (const auto obj : arr) {
        Job job;
        job.in = correctUserInputPath(obj[u"in"].toString());

        QJsonObject transposeOptionsObj = obj[u"transpose"].toObject();
        if (!transposeOptionsObj.isEmpty()) {
            RetVal<TransposeOptions> transposeOptions = ConverterUtils::parseTransposeOptions(transposeOptionsObj);
            if (!transposeOptions.ret) {
                rv.ret = transposeOptions.ret;
                return rv;
            }
            job.transposeOptions = transposeOptions.val;
        }

        QJsonValue pageVal = obj[u"page"];
        if (!pageVal.isUndefined()) {
            job.pageNum = pageVal.toInt() - 1;
        }

        QJsonValue visibleParts = obj[u"visibleParts"];
        if (!visibleParts.isUndefined()) {
            if (visibleParts.isArray()) {
                const QJsonArray partsArray = visibleParts.toArray();
                for (const auto part : partsArray) {
                    if (part.isDouble()) {
                        job.visibleParts.push_back(part.toInt());
                    } else {
                        LOGE() << "Visible parts value must be a Number";
                    }
                }
            } else {
                rv.ret = make_ret(Err::BatchJobFileFailedParse, err.errorString().toStdString());
                return rv;
            }
        }

        QJsonValue copyright = obj[u"copyright"];
        if (!copyright.isUndefined()) {
            if (copyright.isObject()) {
                QJsonValue copyrightText = copyright[u"text"];
                if (copyrightText.isUndefined()) {
                    rv.ret = make_ret(Err::BatchJobFileFailedParse, err.errorString().toStdString());
                    return rv;
                }

                job.copyright.text = copyrightText.toString();

                QJsonValue showOnAllPages = copyright[u"showOnAllPages"];
                if (!showOnAllPages.isUndefined() && showOnAllPages.isBool()) {
                    job.copyright.showOnAllPages = showOnAllPages.toBool();
                }
            } else {
                rv.ret = make_ret(Err::BatchJobFileFailedParse, err.errorString().toStdString());
                return rv;
            }
        }

        const QJsonValue tracksDiffValue = obj[u"tracksDiff"];
        if (tracksDiffValue.isString()) {
            job.tracksDiffPath = correctUserInputPath(tracksDiffValue.toString());
        }

        const QJsonValue outValue = obj[u"out"];
        if (outValue.isString()) {
            job.out = correctUserInputPath(outValue.toString());
            rv.val.push_back(std::move(job));
        } else if (outValue.isArray()) {
            const QJsonArray outArray = outValue.toArray();
            for (const auto outItem : outArray) {
                Job partJob = job; // Copy the input path
                if (outItem.isString()) {
                    partJob.out = correctUserInputPath(outItem.toString());
                } else if (outItem.isArray() && outItem.toArray().size() == 2) {
                    const QJsonArray partOutArray = outItem.toArray();
                    const QString prefix = correctUserInputPath(partOutArray[0].toString());
                    const QString suffix = partOutArray[1].toString();
                    partJob.out = prefix + "*" + suffix; // Use "*" as a placeholder for part names
                }
                rv.val.push_back(std::move(partJob));
            }
        }
    }

    rv.ret = make_ret(Ret::Code::Ok);
    return rv;
}

Ret ConverterController::convertByExtension(INotationWriterPtr writer, INotationPtr notation, const muse::io::path_t& out,
                                            const muse::UriQuery& extensionUri)
{
    extensions::ExtensionUri uri = extensionUri.uri();
    extensions::ExtensionActionCode actionCode = extensionUri.param("action", Val("main")).toString();

    //! NOTE A form is only opened, the file would be written before the user is done with it
    const extensions::Action action = extensionsProvider()->manifest(uri).action(actionCode);
    if (action.type == extensions::ExtensionType::Form) {
        LOGE() << "Only a macro can be used to convert, not a form: " << uri.toString();
        return make_ret(Ret::Code::NotSupported);
    }

    //! NOTE First we do the extension, it can modify the notation (score)
    Ret ret = extensionsProvider()->perform(uri, actionCode);
    if (!ret) {
        return ret;
    }

    return writeNotationToFile(writer, notation, out);
}

bool ConverterController::isConvertPageByPage(const std::string& suffix) const
{
    static const std::unordered_set<std::string> TYPES {
        PNG_SUFFIX,
        SVG_SUFFIX,
    };

    return muse::contains(TYPES, suffix);
}

Ret ConverterController::convertPageByPage(INotationWriterPtr writer, INotationPtr notation, const muse::io::path_t& out) const
{
    TRACEFUNC;

    for (size_t i = 0; i < notation->elements()->pages().size(); i++) {
        const String filePath = muse::io::path_t(io::dirpath(out) + "/"
                                                 + io::completeBasename(out) + "-%1."
                                                 + io::suffix(out)).toString().arg(i + 1);

        Ret ret = convertPage(writer, notation, i, filePath, out);
        if (!ret) {
            return ret;
        }
    }

    return make_ret(Ret::Code::Ok);
}

muse::Ret ConverterController::convertPage(INotationWriterPtr writer, INotationPtr notation, const size_t pageNum,
                                           const muse::io::path_t& filePath, const muse::io::path_t& dirPath) const
{
    TRACEFUNC;

    const INotationWriter::Options options {
        { INotationWriter::OptionKey::PAGE_NUMBER, Val(static_cast<int>(pageNum)) },
    };

    return writeNotationToFile(writer, notation, filePath, options, dirPath);
}

Ret ConverterController::convertFullNotation(INotationWriterPtr writer, INotationPtr notation, const muse::io::path_t& out,
                                             const project::INotationWriter::Options& options) const
{
    return writeNotationToFile(writer, notation, out, options);
}

Ret ConverterController::convertScorePartsToPdf(INotationWriterPtr writer, IMasterNotationPtr masterNotation,
                                                const muse::io::path_t& out) const
{
    TRACEFUNC;

    const INotationWriter::Options options {
        { INotationWriter::OptionKey::UNIT_TYPE, Val(INotationWriter::UnitType::PER_PART) },
    };

    for (const IExcerptNotationPtr& e : masterNotation->excerpts()) {
        QString partName = e->notation()->name().toQString();
        QString baseName = QString::fromStdString(io::completeBasename(out).toStdString());
        muse::io::path_t partOut = io::dirpath(out) + "/" + baseName.replace("*", partName).toStdString() + ".pdf";

        Ret ret = writeNotationToFile(writer, e->notation(), partOut, options);
        if (!ret) {
            return ret;
        }
    }

    return make_ret(Ret::Code::Ok);
}

Ret ConverterController::convertScorePartsToPngs(INotationWriterPtr writer, mu::notation::IMasterNotationPtr masterNotation,
                                                 const muse::io::path_t& out) const
{
    TRACEFUNC;

    for (const IExcerptNotationPtr& e : masterNotation->excerpts()) {
        QString partName = e->notation()->name().toQString();
        QString baseName = QString::fromStdString(io::completeBasename(out).toStdString());
        muse::io::path_t pngFilePath = io::dirpath(out) + "/" + baseName.replace("*", partName).toStdString() + ".png";
        Ret ret = convertPageByPage(writer, e->notation(), pngFilePath);
        if (!ret) {
            return ret;
        }
    }

    return make_ret(Ret::Code::Ok);
}

Ret ConverterController::convertScorePartsToMp3(INotationWriterPtr writer, IMasterNotationPtr masterNotation,
                                                const muse::io::path_t& out) const
{
    TRACEFUNC;

    const INotationWriter::Options options {
        { INotationWriter::OptionKey::UNIT_TYPE, Val(INotationWriter::UnitType::PER_PART) },
    };

    for (const IExcerptNotationPtr& e : masterNotation->excerpts()) {
        QString partName = e->notation()->name().toQString();
        QString baseName = QString::fromStdString(io::completeBasename(out).toStdString());
        muse::io::path_t partOut = io::dirpath(out) + "/" + baseName.replace("*", partName).toStdString() + ".mp3";

        Ret ret = writeNotationToFile(writer, e->notation(), partOut, options);
        if (!ret) {
            return ret;
        }
    }

    return make_ret(Ret::Code::Ok);
}

muse::Ret ConverterController::saveRegion(INotationProjectPtr project, const ConvertRegionJson& regionJson, const path_t& out) const
{
    RetVal<ConvertRegion> region = ConverterUtils::parseRegion(regionJson);
    if (!region.ret) {
        return region.ret;
    }

    INotationPtr notation = project->masterNotation()->notation();
    const mu::engraving::Score* score = notation->elements()->msScore();

    Measure* startMeasure = score->crMeasure(static_cast<int>(region.val.start.measureIdx));
    if (!startMeasure) {
        startMeasure = score->firstMeasure();
    }

    Measure* endMeasure = score->crMeasure(static_cast<int>(region.val.end.measureIdx));
    if (!endMeasure) {
        endMeasure = score->lastMeasure();
    }

    IF_ASSERT_FAILED(startMeasure && endMeasure) {
        return make_ret(Err::UnknownError);
    }

    INotationInteractionPtr interaction = notation->interaction();

    if (!region.val.voiceIdxSet.empty()) {
        using VoiceFilterType = mu::engraving::VoicesSelectionFilterTypes;
        const std::vector<std::pair<size_t, mu::engraving::VoicesSelectionFilterTypes> > VOICE_FILTERS {
            { 0, VoiceFilterType::FIRST_VOICE },
            { 1, VoiceFilterType::SECOND_VOICE },
            { 2, VoiceFilterType::THIRD_VOICE },
            { 3, VoiceFilterType::FOURTH_VOICE },
        };

        for (const auto& pair : VOICE_FILTERS) {
            const bool voiceAccepted = muse::contains(region.val.voiceIdxSet, pair.first);
            interaction->selectionFilter()->setSelectionTypeFiltered(pair.second, voiceAccepted);
        }
    }

    interaction->select({ startMeasure }, SelectType::RANGE, region.val.start.staffIdx);
    interaction->select({ endMeasure }, SelectType::RANGE, region.val.end.staffIdx);

    return project->save(out, SaveMode::SaveSelection);
}

Ret ConverterController::writeTracksDiff(INotationProjectPtr project, const QJsonArray& oldTracks, const path_t& path) const
{
    TRACEFUNC;

    QJsonObject root;
    root["oldTracks"] = oldTracks;
    root["newTracks"] = NotationMeta::tracksJsonArray(project->masterNotation()->notation());

    QJsonDocument document(root);
    QByteArray qJson = document.toJson(QJsonDocument::Compact);
    ByteArray json = ByteArray::fromQByteArrayNoCopy(qJson);

    return File::writeFile(path, json);
}

Ret ConverterController::exportScoreMedia(const muse::io::path_t& in, const muse::io::path_t& out,
                                          const OpenParams& openParams,
                                          const muse::io::path_t& highlightConfigPath)
{
    TRACEFUNC;

    return BackendApi::exportScoreMedia(iocContext(), in, out, highlightConfigPath, openParams);
}

Ret ConverterController::exportScoreMeta(const muse::io::path_t& in, const muse::io::path_t& out, const OpenParams& openParams)
{
    TRACEFUNC;

    return BackendApi::exportScoreMeta(iocContext(), in, out, openParams);
}

Ret ConverterController::exportScoreParts(const muse::io::path_t& in, const muse::io::path_t& out, const OpenParams& openParams)
{
    TRACEFUNC;

    return BackendApi::exportScoreParts(iocContext(), in, out, openParams);
}

Ret ConverterController::exportScorePartsPdfs(const muse::io::path_t& in, const muse::io::path_t& out, const OpenParams& openParams)
{
    TRACEFUNC;

    return BackendApi::exportScorePartsPdfs(iocContext(), in, out, openParams);
}

Ret ConverterController::exportScoreTranspose(const muse::io::path_t& in, const muse::io::path_t& out, const std::string& optionsJson,
                                              const OpenParams& openParams)
{
    TRACEFUNC;

    return BackendApi::exportScoreTranspose(iocContext(), in, out, optionsJson, openParams);
}

Ret ConverterController::exportScoreElements(const muse::io::path_t& in, const muse::io::path_t& out,
                                             const OpenParams& openParams)
{
    TRACEFUNC;

    return BackendApi::exportScoreElements(iocContext(), in, out, openParams);
}

Ret ConverterController::exportScoreVideo(const muse::io::path_t& in, const muse::io::path_t& out, const OpenParams& openParams,
                                          bool withAudio)
{
    TRACEFUNC;

    auto notationProject = notationCreator()->newProject(iocContext());
    IF_ASSERT_FAILED(notationProject) {
        return make_ret(Err::UnknownError);
    }

    std::string suffix = io::suffix(out);
    auto writer = writers()->writer(suffix);
    if (!writer) {
        return make_ret(Err::ConvertTypeUnknown);
    }

    Ret ret = notationProject->load(in, openParams);
    if (!ret) {
        LOGE() << "failed load notation, err: " << ret.toString() << ", path: " << in;
        return make_ret(Err::InFileFailedLoad);
    }

    projectSession()->setProject(notationProject);

    DEFER {
        projectSession()->setProject(nullptr);
    };

    const INotationWriter::Options options {
        { INotationWriter::OptionKey::WITH_AUDIO, Val(withAudio) },
    };

    return convertFullNotation(writer, notationProject->masterNotation()->notation(), out, options);
}

Ret ConverterController::updateSource(const muse::io::path_t& in, const std::string& newSource, bool forceMode)
{
    TRACEFUNC;

    return BackendApi::updateSource(iocContext(), in, newSource, forceMode);
}
