/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>    *
 *   Copyright (C) 2010  Benoit Blancard <benblan@users.sourceforge.net>*
 *   Copyright (C) 2011  Bohdan Stelmakh <chamel@users.sourceforge.net> *
 *   Copyright (C) 2011  Joey Parrish <joey.parrish@gmail.com>          *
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

#include <stdio.h>
#include <assert.h>

#include "confmenu.h"
#include "app.h"
#include "menus/menumanager.h"
#include "menus/gamemenuid.h"
#include "core/gamecontroller.h"
#include "core/gamesession.h"
#include "utils/file.h"
#include "gfx/screen.h"
#include "system.h"

#define NAME_MAX_SIZE 16
#define MAX_COLOUR 8

int g_Colours[MAX_COLOUR] = { 6, 7, 14, 3, 11, 12, 13, 15 };


ConfMenu::ConfMenu(MenuManager *m) :
Menu(m, fs_game_menus::kMenuIdConf, fs_game_menus::kMenuIdMain, "mconfup.dat", "mconfout.dat") {
    isCachable_ = false;
    toAcceptLogo_ = 0;
    toAcceptColourId_ = 0;
    tempLogo_ = 0;
    tempColourId_ = 0;
    
    panelMsgId_ = addStatic(280, 32, 330, "#CONF_MAIN_MSG", FontManager::SIZE_2, true);
    
    logoButId_ = addOption(325, 65, 240, 20, "#CONF_COL_LOGO_BUT", FontManager::SIZE_2, MENU_NO_MENU, true, false, Sprite::MSPR_BULLET_D, Sprite::MSPR_BULLET_L);
    compNameButId_ = addOption(325, 90, 240, 20, "#CONF_COM_NAME_BUT", FontManager::SIZE_2, MENU_NO_MENU, true, false, Sprite::MSPR_BULLET_D, Sprite::MSPR_BULLET_L);
    userNameButId_ = addOption(325, 115, 240, 20, "#CONF_YOUR_NAME_BUT", FontManager::SIZE_2, MENU_NO_MENU, true, false, Sprite::MSPR_BULLET_D, Sprite::MSPR_BULLET_L);
    const bool ko = g_Ctx.currLanguage() == AppContext::KOREAN;
    const char *tabs[] = {"GENERAL", "GAMEPLAY", "CAMERA", "ASSISTS", "EXTRAS", "COMBAT KEYS", "DISPLAY"};
    const char *tabsKo[] = {"일반", "게임 조작", "화면 이동", "편의 기능", "추가 설정", "전투 단축키", "화면 설정"};
    for (int i = 0; i < 7; ++i)
        pages_[i] = addOption(40, 161 + i * 19, 207, 19, ko ? tabsKo[i] : tabs[i],
                              FontManager::SIZE_2, MENU_NO_MENU, true, false);
    classic_ = addOption(27, 298, 104, 26, ko ? "원작 조작" : "CLASSIC", FontManager::SIZE_2, MENU_NO_MENU);
    modern_ = addOption(140, 298, 120, 26, ko ? "현대식 조작" : "MODERN", FontManager::SIZE_2, MENU_NO_MENU);
    for (int i = 0; i < Preferences::Count; ++i) {
        int y = 162 + 24 * i;
        labels_[i] = addStatic(294, y + 3, "", FontManager::SIZE_2, false);
        decrease_[i] = addImageOption(464, y, Sprite::MSPR_LEFT_ARROW_D, Sprite::MSPR_LEFT_ARROW_L);
        values_[i] = addStatic(494, y + 3, 80, "", FontManager::SIZE_2, true);
        increase_[i] = addImageOption(574, y, Sprite::MSPR_RIGHT_ARROW_D, Sprite::MSPR_RIGHT_ARROW_L);
    }
    languageLabel_ = addStatic(294, 285, "#OPT_LANGUAGE", FontManager::SIZE_2, false);
    languageLeft_ = addImageOption(424, 282, Sprite::MSPR_LEFT_ARROW_D, Sprite::MSPR_LEFT_ARROW_L);
    languageValue_ = addStatic(454, 285, 120, "", FontManager::SIZE_2, true);
    languageRight_ = addImageOption(574, 282, Sprite::MSPR_RIGHT_ARROW_D, Sprite::MSPR_RIGHT_ARROW_L);
    extraLabel_ = addStatic(294, 309, "", FontManager::SIZE_2, false);
    extraLeft_ = addImageOption(464, 306, Sprite::MSPR_LEFT_ARROW_D, Sprite::MSPR_LEFT_ARROW_L);
    extraValue_ = addStatic(494, 309, 80, "", FontManager::SIZE_2, true);
    extraRight_ = addImageOption(574, 306, Sprite::MSPR_RIGHT_ARROW_D, Sprite::MSPR_RIGHT_ARROW_L);
    acceptButId_ = addOption(17, 347, 128, 25, "#MENU_ACC_BUT", FontManager::SIZE_2, MENU_NO_MENU);
    // Main menu button
    menuButId_ = addOption(500, 347,  128, 25, "#MENU_MAIN_BUT", FontManager::SIZE_2, fs_game_menus::kMenuIdMain);

    createPanels();

    // Sub panel Ok and Cancel buttons
    okButId_ = addOption(291, 122, 125, 23, "#CONF_OK_BUT", FontManager::SIZE_2, MENU_NO_MENU, false);
    cancelButId_ = addOption(476, 122, 123, 23, "#MENU_CANCEL_BUT", FontManager::SIZE_2, MENU_NO_MENU, false);

    toAcceptCmpNameTxtId_ = addStatic(32, 93, "", FontManager::SIZE_1, false);
    toAcceptUsrNameTxtId_ = addStatic(32, 115, "", FontManager::SIZE_1, false);

    currPanel_ = PNL_MAIN;

    // Initialize data for the buttons frame
    memset(butFrameData_, 255, 68 * 13);
    for (int i = 4; i < 66; i++) {
        butFrameData_[i + 0 * 68] = 16;
        butFrameData_[i + 11 * 68] = 16;
    }

    for (int j = 0; j < 12; j++) {
        butFrameData_[4 + j * 68] = 16;
        butFrameData_[66 + j * 68] = 16;
    }

    // Initialize data for the text field frame
    memset(tfFrameData_, 255, 136 * 13);

    for (int i = 4; i < 134; i++) {
        tfFrameData_[i + 0 * 136] = 16;
        tfFrameData_[i + 11 * 136] = 16;
    }

    for (int j = 0; j < 12; j++) {
        tfFrameData_[4 + j * 136] = 16;
        tfFrameData_[134 + j * 136] = 16;
    }
}

ConfMenu::~ConfMenu() {
}

void ConfMenu::createPanels() {
    // Color picker
    colStaticId_ = addStatic(475, 60, "#CONF_COL_TITLE", FontManager::SIZE_2, true);
    getStatic(colStaticId_)->setVisible(false);
    leftColButId_ = addImageOption(405, 58, Sprite::MSPR_LEFT_ARROW_D, Sprite::MSPR_LEFT_ARROW_L, false);
    rightColButId_ = addImageOption(435, 58, Sprite::MSPR_RIGHT_ARROW_D, Sprite::MSPR_RIGHT_ARROW_L, false);

    // Logo picker
    leftLogoButId_ = addImageOption(405, 94, Sprite::MSPR_LEFT_ARROW_D, Sprite::MSPR_LEFT_ARROW_L, false);
    rightLogoButId_ = addImageOption(435, 94, Sprite::MSPR_RIGHT_ARROW_D, Sprite::MSPR_RIGHT_ARROW_L, false);
    logoStaticId_ = addStatic(475, 96, "#CONF_LOGO_TITLE", FontManager::SIZE_2, true);
    getStatic(logoStaticId_)->setVisible(false);

    // Change names textfields
    pUserNameTF_ = addTextField(312, 79, 255, 21, FontManager::SIZE_2, NAME_MAX_SIZE);
    pCompNameTF_ = addTextField(312, 79, 255, 21, FontManager::SIZE_2, NAME_MAX_SIZE);
}

void ConfMenu::handleRender(DirtyList &dirtyList) {
    for (int i = 0; i < 7; ++i)
        g_Screen.drawRect(28, 164 + i * 19, 5, 14, i == page_ ? fs_cmn::kColorLightGreen : fs_cmn::kColorDarkGreen);
    if (page_ == 0) {
        const char *hints[] = {"LANGUAGE APPLIES ON NEXT LAUNCH", "LANGUE AU PROCHAIN DEMARRAGE",
                               "LINGUA AL PROSSIMO AVVIO", "SPRACHE AB NAECHSTEM START",
                               "언어는 다음 실행부터 적용됩니다"};
        getMenuFont(FontManager::SIZE_1)->drawText(294, 309, hints[g_Ctx.currLanguage()], true);
    }
    if (page_ == 6)
        getMenuFont(FontManager::SIZE_1)->drawText(294, 279,
            g_Ctx.currLanguage() == AppContext::KOREAN ? "화면 모드는 다음 실행부터 적용됩니다" :
            "SCREEN MODE APPLIES ON NEXT LAUNCH", true);
    Controls modern;
    modern.preset(true);
    const auto &opts = pending_.controls.options;
    g_Screen.drawRect(28, 325, 103, 2, opts == Controls{}.options ? fs_cmn::kColorLightGreen : fs_cmn::kColorDarkGreen);
    g_Screen.drawRect(141, 325, 118, 2, opts == modern.options ? fs_cmn::kColorLightGreen : fs_cmn::kColorDarkGreen);
    // Draw the current logo
    g_Screen.drawLogo(28, 22, toAcceptLogo_, g_Colours[toAcceptColourId_]);

    if (currPanel_ == PNL_LOGO) {
        // Draw the selected logo
        g_Screen.drawLogo(336, 55, tempLogo_, g_Colours[tempColourId_]);
    } else if (currPanel_ == PNL_CMPNM || currPanel_ == PNL_USRNM) {
        // draw a frame around the textfield
        g_Screen.scale2x(300, 77, 136, 13, tfFrameData_);
    }

    if (currPanel_ != PNL_MAIN) {
        // draw frame around ok and cancel buttons
        g_Screen.scale2x(283, 122, 68, 13, butFrameData_);
        g_Screen.scale2x(468, 122, 68, 13, butFrameData_);
    }
}

void ConfMenu::refreshSettings() {
    const bool ko = g_Ctx.currLanguage() == AppContext::KOREAN;
    const bool showExtra = page_ >= 2 && page_ <= 5;
    getStatic(extraLabel_)->setVisible(showExtra);
    getStatic(extraLabel_)->setText(page_ == 5 ? (ko ? "비상 전투" : "PANIC MODE") :
                                    page_ == 4 ? (ko ? "요원 길찾기 개선" : "AGENT ROUTING") :
                                    page_ == 2 ? (ko ? "와이드스크린" : "WIDESCREEN") :
                                                (ko ? "적 요원 방향" : "ENEMY ARROWS"));
    getStatic(extraValue_)->setVisible(showExtra);
    if (page_ == 5)
        getStatic(extraValue_)->setTextFormated("%c", binding_ == Controls::Panic ? '?' : pending_.controls.keys[Controls::Panic]-32);
    else getStatic(extraValue_)->setText(pending_.controls[extraSetting()] ? "#OPT_ON" : "#OPT_OFF");
    getOption(extraLeft_)->setVisible(showExtra);
    getOption(extraRight_)->setVisible(showExtra);
    static const char *names[] = {"ENGLISH", "FRANCAIS", "ITALIANO", "DEUTSCH", "한국어"};
    getStatic(languageLabel_)->setVisible(page_ == 0);
    getStatic(languageValue_)->setVisible(page_ == 0);
    getOption(languageLeft_)->setVisible(page_ == 0);
    getOption(languageRight_)->setVisible(page_ == 0);
    if (page_ == 0) getStatic(languageValue_)->setText(names[pending_.language]);
    static const char *general[] = {"#OPT_MUSIC", "#OPT_EFFECTS", "#OPT_UI", "#OPT_SPEED", "#OPT_INTRO"};
    static const char *en[] = {
        "TACTICAL PAUSE","SPEED KEYS","HOTKEYS","DOUBLE TAP","ESC MENU","CONFIRM",
        "SMOOTH PAN","KEYBOARD","MOUSE","EDGE WIDTH","SHIFT BOOST","DOUBLE TAP",
        "MINIMAP PAN","BOX SELECT","PATHS","HEALTH BARS","ALT MARKERS","AUTO SAVE",
        "EQUIP KEYS","REPORTS","QUICK SAVE","MAP ZOOM","MIDDLE DRAG","GROUP KEYS",
        "PREV WEAPON","NEXT WEAPON","MEDIKIT","SHIELD","STOP","HOLSTER"};
    static const char *kr[] = {
        "전술 일시정지","게임 속도 조절","전투 단축키","두 번 눌러 이동","일시정지 메뉴","위험 행동 확인",
        "연속 화면 이동","키보드 속도","마우스 속도","가장자리 범위","고속 이동 배율","두 번 누르기",
        "미니맵 이동","드래그 선택","이동 경로","체력 표시","Alt 강조 표시","자동 저장",
        "장비 단축키","연구와 세금 정보","빠른 저장 단축키","지도 확대","가운데 버튼 이동","그룹 단축키",
        "이전 무기","다음 무기","구급상자","에너지 실드","행동 중지","무기 해제"};
    for (int i = 0; i < Preferences::Count; ++i) {
        auto text = getStatic(values_[i]);
        const bool visible = page_ == 6 ? i < 5 : page_ != 0 || i < Preferences::Cutaway;
        getStatic(labels_[i])->setVisible(visible);
        text->setVisible(visible);
        getOption(decrease_[i])->setVisible(visible);
        getOption(increase_[i])->setVisible(visible);
        if (!visible) continue;
        if (page_ == 6) {
            const char *titles[] = {"SCREEN MODE","INDOORS","FOREGROUND","INTEGER SCALE","CLICK MARKER"};
            const char *titlesKo[] = {"화면 모드","실내 건물","시야 가림","정수 배율","클릭 위치 표시"};
#ifdef __APPLE__
            const char *modes[] = {"WINDOW","NATIVE","BORDERLESS"};
            const char *modesKo[] = {"창 모드","네이티브","무테 전체"};
#else
            const char *modes[] = {"WINDOW","FULL"};
            const char *modesKo[] = {"창 모드","전체 화면"};
#endif
            const char *styles[] = {"CLASSIC","FADE","HIDE"};
            const char *stylesKo[] = {"원작","반투명","숨김"};
            getStatic(labels_[i])->setText(ko ? titlesKo[i] : titles[i]);
            int style = i == 1 ? pending_.value[Preferences::Cutaway] : pending_.foreground;
            if (i == 0) text->setText(ko ? modesKo[pending_.startup] : modes[pending_.startup]);
            else if (i == 3) text->setText(pending_.integerScale ? "#OPT_ON" : "#OPT_OFF");
            else if (i == 4) text->setText(pending_.controls[Controls::ClickMarker] ? "#OPT_ON" : "#OPT_OFF");
            else text->setText(ko ? stylesKo[style] : styles[style]);
            continue;
        }
        int v = pending_.value[i];
        int id = (page_ - 1) * Preferences::Count + i;
        getStatic(labels_[i])->setText(page_ == 0 ? general[i] : ko ? kr[id] : en[id]);
        if (page_ == 5) {
            text->setTextFormated("%c", binding_ == i ? '?' : pending_.controls.keys[i] - 'a' + 'A');
        } else if (page_) {
            v = pending_.controls.options[id];
            if (id == Controls::KeyboardRate || id == Controls::EdgeRate) text->setTextFormated("%d%%", v);
            else if (id == Controls::Margin && v) text->setTextFormated("%dPX", v);
            else if (id == Controls::Boost) text->setTextFormated("%dX", v);
            else if (id == Controls::TapMs) text->setTextFormated("%dMS", v);
            else text->setText(v ? "#OPT_ON" : "#OPT_OFF");
        } else if (i <= Preferences::Interface) text->setTextFormated("%d%%", v);
        else if (i == Preferences::Transition && v) text->setTextFormated("%dX", v);
        else text->setText(v ? "#OPT_ON" : "#OPT_OFF");
    }
    needRendering();
}

void ConfMenu::handleShow() {
    page_ = 0;
    binding_ = -1;
    // Keep the controls legible against the animated artwork.
    g_Screen.drawRect(18, 157, 252, 174, fs_cmn::kColorDarkGreen);
    g_Screen.drawRect(20, 159, 248, 170, fs_cmn::kColorBlack);
    g_Screen.drawRect(280, 157, 334, 174, fs_cmn::kColorDarkGreen);
    g_Screen.drawRect(282, 159, 330, 170, fs_cmn::kColorBlack);
    menu_manager_->saveBackground();
    pending_ = g_Ctx.preferences;
    refreshSettings();

    toAcceptLogo_ = g_Session.getLogo();

    for (unsigned int i = 0; i < sizeof(g_Colours) / sizeof(int); i++) {
        if (g_Colours[i] == g_Session.getLogoColour())
            toAcceptColourId_ = i;
    }

    getStatic(toAcceptUsrNameTxtId_)->setText(g_Session.getUserName());
    getStatic(toAcceptCmpNameTxtId_)->setText(g_Session.getCompanyName());

    g_System.showCursor();
}

void ConfMenu::handleLeave() {
    g_App.applyVolumes(g_Ctx.preferences);
    showMainPanel();

    g_System.hideCursor();
}

void ConfMenu::handleAction(const int actionId, void *ctx, const int modKeys) {
    if (currPanel_ == PNL_MAIN) {
        binding_ = -1;
        getStatic(panelMsgId_)->setText("#CONF_MAIN_MSG");
        for (int i = 0; i < 7; ++i) {
            if (actionId == pages_[i]) {
                page_ = i;
                refreshSettings();
                return;
            }
        }
        if (page_ == 0 && (actionId == languageLeft_ || actionId == languageRight_)) {
            constexpr int count = AppContext::LANGUAGE_COUNT;
            const int dir = actionId == languageLeft_ ? -1 : 1;
            pending_.language = (pending_.language + dir + count) % count;
            refreshSettings();
            return;
        }
        if (actionId == extraLeft_ || actionId == extraRight_) {
            if (page_ == 5) {
                binding_ = Controls::Panic;
                getStatic(panelMsgId_)->setText(g_Ctx.currLanguage() == AppContext::KOREAN ?
                    "문자 키 입력 / ESC 취소" : "PRESS LETTER / ESC CANCEL");
            }
            else pending_.controls.adjust(extraSetting(), 1);
            refreshSettings();
            return;
        }
        if (actionId == classic_ || actionId == modern_) {
            pending_.controls.preset(actionId == modern_);
            pending_.foreground = pending_.value[Preferences::Cutaway] =
                actionId == modern_ ? Preferences::Fade : Preferences::Original;
            page_ = 1;
            refreshSettings();
            return;
        }
    }
    for (int i = 0; i < Preferences::Count; ++i) {
        if (actionId != decrease_[i] && actionId != increase_[i]) continue;
        if (currPanel_ != PNL_MAIN) return;
        int dir = actionId == decrease_[i] ? -1 : 1;
        if (page_) {
            if (page_ == 6) {
#ifdef __APPLE__
                constexpr int modes = 3;
#else
                constexpr int modes = 2;
#endif
                if (i == 0) pending_.startup = (pending_.startup + dir + modes) % modes;
                if (i == 1) pending_.adjust(Preferences::Cutaway, dir);
                if (i == 2) pending_.foreground = (pending_.foreground + dir + 3) % 3;
                if (i == 3) pending_.integerScale = !pending_.integerScale;
                if (i == 4) pending_.controls.adjust(Controls::ClickMarker, dir);
            } else if (page_ == 5) {
                binding_ = i;
                getStatic(panelMsgId_)->setText(g_Ctx.currLanguage() == AppContext::KOREAN ?
                    "문자 키 입력 / ESC 취소" : "PRESS LETTER / ESC CANCEL");
            } else pending_.controls.adjust((page_ - 1) * Preferences::Count + i, dir);
            refreshSettings();
            return;
        }
        pending_.adjust(i, dir);
        refreshSettings();
        if (i <= Preferences::Interface) g_App.applyVolumes(pending_);
        if (i == Preferences::Interface) g_App.gameSounds().play(snd::MENU_CHANGE);
        return;
    }
    if (actionId == logoButId_) {
        showLogoPanel();
    } else if (actionId == userNameButId_) {
        showUserNamePanel();
    } else if (actionId == compNameButId_) {
        showCompanyNamePanel();
    } else if (actionId == leftColButId_) {
        tempColourId_--;
        if (tempColourId_ < 0) {
            tempColourId_ = MAX_COLOUR - 1;
        }
        redrawPanel();
    } else if (actionId == rightColButId_) {
        tempColourId_ = (tempColourId_ + 1) % MAX_COLOUR;
        redrawPanel();
    } else if (actionId == leftLogoButId_) {
        tempLogo_--;
        if (tempLogo_ < 0 ) {
            tempLogo_ = g_Screen.numLogos() - 1;
        }
        redrawPanel();
    } else if (actionId == rightLogoButId_) {
        tempLogo_ = (tempLogo_ + 1) % g_Screen.numLogos();
        redrawPanel();
    } else if (actionId == okButId_) {
        if (currPanel_ == PNL_LOGO) {
            toAcceptColourId_ = tempColourId_;
            toAcceptLogo_ = tempLogo_;
        } else if (currPanel_ == PNL_USRNM) {
            getStatic(toAcceptUsrNameTxtId_)->setText(pUserNameTF_->getText().c_str());
        } else {
            getStatic(toAcceptCmpNameTxtId_)->setText(pCompNameTF_->getText().c_str());
        }
        redrawLogo();
        showMainPanel();
    } else if (actionId == cancelButId_) {
        showMainPanel();
    } else if (actionId == acceptButId_) {
        if (!g_App.savePreferences(pending_)) {
            getStatic(panelMsgId_)->setText("#OPT_FAILED");
            return;
        }
        // Effectively change the user's informations
        g_gameCtrl.change_user_infos(getStatic(toAcceptCmpNameTxtId_)->getText().c_str(),
            getStatic(toAcceptUsrNameTxtId_)->getText().c_str(),
            toAcceptLogo_,
            g_Colours[toAcceptColourId_]);
        menu_manager_->gotoMenu(fs_game_menus::kMenuIdMain);
    }
}

bool ConfMenu::handleUnknownKey(Key key, const int modKeys) {
    if (binding_ >= 0) {
        if (key.repeat) return true;
        if (key.keyFunc != KFC_ESCAPE && !pending_.controls.bind(binding_, key.unicode)) {
            getStatic(panelMsgId_)->setText(g_Ctx.currLanguage() == AppContext::KOREAN ?
                "예약 또는 중복 키" : "RESERVED OR DUPLICATE");
            return true;
        }
        if (key.keyFunc != KFC_ESCAPE) pending_.controls.options[Controls::Shortcuts] = 1;
        binding_ = -1;
        getStatic(panelMsgId_)->setText("#CONF_MAIN_MSG");
        refreshSettings();
        return true;
    }
    if (currPanel_ != PNL_MAIN) {
        if (key.keyFunc == KFC_ESCAPE) {
            showMainPanel();
            return true;
        } else if (key.keyFunc == KFC_RETURN) {
            if (currPanel_ == PNL_LOGO) {
                toAcceptColourId_ = tempColourId_;
                toAcceptLogo_ = tempLogo_;
            } else if (currPanel_ == PNL_USRNM) {
                getStatic(toAcceptUsrNameTxtId_)->setText(pUserNameTF_->getText().c_str());
            } else {
                getStatic(toAcceptCmpNameTxtId_)->setText(pCompNameTF_->getText().c_str());
            }
            redrawLogo();
            showMainPanel();
            return true;
        }
    }

    return false;
}

void ConfMenu::showMainPanel() {
    getOption(logoButId_)->setVisible(true);
    getOption(userNameButId_)->setVisible(true);
    getOption(compNameButId_)->setVisible(true);
    getStatic(panelMsgId_)->setText("#CONF_MAIN_MSG");

    getOption(okButId_)->setVisible(false);
    getOption(cancelButId_)->setVisible(false);
    getOption(acceptButId_)->setWidgetEnabled(true);
    getOption(menuButId_)->setWidgetEnabled(true);

    if (currPanel_ == PNL_LOGO) {
        getOption(leftColButId_)->setVisible(false);
        getOption(rightColButId_)->setVisible(false);
        getOption(leftLogoButId_)->setVisible(false);
        getOption(rightLogoButId_)->setVisible(false);

        getStatic(colStaticId_)->setVisible(false);
        getStatic(logoStaticId_)->setVisible(false);
    } else if (currPanel_ == PNL_USRNM) {
        pUserNameTF_->setVisible(false);
        pUserNameTF_->setText("");
        captureInputBy(NULL);
    } else if (currPanel_ == PNL_CMPNM) {
        pCompNameTF_->setVisible(false);
        pCompNameTF_->setText("");
        captureInputBy(NULL);
    }

    redrawPanel();
    currPanel_ = PNL_MAIN;
}

void ConfMenu::hideMainPanel() {
    getOption(logoButId_)->setVisible(false);
    getOption(userNameButId_)->setVisible(false);
    getOption(compNameButId_)->setVisible(false);

    getOption(acceptButId_)->setWidgetEnabled(false);
    getOption(menuButId_)->setWidgetEnabled(false);

    redrawPanel();
}

void ConfMenu::showLogoPanel() {
    currPanel_ = PNL_LOGO;
    getStatic(panelMsgId_)->setText("#CONF_COL_LOGO_MSG");
    getOption(leftColButId_)->setVisible(true);
    getOption(rightColButId_)->setVisible(true);
    getOption(leftLogoButId_)->setVisible(true);
    getOption(rightLogoButId_)->setVisible(true);

    getOption(okButId_)->setVisible(true);
    getOption(cancelButId_)->setVisible(true);

    getStatic(colStaticId_)->setVisible(true);
    getStatic(logoStaticId_)->setVisible(true);

    tempColourId_ = toAcceptColourId_;
    tempLogo_ = toAcceptLogo_;

    hideMainPanel();
}

void ConfMenu::showUserNamePanel() {
    currPanel_ = PNL_USRNM;
    getStatic(panelMsgId_)->setText("#CONF_YOUR_NAME_MSG");

    pUserNameTF_->setText(getStatic(toAcceptUsrNameTxtId_)->getText().c_str());
    pUserNameTF_->setVisible(true);
    captureInputBy(pUserNameTF_);

    getOption(okButId_)->setVisible(true);
    getOption(cancelButId_)->setVisible(true);

    hideMainPanel();
}

void ConfMenu::showCompanyNamePanel() {
    currPanel_ = PNL_CMPNM;
    getStatic(panelMsgId_)->setText("#CONF_COM_NAME_MSG");

    pCompNameTF_->setText(getStatic(toAcceptCmpNameTxtId_)->getText().c_str());
    pCompNameTF_->setVisible(true);
    captureInputBy(pCompNameTF_);

    getOption(okButId_)->setVisible(true);
    getOption(cancelButId_)->setVisible(true);

    hideMainPanel();
}
