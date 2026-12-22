/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2012  Benoit Blancard <benblan@users.sourceforge.net>*
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> *
 *                                                                      *
 *    This program is free software;  you can redistribute it and / or  *
 *  modify it  under the  terms of the  GNU General  Public License as  *
 *  published by the Free Software Foundation; either version 2 of the  *
 *  License, or (at your option) any later version.                     *
 *                                                                      *
 *    This program is  distributed in the hope that it will be useful,  *
 *  but WITHOUT  ANY WARRANTY;  without even  the implied  warranty of  *
 *  MERCHANTABILITY  or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU  *
 *  General Public License for more details.                            *
 *                                                                      *
 *    You can view the GNU  General Public License, online, at the GNU  *
 *  project's  web  site;  see <http://www.gnu.org/licenses/gpl.html>.  *
 *  The full text of the license is also included in the file COPYING.  *
 *                                                                      *
 ************************************************************************/

#include <stdlib.h>
#include <string>

#include "core/missionbriefing.h"
#include "core/gamesession.h"
#include "map.h"

#include "utils/configfile.h"
#include "utils/file.h"
#include "utils/utf8.h"
#include <sstream>

const int MissionBriefing::kMaxInfos = MAX_INFOS;
const int MissionBriefing::kMaxEnht = MAX_ENHT;

MissionBriefing::MissionBriefing() {
    i_nb_infos_ = 0;
    i_nb_enhts_ = 0;
    p_minimap_ = NULL;

    for (int i = 0; i < kMaxInfos; i++) {
        a_info_costs_[i] = 0;
    }

    for (int i = 0; i < kMaxEnht; i++) {
        a_enhts_costs_[i] = 0;
    }
}

MissionBriefing::~MissionBriefing() {
    delete p_minimap_;
}

void MissionBriefing::loadKoreanText(int mission) {
    std::string translated[MAX_INFOS];
    try {
        // Rebellions in the 29 initially controlled territories reuse the
        // original campaign briefings, even when running from DATADISK.
        const ConfigFile file(File::dataFullPath(File::isRevolt() && GameSession::isRevoltMission(mission)
            ? "lang/briefings_revolt.ko" : "lang/briefings.ko"));
        for (int i = 0; i <= i_nb_infos_; ++i) {
            char key[32];
            snprintf(key, sizeof(key), "M%02d_%d", mission, i);
            std::string &body = translated[i];
            if (!file.readInto(body, key) || body.empty() || !utf8::is_valid(body.begin(), body.end()))
                return;
            body += "\n\n";
        }
    } catch (const ConfigFile::file_not_found &) {
        return;
    }
    for (int i = 0; i <= i_nb_infos_; ++i) a_briefing_[i].swap(translated[i]);
    utf8_ = true;
}

/*!
 * Loads briefing text, infos and enhancement from a mission file.
 * The file is divided in three sections : infos, enhancement and briefing.
 * Each section is separated by the '|' character.
 * Each string in a section is separated with an EOL.
 * \param missData
 * \param size
 */
bool MissionBriefing::loadBriefing(uint8 * missData, int size) {
    if (!missData || size <= 0) return false;
    std::string text(reinterpret_cast<char *>(missData), size);
    size_t start = 0;
    auto readCosts = [&](int *costs, int &count, int limit, char *flags) {
        count = 0;
        while (start < text.size() && text[start] != '|') {
            size_t end = text.find('\n', start);
            if (end == std::string::npos || count >= limit) return false;
            // Enhancement prices can have an O or A suffix.
            std::istringstream price(text.substr(start, end - start));
            int value;
            if (!(price >> value) || value < 0) return false;
            if (flags) {
                flags[count] = 0;
                char flag;
                if (price >> flag) {
                    if (flag != 'O' && flag != 'A') return false;
                    flags[count] = flag;
                }
            }
            costs[count++] = value;
            start = end + 1;
        }
        if (start >= text.size()) return false;
        ++start;
        if (start < text.size() && text[start] == '\n') ++start;
        return true;
    };
    if (!readCosts(a_info_costs_, i_nb_infos_, MAX_INFOS - 1, nullptr) ||
        !readCosts(a_enhts_costs_, i_nb_enhts_, MAX_ENHT, enhancementFlags_)) return false;

    if (start >= text.size()) return false;
    // Some original French/Italian files have fewer sections than prices.
    // Keep the price indices stable and leave absent sections empty.
    for (int i = 0; i <= i_nb_infos_; ++i) {
        std::string &body = a_briefing_[i];
        body.clear();
        if (start >= text.size()) continue;
        // Keep surplus sections with the last level (Plus missions 06/08).
        size_t end = i == i_nb_infos_ ? std::string::npos : text.find('|', start);
        body = text.substr(start, end - start);
        start = end == std::string::npos ? text.size() : end + 1;
        if (start < text.size() && text[start] == '\n') ++start;
        for (char &ch : body) {
            if (ch == '|') ch = '\n';
        }
        // Join wrapped lines, preserving paragraph breaks.
        for (size_t j = 1; j + 1 < body.size(); ++j) {
            if (body[j] == '\n' && body[j-1] != '\n' && body[j+1] != '\n')
                body[j] = ' ';
        }
    }

    return true;
}

/*!
 * This method creates the minimap from the given map.
 * Then it creates a minimap overlay that tells for each tile
 * whether there is an agent (our/enemy) on it or not.
 * \param p_map The big map used to create the minimap
 * \param level_data Mission infos to create the overlay
 */
void MissionBriefing::init_minimap(Map *p_map, LevelData::LevelDataAll &level_data) {
    // Create the minimap
    p_minimap_ = new MiniMap(p_map);

    // Then create the minimap overlay
    // First, put zero every where
    memset(minimap_overlay_, MiniMap::kOverlayNone, 128*128);

    // We use 2 infos to create the overlay: by ped offset or by weapon offset
    // - if weapon has owner we look into type/index of
    // owner to define our/enemy type; 
    // original map overlay is a 16384x2 array(container), only using map size 
    // we can correctly use our minimap_overlay_; 
    // our agent = 1, enemy agent = 2, tile doesn't have ped = 0
    for (uint32 i = 0; i < (128*128); i++) {
        uint32 pin = READ_LE_UINT16(level_data.map.objs + i * 2);
        if (pin >= 0x0002 && pin < 0x5C02) {  // Pointing to the Pedestrian section
            if (pin >= 0x0002 && pin < 0x02e2) {  // Pointing to one of our agents
                minimap_overlay_[i] = MiniMap::kOverlayOurAgent;
            } else {
                LevelData::People ped = level_data.people[(pin - 2) / 92];
                if (ped.type_ped == 2) { // We take only agent type
                    minimap_overlay_[i] = MiniMap::kOverlayEnemyAgent;
                }
            }
        } else if (pin >= 0x9562 && pin < 0xDD62) {  // Pointing to the Weapon section
            pin = (pin - 0x9562) / 36; // 36 = weapon data size
            LevelData::Weapons & wref = level_data.weapons[pin];
            if (wref.desc == 0x05) {
                pin = READ_LE_UINT16(wref.offset_owner);
                if (pin >= 2 && pin < 0x5C02) {
                    pin = (pin - 2) / 92; // 92 = ped data size
                    if (pin > 7) {
                        LevelData::People ped = level_data.people[pin];
                        if (ped.type_ped == 2) {
                            minimap_overlay_[i] = MiniMap::kOverlayEnemyAgent;
                        }
                    } else {
                        // from 0 to 7 are our agents
                        minimap_overlay_[i] = MiniMap::kOverlayOurAgent;
                    }
                }
            }
        }
    }
}

/*!
 * \return - not present, 1 - our agent, 2 - enemy agent
 */
uint8 MissionBriefing::getMinimapOverlay(int x, int y) {
    return minimap_overlay_[x + y * p_minimap_->max_x()];
}
