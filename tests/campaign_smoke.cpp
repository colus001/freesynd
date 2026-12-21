// Integration test using a private installation and a disposable save directory.
#include "app.h"
#include "core/gamecontroller.h"
#include "core/gamesession.h"
#include "core/missionbriefing.h"
#include "menus/gamemenuid.h"
#include "menus/briefmenu.h"
#include "menus/maprenderer.h"
#include "menus/confmenu.h"
#include "mission.h"
#include "model/shot.h"
#include "model/squad.h"
#include "ped.h"
#include "utils/file.h"
#include <cassert>
#include <cmath>
#include <memory>
#include <iostream>
#include <set>

#undef main
class PreferencesTest : public ConfMenu {
public:
    using ConfMenu::ConfMenu;
    void check(const char *ini) {
        auto original = g_Ctx.preferences;
        handleShow();
        handleAction(decrease_[Preferences::Effects], nullptr, 0);
        assert(g_App.gameSounds().getVolume() == 60 * 128 / 100);
        handleLeave();
        assert(g_App.gameSounds().getVolume() == 70 * 128 / 100);
        handleShow();
        for (int i = 0; i < Preferences::Count; ++i)
            handleAction(decrease_[i], nullptr, 0);
        handleAction(decrease_[Preferences::Transition], nullptr, 0);
        handleAction(acceptButId_, nullptr, 0);
        Preferences loaded;
        loaded.read(ConfigFile(ini));
        assert((loaded.value == std::array<int, 6>{40, 60, 10, 0, 1, 0}));
        assert(loaded.value == g_Ctx.preferences.value);
        assert(g_App.savePreferences(original));
        handleLeave();
    }
};

// This building has a disconnected roof rim, sloped corners, and a
// second floor and windows that the map calls ordinary ground.
static void checkCutaway(Mission *mission) {
    MapRenderer renderer;
    renderer.init(mission, nullptr);
    auto a = mission->getSquad()->member(0);
    auto b = mission->getSquad()->member(1);
    auto first = a->position(), second = b->position();
    a->setPosition(64, 53, 1, 128, 128);
    b->setPosition(65, 53, 6);
    renderer.updateOccupiedRoofs();
    assert(!renderer.isCutaway(64, 53, 1));
    assert(renderer.isCutaway(64, 53, 6));
    assert(renderer.isCutaway(68, 54, 6));
    assert(renderer.isCutaway(68, 54, 4));
    assert(renderer.isCutaway(68, 56, 6));
    assert(renderer.isCutaway(61, 51, 7));
    assert(!renderer.isCutaway(69, 54, 4));
    g_Ctx.preferences.value[Preferences::Cutaway] = 0;
    renderer.updateOccupiedRoofs();
    assert(!renderer.isCutaway(64, 53, 7));
    g_Ctx.preferences.value[Preferences::Cutaway] = 1;
    a->setPosition(69, 54, 1);
    renderer.updateOccupiedRoofs();
    assert(!renderer.isCutaway(64, 53, 6));
    assert(renderer.isCutaway(64, 53, 7));
    b->setPosition(69, 54, 1);
    renderer.updateOccupiedRoofs();
    assert(!renderer.isCutaway(64, 53, 7));
    a->setPosition(first);
    b->setPosition(second);
}

class BriefingLayoutTest : public BriefMenu {
public:
    explicit BriefingLayoutTest(MenuManager *menus) : BriefMenu(menus) {}

    void check(MissionBriefing *brief) {
        p_briefing_ = brief;
        auto font = getMenuFont(FontManager::SIZE_2);
        auto &block = g_Session.getSelectedBlock();
        std::string expected;
        auto appendText = [](std::string &out, const std::string &text) {
            for (char c : text)
                if (c != ' ' && c != '\n') out += c;
        };
        for (int level = 0; level <= brief->nb_infos(); ++level) {
            block.infoLevel = level;
            update_briefing_text(level != 0);
            assert(start_line_ >= 0 && start_line_ < (int)lines_.size());
            appendText(expected, brief->briefing(level));
            std::string displayed;
            for (const auto &line : lines_) {
                assert(font->textWidth(line.c_str(), false) <= 470);
                appendText(displayed, line);
            }
            assert(displayed == expected);
            for (start_line_ = 0; start_line_ < (int)lines_.size(); start_line_ += linesPerPage_)
                render_briefing_text();
        }
        p_briefing_ = nullptr;
    }
};

static void checkEquipment(SpriteManager &sprites, bool menu) {
    int size;
    std::string bank = menu ? "mspr-0" : "hspr-0";
    std::unique_ptr<uint8[]> table(File::loadBaseSpriteFile(bank + ".tab", size));
    std::unique_ptr<uint8[]> pixels(File::loadBaseSpriteFile(bank + ".dat", size));
    assert(table && pixels);
    for (int id : menu ? std::vector<int>{15,26,65,76} : std::vector<int>{1603,1614,1643,1654}) {
        Sprite expected;
        assert(expected.loadSprite(table.get(), pixels.get(), id, menu));
        Sprite *actual = sprites.sprite(id);
        assert(actual && expected.width() == actual->width() && expected.height() == actual->height());
        std::vector<uint8> a(actual->width() * actual->height()), b(a.size());
        expected.data(a.data());
        actual->data(b.data());
        assert(a == b);
    }
}

static void checkSquadFire(Mission *mission) {
    Squad *squad = mission->getSquad();
    assert(squad->size() == 4);
    TilePoint original[4];
    int health[4];
    TilePoint center = squad->member(0)->position();
    for (int i = 0; i < 4; ++i) {
        auto agent = squad->member(i);
        original[i] = agent->position();
        health[i] = agent->health();
        TilePoint pos = center;
        squad->getPositionInSquadFormation(i, &pos);
        agent->setPosition(pos);
    }
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (!dx && !dy) continue;
            for (int i = 0; i < 4; ++i) {
                auto agent = squad->member(i);
                fs_dmg::DamageToInflict shot = {};
                shot.d_owner = agent;
                shot.pWeapon = agent->weapon(0);
                assert(shot.pWeapon->isInstanceOf(Weapon::Pistol));
                shot.dtype = fs_dmg::kDmgTypeBullet;
                shot.originLocW = WorldPoint(agent->position());
                shot.aimedLocW = shot.originLocW;
                shot.aimedLocW.x += dx * 256;
                shot.aimedLocW.y += dy * 256;
                shot.aimedLocW.z += 64;
                InstantImpactShot(shot).inflictDamage(mission);
                for (int j = 0; j < 4; ++j) assert(squad->member(j)->health() == health[j]);
            }
        }
    }
    // A non-squad pedestrian directly behind the front agent must still block.
    auto target = mission->ped(4);
    assert(target && target->id() >= 8 && target->isAlive() && !target->inVehicle());
    TilePoint saved = target->position();
    auto shooter = squad->member(0);
    WorldPoint from(shooter->position()), to = from;
    to.x += 224;
    target->setPosition(to);
    to.x += 32;
    to.z += 64;
    double distance = std::sqrt(256.0 * 256 + 64.0 * 64);
    assert(mission->checkBlockedByObject(&from, &to, &distance, shooter) == target);
    target->setPosition(saved);
    for (int i = 0; i < 4; ++i) squad->member(i)->setPosition(original[i]);
    std::cout << "Passed 4-agent pistol fire in 8 directions" << std::endl;
}

int launcherSmoke(const char *ini, const char *operation);

int main(int argc, char **argv) {
    if (argc >= 3 && std::string(argv[2]).find("launcher-") == 0)
        return launcherSmoke(argv[1], argv[2] + 9);
    assert(argc == 3);
    App app(false);
    assert(app.initialize(argv[1]));
    File::setHomePath(".");
    const bool revolt = std::string(argv[2]) == "revolt";
    assert(File::isRevolt() == revolt);
    assert(app.gameSounds().sampleCount() == snd::PRESS_BUTTON + 1);
    if (revolt) {
        checkEquipment(app.menus().menuSprites(), true);
        checkEquipment(app.gameSprites(), false);
    }
    std::set<int> initial, missions;
    for (int i = 0; i < 50; ++i) {
        Block &b = g_Session.getBlock(i);
        if (b.status == BLK_AVAIL) initial.insert(b.mis_id);
        if (b.status != BLK_FINISHED) missions.insert(b.mis_id);
    }
    assert(initial == (revolt ? std::set<int>{5,17,37,44} : std::set<int>{1}));
    assert(missions.size() == (revolt ? 21 : 50));
    std::vector<std::string> slots(10);
    File::getGameSavedNames(slots);
    assert(app.saveGameToFile(0, "test"));
    std::string slot;
    File::getFullPathForSaveSlot(0, slot);
    assert((slot.find("save-revolt/") != std::string::npos) == revolt);
    assert(app.loadGameFromFile(0));
    auto &menus = app.menus();
    menus.setTransitionsEnabled(false);
    menus.setDefaultPalette();
    auto show = [&](int id) {
        menus.gotoMenu(id);
        menus.handleTick(33);
        menus.renderMenu();
    };
    show(fs_game_menus::kMenuIdMain);
    auto agent = g_gameCtrl.agents().squadMember(0);
    assert(agent->carriedWeight() == 1 && agent->weightLimit() == 10);
    assert(WeaponHolder::loadFor(10, 10) == WeaponHolder::Normal);
    assert(WeaponHolder::loadFor(11, 10) == WeaponHolder::Heavy);
    assert(WeaponHolder::loadFor(19, 10) == WeaponHolder::Heavy);
    assert(WeaponHolder::loadFor(20, 10) == WeaponHolder::Overloaded);
    ModOwner mods;
    mods.addMod(g_gameCtrl.mods().getMod(Mod::MOD_ARMS, Mod::MOD_V2));
    assert(mods.weightLimit() == 25);
    PreferencesTest(&menus).check(argv[1]);
    menus.setTransitionsEnabled(true);
    g_Ctx.preferences.value[Preferences::Transition] = 0;
    show(fs_game_menus::kMenuIdConf);
    show(fs_game_menus::kMenuIdSelect);
    g_Ctx.preferences.value[Preferences::Transition] = 2;
    menus.setTransitionsEnabled(false);
    show(fs_game_menus::kMenuIdMap);
    for (int i = 0; i < 50; ++i) {
        int n = g_Session.getBlock(i).mis_id;
        if (!missions.count(n)) continue;
        std::cerr << "Testing mission " << n << std::endl;
        g_Session.setSelectedBlockId(i);
        auto brief = g_gameCtrl.missions().loadBriefing(n);
        assert(brief && brief->usesUtf8());
        for (int level = 0; level <= brief->nb_infos(); ++level)
            assert(*brief->briefing(level));
        if (revolt && n == 17)
            assert(std::string(brief->briefing(0)).find("요새를 지켜라") == 0);
        if (revolt && n == 39)
            assert(std::string(brief->briefing(3)).find("긴급 정보:") != std::string::npos);
        if (revolt) BriefingLayoutTest(&menus).check(brief);
        g_Session.getSelectedBlock().enhanceLevel = brief->nb_enhts();
        show(fs_game_menus::kMenuIdBrief);
        show(fs_game_menus::kMenuIdLoading);
        menus.handleTick(2100);
        assert(g_Session.getMission());
        if (!revolt && n == 18) checkCutaway(g_Session.getMission());
        if (n == (revolt ? 17 : 1)) checkSquadFire(g_Session.getMission());
        if (!revolt && n == 1) {
            assert(!brief->hasEnhancement(1, 'O'));
            assert(brief->hasEnhancement(2, 'O'));
            assert(brief->enhanceCost(1) == 200);
        }
        if (revolt && n == 17) {
            assert(!brief->hasEnhancement(2, 'A'));
            assert(brief->hasEnhancement(3, 'A'));
        }
        delete brief;
        for (int frame = 0; frame < 8; ++frame) {
            menus.handleTick(33);
            menus.renderMenu();
        }
        g_Session.getMission()->endWithStatus(Mission::kMissionStatusAborted);
        show(fs_game_menus::kMenuIdDebrief);
        show(fs_game_menus::kMenuIdMap);
    }
    {
        std::set<int> reached;
        for (int pass = 0; pass < 50; ++pass) {
            for (int i = 0; i < 50; ++i) {
                if (g_Session.getBlock(i).status != BLK_AVAIL) continue;
                g_Session.setSelectedBlockId(i);
                reached.insert(g_Session.getSelectedBlock().mis_id);
                g_Session.mark_selected_block_completed();
                if (revolt && i == 0) {
                    assert(g_Session.getBlock(1).status == BLK_AVAIL);
                    assert(g_Session.getBlock(8).status == BLK_AVAIL);
                }
            }
        }
        assert(reached == missions);
        assert(app.saveGameToFile(1, "completed"));
        assert(app.loadGameFromFile(1));
        for (int i = 0; i < 50; ++i)
            assert(g_Session.getBlock(i).status == BLK_FINISHED);
    }
    std::cout << "Passed " << missions.size() << " mission starts" << std::endl;
    app.destroy();
}
