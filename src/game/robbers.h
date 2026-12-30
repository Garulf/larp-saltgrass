// Two armed people in a car who want the driver dead or the truck stopped.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "joaat.h"
#include "name64.h"
#include "rules/random.h"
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
        for (const Ped one : people_)
            for (const Ped mate : people_) ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(one, FALSE, PED::GET_PED_RELATIONSHIP_GROUP_HASH(mate));
        VEHICLE::SET_VEHICLE_ENGINE_ON(car_, TRUE, TRUE, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(car_, ENTITY::GET_ENTITY_SPEED(truck) + 3, FALSE);
        nextOrders_ = 0;
        return true;
    }

    // Call in each frame.
    void attack(Vehicle truck, Vehicle trailer, Ped player, saltgrass::Random& random, double now) {
        if (hasJustShotAtTyres()) shootTyre(aimOf(shooter_, truck, trailer), random);
        constexpr double kStep = 4;
        constexpr float kRolls = 4;
        if (now < nextOrders_ && nextOrders_ - now <= kStep) return;
        nextOrders_ = now + kStep, shooter_ = {};
        const bool truckRolls = exists(truck) && PED::IS_PED_IN_VEHICLE(player, truck, FALSE, FALSE, FALSE) && ENTITY::GET_ENTITY_SPEED(truck) > kRolls;
        const bool carDrives = exists(car_) && VEHICLE::IS_VEHICLE_DRIVEABLE(car_, FALSE, FALSE);
        bool wheelIsManned = std::any_of(people_.begin(), people_.end(), [&](Ped one) { return fights(one) && isAtWheel(one); });
        for (const Ped one : people_) {
            if (!fights(one)) continue;
            const saltgrass::Robber robber = {isInCar(one), isAtWheel(one), awayFrom(player, one)};
            const saltgrass::Attack next = saltgrass::attackOf(robber, truckRolls, carDrives, wheelIsManned);
            order(one, next, truck, trailer, player, wheelIsManned);
            wheelIsManned |= next == saltgrass::Attack::FromTheCar;
        }
    }

    const std::vector<Ped>& people() const { return people_; }
    bool isInCar(Ped one) const { return exists(car_) && PED::IS_PED_IN_VEHICLE(one, car_, FALSE, FALSE, FALSE); }
    bool isAtWheel(Ped one) const { return exists(car_) && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car_, kWheel) == one; }

    struct Scene {
        int robbers = 0;  // still able to fight
        float away = 1e6f;  // of the nearest of them, from the driver
    };
    Scene look(Ped player) const {
        Scene scene;
        for (const Ped one : people_)
            if (fights(one)) scene.robbers++, scene.away = std::min(scene.away, awayFrom(player, one));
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
        people_.clear(), car_ = {}, shooter_ = {};
    }

private:
    static constexpr int kPeople = 2, kWheel = -1;

    static bool exists(Entity one) { return one.valid() && ENTITY::DOES_ENTITY_EXIST(one); }
    static bool fights(Ped one) { return exists(one) && !ENTITY::IS_ENTITY_DEAD(one); }
    static float awayFrom(Entity a, Entity b) {
        const Vector3 from = ENTITY::GET_ENTITY_COORDS(a, TRUE), to = ENTITY::GET_ENTITY_COORDS(b, TRUE);
        return std::hypot(from.x - to.x, from.y - to.y, from.z - to.z);
    }

    struct Aim {
        Vehicle at;
        saltgrass::Wheels wheels;
        float away = 0;
    };
    static Aim aimOf(Ped one, Vehicle truck, Vehicle trailer) {
        const Vector3 place = ENTITY::GET_ENTITY_COORDS(one, TRUE), beside = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck, place);
        const saltgrass::Wheels wheels = saltgrass::wheelsInSight(beside.x, beside.y, exists(trailer));
        const Vehicle at = wheels.ofTrailer ? trailer : truck;
        const Vector3 from = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(at, place);
        return {at, wheels, std::hypot(from.x - wheels.across, from.y - wheels.along)};
    }

    bool hasJustShotAtTyres() {
        const bool shot = std::exchange(shot_, fights(shooter_) && PED::IS_PED_SHOOTING(shooter_));
        return shot_ && !shot;
    }

    // Bullets stop at the bodywork and never burst a tyre by themselves. Tyres that a vehicle does not have stay whole.
    static void shootTyre(const Aim& aim, saltgrass::Random& random) {
        constexpr float kDamage = 1000;
        if (!exists(aim.at) || !random.chance(saltgrass::burstChance(aim.away))) return;
        for (const int tyre : saltgrass::tyresOn(aim.wheels)) {
            if (isBurst(aim.at, tyre)) continue;
            VEHICLE::SET_VEHICLE_TYRE_BURST(aim.at, tyre, FALSE, kDamage);
            if (isBurst(aim.at, tyre)) return;
        }
    }
    static bool isBurst(Vehicle one, int tyre) { return VEHICLE::IS_VEHICLE_TYRE_BURST(one, tyre, FALSE); }

    void order(Ped one, saltgrass::Attack what, Vehicle truck, Vehicle trailer, Ped player, bool wheelIsManned) {
        constexpr float kRange = 120, kRuns = 2, kWheelHeight = -0.7f;
        constexpr int kHundredPercent = 100, kPatience = 20000, kPullsOut = 8, kPassenger = 0;
        constexpr Hash kFullAuto = static_cast<Hash>(0xC6EE6B4C);
        switch (what) {
        case saltgrass::Attack::Truck: {
            const Aim aim = aimOf(one, truck, trailer);
            TASK::TASK_DRIVE_BY(one, Entity{}, aim.at, {aim.wheels.across, aim.wheels.along, kWheelHeight}, kRange, kHundredPercent, FALSE, kFullAuto);
            shooter_ = one;
            break;
        }
        case saltgrass::Attack::FromTheCar:
            if (!isGettingIn(one)) TASK::TASK_ENTER_VEHICLE(one, car_, kPatience, wheelIsManned ? kPassenger : kWheel, kRuns, kPullsOut);
            break;
        case saltgrass::Attack::Driver:
            if (!PED::IS_PED_IN_COMBAT(one, player)) TASK::CLEAR_PED_TASKS(one, TRUE, FALSE), TASK::TASK_COMBAT_PED(one, player, 0, 16, 0, 0);
            break;
        }
    }

    static bool isGettingIn(Ped one) {
        constexpr int kWaiting = 0, kUnderWay = 1;
        const int status = TASK::GET_SCRIPT_TASK_STATUS(one, joaat("SCRIPT_TASK_ENTER_VEHICLE"), TRUE);
        return status == kWaiting || status == kUnderWay;
    }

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
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(one, TRUE);  // or a stray shot turns them on each other
        people_.push_back(one);
    }

    Vehicle car_;
    Ped shooter_;  // at the wheels, from the car
    bool shot_ = false;
    double nextOrders_ = 0;
    std::vector<Ped> people_;
};
