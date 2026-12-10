/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */
#pragma once

#include <vector>
#include <QVariantList>

namespace mu::engraving {
class Part;
}

namespace mu::appshell {
QVariantList practicePartList(const std::vector<const mu::engraving::Part*>& parts);
}
