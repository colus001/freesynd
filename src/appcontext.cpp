/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2013  Benoit Blancard <benblan@users.sourceforge.net>*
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

#include "appcontext.h"
#include <algorithm>

static const char *volumeKeys[] = {"music_volume", "effects_volume", "ui_volume"};

namespace {
struct Range { const char *key; int min, max, step; };
constexpr Range ranges[] = {
    {"tactical_pause",0,1,1}, {"speed_keys",0,1,1}, {"shortcuts",0,1,1},
    {"double_tap",0,1,1}, {"pause_menu",0,1,1}, {"confirm_actions",0,1,1},
    {"continuous_scroll",0,1,1}, {"keyboard_scroll",25,300,25}, {"edge_scroll",25,300,25},
    {"edge_pixels",0,24,2}, {"scroll_boost",1,4,1}, {"double_tap_ms",150,600,50},
    {"minimap_pan",0,1,1}, {"box_selection",0,1,1}, {"show_paths",0,1,1},
    {"health_bars",0,1,1}, {"highlight_items",0,1,1}, {"autosave",0,1,1},
    {"equipment_keys",0,1,1}, {"campaign_reports",0,1,1}, {"quick_save_keys",0,1,1},
    {"map_zoom",0,1,1}, {"middle_drag",0,1,1}, {"group_keys",0,1,1},
    {"enemy_arrows",0,1,1}, {"widescreen",0,1,1}, {"agent_routing",0,1,1},
    {"click_marker",0,1,1}
};
static_assert(sizeof(ranges)/sizeof(*ranges) == Controls::Count);
}

void Controls::preset(bool modern) {
    *this = Controls{};
    if (modern)
        for (int i = 0; i < Count; ++i)
            if (ranges[i].max == 1) options[i] = 1;
}

void Controls::adjust(int id, int direction) {
    const auto &r = ranges[id];
    options[id] = r.max == 1 ? !options[id] :
        std::clamp(options[id] + direction * r.step, r.min, r.max);
}

bool Controls::bind(int id, int key) {
    if (id < 0 || id >= KeyCount || key < 'a' || key > 'z' ||
        std::string("wasdp").find(char(key)) != std::string::npos) return false;
    auto other = keys.find(char(key));
    if (other != std::string::npos && other != size_t(id)) return false;
    keys[id] = char(key);
    return true;
}

void Controls::read(const ConfigFile &conf) {
    for (int i = 0; i < Count; ++i) {
        const auto &r = ranges[i];
        if (i == ClickMarker) options[i] = options[Paths];
        options[i] = r.max == 1 ? int(conf.read(r.key, bool(options[i]))) :
            std::clamp(conf.read(r.key, options[i]), r.min, r.max);
    }
    auto saved = conf.read("combat_keys", keys);
    if (saved.size() == Panic) {
        for (char key : std::string("rtbyuvin"))
            if (saved.find(key) == std::string::npos) { saved += key; break; }
    }
    if (saved.size() != KeyCount) return;
    Controls candidate;
    candidate.keys.assign(KeyCount, ' ');
    for (int i = 0; i < KeyCount; ++i)
        if (!candidate.bind(i, saved[i])) return;
    keys = candidate.keys;
}

void Controls::write(ConfigFile &conf) const {
    for (int i = 0; i < Count; ++i) {
        if (ranges[i].max == 1) conf.add(ranges[i].key, bool(options[i]));
        else conf.add(ranges[i].key, options[i]);
    }
    conf.add("combat_keys", keys);
}

void Preferences::read(const ConfigFile &conf) {
    controls.read(conf);
    language = conf.read("language", 0);
    if (language < 0 || language >= AppContext::LANGUAGE_COUNT)
        language = AppContext::ENGLISH;
    integerScale = conf.read("integer_scale", false);
    for (int i = Music; i <= Interface; ++i)
        value[i] = std::clamp(conf.read(volumeKeys[i], value[i]), 0, 100);
    int speed = conf.read("menu_speed", 2);
    value[Transition] = (speed == 0 || speed == 1 || speed == 4) ? speed : 2;
    value[Intro] = conf.read("play_intro", false);
    const int legacy = conf.read("building_cutaway", false) ? Fade : Original;
    value[Cutaway] = std::clamp(conf.read("indoor_display", legacy), 0, 2);
    foreground = std::clamp(conf.read("foreground_display", legacy), 0, 2);
    startup = conf.read("fullscreen", false) ? Native : Windowed;
#ifdef __APPLE__
    if (startup && conf.read("borderless", false)) startup = Borderless;
#endif
}

void Preferences::write(ConfigFile &conf) const {
    controls.write(conf);
    conf.add("language", language);
    conf.add("integer_scale", integerScale);
    for (int i = Music; i <= Interface; ++i) conf.add(volumeKeys[i], value[i]);
    conf.add("menu_speed", value[Transition]);
    conf.add("play_intro", bool(value[Intro]));
    conf.add("building_cutaway", bool(value[Cutaway]));
    conf.add("indoor_display", value[Cutaway]);
    conf.add("foreground_display", foreground);
    conf.add("fullscreen", startup != Windowed);
#ifdef __APPLE__
    conf.add("borderless", startup == Borderless);
#endif
}

void Preferences::adjust(int row, int direction) {
    int &v = value[row];
    if (row <= Interface) v = std::clamp(v + direction * 10, 0, 100);
    else if (row == Transition)
        v = direction > 0 ? std::min(4, v ? v * 2 : 1) : v / 2;
    else if (row == Cutaway) v = (v + direction + 3) % 3;
    else v = !v;
}
#include "utils/file.h"
#include "utils/log.h"

AppContext::AppContext() { 
    time_for_click_ = 80; 
    fullscreen_ = false;
    playIntro_ = true;
    language_ = NULL;
}

AppContext::~AppContext() { 
    if (language_) {
        delete language_;
        language_ = NULL;
    }
}

bool AppContext::setLanguage(FS_Lang lang) {
    std::string filename(File::dataFullPath("lang/"));
    switch (lang) {
        case ENGLISH:
            filename.append("english.lng");
            break;
        case FRENCH:
            filename.append("french.lng");
            break;
        case ITALIAN:
            filename.append("italian.lng");
            break;
        case GERMAN:
            filename.append("german.lng");
            break;
        case KOREAN:
            filename.append("korean.lng");
            break;
        default:
            filename.append("english.lng");
            lang = ENGLISH;
            break;
    }

    try {
        auto *loaded = new ConfigFile(filename);
        delete language_;
        language_ = loaded;
        curr_language_ = lang;
        return true;
    } catch (...) {
        printf("ERROR : Unable to load language file %s.\n", filename.c_str());
        return false;
    }
}

std::string AppContext::getMessage(const std::string & id) {
    std::string msg;
    getMessage(id, msg);
    return msg;
}

void AppContext::getMessage(const std::string & id, std::string & msg) {
    if (!language_ || !language_->readInto(msg, id)) {
        msg = "?";
    }
}
