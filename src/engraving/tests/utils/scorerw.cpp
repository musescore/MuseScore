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

#include "scorerw.h"

#include "global/io/buffer.h"
#include "global/io/file.h"

#include "engraving/compat/scoreaccess.h"
#include "engraving/compat/mscxcompat.h"
#include "engraving/infrastructure/localfileinfoprovider.h"
#include "engraving/rw/read400/tread.h"
#include "engraving/rw/write/twrite.h"
#include "engraving/rw/rwregister.h"
#include "engraving/dom/factory.h"
#include "engraving/rw/rwregister.h"

#include "log.h"

using namespace mu;
using namespace muse::io;
using namespace mu::engraving;

path_t ScoreRW::m_rootPath;

//! NOTE Temporary for testing
static const muse::modularity::ContextPtr utestCtx = std::make_shared<muse::modularity::Context>(1);

void ScoreRW::setRootPath(const path_t& path)
{
    m_rootPath = path;
}

path_t ScoreRW::rootPath()
{
    return m_rootPath;
}

MasterScore* ScoreRW::readScore(const path_t& name, bool isAbsolutePath, ImportFunc importFunc,
                                const muse::modularity::ContextPtr& iocCtx_)
{
    const muse::modularity::ContextPtr iocCtx = iocCtx_ ? iocCtx_ : utestCtx;

    const path_t path = isAbsolutePath ? name : rootPath().appendingComponent(name);
    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(iocCtx);
    score->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>(path));
    std::string suffix = muse::io::suffix(path);

    ScoreLoad sl;
    Err rv;
    if (suffix == "mscz" || suffix == "mscx") {
        rv = static_cast<Err>(compat::loadMsczOrMscx(score, path.toString(), false).code());
    } else if (importFunc) {
        rv = importFunc(score, path);
    } else {
        rv = Err::FileUnknownType;
    }

    if (rv != Err::NoError) {
        LOGE() << "can't load score, path: " << path;
        delete score;
        return nullptr;
    }

    for (Score* s : score->scoreList()) {
        s->doLayout();
    }

    return score;
}

bool ScoreRW::saveScore(Score* score, const path_t& path)
{
    File::remove(path);

    auto output = Buffer::opened(IODevice::WriteOnly);
    if (!rw::RWRegister::writer()->writeScore(score, &output)) {
        return false;
    }
    output.close();

    return File::writeFile(path, output.data());
}

bool ScoreRW::saveScore(Score* score, const path_t& path, ExportFunc exportFunc)
{
    File::remove(path);

    Err rv = exportFunc(score, path);

    if (rv != Err::NoError) {
        LOGE() << "can't load score, path: " << path;
        return false;
    } else {
        return true;
    }
}

muse::ByteArray ScoreRW::writeElement(const EngravingItem* element)
{
    auto buffer = Buffer::opened(IODevice::WriteOnly);
    XmlWriter xml(&buffer);
    xml.startDocument();
    rw::RWRegister::writer()->writeItem(element, xml);
    xml.flush();
    buffer.close();
    return buffer.data();
}

EngravingItem* ScoreRW::writeReadElement(EngravingItem* element)
{
    XmlReader e(writeElement(element));
    e.readNextStartElement();
    element = Factory::createItemByName(e.name(), element->score()->dummy());
    rw::RWRegister::reader()->readItem(element, e);
    return element;
}

bool ScoreRW::saveMimeData(muse::ByteArray mimeData, const path_t& savePath)
{
    return File::writeFile(savePath, mimeData);
}
