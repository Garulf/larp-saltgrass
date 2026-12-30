// Who is around the rig: police who can see it, and people on foot, who make a place less lonely.
#pragma once
#include <algorithm>

#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Onlookers {
public:
    void look(Ped player, double now) {
        constexpr double kStep = 0.5;
        if (now >= last_ && now - last_ < kStep) return;
        last_ = now;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        policeSee_ = findPolice(player, at);
        onFoot_ = countOnFoot(player, at);
    }

    bool policeSee() const { return policeSee_; }
    int onFoot() const { return onFoot_; }
    bool isLonely() const { return onFoot_ <= 2; }

    // The game only calls a car the law's when it sent it itself, so its driver counts too.
    static bool isPolice(Entity car, Ped driver) {
        constexpr int kPoliceFaction = 1671220597;
        return _UNNAMED::VI_IS_LAW_VEHICLE(car) || ENTITY::VI_GET_ENTITY_FACTION(driver) == kPoliceFaction;
    }

private:
    static constexpr float kSight = 60, kNeighbourhood = 80;
    static constexpr int kMost = 64;

    static bool findPolice(Ped player, const Vector3& at) {
        Entity cars[kMost];
        const int count = std::min(worldGetNear(VH_WORLD_VEHICLES, &at, kSight, cars, kMost), kMost);
        return std::any_of(cars, cars + std::max(count, 0), [&](Entity car) {
            const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1);
            return driver.valid() && driver != player && isPolice(car, driver) && !ENTITY::IS_ENTITY_DEAD(driver) && ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(driver, player, TRUE, FALSE);
        });
    }

    static int countOnFoot(Ped player, const Vector3& at) {
        constexpr int kCrowd = 256;  // birds and other animals are in it too, often more of them than people
        Entity people[kCrowd];
        const int count = std::min(worldGetNear(VH_WORLD_PEDS, &at, kNeighbourhood, people, kCrowd), kCrowd);
        return static_cast<int>(std::count_if(people, people + std::max(count, 0), [&](Entity one) { return one != player && PED::IS_PED_HUMAN(one) && !ENTITY::IS_ENTITY_DEAD(one) && PED::IS_PED_ON_FOOT(one); }));
    }

    double last_ = -1;
    bool policeSee_ = false;
    int onFoot_ = 0;
};
