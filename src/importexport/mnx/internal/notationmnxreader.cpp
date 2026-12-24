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
#include "notationmnxreader.h"
#include "import/mnximporter.h"

#include <stdexcept>

#include "engraving/dom/masterscore.h"
#include "engraving/engravingerrors.h"
#include "io/file.h"
#include "log.h"

#ifdef MNXDOM_SYSTEM
#include <mnxdom/mnxdom.h>
#else
#include "mnxdom.h"
#endif

using namespace mu::iex::mnxio;
using namespace mu::engraving;
using namespace muse;

const IMnxConfiguration* NotationMnxReader::mnxConfiguration() const
{
    const auto configuration = m_mnxConfiguration();
    IF_ASSERT_FAILED(configuration) {
        throw std::runtime_error("MNX configuration is not available");
    }
    return configuration.get();
}

Ret NotationMnxReader::importJson(MasterScore* score, ByteArray&& jsonData, const io::path_t& path) const
{
    try {
        auto doc = mnx::Document::create(jsonData.constData(), jsonData.size());
        jsonData.clear();
        auto validation = mnx::validation::schemaValidate(doc, { .collectIds = true });
        if (!validation) {
            LOGE() << path << " does not validate to embedded MNX schema.";
            const bool exactSchemaValidation = mnxConfiguration()->mnxRequireExactSchemaValidation();
            if (!exactSchemaValidation && mnx::validation::hasValidDocumentRoot(doc)) {
                LOGW() << path << " has a valid document root; importing with exact schema validation disabled.";
            } else {
                return make_ret(Ret::Code::NotSupported, TranslatableString("importexport/mnx",
                                                                            "File is not a valid MNX document.").translated());
            }
        }
        LOGI() << "MNX import started: schema version=" << doc.mnx().version() << " path=" << path;
        if (doc.global().measures().empty()) {
            LOGE() << path << " contains no measures.";
            return make_ret(Ret::Code::NotSupported, TranslatableString("importexport/mnx", "File contains no measures.").translated());
        }
        IF_ASSERT_FAILED(validation.ids) {
            return make_ret(Ret::Code::InternalError);
        }
        MnxImporter importer(score, std::move(doc));
        importer.importMnx(*validation.ids);
    } catch (const std::exception& ex) {
        LOGE() << String::fromStdString(ex.what());
        return make_ret(Ret::Code::InternalError);
    }

    return make_ok();
}

Ret NotationMnxReader::importMnx(MasterScore* score, ByteArray&& mnxData, const io::path_t& path) const
{
    /// @todo Eventually this will require unzipping the mnx archive and fishing out the json.
    /// Until the mnx archive format is specced out, we simply treat MNX as raw JSON.
    return importJson(score, std::move(mnxData), path);
}

Ret NotationMnxReader::read(MasterScore* score, const io::path_t& path, const Options&)
{
    io::File mnxFile(path);
    if (!mnxFile.exists()) {
        return make_ret(Err::FileNotFound, path);
    }

    if (!mnxFile.open(io::IODevice::ReadOnly)) {
        LOGE() << "could not open MNX file: " << path.toString();
        return make_ret(Err::FileOpenError, path);
    }

    ByteArray data = mnxFile.readAll();
    mnxFile.close();

    std::string suffix = muse::io::suffix(path);
    if (suffix == "json") {
        return importJson(score, std::move(data), path);
    } else if (suffix == "mnx") {
        return importMnx(score, std::move(data), path);
    }

    return make_ret(Err::FileUnknownType, suffix);
}
