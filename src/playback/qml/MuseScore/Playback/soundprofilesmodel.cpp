/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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

#include "soundprofilesmodel.h"

#include "notation/imasternotation.h" // IWYU pragma: keep
#include "notation/inotationplayback.h"

#include "project/inotationproject.h"
#include "project/iprojectaudiosettings.h" // IWYU pragma: keep

using namespace mu::playback;
using namespace mu::project;

SoundProfilesModel::SoundProfilesModel(QObject* parent)
    : QAbstractListModel(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void SoundProfilesModel::init()
{
    beginResetModel();

    const SoundProfilesMap& availableProfiles = profilesRepo()->availableProfiles();
    for (const auto& pair : availableProfiles) {
        m_profiles.push_back(pair.second);
    }

    std::sort(m_profiles.begin(), m_profiles.end(), [this](const SoundProfile& left, const SoundProfile& right) {
        if (left.name == config()->basicSoundProfileName()
            && right.name == config()->museSoundsProfileName()) {
            return true;
        }

        return false;
    });

    if (INotationProjectPtr project = context()->project()) {
        m_activeProfile = project->audioSettings()->activeSoundProfile().toQString();
        m_currentlySelectedProfile = m_activeProfile;
    }

    m_defaultProjectsProfile = config()->defaultProfileForNewProjects().toQString();

    endResetModel();

    emit activeProfileChanged();
    emit currentlySelectedProfileChanged();
}

bool SoundProfilesModel::isProfileEnabled(const QString& profileName) const
{
    return profilesRepo()->profile(SoundProfileName::fromQString(profileName)).isEnabled();
}

int SoundProfilesModel::rowCount(const QModelIndex& /*parent*/) const
{
    return static_cast<int>(m_profiles.size());
}

QVariant SoundProfilesModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()
        || m_profiles.empty()
        || index.row() > static_cast<int>(m_profiles.size() - 1)) {
        return QVariant();
    }

    const SoundProfile& profile = m_profiles.at(index.row());

    switch (role) {
    case RoleTitle:
        return profile.name.toQString();
    case RoleEnabled:
        return profile.isEnabled();
    }

    return QVariant();
}

QHash<int, QByteArray> SoundProfilesModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { RoleTitle, "title" },
        { RoleEnabled, "isEnabled" }
    };

    return roles;
}

const QString& SoundProfilesModel::activeProfile() const
{
    return m_activeProfile;
}

void SoundProfilesModel::setActiveProfile(const QString& newActiveProfile)
{
    //! NOTE: the profile may already be active, in this case it is reapplied to reset the sounds changed in the mixer
    askAboutChangingSounds().onResolve(this, [this, newActiveProfile](bool change) {
        if (change) {
            applyActiveProfile(newActiveProfile);
        }
    });
}

void SoundProfilesModel::applyActiveProfile(const QString& newActiveProfile)
{
    const bool isReactivating = m_activeProfile == newActiveProfile;
    m_activeProfile = newActiveProfile;

    if (INotationProjectPtr project = context()->project()) {
        //! NOTE: the audio settings don't notify about the same profile, but the sound flags removal still changes the score
        const bool needMarkAsUnsaved = isReactivating && notationPlayback()->hasSoundFlags(notationPlayback()->existingTrackIdSet());

        SoundProfileName activeProfileName = SoundProfileName::fromQString(newActiveProfile);
        project->audioSettings()->setActiveSoundProfile(activeProfileName);
        controller()->applyProfile(activeProfileName);

        if (needMarkAsUnsaved) {
            project->markAsUnsaved();
        }
    }

    emit activeProfileChanged();
}

const QString& SoundProfilesModel::defaultProjectsProfile() const
{
    return m_defaultProjectsProfile;
}

void SoundProfilesModel::setDefaultProjectsProfile(const QString& newDefaultProjectsProfile)
{
    if (m_defaultProjectsProfile == newDefaultProjectsProfile) {
        return;
    }

    m_defaultProjectsProfile = newDefaultProjectsProfile;
    config()->setDefaultProfileForNewProjects(SoundProfileName::fromQString(newDefaultProjectsProfile));

    emit defaultProjectsProfileChanged();
}

mu::notation::INotationPlaybackPtr SoundProfilesModel::notationPlayback() const
{
    project::INotationProjectPtr project = context()->project();
    return project ? project->masterNotation()->playback() : nullptr;
}

muse::async::Promise<bool> SoundProfilesModel::askAboutChangingSounds()
{
    if (!config()->needToShowResetSoundFlagsWhenChangePlaybackProfileWarning()
        || !notationPlayback()->hasSoundFlags(notationPlayback()->existingTrackIdSet())) {
        return muse::async::make_promise<bool>([](auto resolve) {
            return resolve(true);
        });
    }

    return muse::async::make_promise<bool>([this](auto resolve) {
        int changeBtn = int(muse::IInteractive::Button::Apply);
        muse::IInteractive::Options options = muse::IInteractive::Option::WithIcon | muse::IInteractive::Option::WithDontShowAgainCheckBox;
        muse::IInteractive::ButtonDatas buttons = {
            interactive()->buttonData(muse::IInteractive::Button::Cancel),
            muse::IInteractive::ButtonData(changeBtn, muse::trc("playback", "Change sounds"), true /*accent*/)
        };

        interactive()->warning(muse::trc("playback", "Are you sure you want to change sounds?"),
                               muse::IInteractive::Text(muse::trc("playback",
                                                                  "Sound flags may be reset, but staff text will remain. This action can’t be undone.")),
                               buttons, changeBtn, options)
        .onResolve(this, [this, changeBtn, resolve](const muse::IInteractive::Result& result) {
            if (result.button() != changeBtn) {
                (void)resolve(false);
                return;
            }

            if (!result.showAgain()) {
                config()->setNeedToShowResetSoundFlagsWhenChangePlaybackProfileWarning(false);
            }

            (void)resolve(true);
        });

        return muse::async::Promise<bool>::dummy_result();
    }, muse::async::PromiseType::AsyncByBody);
}

const QString& SoundProfilesModel::currentlySelectedProfile() const
{
    return m_currentlySelectedProfile;
}

void SoundProfilesModel::setCurrentlySelectedProfile(const QString& newCurrentlySelectedProfile)
{
    if (m_currentlySelectedProfile == newCurrentlySelectedProfile) {
        return;
    }
    m_currentlySelectedProfile = newCurrentlySelectedProfile;
    emit currentlySelectedProfileChanged();
}
