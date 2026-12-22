// Integration test using a private installation and a disposable save directory.
#include "app.h"
#include "core/gamecontroller.h"
#include "core/gamesession.h"
#include "core/missionbriefing.h"
#include "menus/gamemenuid.h"
#include "menus/briefmenu.h"
#include "menus/maprenderer.h"
#include "menus/confmenu.h"
#include "menus/selectmenu.h"
#include "menus/squadselection.h"
#include "mission.h"
#include "model/shot.h"
#include "model/squad.h"
#include "ped.h"
#include "pathsurfaces.h"
#include "ia/actions.h"
#include "utils/file.h"
#include <cassert>
#include <cmath>
#include <memory>
#include <iostream>
#include <set>
#include "smoke_check.h"

#undef main
class PreferencesTest : public ConfMenu {
public:
    using ConfMenu::ConfMenu;
    void check(const char *ini) {
        auto original = g_Ctx.preferences;
        assert(original.controls.options == Controls{}.options);
        handleShow();
        const auto active = g_Ctx.currLanguage();
        assert(active == original.language);
        for (int step = 1; step <= AppContext::LANGUAGE_COUNT; ++step) {
            handleAction(languageRight_, nullptr, 0);
            assert(pending_.language == (active + step) % AppContext::LANGUAGE_COUNT);
            const auto name = getStatic(languageValue_)->getText();
            assert(!name.empty() && getMenuFont(FontManager::SIZE_2)->textWidth(name.c_str(), false) <= 120);
        }
        handleAction(languageLeft_, nullptr, 0);
        const int chosen = pending_.language;
        assert(chosen != active);
        assert(!pending_.integerScale);
        handleAction(pages_[6], nullptr, 0);
        handleAction(increase_[4], nullptr, 0);
        assert(pending_.controls[Controls::ClickMarker]);
        handleAction(increase_[3], nullptr, 0);
        assert(pending_.integerScale);
        handleAction(increase_[0], nullptr, 0);
        assert(pending_.startup == Preferences::Native);
        handleAction(pages_[0], nullptr, 0);
        handleAction(decrease_[Preferences::Effects], nullptr, 0);
        handleAction(modern_, nullptr, 0);
        assert(pending_.controls[Controls::Tactical]);
        assert(pending_.controls[Controls::EnemyArrows]);
        assert(pending_.controls[Controls::ClickMarker]);
        handleAction(classic_, nullptr, 0);
        assert(pending_.language == chosen);
        assert(!pending_.foreground && !pending_.value[Preferences::Cutaway]);
        assert(pending_.controls.options == original.controls.options);
        handleAction(pages_[4], nullptr, 0);
        handleAction(extraRight_, nullptr, 0);
        assert(pending_.controls[Controls::Routing]);
        handleAction(pages_[3], nullptr, 0);
        handleAction(extraRight_, nullptr, 0);
        assert(pending_.controls[Controls::EnemyArrows]);
        assert(!pending_.controls[Controls::Widescreen]);
        handleAction(pages_[2], nullptr, 0);
        handleAction(extraRight_, nullptr, 0);
        assert(pending_.controls[Controls::Widescreen]);
        assert(!pending_.controls[Controls::MiniPan]);
        handleAction(modern_, nullptr, 0);
        assert(g_App.gameSounds().getVolume() == 60 * 128 / 100);
        handleLeave();
        assert(g_Ctx.preferences.language == active && ConfigFile(ini).read("language", -1) == active);
        assert(!g_Ctx.preferences.integerScale);
        assert(!g_Ctx.preferences.controls[Controls::Tactical]);
        assert(g_App.gameSounds().getVolume() == 70 * 128 / 100);
        handleShow();
        handleAction(pages_[6], nullptr, 0);
        handleAction(increase_[3], nullptr, 0);
        handleAction(pages_[0], nullptr, 0);
        assert(pending_.language == active);
        handleAction(languageLeft_, nullptr, 0);
        for (int i = 0; i < Preferences::Cutaway; ++i)
            handleAction(decrease_[i], nullptr, 0);
        handleAction(decrease_[Preferences::Transition], nullptr, 0);
        handleAction(modern_, nullptr, 0);
        handleAction(decrease_[Controls::Tactical], nullptr, 0);
        handleAction(pages_[6], nullptr, 0);
        handleAction(increase_[1], nullptr, 0);
        assert(pending_.foreground == 1 && pending_.value[Preferences::Cutaway] == 2);
        handleAction(pages_[5], nullptr, 0);
        handleAction(extraRight_, nullptr, 0);
        Key panic{};
        panic.unicode = 't';
        keyEvent(panic, 0);
        handleAction(increase_[Controls::Heal], nullptr, 0);
        for (char ch : std::string("wqr")) {
            Key key{};
            key.unicode = ch;
            keyEvent(key, 0);
            assert(binding_ == (ch == 'r' ? -1 : Controls::Heal));
        }
        handleAction(acceptButId_, nullptr, 0);
        Preferences loaded;
        loaded.read(ConfigFile(ini));
        assert(loaded.language == chosen && g_Ctx.currLanguage() == active);
        ConfigFile invalid(ini);
        invalid.add("language", 99);
        Preferences fallback;
        fallback.read(invalid);
        assert(fallback.language == AppContext::ENGLISH);
        assert(loaded.integerScale && g_Ctx.preferences.integerScale);
        assert((loaded.value == std::array<int, 6>{40, 60, 10, 0, 1, 2}));
        assert(loaded.foreground == 1);
        assert(loaded.value == g_Ctx.preferences.value);
        assert(!loaded.controls[Controls::Tactical] && loaded.controls[Controls::Pan]);
        assert(loaded.controls[Controls::EnemyArrows]);
        assert(loaded.controls[Controls::Widescreen]);
        assert(loaded.controls[Controls::Routing]);
        assert(loaded.controls.keys == "qergxzt");
        assert(g_App.savePreferences(original));
        handleLeave();
    }
};

static bool checkArrows(MenuManager &menus, Mission *mission) {
    std::vector<std::pair<PedInstance *, TilePoint>> enemies;
    for (size_t i = 0; i < mission->numPeds(); ++i) {
        auto *p = mission->ped(i);
        if (p->type() == PedInstance::kPedTypeAgent && !p->isOurAgent() &&
            p->isAlive() && !p->isPersuaded() && !p->inVehicle() && p->map() != -1)
            enemies.emplace_back(p, p->position());
    }
    if (enemies.empty()) return false;
    auto &option = g_Ctx.preferences.controls.options[Controls::EnemyArrows];
    const int saved = option;
    auto *leader = mission->getSquad()->member(0);
    auto origin = leader->position();
    leader->setPosition(40, 40, 1, 128, 128);
    menus.handleTick(1);
    auto image = [&](bool arrows) {
        option = arrows;
        menus.addRect(0, 0, GAME_SCREEN_WIDTH, GAME_SCREEN_HEIGHT);
        menus.renderMenu();
        std::vector<uint8> pixels;
        for (int y = 271; y < 399; ++y) {
            auto row = g_Screen.pixels() + y * g_Screen.frameWidth();
            pixels.insert(pixels.end(), row, row + 128);
        }
        return pixels;
    };
    for (auto &e : enemies) e.first->setPosition(42, 40, 1, 128, 128);
    assert(image(true) == image(false));
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (!dx && !dy) continue;
            for (auto &e : enemies)
                e.first->setPosition(40 + dx * 24, 40 + dy * 24, 1, 128, 128);
            auto plain = image(false), marked = image(true);
            int x = dx < 0 ? 6 : dx > 0 ? 121 : 64;
            int y = dy < 0 ? 6 : dy > 0 ? 121 : 64;
            assert(marked[y*128+x] == fs_cmn::kColorLightRed);
            assert(plain != marked);
            for (int i = 0; i < 128*128; ++i)
                if (plain[i] != marked[i])
                    assert(std::abs(i%128-x) <= 7 && std::abs(i/128-y) <= 7);
        }
    }
    // The minimap stops scrolling at the world boundary. A target directly
    // south of a leader on the west edge should still point down, not left.
    leader->setPosition(0, 40, 1, 128, 128);
    for (auto &e : enemies) e.first->setPosition(0, 64, 1, 128, 128);
    menus.handleTick(1);
    assert(image(true)[121*128+6] == fs_cmn::kColorLightRed);
    for (auto &e : enemies) e.first->setPosition(e.second);
    leader->setPosition(origin);
    option = saved;
    menus.handleTick(1);
    std::cout << "Passed enemy arrows in 8 directions" << std::endl;
    return true;
}

void checkMacFullscreen(SDL_Window *window);

static void clickPauseButton(MenuManager &menus, int row) {
    SDL_Event event{};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = (g_Screen.frameWidth() + 128) / 2;
    event.button.y = 149 + 30 * row;
    for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        event.type = type;
        assert(SDL_PushEvent(&event) == 1);
    }
    menus.handleEvents();
}

static void checkControls(MenuManager &menus) {
    auto press = [&](SDL_Keycode k, bool repeat = false, Uint16 mods = KMOD_NONE) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = k;
        event.key.keysym.mod = mods;
        event.key.repeat = repeat;
        assert(SDL_PushEvent(&event) == 1);
        menus.handleEvents();
    };
    auto stats = g_Session.getMission()->stats();
    auto tick = [&](int duration) {
        int start = stats->missionDuration();
        menus.handleTick(40);
        menus.renderMenu();
        assert(stats->missionDuration() == start + duration);
    };
    // Camera movement must not trigger the Ctrl+D confirmation dialog.
    press(SDLK_d);
    tick(40);
    press(SDLK_d, false, KMOD_LSHIFT);
    tick(40);
    press(SDLK_x);
    tick(40);
    assert(g_App.isRunning());
    press(SDLK_d, false, KMOD_LCTRL);
    tick(0);
    press(SDLK_ESCAPE);
    tick(40);
    press(SDLK_SPACE);
    press(SDLK_1);
    press(SDLK_1);
    auto *agent = g_Session.getMission()->getSquad()->member(0);
    const int previous = agent->adrenaline_->getAmount();
    agent->adrenaline_->setAmount(38);
    press(SDLK_r);
    press(SDLK_r, true);
    assert(agent->adrenaline_->getAmount() == 100 && agent->perception_->getAmount() == 100 &&
           agent->intelligence_->getAmount() == 100);
    press(SDLK_r);
    assert(agent->adrenaline_->getAmount() == 38);
    for (auto first : {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT}) {
        for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
            for (int button : {first, 4 - first}) {
                SDL_Event click{};
                click.type = type;
                click.button.x = 380;
                click.button.y = 200;
                click.button.button = button;
                assert(SDL_PushEvent(&click) == 1);
            }
        }
        menus.handleEvents();
        assert(agent->adrenaline_->getAmount() == (first == SDL_BUTTON_LEFT ? 100 : 38));
        assert(!agent->isUsingWeapon());
    }
    agent->adrenaline_->setAmount(previous);
    press(SDLK_SPACE, true);
    tick(0);
    auto view = [&]() {
        std::vector<uint8> map;
        for (int y = 40; y < 360; ++y) {
            auto row = g_Screen.pixels() + y * g_Screen.frameWidth();
            map.insert(map.end(), row + 150, row + 630);
        }
        return map;
    };
    auto centered = view();
    // A released click gives immediate feedback even during tactical pause.
    for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        SDL_Event event{};
        event.type = type;
        event.button.x = 380;
        event.button.y = 200;
        event.button.button = SDL_BUTTON_LEFT;
        assert(SDL_PushEvent(&event) == 1);
    }
    menus.handleEvents();
    tick(0);
    const auto marked = view();
    assert(marked != centered);
    auto at = [](int x, int y) { return g_Screen.pixels()[y*g_Screen.frameWidth()+x]; };
    assert((at(376,200) == 11 && at(384,200) == 11) ||
           (at(376,196) == 14 && at(384,204) == 14));
    press(SDLK_x);
    menus.handleTick(500);
    menus.renderMenu();
    assert(view() == centered);
    // Select the squad and click the centre of its tight formation.
    press(SDLK_0);
    press(SDLK_0);
    tick(0);
    for (auto type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        SDL_Event event{};
        event.type = type;
        event.button.x = (g_Screen.frameWidth()+129)/2;
        event.button.y = 200;
        event.button.button = SDL_BUTTON_LEFT;
        assert(SDL_PushEvent(&event) == 1);
    }
    menus.handleEvents();
    tick(0);
    int farthest = 0;
    for (int slot = 0; slot < 4; ++slot) {
        auto *ped = g_Session.getMission()->getSquad()->member(slot);
        auto *order = dynamic_cast<WalkAction *>(ped->currentAction());
        assert(order);
        auto goal = order->destination();
        farthest = std::max(farthest, std::max(abs(goal.tx-ped->tileX()), abs(goal.ty-ped->tileY())));
    }
    assert(farthest >= 2);
    press(SDLK_x);
    press(SDLK_1);
    press(SDLK_1);
    tick(0);
    assert(view() == centered);
    auto notice = []() {
        auto *pixels = g_Screen.pixels();
        return std::vector<uint8>(pixels + 362*g_Screen.frameWidth(),
                                  pixels + 386*g_Screen.frameWidth());
    };
    const auto original = notice();
    auto *squad = g_Session.getMission()->getSquad();
    GameEvent::sendEvt(GameEvent::kMission, GameEvent::kAgentRouteFailed, squad->member(0));
    tick(0);
    const auto firstNotice = notice();
    assert(firstNotice != original);
    GameEvent::sendEvt(GameEvent::kMission, GameEvent::kAgentRouteFailed, squad->member(1));
    tick(0);
    assert(notice() != firstNotice);
    menus.handleTick(1800);
    menus.renderMenu();
    assert(notice() == original);
    press(SDLK_RIGHTBRACKET);
    tick(0);
    assert(view() != centered);
    press(SDLK_LEFTBRACKET);
    tick(0);
    assert(view() == centered);
    auto wheel = [&](int delta, Uint32 direction) {
        SDL_Event event{};
        event.type = SDL_MOUSEWHEEL;
        event.wheel.y = delta;
        event.wheel.direction = direction;
        assert(SDL_PushEvent(&event) == 1);
        menus.handleEvents();
        tick(0);
    };
    wheel(-1, SDL_MOUSEWHEEL_NORMAL);
    auto overview = view();
    assert(overview != centered && g_Screen.frameHeight() == 400);
    wheel(-1, SDL_MOUSEWHEEL_FLIPPED);
    assert(view() == centered);
    press(SDLK_LEFTBRACKET);
    tick(0);
    assert(view() == overview);
    press(SDLK_RIGHTBRACKET);
    tick(0);
    assert(view() == centered);
    auto drag = [&](int endX) {
        SDL_Event event{};
        event.type = SDL_MOUSEBUTTONDOWN;
        event.button.button = SDL_BUTTON_MIDDLE;
        event.button.x = 380;
        event.button.y = 200;
        assert(SDL_PushEvent(&event) == 1);
        event.type = SDL_MOUSEMOTION;
        event.motion.x = endX;
        event.motion.y = 200;
        assert(SDL_PushEvent(&event) == 1);
        event.type = SDL_MOUSEBUTTONUP;
        event.button.button = SDL_BUTTON_MIDDLE;
        assert(SDL_PushEvent(&event) == 1);
        menus.handleEvents();
        tick(0);
    };
    drag(290);
    if (view() == centered) drag(470);
    auto moved = view();
    assert(moved != centered);
    press(SDLK_1);
    press(SDLK_1, true);
    tick(0);
    assert(view() == moved);
    press(SDLK_1);
    tick(0);
    assert(view() == centered);
    auto *window = SDL_GetWindowFromID(1);
    assert(window);
    auto *renderer = SDL_GetRenderer(window);
    int originalW, originalH;
    SDL_GetWindowSize(window, &originalW, &originalH);
    if (std::getenv("OPENSYND_TEST_FULLSCREEN")) {
        checkMacFullscreen(window);
        menus.handleEvents();
        tick(0);
        std::cout << "Passed macOS fullscreen and window restoration" << std::endl;
    }
    auto resize = [&](int w, int h, int expected) {
        SDL_SetWindowSize(window, w, h);
        menus.handleEvents();
        tick(0);
        g_System.updateScreen();
        int logicalW, logicalH;
        SDL_RenderGetLogicalSize(renderer, &logicalW, &logicalH);
        assert(logicalW == expected && logicalH == GAME_SCREEN_HEIGHT);
        assert(g_Screen.frameWidth() == expected);
    };
    resize(800, 450, 712);
    g_Ctx.preferences.integerScale = true;
    resize(711, 400, 708);
    resize(800, 450, 712);
    g_System.updateScreen();
    float sx, sy;
    SDL_RenderGetScale(renderer, &sx, &sy);
    assert(sx >= 1 && sx == sy && sx == int(sx));
    for (int x : {64, 130, 356, 700}) {
        int wx, wy;
        float lx, ly;
        SDL_RenderLogicalToWindow(renderer, float(x), 200, &wx, &wy);
        SDL_RenderWindowToLogical(renderer, wx, wy, &lx, &ly);
        assert(std::abs(lx - x) <= 1 && std::abs(ly - 200) <= 1);
    }
    g_Ctx.preferences.integerScale = false;
    g_System.updateScreen();
    assert(!SDL_RenderGetIntegerScale(renderer));
    press(SDLK_1);
    press(SDLK_1);
    tick(0);
    const auto wide = view();
    press(SDLK_RIGHTBRACKET);
    tick(0);
    assert(view() != wide);
    resize(960, 400, 960);
    press(SDLK_LEFTBRACKET);
    tick(0);
    auto *pixels = g_Screen.pixels();
    int visible = 0;
    for (int y = 0; y < 400; ++y)
        for (int x = 640; x < 960; ++x)
            if (pixels[y * 960 + x]) ++visible;
    assert(visible > 1000);
    press(SDLK_LEFTBRACKET);
    tick(0);
    assert(g_Screen.frameWidth() == 960 && g_Screen.frameHeight() == 400);
    press(SDLK_RIGHTBRACKET);
    press(SDLK_ESCAPE);
    tick(0);
    auto pause = view();
    auto checkInk = [](int x, int y, int width, int color) {
        int count = 0;
        const int stride = g_Screen.frameWidth();
        x += (stride - 640) / 2;
        for (int i = 0; i < 14; ++i)
            for (int j = 0; j < width; ++j)
                count += g_Screen.pixels()[(y+i)*stride+x+j] == color;
        assert(count > 10);
    };
    for (int i = 0; i < 6; ++i) checkInk(288,143+30*i,150,i == 5 ? 14 : 11);
    checkInk(448,360,76,11);
    press(SDLK_6);
    tick(0);
    checkInk(288,143,150,14);
    checkInk(288,173,150,11);
    assert(view() != pause);
    auto quitPanel = view();
    press(SDLK_ESCAPE);
    press(SDLK_x);
    tick(0);
    assert(view() == pause);
    clickPauseButton(menus, 5);
    tick(0);
    assert(view() == quitPanel);
    clickPauseButton(menus, 1);
    tick(0);
    assert(view() == pause);
    press(SDLK_4);
    tick(0);
    for (int i = 0; i < Controls::KeyCount; ++i) checkInk(252+140*(i%2),190+26*(i/2),120,11);
    checkInk(252,316,200,11);
    assert(g_Screen.pixels()[339 * g_Screen.frameWidth() + 384 + (g_Screen.frameWidth()-640)/2] == 11);
    assert(view() != pause);
    press(SDLK_ESCAPE);
    tick(0);
    assert(view() == pause);
    press(SDLK_3);
    tick(0);
    for (int i = 0; i < 6; ++i) checkInk(288,143+30*i,150,11);
    press(SDLK_ESCAPE);
    tick(0);
    resize(800, 450, 712);
    press(SDLK_ESCAPE);
    resize(originalW, originalH, 640);
    std::cout << "Passed 16:9 and ultrawide viewport changes" << std::endl;
    press(SDLK_ESCAPE);
    tick(0);
    press(SDLK_ESCAPE);
    press(SDLK_SPACE);
    press(SDLK_MINUS);
    tick(20);
    press(SDLK_EQUALS);
    menus.renderMenu();
    auto besideSpeed = [] {
        std::vector<uint8> pixels;
        for (int y = 6; y < 25; ++y) {
            auto row = g_Screen.pixels() + y * g_Screen.frameWidth();
            pixels.insert(pixels.end(), row + 168, row + 286);
        }
        return pixels;
    };
    const auto normalSpeed = besideSpeed();
    press(SDLK_EQUALS);
    menus.renderMenu();
    checkInk(140, 8, 18, 11);
    assert(besideSpeed() == normalSpeed);
    tick(80);
    press(SDLK_EQUALS);
    tick(160);
    press(SDLK_MINUS);
    press(SDLK_MINUS);
    press(SDLK_p);
    tick(0);
    press(SDLK_p);
    tick(40);
    // The first scan has no target. Bring a hostile into view later, with
    // no implants and only the initial pistol available to the shooter.
    press(SDLK_1);
    agent->clearSlots();
    auto *gun = agent->weapon(0);
    assert(gun->isInstanceOf(Weapon::Pistol));
    agent->deselectWeapon();
    const int ammo = gun->ammoRemaining();
    auto *enemy = g_Session.getMission()->ped(4);
    assert(enemy->isAlive() && !enemy->isOurAgent() && !enemy->inVehicle());
    enemy->setTypeFromValue(PedInstance::kPedTypeAgent);
    // The test pedestrian can also be a mission objective. Keep it alive
    // until the retry below replaces the entire scene.
    enemy->setStartHealth(255);
    enemy->setHealth(255);
    enemy->setEnergyActivated(true);
    WorldPoint near(agent->position());
    near.x += 192;
    enemy->setPosition(near);
    press(SDLK_r);
    for (int frame = 0; frame < 5; ++frame) tick(40);
    assert(agent->selectedWeapon() == gun && gun->ammoRemaining() == ammo);
    const int dose = agent->intelligence_->getAmount();
    press(SDLK_z);
    assert(!agent->selectedWeapon() && agent->intelligence_->getAmount() == dose);
    for (int frame = 0; frame < 10; ++frame) tick(40);
    assert(!agent->selectedWeapon() && gun->ammoRemaining() == ammo);
    press(SDLK_e);
    assert(agent->selectedWeapon() == gun);
    enemy->setEnergyActivated(false);
    const int hp = enemy->health();
    auto goal = agent->position();
    goal.ox = goal.ox < 128 ? 240 : 16;
    agent->addMovementAction(new WalkAction(goal, 40), false);
    tick(40);
    assert(agent->isMoving() && gun->ammoRemaining() == ammo);
    for (int frame = 0; frame < 40 && agent->isMoving(); ++frame) {
        enemy->setPosition(near);
        tick(40);
        assert(gun->ammoRemaining() == ammo);
    }
    assert(!agent->isMoving() && agent->offX() != goal.ox);
    for (int frame = 0; frame < 4; ++frame) {
        enemy->setPosition(near);
        tick(40);
        assert(gun->ammoRemaining() == ammo);
    }
    for (int frame = 0; frame < 12 && gun->ammoRemaining() == ammo; ++frame) {
        enemy->setPosition(near);
        tick(40);
    }
    assert(gun->ammoRemaining() < ammo);
    assert(enemy->health() < hp);
    const int afterFirst = gun->ammoRemaining();
    for (int frame = 0; frame < 95 && gun->ammoRemaining() == afterFirst; ++frame) {
        enemy->setPosition(near);
        tick(40);
    }
    assert(gun->ammoRemaining() < afterFirst);
    press(SDLK_r);
    const int left = gun->ammoRemaining();
    for (int frame = 0; frame < 50; ++frame) {
        enemy->setPosition(near);
        tick(40);
    }
    assert(gun->ammoRemaining() == left);
    std::cout << "Passed unmodified agent panic fire and disengagement" << std::endl;
    assert(g_App.canRetry());
    const auto block = g_Session.getSelectedBlockId();
    press(SDLK_ESCAPE);
    press(SDLK_2);
    press(SDLK_RETURN);
    menus.handleTick(10);
    menus.handleTick(2100);
    assert(g_Session.getSelectedBlockId() == block);
    assert(g_Session.getMission()->stats()->missionDuration() == 0);
    g_Ctx.preferences.controls.preset(false);
    stats = g_Session.getMission()->stats();
    press(SDLK_SPACE);
    press(SDLK_MINUS);
    tick(40);
}

// This building has a disconnected roof rim, sloped corners, and a
// second floor and windows that the map calls ordinary ground.
static void checkCutaway(Mission *mission) {
    const auto original = g_Ctx.preferences;
    g_Ctx.preferences.value[Preferences::Cutaway] = Preferences::Fade;
    g_Ctx.preferences.foreground = 0;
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
    // Approach from behind the building without entering the roof footprint.
    a->setPosition(61, 50, 1, 128, 128);
    Point2D viewport;
    mission->get_map()->tileToScreenPoint(a->position(), &viewport);
    viewport.x -= 256;
    viewport.y -= 200;
    auto foreground = [&](int mode) {
        g_Ctx.preferences.foreground = mode;
        g_Screen.clear();
        renderer.render(viewport);
        assert(!renderer.isCutaway(64, 53, 7));
        std::vector<uint8> body;
        for (int y = 170; y < 198; ++y) {
            auto row = g_Screen.pixels() + y * g_Screen.frameWidth();
            body.insert(body.end(), row + 377, row + 392);
        }
        return body;
    };
    const auto covered = foreground(0);
    const auto faded = foreground(1);
    assert(covered != faded && faded != foreground(2));
    assert(covered == foreground(0));
    g_Ctx.preferences = original;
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
        auto money = g_Session.getMoney();
        g_Session.setMoney(0);
        if (brief->nb_infos() && brief->infoCost(0) > 0) {
            handleAction(infosButId_, nullptr, 0);
            assert(block.infoLevel == 0);
        }
        if (brief->nb_enhts() && brief->enhanceCost(0) > 0) {
            handleAction(enhButId_, nullptr, 0);
            assert(block.enhanceLevel == 0);
        }
        g_Session.setMoney(money);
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

static void checkRefill(MenuManager &menus) {
    auto *first = g_gameCtrl.agents().squadMember(0);
    auto *second = g_gameCtrl.agents().squadMember(1);
    auto *pistol = first->weapon(0)->getClass();
    auto *shotgun = g_gameCtrl.weaponManager().getAvailable(Weapon::Shotgun);
    auto *a = WeaponInstance::createInstance(pistol, 0);
    auto *b = WeaponInstance::createInstance(shotgun, 1);
    first->addWeapon(a);
    second->addWeapon(b);
    int budget = g_Session.getMoney();
    int cost = pistol->calculateReloadingCost(0) + shotgun->calculateReloadingCost(1);
    assert(cost > 0);
    SelectMenu equipment(&menus);
    equipment.handleShow();
    Key refill{};
    refill.unicode = 'r';
    equipment.keyEvent(refill, KMD_SHIFT);
    assert(a->needsReloading() && b->needsReloading());
    g_Ctx.preferences.controls.options[Controls::Equipment] = 1;
    Key all{};
    all.keyVirt = KVT_NUMPAD0;
    equipment.keyEvent(all, 0);
    g_Session.setMoney(cost - 1);
    equipment.keyEvent(refill, KMD_SHIFT);
    assert(g_Session.getMoney() == cost - 1 && a->needsReloading() && b->needsReloading());
    g_Session.setMoney(cost);
    equipment.keyEvent(refill, KMD_SHIFT);
    assert(g_Session.getMoney() == 0 && !a->needsReloading() && !b->needsReloading());
    equipment.handleLeave();
    first->removeWeapon(a);
    second->removeWeapon(b);
    delete a;
    delete b;
    g_Session.setMoney(budget);
    g_Ctx.preferences.controls.options[Controls::Equipment] = 0;
}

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

static void checkRoute(Mission *mission) {
    auto *agent = mission->getSquad()->member(0);
    const auto origin = agent->position();
    auto goal = origin;
    goal.ox = origin.ox < 128 ? 192 : 64;
    assert(agent->initMovementToDestination(mission, goal));
    assert(agent->movementPath().size() == 1 && agent->movementPath().back().ox == goal.ox);
    agent->clearDestination();
    // A wall blocks the direct eastward route. Only the upper detour connects.
    const int w = mission->mmax_x_;
    const int base = origin.tx + origin.ty*w + origin.tz*mission->mmax_m_xy;
    assert(origin.tx + 2 < w && origin.ty > 0);
    int offsets[] = {0, -w, 1-w, 2-w, 2};
    int links[] = {16, 4, 4, 1, 0};
    floodPointDesc saved[5];
    for (int i = 0; i < 5; ++i) {
        auto &node = mission->mdpoints_[base + offsets[i]];
        saved[i] = node;
        node.bfNodeDesc = m_fdWalkable;
        node.dirh = node.dirl = 0;
        node.dirm = links[i];
    }
    goal.tx += 2;
    assert(agent->initMovementToDestination(mission, goal));
    assert(agent->movementPath().size() == 4);
    assert(agent->movementPath().front().ty == origin.ty - 1);
    assert(agent->movementPath().back().tx == goal.tx);
    // Close a gate after a direct path was chosen. Only the detour remains.
    struct Gate : PedInstance {
        Gate() : PedInstance(new Ped(), 302, 0, false) {}
        bool isPathBlocker() override { return true; }
    } gate;
    const auto savedMiddle = mission->mdpoints_[base+1];
    mission->mdpoints_[base+1] = mission->mdpoints_[base-w];
    mission->mdpoints_[base].dirm |= 4;
    assert(agent->initMovementToDestination(mission, goal));
    assert(agent->movementPath().front().tx == origin.tx+1);
    agent->hold_on_ = {2, origin.tx+1, origin.ty, origin.tz, 0, 0, &gate};
    agent->doMove(0, mission);
    assert(!agent->movementPath().empty() && agent->movementPath().front().ty == origin.ty-1);
    agent->hold_on_ = {};
    mission->mdpoints_[base+1] = savedMiddle;
    mission->mdpoints_[base].dirm = 16;
    mission->mdpoints_[base - w].dirm = 0;
    assert(!agent->initMovementToDestination(mission, goal));
    assert(agent->movementPath().empty());
    // A height change requires an explicit ramp link, even if the tile
    // directly above a wall is marked walkable.
    if (origin.tz+1 < mission->mmax_z_) {
        const int top = base+1+mission->mmax_m_xy;
        const auto savedTop = mission->mdpoints_[top];
        mission->mdpoints_[top] = mission->mdpoints_[base+2];
        auto upstairs = origin;
        ++upstairs.tx;
        ++upstairs.tz;
        assert(!agent->initMovementToDestination(mission, upstairs));
        mission->mdpoints_[base].dirh = 4;
        assert(agent->initMovementToDestination(mission, upstairs));
        assert(agent->movementPath().back().tz == upstairs.tz);
        agent->clearDestination();
        mission->mdpoints_[top] = savedTop;
    }
    for (int i = 0; i < 5; ++i) mission->mdpoints_[base + offsets[i]] = saved[i];

    // A controlled, open 5x5 floor for DOS scatter and centred formation.
    assert(origin.tx >= 2 && origin.ty >= 2 && origin.ty+2 < mission->mmax_y_);
    std::vector<floodPointDesc> old;
    for (int y=-2; y<=2; ++y) for (int x=-2; x<=2; ++x) {
        auto &node = mission->mdpoints_[base + y*w + x];
        old.push_back(node);
        node.bfNodeDesc = m_fdWalkable;
        node.dirm = 255;
        node.dirh = node.dirl = 0;
    }
    SquadSelection selection;
    selection.setSquad(mission->getSquad());
    selection.selectAllAgents(true);
    assert(selection.size() == 4);
    for (bool improved : {false,true}) {
        g_Ctx.preferences.controls.options[Controls::Routing] = improved;
        for (bool spread : {false,true}) {
            auto click = origin;
            click.ox = 224;
            click.oy = 96;
            selection.moveTo(mission, click, false, spread);
            int sumX = 0, sumY = 0;
            std::set<std::pair<int,int>> positions;
            for (int i=0; i<4; ++i) {
                auto *ped = mission->getSquad()->member(i);
                auto *walk = dynamic_cast<WalkAction *>(ped->currentAction());
                assert(walk);
                const auto &q = walk->destination();
                int x = (q.tx-origin.tx)*256+q.ox, y = (q.ty-origin.ty)*256+q.oy;
                if (spread || !improved) {
                    const int extent = spread ? 576 : 64;
                    assert(x == 128 + (i&2 ? extent : -extent));
                    assert(y == 128 + (i&1 ? extent : -extent));
                }
                sumX += x; sumY += y;
                positions.emplace(x,y);
                ped->stopMovement();
            }
            assert(positions.size() == 4);
            if (improved && !spread) assert(sumX == 4*click.ox && sumY == 4*click.oy);
        }
    }
    // Agents approaching the same narrow entrance yield in slot order.
    auto *second = mission->getSquad()->member(1);
    const auto savedPosition = second->position();
    second->setPosition(origin);
    mission->mdpoints_[base].dirm = 4;
    mission->mdpoints_[base+1].dirm = 0x44;
    assert(agent->initMovementToDestination(mission, goal));
    assert(second->initMovementToDestination(mission, goal));
    assert(!second->doMove(40, mission));
    assert(second->samePosition(agent));
    agent->clearDestination();
    assert(second->doMove(40, mission));
    second->clearDestination();
    second->setPosition(savedPosition);
    int n = 0;
    for (int y=-2; y<=2; ++y) for (int x=-2; x<=2; ++x)
        mission->mdpoints_[base + y*w + x] = old[n++];
    std::cout << "Passed DOS scatter and formation destinations" << std::endl;
}

static void checkContestedPickup(Mission *mission) {
    auto *owner = mission->getSquad()->member(0);
    auto *previous = owner->selectedWeapon();
    if (!previous) owner->selectWeapon(0);
    assert(owner->isArmed());
    PedInstance first(new Ped(), 300, owner->map(), false);
    PedInstance second(new Ped(), 301, owner->map(), false);
    auto *gun = WeaponInstance::createInstance(g_gameCtrl.weaponManager().getWeapon(Weapon::Pistol));
    gun->setPosition(owner->position());
    gun->setHealth(1);
    const auto count = mission->numWeaponsOnGround();
    mission->addWeaponToGround(gun);
    auto start = [&](PedInstance &ped) {
        ped.setTypeFromValue(PedInstance::kPedTypeCivilian);
        ped.setHealth(10);
        ped.setPosition(owner->position());
        ped.handlePersuadedBy(owner);
        ped.behaviour().handleBehaviourEvent(Behaviour::kBehvEvtActionEnded);
        auto *pickup = new PickupWeaponAction(gun);
        pickup->setWarnBehaviour(true);
        ped.addMovementAction(pickup, false);
        ped.executeAction(40, mission);
        assert(pickup->isWaitingForAnimation());
        pickup->setRunning();
    };
    start(first);
    start(second);
    first.executeAction(40, mission);
    second.executeAction(40, mission);
    assert(first.selectedWeapon() == gun && gun->owner() == &first);
    assert(mission->numWeaponsOnGround() == count);
    assert(!second.numWeapons() && !second.selectedWeapon());
    // A follower reaching the item after the pickup must also fail safely.
    auto *late = new PickupWeaponAction(gun);
    late->setWarnBehaviour(true);
    second.addMovementAction(late, false);
    second.executeAction(40, mission);
    second.selectWeapon(0);
    assert(!second.selectedWeapon() && gun->owner() == &first);
    first.deselectWeapon();
    owner->rmvPersuaded(&first);
    owner->rmvPersuaded(&second);
    if (!previous) owner->deselectWeapon();
    std::cout << "Passed simultaneous and late follower pickups" << std::endl;
}

static void checkBurst(Mission *mission) {
    auto *agent = mission->getSquad()->member(0);
    auto *target = mission->getSquad()->member(1);
    auto *type = g_gameCtrl.weaponManager().getWeapon(Weapon::Uzi);
    auto *gun = WeaponInstance::createInstance(type);
    auto *original = agent->selectedWeapon();
    gun->setOwner(agent);
    agent->addWeapon(gun);
    agent->selectWeapon(*gun);
    assert(agent->selectedWeapon() == gun);
    const auto saved = target->position();
    auto dest = agent->position();
    dest.ox = dest.ox < 128 ? 192 : 64;
    target->setPosition(dest);
    AutomaticShootAction burst(WorldPoint(dest), gun, target);
    for (int i = 0; i < 100; ++i) burst.execute(100, mission, agent);
    assert(burst.isFinished() && gun->ammoRemaining() == type->ammo() - 3*type->ammoPerShot());
    gun->reload();
    AutomaticShootAction interrupted(WorldPoint(dest), gun, target);
    interrupted.execute(40, mission, agent);
    target->setEnergyActivated(true);
    for (int i = 0; i < 100; ++i) interrupted.execute(100, mission, agent);
    assert(interrupted.isFinished() && gun->ammoRemaining() == type->ammo() - type->ammoPerShot());
    target->setEnergyActivated(false);
    gun->reload();
    AutomaticShootAction moving(WorldPoint(dest), gun, target);
    moving.execute(40, mission, agent);
    agent->setSpeed(40);
    for (int i = 0; i < 100; ++i) moving.execute(100, mission, agent);
    assert(moving.isFinished() && gun->ammoRemaining() == type->ammo() - type->ammoPerShot());
    agent->setSpeed(0);
    gun->reload();
    AutomaticShootAction tap(WorldPoint(dest), gun);
    tap.stop();
    for (int i = 0; i < 100; ++i) tap.execute(100, mission, agent);
    assert(tap.isFinished() && gun->ammoRemaining() == type->ammo() - type->ammoPerShot());
    gun->reload();
    AutomaticShootAction held(WorldPoint(dest), gun);
    for (int i = 0; i < 12; ++i) held.execute(100, mission, agent);
    const int remaining = gun->ammoRemaining();
    assert(remaining < type->ammo() - 3*type->ammoPerShot());
    held.stop();
    for (int i = 0; i < 100; ++i) held.execute(100, mission, agent);
    assert(held.isFinished() && gun->ammoRemaining() == remaining);
    target->setPosition(saved);
    agent->deselectWeapon();
    agent->removeWeapon(gun);
    if (original) agent->selectWeapon(*original);
    delete gun;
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
    if (std::string(argv[2]) == "fullscreen") {
        auto *window = SDL_GetWindowFromID(1);
        assert(window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        assert(SDL_GetHintBoolean(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, SDL_TRUE) ==
               (g_Ctx.preferences.startup == Preferences::Native));
        checkMacFullscreen(window);
        app.destroy();
        return 0;
    }
    {
        Research project(Weapon::Uzi, "TEST", 250, Weapon::Unknown);
        project.start();
        assert(project.remainingCost() == 2400);
        assert(project.updateProgression(5, 100) == 50);
        assert(project.remainingCost() == 2350);
        assert(project.decrFunding() && project.getCurrFunding() == 0);
        assert(!project.decrFunding() && project.updateProgression(24, 1000) == 0);
        assert(project.incrFunding() && project.remainingCost() == 2350);
        assert(project.incrFunding());
        const int estimate = project.remainingCost();
        assert(estimate > 0 && project.updateProgression(240, estimate) == estimate);
        assert(project.remainingCost() == 0);
    }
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
    g_Session.setSelectedBlockId(7);
    assert(g_Session.addToTaxRate(5));
    assert(app.saveGameToFile(App::QuickSlot, "QUICK SAVE"));
    g_Session.setSelectedBlockId(8);
    assert(app.loadGameFromFile(App::QuickSlot));
    assert(g_Session.getSelectedBlockId() == 7);
    assert(g_Session.getSelectedBlock().addToTax == 5);
    assert(app.saveHistory() == std::vector<int>{App::QuickSlot});
    for (int i = 0; i < 7; ++i) assert(app.checkpoint(false));
    assert(app.saveHistory().size() == 6);
    assert(app.saveHistory().front() == app.latestSave());
    assert(app.latestSave(true) >= 10 && app.latestSave(true) <= 14);
    File::getGameSavedNames(slots);
    assert(slots[0] == "test");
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
    checkRefill(menus);
    show(fs_game_menus::kMenuIdSelect);
    g_Ctx.preferences.value[Preferences::Transition] = 2;
    menus.setTransitionsEnabled(false);
    show(fs_game_menus::kMenuIdMap);
    {
        auto &reports = g_Ctx.preferences.controls.options[Controls::Reports];
        auto &status = g_Session.getSelectedBlock().status;
        const auto savedStatus = status;
        const int savedReports = reports;
        auto reportPixels = [&]() {
            menus.handleTick(240);
            menus.renderMenu();
            std::vector<uint8> result;
            for (int y = 375; y < 395; ++y) {
                auto *row = g_Screen.pixels() + y * g_Screen.frameWidth();
                result.insert(result.end(), row + 150, row + 496);
            }
            return result;
        };
        reports = 0;
        status = BLK_AVAIL;
        const auto background = reportPixels();
        reports = 1;
        assert(reportPixels() == background);
        status = BLK_FINISHED;
        assert(reportPixels() != background);
        status = BLK_AVAIL;
        assert(reportPixels() == background);
        status = savedStatus;
        reports = savedReports;
    }
    bool testedArrows = false;
    for (int i = 0; i < 50; ++i) {
        int n = g_Session.getBlock(i).mis_id;
        bool retake = !missions.count(n);
        if (retake) {
            assert(revolt && g_Session.getBlock(i).status == BLK_FINISHED);
            g_Session.getBlock(i).status = BLK_REBEL;
        }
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
        BriefingLayoutTest(&menus).check(brief);
        g_Session.getSelectedBlock().enhanceLevel = brief->nb_enhts();
        show(fs_game_menus::kMenuIdBrief);
        bool testControls = n == (revolt ? 17 : 1);
        if (testControls) g_Ctx.preferences.controls.preset(true);
        show(fs_game_menus::kMenuIdLoading);
        menus.handleTick(2100);
        assert(g_Session.getMission());
        if (testControls) {
            checkContestedPickup(g_Session.getMission());
            checkRoute(g_Session.getMission());
            checkBurst(g_Session.getMission());
            checkControls(menus);
        }
        if (!testedArrows) testedArrows = checkArrows(menus, g_Session.getMission());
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
        if (i == 49) {
            g_Ctx.preferences.controls.options[Controls::PauseMenu] = 1;
            assert(app.isRunning());
            if (revolt) {
                SDL_Event close{};
                close.type = SDL_WINDOWEVENT;
                close.window.event = SDL_WINDOWEVENT_CLOSE;
                assert(SDL_PushEvent(&close) == 1);
                menus.handleEvents();
                assert(!app.isRunning());
            } else {
                SDL_Event event{};
                event.type = SDL_KEYDOWN;
                event.key.keysym.sym = SDLK_ESCAPE;
                assert(SDL_PushEvent(&event) == 1);
                menus.handleEvents();
                clickPauseButton(menus, 5);
                assert(app.isRunning());
                clickPauseButton(menus, 0);
                assert(!app.isRunning());
            }
        }
        g_Session.getMission()->endWithStatus(Mission::kMissionStatusAborted);
        show(fs_game_menus::kMenuIdDebrief);
        if (retake) g_Session.mark_selected_block_completed();
        show(fs_game_menus::kMenuIdMap);
    }
    {
        assert(testedArrows);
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
    std::cout << "Passed 50 mission starts (" << missions.size() << " campaign, "
              << 50 - missions.size() << " retakes)" << std::endl;
    app.destroy();
}
