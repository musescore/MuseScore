/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#include "inputresourceitem.h"

#include <optional>

#include <QList>

#include "log.h"
#include "stringutils.h"
#include "translation.h"
#include "types/string.h"

#include "audio/common/soundfonttypes.h"
#include "audio/common/audioutils.h"

#include "msbasicpresetscategories.h"

using namespace mu::playback;
using namespace muse;
using namespace muse::audio;
using namespace muse::audio::synth;

static const QString VST_MENU_ITEM_ID("VST3");
static const QString SOUNDFONTS_MENU_ITEM_ID("SoundFonts");
static const QString MUSE_MENU_ITEM_ID("MuseSounds");
static const QString GET_MORE_SOUNDS_ID("getMoreSounds");

static const muse::String MS_BASIC_SOUNDFONT_NAME(u"MS Basic");

static std::unordered_map<AudioResourceType, QString> AUDIO_RESOURCE_TYPE_TO_STR {
    { AudioResourceType::FluidSoundfont, SOUNDFONTS_MENU_ITEM_ID },
    { AudioResourceType::VstPlugin, VST_MENU_ITEM_ID },
    { AudioResourceType::MuseSamplerSoundPack, MUSE_MENU_ITEM_ID },
};

static QString makeMenuResourceItemId(AudioResourceType type, const QString& resourceId)
{
    QString str = muse::value(AUDIO_RESOURCE_TYPE_TO_STR, type);
    IF_ASSERT_FAILED(!str.isEmpty()) {
        return QString();
    }

    return str + "\\" + resourceId;
}

static void parseAudioResourceTypeAndId(const QString& menuItemId, AudioResourceType& type, audioplugins::PluginResourceId& resourceId)
{
    QString typeStr = menuItemId.section("\\", 0, 0);
    type = muse::key(AUDIO_RESOURCE_TYPE_TO_STR, typeStr);
    resourceId = menuItemId.section("\\", 1).toStdString();
}

InputResourceItem::InputResourceItem(QObject* parent)
    : AbstractAudioResourceItem(parent)
{
}

void InputResourceItem::requestAvailableResources()
{
    playback()->availableInputResources()
    .onResolve(this, [this](const AudioResourceMetaList& availableResources) {
        updateAvailableResources(availableResources);

        QVariantList result;

        if (!isBlank()) {
            QString currentResourceId = QString::fromStdString(m_currentInputParams.resourceMeta.id);

            result <<
                buildMenuItem(makeMenuResourceItemId(muse::audio::resourceTypeFromString(m_currentInputParams.resourceMeta.type),
                                                     currentResourceId),
                              title(),
                              /*checked*/ true, /*subItems*/ QVariantList(), /*includeInFilteredLists*/ false);

            result << buildSeparator();
        }

        auto museResourcesSearch = m_availableResourceMap.find(AudioResourceType::MuseSamplerSoundPack);
        if (museResourcesSearch != m_availableResourceMap.end()) {
            result << buildMuseMenuItem(museResourcesSearch->second);

            result << buildSeparator();
        }

        auto vstResourcesSearch = m_availableResourceMap.find(AudioResourceType::VstPlugin);
        if (vstResourcesSearch != m_availableResourceMap.end()) {
            result << buildVstMenuItem(vstResourcesSearch->second);

            result << buildSeparator();
        }

        auto sfResourcesSearch = m_availableResourceMap.find(AudioResourceType::FluidSoundfont);
        if (sfResourcesSearch != m_availableResourceMap.end()) {
            result << buildSoundFontsMenuItem(sfResourcesSearch->second);
        }

        result << buildSeparator();
        QVariantMap getMore =  buildExternalLinkMenuItem(GET_MORE_SOUNDS_ID, muse::qtrc("playback", "Get more sounds"));
        getMore["alwaysAppend"] = true; // Always add this to the end of our lists, ignoring filters
        result << getMore;

        emit availableResourceListResolved(result);
    })
    .onReject(this, [](const int errCode, const std::string& errText) {
        LOGE() << "Unable to resolve available output resources"
               << " , errCode:" << errCode
               << " , errText:" << errText;
    });
}

void InputResourceItem::handleMenuItem(const QString& menuItemId)
{
    if (menuItemId == GET_MORE_SOUNDS_ID) {
        const QString url = QString::fromStdString(globalConfiguration()->museHubWebUrl());
        const QString urlParams("muse-sounds?utm_medium=Referral&utm_source=mss"
                                "&utm_campaign=MH_WW_REF_MSS_DESKTOP_ALL_261026_crosslink&utm_content=mixer_sounds");
        platformInteractive()->openUrl(url + urlParams);
        return;
    }

    AudioResourceType newResourceType = AudioResourceType::Undefined;
    audioplugins::PluginResourceId newResourceId;
    parseAudioResourceTypeAndId(menuItemId, newResourceType, newResourceId);

    auto resourcesIt = m_availableResourceMap.find(newResourceType);
    if (resourcesIt == m_availableResourceMap.cend()) {
        LOGE() << "Resource not found: " << menuItemId;
        return;
    }

    for (const auto& pairByVendor : resourcesIt->second) {
        for (const AudioResourceMeta& resourceMeta : pairByVendor.second) {
            if (newResourceId != resourceMeta.id) {
                continue;
            }

            if (m_currentInputParams.resourceMeta == resourceMeta) {
                continue;
            }

            emit inputParamsChangeRequested(resourceMeta);
            return;
        }
    }
}

const AudioInputParams& InputResourceItem::params() const
{
    return m_currentInputParams;
}

void InputResourceItem::setParams(const audio::AudioInputParams& newParams)
{
    m_currentInputParams = newParams;

    emit titleChanged();
    emit isBlankChanged();
    emit isActiveChanged();
}

void InputResourceItem::setParamsRecourceMeta(const AudioResourceMeta& newMeta)
{
    requestToCloseNativeEditorView();

    m_currentInputParams.resourceMeta = newMeta;
    m_currentInputParams.configuration.clear();

    emit titleChanged();
    emit isBlankChanged();
    emit isActiveChanged();
    emit inputParamsChanged();

    requestToLaunchNativeEditorView();
}

QString InputResourceItem::title() const
{
    return audio::audioSourceName(m_currentInputParams).toQString();
}

bool InputResourceItem::isBlank() const
{
    return !m_currentInputParams.isValid();
}

bool InputResourceItem::isActive() const
{
    return m_currentInputParams.isValid();
}

bool InputResourceItem::hasNativeEditorSupport() const
{
    return muse::audio::hasNativeEditorSupport(m_currentInputParams.resourceMeta);
}

QVariantMap InputResourceItem::buildMuseMenuItem(const ResourceByVendorMap& resourcesByVendor) const
{
    QVariantList subItemsByType;

    // Vendor -> Pack -> Category -> Instruments
    using Instruments = std::vector<std::pair<std::string /*id*/, String /*name*/> >;
    using CategoryMap = std::map<String, Instruments>;
    using PackMap = std::map<String, CategoryMap>;
    using VendorMap = std::map<String, PackMap>;

    for (const auto& [_, metaList] : resourcesByVendor) {
        VendorMap vendorMap;

        for (const AudioResourceMeta& resourceMeta : metaList) {
            const muse::String& vendorName = resourceMeta.attributeVal(u"museVendorName");
            const muse::String& pack = resourceMeta.attributeVal(u"musePack");
            const muse::String& category = resourceMeta.attributeVal(u"museCategory");
            const muse::String& name = resourceMeta.attributeVal(u"museName");

            vendorMap[vendorName][pack][category].emplace_back(std::make_pair(resourceMeta.id, name));
        }

        for (const auto& [vendorName, packs] : vendorMap) {
            QVariantList subItemsByVendor;
            bool isCurrentVendor = false;

            for (const auto& [packName, categories] : packs) {
                QVariantList subItemsByPack;
                bool isCurrentPack = false;

                for (const auto& [categoryName, instruments] : categories) {
                    QVariantList subItemsByCategory;
                    bool isCurrentCategory = false;

                    for (const auto& [instId, instName] : instruments) {
                        bool isCurrentInstrument = m_currentInputParams.resourceMeta.id == instId;
                        QString itemId = makeMenuResourceItemId(AudioResourceType::MuseSamplerSoundPack, QString::fromStdString(instId));

                        subItemsByCategory << buildMenuItem(itemId, instName.toQString(), isCurrentInstrument);
                        isCurrentCategory = isCurrentCategory || isCurrentInstrument;
                    }

                    // Create submenu only if there are 2 or more categories
                    if (categories.size() > 1 && !categoryName.empty()) {
                        QString categoryString = categoryName.toQString();
                        subItemsByPack << buildMenuItem(categoryString,
                                                        categoryString,
                                                        isCurrentCategory,
                                                        subItemsByCategory,
                                                        /*includeInFilteredLists*/ false);
                    } else {
                        subItemsByPack << subItemsByCategory;
                    }

                    isCurrentPack = isCurrentPack || isCurrentCategory;
                }

                // Create submenu only if there are 2 or more packs
                if (packs.size() > 1 && !packName.empty()) {
                    QString packString = packName.toQString();
                    subItemsByVendor << buildMenuItem(packString,
                                                      packString,
                                                      isCurrentPack,
                                                      subItemsByPack,
                                                      /*includeInFilteredLists*/ false,
                                                      /*isFilterCategory*/ true);
                } else {
                    subItemsByVendor << subItemsByPack;
                }

                isCurrentVendor = isCurrentVendor || isCurrentPack;
            }

            if (!vendorName.empty()) {
                QString vendorString = vendorName.toQString();
                subItemsByType << buildMenuItem(vendorString,
                                                vendorString,
                                                isCurrentVendor,
                                                subItemsByVendor,
                                                /*includeInFilteredLists*/ false,
                                                /*isFilterCategory*/ true);
            } else {
                subItemsByType << subItemsByVendor;
            }
        }
    }

    return buildMenuItem(MUSE_MENU_ITEM_ID,
                         MUSE_MENU_ITEM_ID,
                         muse::audio::isResourceType(m_currentInputParams.resourceMeta,
                                                     muse::audio::AudioResourceType::MuseSamplerSoundPack),
                         subItemsByType,
                         /*includeInFilteredLists*/ false);
}

QVariantMap InputResourceItem::buildVstMenuItem(const ResourceByVendorMap& resourcesByVendor) const
{
    QVariantList subItemsByType;

    for (const auto& pair : resourcesByVendor) {
        QVariantList subItemsByVendor;

        for (const AudioResourceMeta& resourceMeta : pair.second) {
            QString resourceId = QString::fromStdString(resourceMeta.id);
            subItemsByVendor << buildMenuItem(makeMenuResourceItemId(muse::audio::resourceTypeFromString(resourceMeta.type), resourceId),
                                              resourceId,
                                              m_currentInputParams.resourceMeta.id == resourceMeta.id);
        }

        QString vendor = QString::fromStdString(pair.first);
        subItemsByType << buildMenuItem(vendor,
                                        vendor,
                                        m_currentInputParams.resourceMeta.vendor == pair.first,
                                        subItemsByVendor,
                                        /*includeInFilteredLists*/ false,
                                        /*isFilterCategory*/ true);
    }

    return buildMenuItem(VST_MENU_ITEM_ID,
                         VST_MENU_ITEM_ID,
                         muse::audio::isResourceType(m_currentInputParams.resourceMeta,
                                                     muse::audio::AudioResourceType::VstPlugin),
                         subItemsByType,
                         /*includeInFilteredLists*/ false);
}

QVariantMap InputResourceItem::buildSoundFontsMenuItem(const ResourceByVendorMap& resourcesByVendor) const
{
    // Get info about current resource
    const muse::String& currentSoundFontName = m_currentInputParams.resourceMeta.attributeVal(SOUNDFONT_NAME_ATTRIBUTE);
    std::optional<midi::Program> currentPreset = std::nullopt;
    {
        if (!currentSoundFontName.empty()) {
            bool bankOk = false, programOk = false;
            int currentPresetBank = m_currentInputParams.resourceMeta.attributeVal(PRESET_BANK_ATTRIBUTE).toInt(&bankOk);
            int currentPresetProgram = m_currentInputParams.resourceMeta.attributeVal(PRESET_PROGRAM_ATTRIBUTE).toInt(&programOk);

            if (bankOk && programOk) {
                currentPreset = midi::Program(currentPresetBank, currentPresetProgram);
            }
        }
    }

    // Group resources by SoundFont name
    std::map<muse::String, AudioResourceMetaList> resourcesBySoundFont;

    for (const auto& pair : resourcesByVendor) {
        for (const AudioResourceMeta& resourceMeta : pair.second) {
            const muse::String& soundFontName = resourceMeta.attributeVal(SOUNDFONT_NAME_ATTRIBUTE);

            resourcesBySoundFont[soundFontName].push_back(resourceMeta);
        }
    }

    // Sort SoundFonts by name and add them to the menu
    std::vector<muse::String> soundFonts;
    soundFonts.reserve(resourcesBySoundFont.size());
    for (const auto& pair : resourcesBySoundFont) {
        soundFonts.push_back(pair.first);
    }

    std::sort(soundFonts.begin(), soundFonts.end(), [](const muse::String& s1, const muse::String& s2) {
        return muse::strings::lessThanCaseInsensitive(s1, s2);
    });

    QVariantList soundFontItems;
    muse::String currentSoundFontId = muse::String::fromStdString(m_currentInputParams.resourceMeta.id);

    for (const muse::String& soundFont : soundFonts) {
        // currentSoundFontId will be equal to soundFont in the case of "choose automatically" for older files (this is a temporary fix)
        // See: https://github.com/musescore/MuseScore/pull/20316#issuecomment-1841326774
        bool isCurrentSoundFont = currentSoundFontName == soundFont || currentSoundFontId == soundFont;

        if (soundFont == MS_BASIC_SOUNDFONT_NAME) {
            soundFontItems << buildMsBasicMenuItem(resourcesBySoundFont[soundFont], isCurrentSoundFont, currentPreset);
        } else {
            soundFontItems << buildSoundFontMenuItem(soundFont, resourcesBySoundFont[soundFont], isCurrentSoundFont, currentPreset);
        }
    }

    return buildMenuItem(SOUNDFONTS_MENU_ITEM_ID,
                         muse::qtrc("playback", "SoundFonts"),
                         muse::audio::isResourceType(m_currentInputParams.resourceMeta,
                                                     muse::audio::AudioResourceType::FluidSoundfont),
                         soundFontItems,
                         /*includeInFilteredLists*/ false);
}

QVariantMap InputResourceItem::buildMsBasicMenuItem(const AudioResourceMetaList& availableResources, bool isCurrentSoundFont,
                                                    const std::optional<midi::Program>& currentPreset) const
{
    std::map<midi::Program, AudioResourceMeta> resourcesByProgram;
    AudioResourceMeta chooseAutomaticMeta;

    for (const AudioResourceMeta& resourceMeta : availableResources) {
        bool bankOk = false, programOk = false;
        int presetBank = resourceMeta.attributeVal(PRESET_BANK_ATTRIBUTE).toInt(&bankOk);
        int presetProgram = resourceMeta.attributeVal(PRESET_PROGRAM_ATTRIBUTE).toInt(&programOk);

        if (bankOk && programOk) {
            resourcesByProgram[midi::Program(presetBank, presetProgram)] = resourceMeta;
        } else {
            chooseAutomaticMeta = resourceMeta;
        }
    }

    std::function<QVariantMap(const MsBasicItem&, const QString&, bool&, bool&)> buildMsBasicItem
        = [&](const MsBasicItem& item, const QString& parentMenuId, bool& ok, bool& isCurrent) {
        ok = true;
        if (item.subItems.empty()) {
            auto it = resourcesByProgram.find(item.preset);
            if (it == resourcesByProgram.cend()) {
                LOGW() << "Preset specified in MS_BASIC_PRESET_CATEGORIES not found in SoundFont: bank " << item.preset.bank
                       << ", program " << item.preset.program;

                ok = false;
                return QVariantMap();
            }

            const AudioResourceMeta& resourceMeta = it->second;

            isCurrent = isCurrentSoundFont && currentPreset.has_value() && currentPreset.value() == item.preset;

            QString presetName = resourceMeta.attributeVal(PRESET_NAME_ATTRIBUTE);
            if (presetName.isEmpty()) {
                presetName = muse::qtrc("playback", "Bank %1, preset %2").arg(item.preset.bank).arg(item.preset.program);
            }

            return buildMenuItem(makeMenuResourceItemId(muse::audio::resourceTypeFromString(resourceMeta.type),
                                                        QString::fromStdString(resourceMeta.id)),
                                 presetName,
                                 isCurrent);
        }

        QString menuId = parentMenuId + "\\" + item.title + "\\menu";

        QVariantList subItems;

        for (const MsBasicItem& subItem : item.subItems) {
            bool _ok = false;
            bool isSubItemCurrent = false;

            QVariantMap menuItem = buildMsBasicItem(subItem, parentMenuId, _ok, isSubItemCurrent);
            if (!_ok) {
                continue;
            }

            // Temporary fix, see: https://github.com/musescore/MuseScore/issues/20142
            muse::String title = menuItem.value("title").toString();
            if (title.contains(muse::String(u"Expr."))) {
                continue;
            }

            subItems << menuItem;

            if (isSubItemCurrent) {
                isCurrent = true;
            }
        }

        return buildMenuItem(menuId,
                             item.title,
                             isCurrent,
                             subItems,
                             /*includeInFilteredLists*/ false);
    };

    QString menuId = MS_BASIC_SOUNDFONT_NAME.toQString() + "\\menu";

    QVariantList categoryItems;

    for (const MsBasicItem& category : MS_BASIC_PRESET_CATEGORIES) {
        bool ok = false;
        bool isCurrent = false;

        categoryItems << buildMsBasicItem(category, menuId, ok, isCurrent);
    }

    // Prepend the "Choose automatically" item
    categoryItems.prepend(buildSeparator());
    categoryItems.prepend(buildMenuItem(makeMenuResourceItemId(muse::audio::resourceTypeFromString(chooseAutomaticMeta.type),
                                                               QString::fromStdString(chooseAutomaticMeta.id)),
                                        muse::qtrc("playback", "Choose automatically"),
                                        isCurrentSoundFont && !currentPreset.has_value(),
                                        /*subItems*/ QVariantList(),
                                        /*includeInFilteredLists*/ false));

    return buildMenuItem(menuId,
                         MS_BASIC_SOUNDFONT_NAME,
                         isCurrentSoundFont,
                         categoryItems,
                         /*includeInFilteredLists*/ false,
                         /*isFilterCategory*/ true);
}

QVariantMap InputResourceItem::buildSoundFontMenuItem(const muse::String& soundFont,
                                                      const audio::AudioResourceMetaList& availableResources,
                                                      bool isCurrentSoundFont,
                                                      const std::optional<midi::Program>& currentPreset) const
{
    // Group resources by bank, and use this to sort them
    std::map<int, std::map<int, AudioResourceMeta> > resourcesByBank;
    AudioResourceMeta chooseAutomaticMeta;

    for (const AudioResourceMeta& resourceMeta : availableResources) {
        bool bankOk = false, programOk = false;
        int presetBank = resourceMeta.attributeVal(PRESET_BANK_ATTRIBUTE).toInt(&bankOk);
        int presetProgram = resourceMeta.attributeVal(PRESET_PROGRAM_ATTRIBUTE).toInt(&programOk);

        if (bankOk && programOk) {
            resourcesByBank[presetBank][presetProgram] = resourceMeta;
        } else {
            chooseAutomaticMeta = resourceMeta;
        }
    }

    QVariantList bankItems;

    for (const auto& bankPair : resourcesByBank) {
        bool isCurrentBank = isCurrentSoundFont && currentPreset.has_value() && currentPreset.value().bank == bankPair.first;

        QVariantList presetItems;

        for (const auto& presetPair : bankPair.second) {
            bool isCurrentPreset = isCurrentBank && currentPreset.value().program == presetPair.first;

            QString presetName = presetPair.second.attributeVal(PRESET_NAME_ATTRIBUTE);
            if (presetName.isEmpty()) {
                presetName = muse::qtrc("playback", "Preset %1").arg(presetPair.first);
            }

            QString itemId = makeMenuResourceItemId(AudioResourceType::FluidSoundfont, QString::fromStdString(presetPair.second.id));
            presetItems << buildMenuItem(itemId,
                                         presetName,
                                         isCurrentPreset);
        }

        bankItems << buildMenuItem(soundFont + u"\\" + muse::String::number(bankPair.first),
                                   muse::qtrc("playback", "Bank %1").arg(bankPair.first),
                                   isCurrentBank,
                                   presetItems,
                                   /*includeInFilteredLists*/ false);
    }

    // Prepend the "Choose automatically" item
    bankItems.prepend(buildSeparator());
    bankItems.prepend(buildMenuItem(makeMenuResourceItemId(muse::audio::resourceTypeFromString(chooseAutomaticMeta.type),
                                                           QString::fromStdString(chooseAutomaticMeta.id)),
                                    muse::qtrc("playback", "Choose automatically"),
                                    isCurrentSoundFont && !currentPreset.has_value(),
                                    /*subItems*/ QVariantList(),
                                    /*includeInFilteredLists*/ false));

    return buildMenuItem(soundFont + u"\\menu",
                         soundFont,
                         isCurrentSoundFont,
                         bankItems,
                         /*includeInFilteredLists*/ false,
                         /*isFilterCategory*/ true);
}

void InputResourceItem::updateAvailableResources(const AudioResourceMetaList& availableResources)
{
    m_availableResourceMap.clear();

    for (const AudioResourceMeta& meta : availableResources) {
        ResourceByVendorMap& resourcesByVendor = m_availableResourceMap[muse::audio::resourceTypeFromString(meta.type)];
        AudioResourceMetaList& resourcesMetaList = resourcesByVendor[meta.vendor];
        resourcesMetaList.push_back(meta);
    }

    for (auto& [type, resourcesByVendor] : m_availableResourceMap) {
        for (auto& [vendor, resourceMetaList] : resourcesByVendor) {
            sortResourcesList(resourceMetaList);
        }
    }
}
