// Two armed people in a car who are after the load.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "name64.h"
#include "rules/robbery.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Robbers {
public:
    bool areHere() const { return exists(car_); }

    // They come up the road from behind. FALSE when there is no road there, or the game made no car.
    bool come(Vehicle truck, Ped player) {
        constexpr float kBehind = 110, kNearest = 60;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(truck, TRUE), back = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(truck, {0, -kBehind, 0});
        Vector3 road{};
        float heading = 0;
        if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(back, reinterpret_cast<Any>(&road), reinterpret_cast<Any>(&heading), 1, 3.0f, FALSE) || apart(road, at) < kNearest) return false;
        road.z += 1;
        if (!spawnVehicle(names::name64("contender"), road, std::atan2(road.x - at.x, at.y - road.y), &car_)) return false;
        for (int seat = -1; seat < kPeople - 1; seat++) board(seat, road);
        if (people_.empty()) return leave(), false;
        VEHICLE::SET_VEHICLE_ENGINE_ON(car_, TRUE, TRUE, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(car_, ENTITY::GET_ENTITY_SPEED(truck) + 3, FALSE);
        for (const Ped one : people_) TASK::TASK_COMBAT_PED(one, player, 0, 16, 0, 0);
        return true;
    }

    saltgrass::HoldUp::Scene look(Vehicle truck, Vehicle trailer) const {
        constexpr float kNowhere = 1e6f;
        saltgrass::HoldUp::Scene scene{0, kNowhere, kNowhere, ENTITY::GET_ENTITY_SPEED(truck)};
        const Vector3 cab = ENTITY::GET_ENTITY_COORDS(truck, TRUE), load = ENTITY::GET_ENTITY_COORDS(trailer, TRUE);
        for (const Ped one : people_) {
            if (!exists(one) || ENTITY::IS_ENTITY_DEAD(one)) continue;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(one, TRUE);
            scene.robbers++;
            scene.toTruck = std::min(scene.toTruck, apart(at, cab)), scene.toTrailer = std::min(scene.toTrailer, apart(at, load));
        }
        return scene;
    }

    // They drive off, and the game may take them away once nobody is near.
    void leave() {
        for (Ped one : people_) {
            if (!exists(one)) continue;
            if (!ENTITY::IS_ENTITY_DEAD(one)) TASK::CLEAR_PED_TASKS(one, TRUE, FALSE);
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&one));
        }
        if (exists(car_)) ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&car_));
        people_.clear(), car_ = {};
    }

private:
    static constexpr int kPeople = 2;

    static bool exists(Entity one) { return one.valid() && ENTITY::DOES_ENTITY_EXIST(one); }
    static float apart(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

    void board(int seat, const Vector3& road) {
        constexpr uint32_t kPistol = 0x63701876;  // WEAPONSPEC_PISTOL_SERVICE_DEFAULT
        constexpr int kUsesCars = 1, kShootsFromCars = 2, kLeavesCars = 3, kAlwaysFights = 46;
        Ped one;
        if (!spawnPed(names::name64("a_m_x_aa_criminalrural_casual_mixed_mid_00"), road, 0, &one)) return;
        PED::SET_PED_INTO_VEHICLE(one, car_, seat);
        giveWeapon(one, kPistol);
        PED::SET_PED_ACCURACY(one, 20);
        for (const int can : {kUsesCars, kShootsFromCars, kLeavesCars, kAlwaysFights}) PED::SET_PED_COMBAT_ATTRIBUTES(one, can, TRUE);
        PED::SET_PED_KEEP_TASK(one, TRUE);
        people_.push_back(one);
    }

    Vehicle car_;
    std::vector<Ped> people_;
};
