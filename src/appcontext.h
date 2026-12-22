/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>    *
 *   Copyright (C) 2013  Benoit Blancard <benblan@users.sourceforge.net>*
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

#ifndef CORE_APPCONTEXT_H_
#define CORE_APPCONTEXT_H_

#include "common.h"
#include "utils/configfile.h"
#include <array>

struct Controls {
    enum Setting {
        Tactical, Speed, Shortcuts, DoubleTap, PauseMenu, Confirm,
        Pan, KeyboardRate, EdgeRate, Margin, Boost, TapMs,
        MiniPan, BoxSelect, Paths, Health, Highlight, Autosave,
        Equipment, Reports, Quick, Zoom, Middle, GroupKeys,
        EnemyArrows, Widescreen, Routing, ClickMarker,
        Count
    };
    enum Binding { Previous, Next, Heal, Shield, Stop, Holster, Panic, KeyCount };
    std::array<int, Count> options = {0,0,0,0,0,0, 0,100,100,12,2,300, 0,0,0,0,0,0};
    std::string keys = "qehgxzr";
    int operator[](Setting id) const { return options[id]; }
    void preset(bool modern);
    void adjust(int id, int direction);
    void read(const ConfigFile &conf);
    void write(ConfigFile &conf) const;
    bool bind(int id, int key);
};

struct Preferences {
    Controls controls;
    int language = 0; // Saved language for the next launch.
    bool integerScale = false;
    enum Display { Windowed, Native, Borderless };
    enum Visibility { Original, Fade, Hide };
    int startup = Windowed, foreground = Original;
    enum Row { Music, Effects, Interface, Transition, Intro, Cutaway, Count };
    std::array<int, Count> value = {50, 70, 20, 2, 0, Original};
    void read(const ConfigFile &conf);
    void write(ConfigFile &conf) const;
    void adjust(int row, int direction);
};

/*!
 * This class stores application level parameters.
 */
class AppContext : public Singleton < AppContext > {
public:
    /*!
     * Available language in the game.
     */
    enum FS_Lang {
        ENGLISH = 0,
        FRENCH = 1,
        ITALIAN = 2,
        GERMAN = 3,
        KOREAN = 4
    };
    static constexpr int LANGUAGE_COUNT = KOREAN + 1;

    AppContext();
    ~AppContext();

    bool isFullScreen() { return fullscreen_; }
    void setFullScreen(bool isFull) { fullscreen_ = isFull; }
    int windowScale = 2;
    Preferences preferences;

    bool isPlayIntro() { return playIntro_; }
    void setPlayIntro(bool doPlay) { playIntro_ = doPlay; }

    void setTimeForClick(int32 time) { time_for_click_ = time; }
    int32 getTimeForClick() { return time_for_click_; }

    bool setLanguage(FS_Lang lang);
    FS_Lang currLanguage(void) {return curr_language_; }
    std::string getMessage(const std::string & id);
    void getMessage(const std::string & id, std::string & msg);
    
private:
    /*! True means the game will run in fullscreen. */
    bool fullscreen_;
    /*! True means the intro will be played.*/
    bool playIntro_;
    /*! Time range between mouse up and down that is treated as click,
     * if it will be longer it will be treated as dragging
    */
    int32 time_for_click_;
    /*! Language file. */
    ConfigFile  *language_;
    FS_Lang curr_language_;
};

#define g_Ctx   AppContext::singleton()

#endif // CORE_APPCONTEXT_H_
