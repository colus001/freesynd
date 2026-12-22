#include "app.h"
#include "gameplaymenu.h"
#include "menus/gamemenuid.h"
#include "mission.h"
#include "model/vehicle.h"
#include <algorithm>
#include <cmath>

namespace {
const Controls &controls() { return g_Ctx.preferences.controls; }
bool korean() { return g_Ctx.currLanguage() == AppContext::KOREAN; }
const TilePoint &location(PedInstance *p) {
    return p->inVehicle() ? p->inVehicle()->position() : p->position();
}

// DOS MAIN.EXE, code offset 0x24728: the panic command requests a
// weapon at distance zero. This order differs from the equipment ranks.
void equipPanicWeapon(PedInstance *agent) {
    constexpr Weapon::WeaponType order[] = {Weapon::Laser, Weapon::Minigun, Weapon::Uzi,
        Weapon::Flamer, Weapon::Shotgun, Weapon::LongRange, Weapon::Pistol, Weapon::GaussGun};
    for (auto type : order) {
        for (int i = 0; i < agent->numWeapons(); ++i) {
            auto *w = agent->weapon(i);
            if (w->isInstanceOf(type) && w->ammoRemaining() > 0 && w->canShoot()) {
                if (agent->selectedWeapon() != w) agent->selectWeapon(i);
                return;
            }
        }
    }
}

bool panicTarget(PedInstance *p) {
    if (p->isOurAgent() || !p->isAlive() || p->isPersuaded() || p->inVehicle() ||
        p->isEnergyShieldActivated()) return false;
    if (p->type() == PedInstance::kPedTypeAgent) return true;
    return (p->type() == PedInstance::kPedTypeGuard || p->type() == PedInstance::kPedTypePolice)
        && p->selectedWeapon() && p->selectedWeapon()->canShoot();
}
}

int GameplayMenu::panelOffset() const {
    return (g_Screen.frameWidth() - GAME_SCREEN_WIDTH) / 2;
}

int GameplayMenu::zoomLeft() const {
    return 128 + (g_Screen.frameWidth() - 128) / 4;
}

void GameplayMenu::mapPixel(int &x, int &y) const {
    if (x < 129) return;
    if (zoom_ < 0) {
        x = 128 + 2 * (x - 128) - (g_Screen.frameWidth() - 128) / 2;
        y = 2 * y - 200;
    } else if (zoom_ > 0) {
        x = zoomLeft() + (x - 128) / 2;
        y = 100 + y / 2;
    }
}

Point2D GameplayMenu::projected(const TilePoint &pt) const {
    Point2D result;
    mission_->get_map()->tileToScreenPoint(pt, &result);
    result.y -= pt.tz * (TILE_HEIGHT / 3) + pt.oz * (TILE_HEIGHT / 3) / 128;
    return result;
}

void GameplayMenu::setOrigin(int x, int y) {
    Map *map = mission_->get_map();
    TilePoint pt = map->screenToTilePoint(x, y);
    // Clamp in isometric space, retaining sub-tile movement at the edges.
    int u = std::clamp(pt.tx * 256 + pt.ox, int(mission_->minX()) * 256, int(mission_->maxX()) * 256);
    int v = std::clamp(pt.ty * 256 + pt.oy, int(mission_->minY()) * 256, int(mission_->maxY()) * 256);
    map->tileToScreenPoint(u / 256, v / 256, 0, u % 256, v % 256, &displayOriginPt_);
    needRendering();
}

void GameplayMenu::centerSelection() {
    int x = 0, y = 0, count = 0;
    for (auto *agent : selection_) {
        auto point = projected(location(agent));
        x += point.x;
        y += point.y;
        ++count;
    }
    if (count) {
        setOrigin(x / count - (g_Screen.frameWidth() - 129) / 2, y / count - GAME_SCREEN_HEIGHT / 2);
        handleMouseMotion(last_motion_x_, last_motion_y_, 0, KMD_NONE);
    }
}

void GameplayMenu::number(int digit, bool additive, bool portrait) {
    const int id = digit + (portrait ? 10 : 0);
    const uint32_t now = g_System.getTicks();
    bool twice = controls()[Controls::DoubleTap] && !additive && lastNumber_ == id &&
                 now - lastTap_ <= uint32_t(controls()[Controls::TapMs]);
    lastNumber_ = twice || additive ? -1 : id;
    lastTap_ = now;
    if (isPlayerShooting_) stopShootingEvent();
    if (digit) {
        auto *agent = mission_->getSquad()->member(digit - 1);
        if (!agent || !agent->isAlive()) return;
        selectAgent(digit - 1, additive);
    } else if (twice || (!portrait && controls()[Controls::GroupKeys])) {
        selection_.selectAllAgents(true);
        updateSelectAll();
        needRendering();
    } else selectAllAgents();
    if (twice) centerSelection();
}

bool GameplayMenu::pan(int elapsed) {
    const auto &c = controls();
    bool highlight = c[Controls::Highlight] && (g_System.getKeyModState() & KMD_ALT);
    if (highlight != markers_) { markers_ = highlight; needRendering(); }
    if (!c[Controls::Pan]) {
        bool moved = scroll_x_ && scrollOnX();
        if (scroll_y_) moved |= scrollOnY();
        scroll_x_ = scroll_y_ = 0;
        return moved;
    }
    if (!SDL_GetKeyboardFocus() || drag_ != None || ipa_chng_.ipa_chng >= 0) return false;
    const auto *keys = SDL_GetKeyboardState(nullptr);
    const bool letters = !(SDL_GetModState() & (KMOD_GUI | KMOD_CTRL | KMOD_ALT));
    int x = int(keys[SDL_SCANCODE_RIGHT] || (letters && keys[SDL_SCANCODE_D]))
          - int(keys[SDL_SCANCODE_LEFT] || (letters && keys[SDL_SCANCODE_A]));
    int y = int(keys[SDL_SCANCODE_DOWN] || (letters && keys[SDL_SCANCODE_S]))
          - int(keys[SDL_SCANCODE_UP] || (letters && keys[SDL_SCANCODE_W]));
    int rate = c[Controls::KeyboardRate];
    if (!x && !y && c[Controls::Margin] && SDL_GetMouseFocus() == SDL_GetKeyboardFocus()) {
        const int margin = c[Controls::Margin];
        x = (last_motion_x_ >= g_Screen.frameWidth() - margin) - (last_motion_x_ < margin);
        y = (last_motion_y_ >= GAME_SCREEN_HEIGHT - margin) - (last_motion_y_ < margin);
        rate = c[Controls::EdgeRate];
    }
    if (!x && !y) { fractionX_ = fractionY_ = 0; return false; }
    double pixels = 512.0 * rate * std::min(elapsed, 100) / 100000.0;
    if (zoom_ > 0) pixels /= 2;
    if (zoom_ < 0) pixels *= 2;
    if (x && y) pixels /= std::sqrt(2.0);
    if (g_System.getKeyModState() & KMD_SHIFT) pixels *= c[Controls::Boost];
    fractionX_ += x * pixels;
    fractionY_ += y * pixels;
    const int dx = int(fractionX_), dy = int(fractionY_);
    fractionX_ -= dx;
    fractionY_ -= dy;
    setOrigin(displayOriginPt_.x + dx, displayOriginPt_.y + dy);
    return true;
}

void GameplayMenu::finishSelection(int x, int y, bool additive) {
    if (isPlayerShooting_) stopShootingEvent();
    x = std::max(x, 129);
    mapPixel(x, y);
    mapPixel(dragX_, dragY_);
    bool found = additive && selection_.size();
    for (int i = 0; i < 4; ++i) {
        auto *agent = mission_->getSquad()->member(i);
        if (!agent || !agent->isAlive()) continue;
        auto point = projected(location(agent));
        int sx = point.x - displayOriginPt_.x + 129, sy = point.y - displayOriginPt_.y;
        if (sx < std::min(x,dragX_) || sx > std::max(x,dragX_) ||
            sy < std::min(y,dragY_) || sy > std::max(y,dragY_)) continue;
        if (!found || !selection_.isAgentSelected(i)) selection_.selectAgent(i, found);
        found = true;
    }
    if (found) { updateSelectAll(); centerMinimapOnLeader(); highlightLeaderMarker(); }
}

void GameplayMenu::openPanel(Panel panel) {
    pendingClick_ = {};
    mapButtons_ = 0;
    if (isPlayerShooting_) stopShootingEvent();
    drag_ = None;
    ipa_chng_.ipa_chng = -1;
    lastNumber_ = -1;
    backPanel_ = panel_ == Pause ? Pause : Closed;
    panel_ = panel;
    hoverRow_ = -1;
    g_System.usePointerCursor();
    needRendering();
}

int GameplayMenu::panelRowAt(int x, int y) const {
    x -= panelOffset();
    if (x < 250 || x >= 518 || y < 136 || y >= 316) return -1;
    const int row = (y - 136) / 30;
    if ((y - 136) % 30 >= 26) return -1;
    if (panel_ == Pause) {
        if (row == 1 && !g_App.canRetry()) return -1;
        if (row == 4 && (mission_->completed() || mission_->failed())) return -1;
    } else if (panel_ != Options && panel_ != Help && row > 1) return -1;
    return row;
}

void GameplayMenu::panelAction(int row) {
    if (panel_ == Help) { openPanel(backPanel_); return; }
    if (panel_ == Pause) {
        if (row == 0) {
            paused_ = false;
            openPanel(Closed);
        }
        if (row == 1 && g_App.canRetry()) openPanel(Retry);
        if (row == 2) openPanel(Options);
        if (row == 3) openPanel(Help);
        if (row == 4 && !mission_->completed() && !mission_->failed()) openPanel(Abort);
        if (row == 5) openPanel(QuitGame);
    } else if (panel_ == Options) {
        const Controls::Setting settings[] = {Controls::Tactical, Controls::Pan, Controls::DoubleTap,
                                               Controls::Paths, Controls::Health, Controls::EnemyArrows};
        auto pending = g_Ctx.preferences;
        pending.controls.adjust(settings[row], 1);
        if (g_App.savePreferences(pending) && !controls()[Controls::Tactical]) tactical_ = false;
        needRendering();
    } else if (row == 1) openPanel(backPanel_);
    else if (row == 0) {
        Panel action = panel_;
        openPanel(Closed);
        if (action == QuitGame) {
            g_App.quit();
        } else if (action == Abort || action == Retry) {
            mission_->endWithStatus(Mission::kMissionStatusAborted);
            if (action == Retry) g_App.requestRetry();
            menu_manager_->gotoMenu(action == Retry ? fs_game_menus::kMenuIdLoading : fs_game_menus::kMenuIdDebrief);
        } else if (action == SelfDestruct) {
            std::vector<PedInstance *> agents;
            for (auto *agent : selection_) agents.push_back(agent);
            for (auto *agent : agents) agent->commitSuicide();
        }
    }
}

bool GameplayMenu::controlKey(Key key, int mods) {
    dispatchMapClick();
    const auto &c = controls();
    const int k = key.unicode;
    const bool numberKey = key.keyVirt >= KVT_NUMPAD0 && key.keyVirt <= KVT_NUMPAD4;
    if (panel_ != Closed && key.repeat) return true;
    if (key.repeat && (numberKey || k == 'p' || k == K_SPACE ||
            key.keyFunc == KFC_ESCAPE || c[Controls::Shortcuts] || c[Controls::Speed])) {
        if (key.keyFunc < KFC_UP || key.keyFunc > KFC_LEFT) return true;
    }
    if (!numberKey) lastNumber_ = -1;
    if (panel_ != Closed) {
        if (key.keyFunc == KFC_ESCAPE) openPanel(backPanel_);
        else if (k == '?') openPanel(panel_ == Pause ? Help : backPanel_);
        else if (key.keyFunc == KFC_RETURN) panelAction(0);
        else if (k >= '1' && k <= '6') panelAction(k - '1');
        return true;
    }
    if (paused_ && key.keyFunc == KFC_ESCAPE && c[Controls::PauseMenu]) {
        openPanel(Pause);
        return true;
    }
    if (paused_) return false;
    if (key.keyFunc == KFC_ESCAPE && (c[Controls::PauseMenu] || c[Controls::Confirm])) {
        if (!c[Controls::PauseMenu] && (mission_->completed() || mission_->failed())) return true;
        openPanel(c[Controls::PauseMenu] ? Pause : Abort);
        return true;
    }
    if (k == '?' && (c[Controls::Shortcuts] || c[Controls::PauseMenu])) {
        openPanel(Help);
        return true;
    }
    if (mission_->failed() || mission_->completed()) return false;
    if (c[Controls::Zoom] && (k == '[' || k == ']' ||
        key.keyFunc == KFC_ZOOM_IN || key.keyFunc == KFC_ZOOM_OUT)) {
        if (drag_ == None) {
            const int delta = k == ']' || key.keyFunc == KFC_ZOOM_IN ? 1 : -1;
            zoom_ = std::clamp(zoom_ + delta, -1, 1);
            handleMouseMotion(last_motion_x_, last_motion_y_, 0, KMD_NONE);
            needRendering();
        }
        return true;
    }
    if (k == K_SPACE && c[Controls::Tactical]) {
        tactical_ = !tactical_;
        if (isPlayerShooting_) stopShootingEvent();
        needRendering();
        return true;
    }
    if (tactical_ && (k == 'p' || key.keyFunc == KFC_ESCAPE)) {
        tactical_ = false;
        needRendering();
        return true;
    }
    if (c[Controls::Speed] && (k == K_MINUS || k == K_PLUS || k == '=')) {
        speed_ = k == K_MINUS ? std::max(1, speed_/2) : std::min(8, speed_*2);
        needRendering();
        return true;
    }
    if (c[Controls::Pan] && key.keyFunc >= KFC_UP && key.keyFunc <= KFC_LEFT) return true;
    if (isLetterD(k) && (mods & KMD_CTRL) && c[Controls::Confirm]) {
        openPanel(SelfDestruct);
        return true;
    }
    if (c[Controls::GroupKeys] && numberKey && (mods & KMD_SHIFT)) {
        number(key.keyVirt - KVT_NUMPAD0, true, false);
        return true;
    }
    if (c[Controls::GroupKeys] && key.keyFunc == KFC_TAB) {
        if (isPlayerShooting_) stopShootingEvent();
        int step = (mods & KMD_SHIFT) ? 3 : 1;
        for (int i = 1; i <= 4; ++i) {
            int slot = (selection_.getLeaderSlot() + step * i) % 4;
            auto *agent = mission_->getSquad()->member(slot);
            if (agent && agent->isAlive()) { selectAgent(slot, false); break; }
        }
        return true;
    }
    if (!c[Controls::Shortcuts] || (mods & (KMD_CTRL | KMD_ALT | KMD_GUI))) return false;
    auto command = c.keys.find(char(k));
    if (command == std::string::npos) return false;
    auto *leader = selection_.leader();
    if (command == Controls::Panic) {
        togglePanic();
    } else if (command == Controls::Next || command == Controls::Previous) {
        const int count = leader->numWeapons();
        if (!count) return true;
        int i = 0;
        while (i < count && leader->weapon(i) != leader->selectedWeapon()) ++i;
        int next = command == Controls::Next ? (i == count ? 0 : (i+1)%count) : (i+count-1)%count;
        if (leader->weapon(next) != leader->selectedWeapon()) selection_.selectWeaponFromLeader(next, false);
    } else {
        if (isPlayerShooting_) stopShootingEvent();
        if (command == Controls::Stop)
            for (int i = 0; i < AgentManager::kMaxSlot; ++i)
                if (selection_.isAgentSelected(i)) endPanic(i);
        for (auto *agent : selection_) {
            if (command == Controls::Stop) {
                agent->stopShooting();
                agent->stopMovement();
            } else if (command == Controls::Holster) {
                agent->stopUsingWeapon();
                agent->deselectWeapon();
            } else agent->selectMedikitOrShield(command == Controls::Heal ? Weapon::MediKit : Weapon::EnergyShield);
        }
        if (command == Controls::Holster) holsterPanicWeapons();
    }
    needRendering();
    return true;
}

void GameplayMenu::togglePanic() {
    if (mission_->completed() || mission_->failed()) return;
    if (isPlayerShooting_) stopShootingEvent();
    bool enable = false;
    for (int i = 0; i < AgentManager::kMaxSlot; ++i)
        if (selection_.isAgentSelected(i) && !panic_[i].active) enable = true;
    for (int i = 0; i < AgentManager::kMaxSlot; ++i) {
        auto *a = mission_->getSquad()->member(i);
        auto &state = panic_[i];
        if (!selection_.isAgentSelected(i) || !a || !a->isAlive() || state.active == enable) continue;
        if (!enable) { endPanic(i); continue; }
        state = {true, true, a->adrenaline_->getAmount(), a->perception_->getAmount(),
                 a->intelligence_->getAmount()};
        // Only change the requested doses. Dependency and fatigue keep evolving.
        a->adrenaline_->setAmount(100);
        a->perception_->setAmount(100);
        a->intelligence_->setAmount(100);
    }
    needRendering();
}

void GameplayMenu::holsterPanicWeapons() {
    for (int i = 0; i < AgentManager::kMaxSlot; ++i) {
        auto &state = panic_[i];
        if (!state.active || !selection_.isAgentSelected(i)) continue;
        auto *agent = mission_->getSquad()->member(i);
        if (!agent || agent->selectedWeapon()) continue;
        state.target = nullptr;
        state.equip = false;
        state.holstered = true;
    }
}

void GameplayMenu::endPanic(int slot) {
    auto &state = panic_[slot];
    if (!state.active) return;
    auto *a = mission_->getSquad()->member(slot);
    if (a && a->isAlive()) {
        a->stopShooting();
        a->adrenaline_->setAmount(state.adrenaline);
        a->perception_->setAmount(state.perception);
        a->intelligence_->setAmount(state.intelligence);
    }
    state = {};
}

// The DOS input handler boosts doses once; its pedestrian update keeps
// scanning while intelligence and perception exceed dependency.
void GameplayMenu::updatePanic(int elapsed) {
    if (std::none_of(panic_.begin(), panic_.end(), [](const PanicState &s) { return s.active; }))
        return;
    // DOS 1CBF0 rotates through observers, not through potential targets.
    // Count other pedestrians too, without changing their own AI.
    for (auto &state : panic_) state.scanDue = false;
    int budget = 8;
    const size_t count = mission_->numPeds();
    for (size_t n = 0; n < count && budget; ++n) {
        auto *ped = mission_->ped(panicCursor_ % count);
        panicCursor_ = (panicCursor_ + 1) % count;
        if (!ped->isAlive() || ped->inVehicle() || ped->type() == PedInstance::kPedTypeCriminal)
            continue;
        --budget;
        if (ped->isOurAgent())
            for (int i = 0; i < AgentManager::kMaxSlot; ++i)
                if (mission_->getSquad()->member(i) == ped) panic_[i].scanDue = true;
    }
    for (int i = 0; i < AgentManager::kMaxSlot; ++i) {
        auto &state = panic_[i];
        if (!state.active) continue;
        auto *a = mission_->getSquad()->member(i);
        if (!a || !a->isAlive()) { state = {}; continue; }
        auto *action = a->currentAction();
        const bool walking = action && action->type() == Action::kActTypeWalk &&
                             action->isRunning() && !action->next();
        if (a->inVehicle() || a->isUsingWeapon() || (action && !walking) ||
            (isPlayerShooting_ && selection_.isAgentSelected(i))) {
            state.target = nullptr;
            continue;
        }
        auto *weapon = a->selectedWeapon();
        if (state.holstered) {
            if (!weapon || !weapon->canShoot()) continue;
            state.holstered = false;
        }
        if (state.equip || !weapon || (weapon->canShoot() && weapon->ammoRemaining() <= 0)) {
            equipPanicWeapon(a);
            state.equip = false;
            weapon = a->selectedWeapon();
        }
        if (!weapon || !weapon->canShoot() || !a->canAddUseWeaponAction()) {
            state.target = nullptr;
            continue;
        }
        if (!state.target && !state.scanDue) continue;
        const int perception = a->perception_->getAmount() - a->perception_->getDependency();
        if (a->intelligence_->getAmount() <= a->intelligence_->getDependency() || perception <= 0) {
            state.target = nullptr;
            continue;
        }
        const int range = weapon->range() * perception / (100 - a->perception_->getDependency());
        WorldPoint from(a->position());
        from.z += a->sizeZ()/2;
        auto inSight = [&](PedInstance *p, WorldPoint &to) {
            if (p->map() != a->map() || !panicTarget(p)) return false;
            to = WorldPoint(p->position());
            to.z += p->sizeZ()/2;
            double distance = a->distanceToPosSz(to);
            if (distance <= 0 || distance >= std::min(range, 14 * 256) ||
                mission_->checkBlockedByTile(from, &to, false, range) != 1) return false;
            WorldPoint start = from, end = to;
            auto *blocker = mission_->checkBlockedByObject(&start, &end, &distance, a);
            return !blocker || blocker == p;
        };
        WorldPoint to;
        if (state.target) {
            if (action || a->isMoving() || !inSight(state.target, to)) {
                state.target = nullptr;
                continue;
            }
            state.aimMs -= elapsed;
            if (state.aimMs <= 0) {
                a->addActionShootAt(to, state.target);
                state.target = nullptr;
            }
            continue;
        }
        for (size_t j = 0; j < count; ++j) {
            auto *p = mission_->ped(j);
            if (!inSight(p, to)) continue;
            if (walking) a->stopMovement();
            if (a->isMoving() || a->currentAction()) break;
            a->setDirectionTowardPosition(to);
            state.target = p;
            state.aimMs = PedInstance::kDefaultShootReactionTime;
            break;
        }
    }
}

void GameplayMenu::markClick(Point2D point, ClickKind kind) {
    if (!controls()[Controls::ClickMarker]) return;
    clickPoint_ = point;
    clickKind_ = kind;
    clickMs_ = 450;
    needRendering();
}

Point2D GameplayMenu::routePoint(TilePoint pt) const {
    // Match MapRenderer::drawObjectsOnTile and MapObject::offzOnStairs.
    if (pt.tx >= 0 && pt.tx < mission_->mmax_x_ && pt.ty >= 0 && pt.ty < mission_->mmax_y_ &&
        pt.tz >= 0 && pt.tz < mission_->mmax_z_) {
        switch (mission_->mtsurfaces_[pt.tx + pt.ty*mission_->mmax_x_ + pt.tz*mission_->mmax_m_xy]) {
        case 1: pt.oz = 127 - pt.oy/2; break;
        case 2: pt.oz = pt.oy/2; break;
        case 3: pt.oz = pt.ox/2; break;
        case 4: pt.oz = 127 - pt.ox/2; break;
        default: pt.oz = 0; break;
        }
    }
    auto point = projected(pt);
    point.y += TILE_HEIGHT/3;
    return point;
}

void GameplayMenu::drawMapSymbol(Point2D point, ClickKind kind) {
    // Invert mapPixel after scaling so the reticle stays the same size.
    int x = point.x - displayOriginPt_.x + 129;
    int y = point.y - displayOriginPt_.y;
    if (zoom_ < 0) {
        x = 128 + (x - 128 + (g_Screen.frameWidth() - 128) / 2) / 2;
        y = (y + 200) / 2;
    } else if (zoom_ > 0) {
        x = 128 + (x - zoomLeft()) * 2;
        y = (y - 100) * 2;
    }
    const int color = kind == ClickKind::Order ? fs_cmn::kColorYellow : fs_cmn::kColorLightRed;
    auto pixel = [](int px, int py, int ink) {
        if (px >= 129 && px < g_Screen.frameWidth() && py >= 0 && py < GAME_SCREEN_HEIGHT)
            g_Screen.setPixel(px, py, ink);
    };
    // Outline the whole shape before drawing its bright pixels.
    for (bool outline : {true, false}) {
        auto dot = [&](int dx, int dy) {
            if (outline) {
                pixel(x+dx-1, y+dy, 0);
                pixel(x+dx+1, y+dy, 0);
                pixel(x+dx, y+dy-1, 0);
                pixel(x+dx, y+dy+1, 0);
            } else pixel(x+dx, y+dy, color);
        };
        for (int sx : {-1, 1}) for (int sy : {-1, 1}) {
            if (kind == ClickKind::Invalid) {
                for (int i = 0; i <= 4; ++i) dot(sx*i, sy*i);
            } else {
                for (int i = 0; i <= 2; ++i) dot(sx*i, sy*3);
                dot(sx*3, sy*2);
                dot(sx*4, sy);
                dot(sx*4, 0);
            }
        }
    }
}

void GameplayMenu::drawClickMarker() {
    if (!controls()[Controls::ClickMarker] || panel_ != Closed || paused_) return;
    if (clickMs_ > 0) drawMapSymbol(clickPoint_, clickKind_);
    for (auto *agent : selection_) {
        if (!agent->isAlive()) continue;
        for (auto *action = agent->currentAction(); action; action = action->next()) {
            if (action->isFinished()) continue;
            if (auto *drive = dynamic_cast<DriveVehicleAction *>(action)) {
                if (auto *vehicle = agent->inVehicle()) {
                    auto goal = drive->destination();
                    goal.tz = vehicle->tileZ();
                    if (action->isRunning() && !vehicle->movementPath().empty())
                        goal = vehicle->movementPath().back();
                    drawMapSymbol(routePoint(goal), ClickKind::Order);
                }
                continue;
            }
            auto *walk = dynamic_cast<WalkAction *>(action);
            if (!walk || agent->inVehicle()) continue;
            const auto &path = agent->movementPath();
            auto goal = action == agent->currentAction() && !path.empty() && action->isRunning()
                ? path.back() : walk->destination();
            drawMapSymbol(routePoint(goal), ClickKind::Order);
        }
    }
}

void GameplayMenu::drawIndicators() {
    const auto &c = controls();
    auto screen = [&](const TilePoint &pos, bool feet = false) {
        auto p = feet ? routePoint(pos) : projected(pos);
        p.x += 129 - displayOriginPt_.x;
        p.y -= displayOriginPt_.y;
        if (zoom_ < 0) {
            p.x = 128 + (p.x - 128 + (g_Screen.frameWidth() - 128) / 2) / 2;
            p.y = (p.y + 200) / 2;
        }
        return p;
    };
    auto visible = [](Point2D p) { return p.x >= 129 && p.x < g_Screen.frameWidth() && p.y >= 0 && p.y < 400; };
    std::vector<Point2D> numbers, bars;
    for (int i = 0; i < 4; ++i) {
        auto *a = mission_->getSquad()->member(i);
        if (a && a->isAlive()) numbers.push_back(screen(location(a)));
    }
    for (int i = 0; i < 4; ++i) {
        auto *a = mission_->getSquad()->member(i);
        if (!a || !a->isAlive()) continue;
        auto p = screen(location(a));
        // Leave the original animated slot number clear. Overview shrinks
        // the sprite before this pass; 2x zoom scales both layers together.
        const bool health = c[Controls::Health] && a->startHealth() > 0;
        if ((health || panic_[i].active) && visible(p)) {
            const bool small = zoom_ < 0;
            int y = p.y - (small ? 19 : 32);
            auto overlaps = [&]() {
                for (auto n : numbers)
                    if (abs(n.x-p.x) < 17 && abs(n.y-(small ? 10 : 20)-y) < (small ? 7 : 10)) return true;
                for (auto b : bars)
                    if (abs(b.x-p.x) < 21 && abs(b.y-y) < 8) return true;
                return false;
            };
            while (y >= 2 && overlaps()) --y;
            if (y >= 2 && p.x >= 137 && p.x+14 <= g_Screen.frameWidth()) {
                bars.push_back({p.x,y});
                if (health) {
                    g_Screen.drawRect(p.x-8,y,16,3,0);
                    int hp = std::clamp(14*a->health()/a->startHealth(), 1, 14);
                    g_Screen.drawRect(p.x-7,y+1,hp,1,hp <= 3 ? 14 : 11);
                }
                if (panic_[i].active) {
                    int x = p.x + (health ? 10 : 0);
                    g_Screen.drawRect(x,y-1,2,4,0);
                    g_Screen.drawRect(x,y-2,2,4,fs_cmn::kColorLightRed);
                    g_Screen.drawRect(x,y+3,2,2,fs_cmn::kColorLightRed);
                }
            }
        }
        if (c[Controls::Paths] && selection_.isAgentSelected(i)) {
            p = screen(location(a), true);
            const auto &path = a->inVehicle() ? a->inVehicle()->movementPath() : a->movementPath();
            for (const auto &pt : path) {
                auto to = screen(pt, true);
                if (visible(p) && visible(to)) g_Screen.drawLine(p.x,p.y,to.x,to.y,11,3);
                p = to;
            }
        }
    }
}

// Negative: invalid ground. Positive: squad slots that couldn't reach it.
void GameplayMenu::routeFeedback(int blockedAgents) {
    if (!controls()[Controls::Routing] && !routeNoticeMs_) return;
    blockedAgents_ = blockedAgents;
    routeNoticeMs_ = blockedAgents ? 1800 : 0;
    needRendering();
}

void GameplayMenu::drawControls() {
    if (drag_ == SelectBox) {
        int x = last_motion_x_, y = last_motion_y_;
        g_Screen.drawLine(dragX_,dragY_,x,dragY_,11);
        g_Screen.drawLine(x,dragY_,x,y,11);
        g_Screen.drawLine(x,y,dragX_,y,11);
        g_Screen.drawLine(dragX_,y,dragX_,dragY_,11);
    }
    auto drawBadge = [&](const char *label, bool right) {
        const int width = gameFont()->textWidth(label, false, false) + 8;
        const int x = right ? g_Screen.frameWidth() - 6 - width : 136;
        g_Screen.drawRect(x, 6, width, gameFont()->textHeight(false) + 4, 0);
        gameFont()->drawText(x + 4, 8, label, fs_cmn::kColorYellow);
    };
    if (speed_ != 2 || tactical_)
        drawBadge(tactical_ ? (korean() ? "전술 정지  SPACE" : "TACTICAL  SPACE") :
                  speed_ == 1 ? "0.5X" : speed_ == 4 ? "2X" : "4X", false);
    if (paused_ && panel_ == Closed) {
        auto label = getMessage("GAME_PAUSED");
        int w = gameFont()->textWidth(label.c_str(), false, false);
        int h = gameFont()->textHeight(false);
        int x = (g_Screen.frameWidth() - w) / 2, y = (GAME_SCREEN_HEIGHT - h) / 2;
        g_Screen.drawRect(x - 10, y - 5, w + 20, h + 10);
        gameFont()->drawText(x, y, label.c_str(), 11);
    }
    if (zoom_ && panel_ == Closed) drawBadge(zoom_ < 0 ? "0.5X" : "2X", true);
    if (panel_ == Closed) {
        if (!paused_ && controls()[Controls::PauseMenu] && (mission_->completed() || mission_->failed())) {
            const std::string label = getMessage(mission_->completed() ? "HINT_MISSION_COMPLETE" :
                                                 "HINT_MISSION_FAILED") + "   " + getMessage("HINT_PRESS_SPACE");
            const int width = gameFont()->textWidth(label.c_str(), false, false);
            const int x = (g_Screen.frameWidth() + 128 - width) / 2;
            g_Screen.drawRect(x-8, 362, width+16, 24, 0);
            gameFont()->drawText(x, 368, label.c_str(), 11);
        } else if (routeNoticeMs_ > 0 && !paused_ && !mission_->completed() && !mission_->failed()) {
            std::string label = korean() ? "이동할 수 없는 지점입니다" : "INVALID DESTINATION";
            if (blockedAgents_ > 0) {
                label = korean() ? "경로 없음   요원" : "NO ROUTE   AGENT";
                for (int i = 0; i < 4; ++i)
                    if (blockedAgents_ & (1 << i)) label += " " + std::to_string(i + 1);
            }
            const int width = gameFont()->textWidth(label.c_str(), false, false);
            const int x = (g_Screen.frameWidth() + 128 - width) / 2;
            g_Screen.drawRect(x-8, 362, width+16, 24, 0);
            gameFont()->drawText(x, 368, label.c_str(), fs_cmn::kColorLightRed);
        }
        return;
    }
    const int offset = panelOffset();
    auto text = [&](int x, int y, const std::string &s, int color = 11) {
        gameFont()->drawText(x + offset,y,s.c_str(),color);
    };
    const int height = panel_ == Pause ? 284 : panel_ == Help ? 244 : 226;
    g_Screen.drawRect(234 + offset,96,300,height,11);
    g_Screen.drawRect(236 + offset,98,296,height-4,0);
    text(252,110, panel_ == QuitGame ? (korean() ? "게임을 종료할까요?" : "QUIT GAME?") :
                                        (korean() ? "일시정지" : "PAUSED"));
    text(483,110,"ESC");
    auto line = [&](int i, const std::string &label, bool danger = false) {
        const int y = 136 + 30*i;
        const int accent = danger ? fs_cmn::kColorLightRed : 11;
        const bool hover = i == hoverRow_;
        // Use the mission palette; sprite index 252 can be black here.
        g_Screen.drawRect(250+offset,y,268,26,accent);
        g_Screen.drawRect(251+offset,y+1,266,24,hover ? accent : 0);
        const int ink = hover ? 0 : accent;
        text(260,y+7,std::to_string(i+1),ink);
        text(288,y+7,label,ink);
    };
    if (panel_ == Pause) {
        line(0,korean() ? "계속하기" : "RESUME");
        if (g_App.canRetry()) line(1,korean() ? "다시 시작" : "RETRY");
        line(2,korean() ? "조작 설정" : "CONTROLS");
        line(3,korean() ? "단축키" : "SHORTCUTS");
        if (!mission_->completed() && !mission_->failed()) line(4,korean() ? "미션 포기" : "ABORT");
        line(5,korean() ? "게임 종료" : "QUIT GAME",true);
        g_Screen.drawHLine(250+offset,316,268,11);
        const auto &c = controls();
        if (c[Controls::Tactical]) text(252,324,korean() ? "SPACE 전술 정지" : "SPACE TACTICAL");
        text(392,324,korean() ? "P 일시정지" : "P PAUSE");
        if (c[Controls::Pan]) text(252,342,korean() ? "WASD 이동" : "WASD PAN");
        if (c[Controls::Zoom]) text(392,342,korean() ? "휠 확대 / 축소" : "WHEEL ZOOM");
        if (c[Controls::Shortcuts]) {
            auto key = [&](int i) { return std::string(1, char(c.keys[i] - 'a' + 'A')); };
            text(252,360,key(Controls::Previous)+"/"+key(Controls::Next)+(korean() ? " 무기" : " WEAPON"));
            text(334,360,key(Controls::Heal)+(korean() ? " 치료" : " HEAL"));
            text(392,360,key(Controls::Stop)+(korean() ? " 중지" : " STOP"));
            text(448,360,key(Controls::Holster)+(korean() ? " 무기 해제" : " HOLSTER"));
        }
    } else if (panel_ == Options) {
        const char *ko[] = {"전술 일시정지","연속 화면 이동","두 번 눌러 이동","이동 경로","체력 표시","적 요원 방향"};
        const char *en[] = {"TACTICAL PAUSE","SMOOTH PAN","DOUBLE TAP","PATHS","HEALTH","ENEMY ARROWS"};
        const Controls::Setting ids[] = {Controls::Tactical, Controls::Pan, Controls::DoubleTap,
                                         Controls::Paths, Controls::Health, Controls::EnemyArrows};
        for (int i = 0; i < 6; ++i) {
            line(i,korean() ? ko[i] : en[i]);
            text(465,143+30*i,controls()[ids[i]] ? "ON" : "OFF",i == hoverRow_ ? 0 : 11);
        }
    } else if (panel_ == Help) {
        const auto &c = controls();
        const char *ko[] = {"이전 무기","다음 무기","치료","실드","행동 중지","무기 해제","비상 전투"};
        const char *en[] = {"PREV","NEXT","HEAL","SHIELD","STOP","HOLSTER","PANIC"};
        text(252,140,c[Controls::DoubleTap] ? (korean() ? "1-4  선택 / 두 번 누르면 이동" : "1-4  SELECT / X2 CENTER") :
             (korean() ? "1-4  요원 선택" : "1-4  SELECT"));
        text(252,162,c[Controls::Tactical] ? (korean() ? "SPACE  전술 정지 / P  일시정지" : "SPACE  TACTICAL / P  PAUSE") :
             (korean() ? "P  일시정지" : "P  PAUSE"));
        if (c[Controls::Shortcuts])
            for (int i=0; i<Controls::KeyCount; ++i)
                text(252+140*(i%2),190+26*(i/2),std::string(1,char(c.keys[i]-32))+"  "+(korean()?ko[i]:en[i]));
        if (c[Controls::Pan]) text(252,316,korean() ? "WASD  이동 / SHIFT  가속" : "WASD  PAN / SHIFT  FAST");
        if (c[Controls::Speed]) text(252,292,korean() ? "+ / -  배속" : "+ / -  SPEED");
        if (c[Controls::Zoom]) text(376,292,korean() ? "휠  확대 / 축소" : "WHEEL ZOOM");
    } else {
        line(0,panel_ == QuitGame ? (korean() ? "게임 종료" : "QUIT GAME") :
               panel_ == Retry ? (korean() ? "다시 시작" : "RETRY") :
               panel_ == Abort ? (korean() ? "미션 포기" : "ABORT MISSION") :
               (korean() ? "선택 요원 자폭" : "SELF DESTRUCT"),true);
        line(1,korean() ? "취소" : "CANCEL");
        if (panel_ == QuitGame) text(252,218,korean() ? "현재 전투는 저장되지 않습니다" : "BATTLE WILL NOT BE SAVED");
    }
}
