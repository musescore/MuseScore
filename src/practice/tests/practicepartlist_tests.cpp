/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Copyright (C) 2026 MuseScore Limited and others
 */
#include <gtest/gtest.h>
#include <QVariantMap>

#include "appshell/qml/MuseScore/AppShell/practicepartlist.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/part.h"

using namespace mu::engraving;

TEST(PracticePartListTest, IncludesImportedAndNonPianoParts)
{
    Part importedPiano;
    importedPiano.setId(muse::ID(uint64_t(1)));
    importedPiano.setPartName(muse::String::fromUtf8("Imported piano"));

    Part piano;
    piano.setId(muse::ID(uint64_t(2)));
    piano.instrument()->setId(muse::String::fromUtf8("piano"));
    piano.setPartName(muse::String::fromUtf8("Piano"));
    piano.setLongName(muse::String::fromUtf8("Grand piano"));

    Part guitar;
    guitar.setId(muse::ID(uint64_t(3)));
    guitar.instrument()->setId(muse::String::fromUtf8("electric-guitar"));
    guitar.setPartName(muse::String::fromUtf8("Guitar"));

    Part drums;
    drums.setId(muse::ID(uint64_t(4)));
    drums.instrument()->setId(muse::String::fromUtf8("drumset"));

    const QVariantList parts = mu::appshell::practicePartList({ &importedPiano, &piano, &guitar, &drums, nullptr });

    ASSERT_EQ(parts.size(), 4);
    for (int i = 0; i < parts.size(); ++i) {
        const QVariantMap option = parts.at(i).toMap();
        EXPECT_EQ(option.value(QStringLiteral("value")).toString(), QString::number(i + 1));
        EXPECT_FALSE(option.value(QStringLiteral("text")).toString().isEmpty());
    }
    EXPECT_EQ(parts.at(0).toMap().value(QStringLiteral("text")).toString(), QStringLiteral("Imported piano"));
    EXPECT_EQ(parts.at(1).toMap().value(QStringLiteral("text")).toString(), QStringLiteral("Grand piano"));
    EXPECT_EQ(parts.at(2).toMap().value(QStringLiteral("text")).toString(), QStringLiteral("Guitar"));
}

TEST(PracticePartListTest, EmptyScoreHasNoOptions)
{
    EXPECT_TRUE(mu::appshell::practicePartList({}).isEmpty());
}
