/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "welcomedialogmodel.h"

#include "translation.h"
#include "log.h"

using namespace mu::appshell;

static std::vector<QVariantMap> welcomeDialogData()
{
#ifndef Q_OS_LINUX
    QVariantMap museSoundsPro;
    museSoundsPro.insert("title", muse::qtrc("appshell/welcome", "Unlock Premium Playback"));
    museSoundsPro.insert("imageUrl", "qrc:/resources/welcomedialog/MuseSoundsPro.png");
    museSoundsPro.insert("description", muse::qtrc("appshell/welcome",
                                                   "Hear your scores come to life with professionally recorded instrument libraries for expressive, realistic playback in MuseScore Studio."));
    museSoundsPro.insert("buttonText", muse::qtrc("appshell/welcome", "Get MuseSounds Pro"));
    museSoundsPro.insert("museHubPage", static_cast<int>(mu::musesounds::MuseHubPage::MuseSoundsPro));
#endif

    QVariantMap whatsNew;
    whatsNew.insert("title", muse::qtrc("appshell/welcome", "What’s new in MuseScore Studio"));
    whatsNew.insert("imageUrl", "qrc:/resources/welcomedialog/WhatsNew.png");
    whatsNew.insert("description", muse::qtrc("appshell/welcome",
                                              "Includes essential new engraving tools, major improvements to playback, video export, dive notation for guitar, and features to speed up your workflow."));
    whatsNew.insert("buttonText", muse::qtrc("appshell/welcome", "Watch video"));
    whatsNew.insert("destinationUrl", "https://youtu.be/grKX-cBEEmM");

    QVariantMap cloudStorage;
    cloudStorage.insert("title", muse::qtrc("appshell/welcome", "Enjoy free cloud storage"));
    cloudStorage.insert("imageUrl", "qrc:/resources/welcomedialog/MuseScoreCom.png");
    cloudStorage.insert("description", muse::qtrc("appshell/welcome",
                                                  "Save your scores privately on MuseScore.com to revisit past versions and invite others to view and comment – and when you’re ready, share your music with the world."));
    cloudStorage.insert("buttonText", muse::qtrc("appshell/welcome", "View my scores online"));
    cloudStorage.insert("destinationUrl",
                        "https://musescore.com/redirect/af?mu_target=https%3A%2F%2Fmusescore.com%2Fmy-scores%3Futm_medium%3DReferral%26utm_source%3Dmss%26utm_campaign%3DMU_WW_REF_MSS_DESKTOP_ALL_261026_crosslink%26utm_content%3Dwelcome_screen&utm_medium=Referral&utm_source=mss&utm_campaign=MU_WW_REF_MSS_DESKTOP_ALL_261026_crosslink&utm_content=welcome_screen");

    QVariantMap freeMuseSounds;
    freeMuseSounds.insert("title", muse::qtrc("appshell/welcome", "Install our free MuseSounds libraries"));
    freeMuseSounds.insert("imageUrl", "qrc:/resources/welcomedialog/MuseSounds.png");
    freeMuseSounds.insert("description", muse::qtrc("appshell/welcome",
                                                    "Explore our collection of realistic sample libraries, including solo instruments, marching percussion, and full orchestra - available for free on MuseHub."));
    freeMuseSounds.insert("buttonText", muse::qtrc("appshell/welcome", "Get it on MuseHub"));
    freeMuseSounds.insert("museHubPage", static_cast<int>(mu::musesounds::MuseHubPage::MuseSoundsCore));

    QVariantMap exploreTutorials;
    exploreTutorials.insert("title", muse::qtrc("appshell/welcome", "Explore our tutorials"));
    exploreTutorials.insert("imageUrl", "qrc:/resources/welcomedialog/ExploreTutorials.png");
    exploreTutorials.insert("description", muse::qtrc("appshell/welcome",
                                                      "We’ve put together a playlist of tutorials to help both beginners and experienced users get the most out of MuseScore Studio."));
    exploreTutorials.insert("buttonText", muse::qtrc("appshell/welcome", "View tutorials"));
    exploreTutorials.insert("destinationUrl",
                            "https://www.youtube.com/playlist?list=PLTYuWi2LmaPECOZrC6bkPHBkYY9_WEexT&utm_source=mss-app-welcome-tutorials&utm_medium=mss-app-welcome-tutorials&utm_campaign=mss-app-welcome-tutorials&utm_id=mss-app-welcome-tutorials");

    //! NOTE: This is the order the above items will appear in the carousel
#ifdef Q_OS_LINUX
    return { whatsNew, freeMuseSounds, cloudStorage, exploreTutorials };
#else
    return { museSoundsPro, freeMuseSounds, whatsNew, cloudStorage, exploreTutorials };
#endif
}

WelcomeDialogModel::WelcomeDialogModel()
    : muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void WelcomeDialogModel::init()
{
    IF_ASSERT_FAILED(configuration()) {
        return;
    }

    m_items = welcomeDialogData();

    m_currentIndex = configuration()->welcomeDialogLastShownIndex();
    nextItem();

    IF_ASSERT_FAILED(m_currentIndex != muse::nidx) {
        m_currentIndex = 0;
    }
    configuration()->setWelcomeDialogLastShownIndex(static_cast<int>(m_currentIndex));

    emit itemsChanged();
    emit currentItemChanged();
}

QVariantMap WelcomeDialogModel::currentItem() const
{
    if (m_items.empty()) {
        return QVariantMap();
    }
    return m_items.at(m_currentIndex);
}

void WelcomeDialogModel::nextItem()
{
    IF_ASSERT_FAILED(!m_items.empty()) {
        return;
    }

    if (hasNext()) {
        ++m_currentIndex;
    } else {
        // Cycle to first...
        m_currentIndex = 0;
    }
    configuration()->setWelcomeDialogLastShownIndex(static_cast<int>(m_currentIndex));

    emit currentItemChanged();
}

void WelcomeDialogModel::prevItem()
{
    IF_ASSERT_FAILED(!m_items.empty()) {
        return;
    }

    if (hasPrev()) {
        --m_currentIndex;
    } else {
        // Cycle to last....
        m_currentIndex = count() - 1;
    }
    configuration()->setWelcomeDialogLastShownIndex(static_cast<int>(m_currentIndex));

    emit currentItemChanged();
}

void WelcomeDialogModel::openCurrentItem()
{
    if (m_items.empty()) {
        return;
    }

    const QVariantMap& item = m_items.at(m_currentIndex);
    const QVariantMap::const_iterator pageIt = item.constFind("museHubPage");

    if (pageIt != item.cend()) {
        museHubLauncher()->open(static_cast<mu::musesounds::MuseHubPage>(pageIt.value().toInt()), "welcome_screen");
        return;
    }

    interactive()->openUrl(item.value("destinationUrl").toString().toStdString());
}

bool WelcomeDialogModel::showOnStartup() const
{
    return configuration()->welcomeDialogShowOnStartup();
}

void WelcomeDialogModel::setShowOnStartup(bool show)
{
    if (show == showOnStartup()) {
        return;
    }

    configuration()->setWelcomeDialogShowOnStartup(show);
    emit showOnStartupChanged();
}
