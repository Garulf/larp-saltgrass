// Two armed people in a car who want the truck, and shoot at whoever drives it.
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
        truck_ = truck, nextOrders_ = 0;
        return true;
    }

    // Call in each frame.
    void attack(Vehicle trailer, Ped player, bool resists, saltgrass::Random& random, double now) {
        if (hasJustShotAtTyres()) shootTyre(aimOf(shooter_, trailer), random);
        constexpr double kStep = 4, kQuickStep = 1;
        constexpr float kRolls = 4;
        if (now < nextOrders_ && nextOrders_ - now <= kStep) return;
        const bool truckExists = exists(truck_);
        const saltgrass::Prey prey = {truckExists && ENTITY::GET_ENTITY_SPEED(truck_) > kRolls, truckExists && VEHICLE::IS_VEHICLE_DRIVEABLE(truck_, FALSE, FALSE), exists(trailer),
            truckExists && !ENTITY::IS_ENTITY_DEAD(player) && PED::IS_PED_IN_VEHICLE(player, truck_, FALSE, FALSE, FALSE), haveTruck(), resists};
        nextOrders_ = now + (prey.rolls ? kStep : kQuickStep), shooter_ = {};
        const bool carDrives = exists(car_) && VEHICLE::IS_VEHICLE_DRIVEABLE(car_, FALSE, FALSE);
        const Ped nearest = nearestToTruck();
        const Ped thief = nearest.valid() && saltgrass::canBeTaken(prey, awayFrom(truck_, nearest)) ? nearest : Ped{};
        bool wheelIsManned = std::any_of(people_.begin(), people_.end(), [&](Ped one) { return fights(one) && isAtWheel(one) && one != thief; });
        for (const Ped one : people_) {
            if (!fights(one)) continue;
            const bool seesDriver = ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(one, player, TRUE, FALSE);
            const saltgrass::Robber robber = {isInCar(one), isAtWheel(one), seesDriver, one == thief, hasTruck(one), awayFrom(player, one)};
            const saltgrass::Attack next = saltgrass::attackOf(robber, prey, carDrives, wheelIsManned);
            order(one, next, trailer, player, wheelIsManned, now);
            wheelIsManned |= next == saltgrass::Attack::FromTheCar;
        }
    }

    const std::vector<Ped>& people() const { return people_; }
    bool isInCar(Ped one) const { return exists(car_) && PED::IS_PED_IN_VEHICLE(one, car_, FALSE, FALSE, FALSE); }
    bool isAtWheel(Ped one) const { return exists(car_) && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car_, kWheel) == one; }

    bool hasTruck(Ped one) const { return exists(truck_) && VEHICLE::GET_PED_IN_VEHICLE_SEAT(truck_, kWheel) == one; }
    bool haveTruck() const {
        return std::any_of(people_.begin(), people_.end(), [&](Ped one) { return fights(one) && hasTruck(one); });
    }

    struct Scene {
        int robbers = 0;  // still able to fight
        float away = 1e6f;  // from the driver: of the truck once they have it, and else of the nearest of them
        bool haveTruck = false;
    };
    Scene look(Ped player) const {
        Scene scene;
        for (const Ped one : people_)
            if (fights(one)) scene.robbers++, scene.away = std::min(scene.away, awayFrom(player, one));
        scene.haveTruck = haveTruck();
        if (scene.haveTruck) scene.away = awayFrom(player, truck_);
        return scene;
    }

    // They drive off, and the game may take them away once nobody is near.
    void leave() {
        if (haveTruck()) ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&truck_));
        for (Ped one : people_) {
            if (!exists(one)) continue;
            if (!ENTITY::IS_ENTITY_DEAD(one) && !hasTruck(one)) TASK::CLEAR_PED_TASKS(one, TRUE, FALSE);
            ENTITY::SET_PED_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&one));
        }
        if (exists(car_)) ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&car_));
        people_.clear(), car_ = {}, truck_ = {}, shooter_ = {}, thief_ = {}, errands_.clear();
    }

private:
    static constexpr int kPeople = 2, kWheel = -1;

    static bool exists(Entity one) { return one.valid() && ENTITY::DOES_ENTITY_EXIST(one); }
    static bool fights(Ped one) { return exists(one) && !ENTITY::IS_ENTITY_DEAD(one); }
    static float awayFrom(Entity a, Entity b) {
        const Vector3 from = ENTITY::GET_ENTITY_COORDS(a, TRUE), to = ENTITY::GET_ENTITY_COORDS(b, TRUE);
        return std::hypot(from.x - to.x, from.y - to.y, from.z - to.z);
    }

    // The same one as before while they can, or two would run for one door.
    Ped nearestToTruck() const {
        if (fights(thief_)) return thief_;
        Ped nearest;
        for (const Ped one : people_)
            if (fights(one) && (!nearest.valid() || awayFrom(truck_, one) < awayFrom(truck_, nearest))) nearest = one;
        return nearest;
    }

    struct Aim {
        Vehicle at;
        saltgrass::Wheels wheels;
        float away = 0;
    };
    static Aim aimOf(Ped one, Vehicle trailer) {
        const Vector3 from = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer, ENTITY::GET_ENTITY_COORDS(one, TRUE));
        const saltgrass::Wheels wheels = saltgrass::wheelsInSight(from.x);
        return {trailer, wheels, std::hypot(from.x - wheels.across, from.y - wheels.along)};
    }

    bool hasJustShotAtTyres() {
        const bool shot = std::exchange(shot_, fights(shooter_) && PED::IS_PED_SHOOTING(shooter_));
        return shot_ && !shot;
    }

    // Bullets stop at the bodywork and never burst a tyre by themselves.
    static void shootTyre(const Aim& aim, saltgrass::Random& random) {
        constexpr float kDamage = 1000;
        if (!exists(aim.at) || !random.chance(saltgrass::burstChance(aim.away))) return;
        const auto isBurst = [&](int tyre) { return VEHICLE::IS_VEHICLE_TYRE_BURST(aim.at, tyre, FALSE) != FALSE; };
        if (const std::optional<int> tyre = saltgrass::nextTyre(aim.wheels, isBurst)) VEHICLE::SET_VEHICLE_TYRE_BURST(aim.at, *tyre, FALSE, kDamage);
    }

    void order(Ped one, saltgrass::Attack what, Vehicle trailer, Ped player, bool wheelIsManned, double now) {
        constexpr float kRange = 120, kWheelHeight = -0.7f;
        constexpr int kHundredPercent = 100, kPassenger = 0;
        constexpr Hash kFullAuto = static_cast<Hash>(0xC6EE6B4C);
        if (one == thief_ && what != saltgrass::Attack::TakeTruck && what != saltgrass::Attack::DriveOff) thief_ = {}, TASK::CLEAR_PED_TASKS(one, TRUE, FALSE);
        if (what == saltgrass::Attack::Driver || what == saltgrass::Attack::Tyres || what == saltgrass::Attack::Wait) forget(one);
        switch (what) {
        case saltgrass::Attack::Tyres: {
            const Aim aim = aimOf(one, trailer);
            TASK::TASK_DRIVE_BY(one, Entity{}, aim.at, {aim.wheels.across, aim.wheels.along, kWheelHeight}, kRange, kHundredPercent, FALSE, kFullAuto);
            shooter_ = one;
            break;
        }
        case saltgrass::Attack::FromTheCar: getInto(one, car_, wheelIsManned ? kPassenger : kWheel, now); break;
        case saltgrass::Attack::TakeTruck:
            if (one != thief_) thief_ = one, TASK::CLEAR_PED_TASKS(one, TRUE, FALSE);
            if (!isInCar(one)) getInto(one, truck_, kWheel, now);
            else if (!isOn(one, Errand::GetOut, now)) TASK::TASK_LEAVE_ANY_VEHICLE(one, 0, 0);
            break;
        case saltgrass::Attack::DriveOff: driveOff(one, hasTruck(one) ? truck_ : car_, now); break;
        case saltgrass::Attack::Driver:
            if (!PED::IS_PED_IN_COMBAT(one, player)) TASK::CLEAR_PED_TASKS(one, TRUE, FALSE), TASK::TASK_COMBAT_PED(one, player, 0, 16, 0, 0);
            break;
        case saltgrass::Attack::Wait:
            if (PED::IS_PED_IN_COMBAT(one, player)) TASK::CLEAR_PED_TASKS(one, TRUE, FALSE);
            break;
        }
    }

    // The game doesn't tell whether somebody is still at it, and a second order would make them begin anew.
    enum class Errand { GetOut, GetInto, DriveOff };
    struct Order {
        Ped who;
        Errand what;
        double since = 0;
    };
    bool isOn(Ped one, Errand what, double now) {
        const double patience = what == Errand::GetOut ? 3 : 20;
        if (std::any_of(errands_.begin(), errands_.end(), [&](const Order& order) { return order.who == one && order.what == what && now - order.since < patience; })) return true;
        forget(one), errands_.push_back({one, what, now});
        return false;
    }
    void forget(Ped one) { std::erase_if(errands_, [&](const Order& order) { return order.who == one; }); }

    // They walk to the door and drag out whoever sits there. Other flags put them straight into the seat.
    void getInto(Ped one, Vehicle what, int seat, double now) {
        constexpr float kRuns = 3;
        constexpr int kPatience = 20000, kOnFoot = 1;
        if (!isOn(one, Errand::GetInto, now)) TASK::TASK_ENTER_VEHICLE(one, what, kPatience, seat, kRuns, kOnFoot);
    }

    void driveOff(Ped one, Vehicle what, double now) {
        constexpr float kFast = 25;
        constexpr Hash kAroundEverybody = 786468;
        if (isOn(one, Errand::DriveOff, now)) return;
        VEHICLE::SET_VEHICLE_ENGINE_ON(what, TRUE, TRUE, FALSE);
        TASK::TASK_VEHICLE_DRIVE_WANDER(one, what, kFast, kAroundEverybody, FALSE);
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

    Vehicle car_, truck_;
    std::vector<Order> errands_;
    Ped thief_;    // takes the truck
    Ped shooter_;  // at the tyres, from the car
    bool shot_ = false;
    double nextOrders_ = 0;
    std::vector<Ped> people_;
};
