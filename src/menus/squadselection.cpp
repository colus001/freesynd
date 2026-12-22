/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2012  Benoit Blancard <benblan@users.sourceforge.net>*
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

#include "menus/squadselection.h"
#include "ped.h"
#include "model/vehicle.h"
#include "core/gameevent.h"
#include "mission.h"
#include "appcontext.h"
#include "pathsurfaces.h"
#include <algorithm>
#include <array>
#include <limits>


/*!
 * Default constructor.
 */
SquadSelection::SquadSelection() {
    pSquad_ = NULL;
    selected_agents_ = 0;
    leader_ = 0;
}

/*!
 * Sets the squad and selects the first selectable agent.
 * Pre existing selection has been cleared.
 * \param pSquad The current squad.
 */
void SquadSelection::setSquad(Squad *pSquad) {
    clear();
    pSquad_ = pSquad;

    for (size_t i = AgentManager::kSlot1; i < AgentManager::kMaxSlot; i++) {
        // try to select agent. if true means agent has been selected
        if (selectAgent(i, false)) {
            break;
        }
    }
}

/*!
 * Clear current selection.
 */
void SquadSelection::clear() {
    selected_agents_ = 0;
}

/*!
 * Returns the number of selected agents
 * \return 0 if no agent is selected.
 */
size_t SquadSelection::size() {
    int agents = 0;

    for (size_t i = AgentManager::kSlot1; i < AgentManager::kMaxSlot; i++) {
        if (isAgentSelected(i)) {
            agents++;
        }
    }

    return agents;
}

/*!
 * Selects or deselects the agent on the given slot.
 * \param agentNo
 * \param addToGroup True if agent is added to the selection.
 * \return True if agent has been selected or deselected.
 */
bool SquadSelection::selectAgent(size_t agentNo, bool addToGroup) {
    if (isAgentSelectable(agentNo)) {
        // saves the current selection to check if it changes
        size_t oldSelection = selected_agents_;
        if (addToGroup) {
            if (size() == 1 && isAgentSelected(agentNo)) return false;
            // Add/remove to the group
            selected_agents_ ^= 1 << agentNo;
            // check if leader was deselected
            checkLeader(agentNo);
        } else {
            selected_agents_ = 1 << agentNo;
            leader_ = agentNo;
        }

        return (oldSelection != selected_agents_);
    }

    return false;
}

/*!
 * Deselects an agent. Called when an agent died.
 * \param p_ped The agent to deselect.
 */
void SquadSelection::deselectAgent(PedInstance *p_ped) {
    for (size_t i = AgentManager::kSlot1; i < AgentManager::kMaxSlot; i++) {
        if (pSquad_->member(i) == p_ped) {
            selected_agents_ &= ~(1 << i);
            // check if leader was deselected
            checkLeader(i);
            return;
        }
    }
}

/*!
 * Selects all agents.
 * \param b_selectAll True to select, false deselect
 */
void SquadSelection::selectAllAgents(bool b_selectAll) {
    if (b_selectAll) {
        // Select all agents
        for (size_t i = AgentManager::kSlot1; i < AgentManager::kMaxSlot; i++) {
            if (isAgentSelectable(i)) {
                selected_agents_ |= (1 << i);
            }
        }
    } else {
        // Deselect all except leader
        selected_agents_ = (1 << leader_);
    }
}

/*!
 * Returns true if agent is active and alive.
 */
bool SquadSelection::isAgentSelectable(size_t agentNo) {
    PedInstance *pPed = pSquad_->member(agentNo);
    return  pPed && pPed->isAlive();
}

/*!
 * checks if leader has been deselected then finds
 * a new leader.
 */
void SquadSelection::checkLeader(size_t agentNo) {
    if (agentNo == leader_) {
        // The leader has been deselected
        // find another leader among the remaining selection
        for (size_t i = AgentManager::kSlot1; i < AgentManager::kMaxSlot; i++) {
            if (isAgentSelected(i) && isAgentSelectable(i) && leader_ != i) {
                leader_ = i;
                break;
            }
        }
    }
}

/*!
 * Deselects the leader selected weapon and for the other agents, it depends
 * on the leader's weapon.
 */
void SquadSelection::deselectWeaponOfSameCategory(Weapon *pWeaponFromLeader) {
    bool categoryShooting = pWeaponFromLeader->canShoot();
    for (SquadSelection::Iterator it = begin(); it != end(); ++it) {
        PedInstance *pAgent = *it;
        WeaponInstance *pWeaponToDeselect = pAgent->selectedWeapon();
        if (pWeaponToDeselect != NULL) {
            if (pAgent == leader() ||
                (categoryShooting && pWeaponToDeselect->getClass()->canShoot()) ||
                (pWeaponToDeselect->isInstanceOf(pWeaponFromLeader->getType()))) {
                pAgent->stopUsingWeapon();
                pAgent->deselectWeapon();
            }
        }
    }
}

/*!
 * Selects the given weapon for the leader and updates weapon selection
 * for other selected agents.
 * \param weapon_idx The index in the leader inventory of the weapon to select.
 * \param apply_to_all In case of Medikit, all selected agents must use one.
 */
void SquadSelection::selectWeaponFromLeader(int weapon_idx, bool applySelectionToAll) {
    PedInstance *pLeader = leader();
    WeaponInstance *pLeaderWeapon = pLeader->weapon(weapon_idx);

    for (SquadSelection::Iterator it = begin(); it != end(); ++it)
    {
        PedInstance *ped = *it;
        ped->stopUsingWeapon();
        if (pLeader == ped) {
            // Forces selection of the weapon for the leader
            pLeader->selectWeapon(weapon_idx);
        } else if (pLeaderWeapon->canShoot()) {
            ped->selectShootingWeaponWithSameTypeFirst(pLeaderWeapon);
        } else if (applySelectionToAll) {
            ped->selectMedikitOrShield(pLeaderWeapon->getClass()->getType());
        }
    } // end for
}

/*!
 * Choose the first agent who has free space in his inventory and send
 * him pickup weapon.
 * \param pWeapon The weapon to pickup
 * \param addAction True to add the action at the end of the list of action,
 * false to set as the only action.
 */
void SquadSelection::pickupWeapon(WeaponInstance *pWeapon, bool addAction) {
    for (SquadSelection::Iterator it = begin(); it != end(); ++it)
    {
        PedInstance *pAgent = *it;
        // Agent has space in inventory
        if (pAgent->numWeapons() < WeaponHolder::kMaxHoldedWeapons) {
            MovementAction * pActions = pAgent->createActionPickup(pWeapon);
            pAgent->addMovementAction(pActions, addAction);

            break;
        }
    }
}

/*!
 * All selected agents that are not in a vehicle, follows the given pedestrian.
 * \param pPed The ped to follow
 * \param addAction True to add the action at the end of the list of action,
 * false to set as the only action.
 */
void SquadSelection::followPed(PedInstance *pPed, bool addAction) {
    for (SquadSelection::Iterator it = begin(); it != end(); ++it)
    {
        PedInstance *pAgent = *it;
        if (!pAgent->inVehicle()) { // Agent must not be in a vehicle
            pAgent->addActionFollowPed(pPed);
        }
    }
}

/*!
 * Selected agents enter or leave the given vehicle.
 * - if he is in the vehicle, the vehicle stops and he gets out. It only works
 *    with cars : Trains automatically drop their passengers.
 * - else he gets in the given vehicle.
 * \param pVehicle The vehicle
 * \param addAction True to add the action at the end of the list of action,
 * false to set as the only action.
 */
void SquadSelection::enterOrLeaveVehicle(Vehicle *pVehicle, bool addAction) {
    for (SquadSelection::Iterator it = begin(); it != end(); ++it)
    {
        PedInstance *pAgent = *it;

        if (pVehicle->isCar() && pAgent->inVehicle() == pVehicle) {
            // First stop the car
            if (pVehicle->speed() != 0) {
                pVehicle->clearDestination();
                GenericCar *pCar = dynamic_cast<GenericCar *>(pVehicle);
                pCar->getDriver()->destroyAllActions();
            }

            // then drop passenger
            pVehicle->dropPassenger(pAgent);
            pAgent->dropPersuadedFromCar(pVehicle);
        } else {
            // Agent is out
            MovementAction *pAction =
                pAgent->createActionEnterVehicle(pVehicle);
            pAgent->addMovementAction(pAction, addAction);
            pAgent->informPersuadedToEnterVehicle(pVehicle);
        }
    }
}

/*!
 * Tells every agents in the selection to go to the given point.
 * Agents in a drivable vehicle will use vehicle and other will walk.
 * \param mapPt The destination point
 * \param addAction True to add the action at the end of the list of action,
 * false to set as the only action.
 */
void SquadSelection::moveTo(Mission *mission, const TilePoint &mapPt, bool addAction, bool scatter) {
    std::vector<PedInstance *> walkers;
    std::vector<int> slots;
    for (size_t slot = 0; slot < AgentManager::kMaxSlot; ++slot) {
        if (!isAgentSelected(slot)) continue;
        auto *pAgent = pSquad_->member(slot);
        Vehicle *pVehicle = pAgent->inVehicle();
        if (pVehicle) {
            if (scatter) continue;
            if (pVehicle->isCar()) {
                // Agent is in drivable vehicle
                GenericCar *pCar = dynamic_cast<GenericCar *>(pVehicle);
                if (pCar->isDriver(pAgent))
                {
                    int stx = mapPt.tx;
                    int sty = mapPt.ty;
                    //int sox = ox;
                    //int soy = oy;
                    stx = mapPt.tx * 256 + mapPt.ox + 128 * (pVehicle->tileZ() - 1);
                    //sox = stx % 256;
                    stx = stx / 256;
                    sty = mapPt.ty * 256 + mapPt.oy + 128 * (pVehicle->tileZ() - 1);
                    //soy = sty % 256;
                    sty = sty / 256;
                    TilePoint posT = TilePoint(stx, sty, 0, 128, 128);
                    pAgent->addActionDriveVehicle(pCar, posT, addAction);
                }
            }
        } else {
            walkers.push_back(pAgent);
            slots.push_back(slot);
        }
    }
    const int count = walkers.size();
    if (!count) return;
    if (count == 1 && !scatter) {
        walkers.front()->addActionWalk(mapPt, addAction);
        return;
    }
    if (mapPt.tx < 0 || mapPt.tx >= mission->mmax_x_ ||
        mapPt.ty < 0 || mapPt.ty >= mission->mmax_y_ ||
        mapPt.tz < 0 || mapPt.tz >= mission->mmax_z_) return;

    // Only use positions connected to the clicked floor. A walkable tile
    // across a wall or on the roof is not a suitable formation slot.
    std::vector<TilePoint> nearby{mapPt};
    const int radius = scatter ? 2 : 1;
    constexpr int dx[] = {0,1,1,1,0,-1,-1,-1};
    constexpr int dy[] = {1,1,0,-1,-1,-1,0,1};
    for (size_t n = 0; n < nearby.size(); ++n) {
        const auto p = nearby[n];
        const int index = p.tx + p.ty*mission->mmax_x_ + p.tz*mission->mmax_m_xy;
        for (int d = 0; d < 8; ++d) {
            if (!(mission->mdpoints_[index].dirm & (1 << d))) continue;
            int x = p.tx + dx[d], y = p.ty + dy[d];
            if (x < 0 || x >= mission->mmax_x_ || y < 0 || y >= mission->mmax_y_ ||
                abs(x-mapPt.tx) > radius || abs(y-mapPt.ty) > radius) continue;
            if (std::any_of(nearby.begin(), nearby.end(), [=](const TilePoint &q) {
                return q.tx == x && q.ty == y;
            })) continue;
            if (mission->mdpoints_[index + dx[d] + dy[d]*mission->mmax_x_].bfNodeDesc & m_fdWalkable)
                nearby.emplace_back(x, y, p.tz);
        }
    }
    const bool centered = !scatter && g_Ctx.preferences.controls[Controls::Routing];
    std::vector<TilePoint> goals;
    for (int i = 0; i < count; ++i) {
        // DOS MAIN.EXE 12603 / 12683: fixed squad slots, plus or minus
        // two full tiles per axis for the scatter command.
        const int slot = slots[i];
        const int extent = scatter ? 576 : 64;
        int x = mapPt.tx*256 + 128 + ((slot & 2) ? extent : -extent);
        int y = mapPt.ty*256 + 128 + ((slot & 1) ? extent : -extent);
        if (centered) {
            x = mapPt.tx*256 + mapPt.ox + (count == 3 ? (i-1)*64 : (i & 1 ? 64 : -64));
            y = mapPt.ty*256 + mapPt.oy + (count == 3 ? (i == 1 ? 80 : -40) :
                                         count == 2 ? 0 : (i & 2 ? 64 : -64));
        }
        TilePoint best = mapPt;
        int score = std::numeric_limits<int>::max();
        for (auto q : nearby) {
            const int low = centered ? 0 : 64;
            const int high = low ? 192 : 255;
            q.ox = std::clamp(x-q.tx*256, low, high);
            q.oy = std::clamp(y-q.ty*256, low, high);
            const int ex = q.tx*256+q.ox-x, ey = q.ty*256+q.oy-y;
            int cost = ex*ex + ey*ey;
            for (const auto &g : goals)
                if (abs((g.tx-q.tx)*256 + g.ox-q.ox)<48 && abs((g.ty-q.ty)*256 + g.oy-q.oy)<48)
                    cost += 2000000;
            if (cost < score) { best = q; score = cost; }
        }
        goals.push_back(best);
    }
    // If a wall compressed two slots onto the same point, regroup
    // within the destination tile instead of stacking on the wall.
    if (centered) {
        bool crowded = false;
        for (int i=0; i<count; ++i) for (int j=0; j<i; ++j) {
            const auto &a = goals[i], &b = goals[j];
            if (abs((a.tx-b.tx)*256+a.ox-b.ox)<48 && abs((a.ty-b.ty)*256+a.oy-b.oy)<48)
                crowded = true;
        }
        if (crowded) {
            for (int i=0; i<count; ++i)
                goals[i] = TilePoint(mapPt.tx, mapPt.ty, mapPt.tz, 64+128*(i&1), 64+128*(i>>1));
        }
    }
    // At most 24 assignments. Keep the DOS slot order for scatter.
    std::array<int,4> order{0,1,2,3}, chosen = order;
    if (centered) {
        long long best = std::numeric_limits<long long>::max();
        do {
            long long cost = 0;
            for (int i = 0; i < count; ++i) {
                const auto &path = walkers[i]->movementPath();
                const auto &p = addAction && !path.empty() ? path.back() : walkers[i]->position();
                const auto &q = goals[order[i]];
                long long x = (p.tx-q.tx)*256+p.ox-q.ox, y = (p.ty-q.ty)*256+p.oy-q.oy;
                cost += x*x + y*y;
            }
            if (cost < best) { best = cost; chosen = order; }
        } while (std::next_permutation(order.begin(), order.begin()+count));
    }
    for (int i = 0; i < count; ++i) walkers[i]->addActionWalk(goals[chosen[i]], addAction);
}

/*!
 * Each selected agent will use his weapon and shoot at the given target.
 * Agent will shoot only if he's armed and ready to shoot.
 * \param aimedLocW Where the agent must shoot
 */
void SquadSelection::shootAt(const WorldPoint &aimedLocW) {
    for (SquadSelection::Iterator it = begin(); it != end(); ++it) {
        PedInstance *pAgent = *it;
        pAgent->addActionShootAt(aimedLocW);
    }
}


/**
 * Return true if the given object is in the line of fire of at least
 * one selected agent.
 * \param pMission Mission*
 * \param pTarget ShootableMapObject*
 * \return bool
 *
 */
bool SquadSelection::isTargetInRange(Mission *pMission, ShootableMapObject *pTarget) {
    for (SquadSelection::Iterator it = begin(); it != end(); ++it) {
        if ((*it)->isArmed()) {
            WorldPoint shooterPosW((*it)->position());
            WeaponInstance *pWeapon = (*it)->selectedWeapon();

            uint8 blockRes = pMission->checkIfBlockersInShootingLine(
                shooterPosW, &pTarget, NULL, false, false, pWeapon->range(), NULL, (*it));

            if (blockRes == 1) {
                return true;
            }
        }
    }

    return false;
}
