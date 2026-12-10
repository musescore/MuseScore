/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */
#include "practicepartlist.h"

#include <QVariantMap>

#include "engraving/dom/part.h"
#include "translation.h"

QVariantList mu::appshell::practicePartList(const std::vector<const mu::engraving::Part*>& parts)
{
    QVariantList result;
    for (const mu::engraving::Part* part : parts) {
        if (!part) {
            continue;
        }

        QString partName = part->longName().toQString();
        if (partName.isEmpty()) {
            partName = part->partName().toQString();
        }
        if (partName.isEmpty()) {
            partName = muse::qtrc("appshell", "Unnamed part");
        }
        result.push_back(QVariantMap {
            { QStringLiteral("text"), partName },
            { QStringLiteral("value"), QString::fromStdString(part->id().toStdString()) }
        });
    }
    return result;
}
