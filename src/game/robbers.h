// Two armed people in a car who want the driver dead or the truck stopped.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "name64.h"
#include "rules/robbery.h"
#include "rules/trail.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Robbers {
public:
    bool areHere() const { return exists(car_); }

    // They come from behind, over the way the truck itself took. FALSE when that is too short yet, or the game made no car.
    bool come(const saltgrass::Trail& trail, Vehicle truck) {
        constexpr float kBehind = 110, kDegrees = 57.2957795f;
        const std::optional<saltgrass::Trail::Step> start = trail.back(kBehind);
        if (!start) return false;
        const Vector3 road = {start->at.x, start->at.y, start->at.z + 1};
        if (!spawnVehicle(names::name64("contender"), road, start->heading / kDegrees, &car_)) return false;
        for (int seat = -1; seat < kPeople - 1; seat++) board(seat, road);
        if (people_.empty()) return leave(), false;
        VEHICLE::SET_VEHICLE_ENGINE_ON(car_, TRUE, TRUE, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(car_, ENTITY::GET_ENTITY_SPEED(truck) + 3, FALSE);
        nextOrders_ = 0;
        return true;
    }

    // The one at the wheel goes for the driver, the other shoots the truck to pieces while it rolls. On foot both go for the driver.
    void attack(Vehicle truck, Ped player, double now) {
        constexpr double kStep = 4;
        constexpr float kRolls = 4, kRange = 120;
        constexpr int kHundredPercent = 100;
        constexpr Hash kFullAuto = static_cast<Hash>(0xC6EE6B4C);
        if (now < nextOrders_ && nextOrders_ - now <= kStep) return;
        nextOrders_ = now + kStep;
        const bool truckRolls = exists(truck) && PED::IS_PED_IN_VEHICLE(player, truck, FALSE, FALSE, FALSE) && ENTITY::GET_ENTITY_SPEED(truck) > kRolls;
        for (size_t i = 0; i < people_.size(); i++) {
            const Ped one = people_[i];
            if (!exists(one) || ENTITY::IS_ENTITY_DEAD(one)) continue;
            const bool shootsTruck = i > 0 && truckRolls && PED::IS_PED_IN_VEHICLE(one, car_, FALSE, FALSE, FALSE);
            if (shootsTruck) TASK::TASK_DRIVE_BY(one, Entity{}, truck, {0, -2, 0.5f}, kRange, kHundredPercent, FALSE, kFullAuto);  // at its rear wheels
            else if (!PED::IS_PED_IN_COMBAT(one, player)) TASK::TASK_COMBAT_PED(one, player, 0, 16, 0, 0);
        }
    }

    struct Scene {
        int robbers = 0;  // still able to fight
        float away = 1e6f;  // of the nearest of them, from the driver
    };
    Scene look(Ped player) const {
        Scene scene;
        const Vector3 here = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        for (const Ped one : people_)
            if (exists(one) && !ENTITY::IS_ENTITY_DEAD(one)) scene.robbers++, scene.away = std::min(scene.away, apart(ENTITY::GET_ENTITY_COORDS(one, TRUE), here));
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
        PED::SET_PED_ACCURACY(one, 25);
        for (const int can : {kUsesCars, kShootsFromCars, kLeavesCars, kAlwaysFights}) PED::SET_PED_COMBAT_ATTRIBUTES(one, can, TRUE);
        PED::SET_PED_KEEP_TASK(one, TRUE);
        people_.push_back(one);
    }

    Vehicle car_;
    double nextOrders_ = 0;
    std::vector<Ped> people_;
};
