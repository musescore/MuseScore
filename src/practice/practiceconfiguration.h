/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 */
#pragma once

#include "framework/global/settings.h"

namespace mu::practice {
inline const muse::Settings::Key AUDIO_ALIGNMENT_OFFSET("practice", "timing/audioAlignmentOffsetMs");
inline const muse::Settings::Key ACCOMPANIMENT_LOOKAHEAD("practice", "timing/accompanimentLookaheadMs");
inline const muse::Settings::Key CONDUCTOR_INTERVAL("practice", "timing/conductorIntervalMs");
inline const muse::Settings::Key STOP_SESSION_ON_PAGE_EXIT("practice", "session/stopOnPageExit");

inline void initializePracticeSettings()
{
    muse::settings()->setDefaultValue(AUDIO_ALIGNMENT_OFFSET, muse::Val(0));
    muse::settings()->setCanBeManuallyEdited(AUDIO_ALIGNMENT_OFFSET, true, muse::Val(-200), muse::Val(200));
    muse::settings()->setDefaultValue(ACCOMPANIMENT_LOOKAHEAD, muse::Val(50));
    muse::settings()->setCanBeManuallyEdited(ACCOMPANIMENT_LOOKAHEAD, true, muse::Val(0), muse::Val(500));
    muse::settings()->setDefaultValue(CONDUCTOR_INTERVAL, muse::Val(5));
    muse::settings()->setCanBeManuallyEdited(CONDUCTOR_INTERVAL, true, muse::Val(1), muse::Val(20));
    muse::settings()->setDefaultValue(STOP_SESSION_ON_PAGE_EXIT, muse::Val(true));
    muse::settings()->setCanBeManuallyEdited(STOP_SESSION_ON_PAGE_EXIT, true);
}
}
