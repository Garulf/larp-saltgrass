// Keeps the bay of a haul and the way into it free of the vehicles that the game parks there.
#pragma once
#include <algorithm>

#include "rules/pad.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Lane {
public:
    // Call in each frame while the haul leads to this bay, from far enough away that nothing is parked there yet.
    void keep(const saltgrass::Pad& pad, Ped player, Vehicle truck, Vehicle trailer, double now) {
        constexpr double kStep = 1;
        if (pad_ != &pad) release(), pad_ = &pad, park(false);
        if (now < next_) return;
        next_ = now + kStep;
        tidy(player, truck, trailer, false);
    }

    // Traffic too, and in plain sight: for when it has stood there for a long time.
    void sweep(Ped player, Vehicle truck, Vehicle trailer) const {
        if (pad_) tidy(player, truck, trailer, true);
    }

    void release() {
        if (pad_) park(true);
        pad_ = nullptr;
    }

private:
    static constexpr float kReach = 45;

    void park(bool allowed) const {
        const saltgrass::Point at = pad_->bay.at;
        constexpr float kHigh = 10;
        VEHICLE::SET_ALL_VEHICLE_GENERATORS_ACTIVE_IN_AREA({at.x - kReach, at.y - kReach, pad_->height - kHigh}, {at.x + kReach, at.y + kReach, pad_->height + kHigh}, allowed, TRUE);
    }

    // Only what is nobody's: not the rig or the driver's last vehicle, and nothing a script looks after. Traffic and what the driver can see only when TRAFFICTOO.
    void tidy(Ped player, Vehicle truck, Vehicle trailer, bool trafficToo) const {
        constexpr int kMost = 32;
        constexpr float kInPlainSight = 45;
        const Vector3 bay = {pad_->bay.at.x, pad_->bay.at.y, pad_->height}, eye = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        const Entity last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
        Entity cars[kMost];
        const int count = std::min(worldGetNear(VH_WORLD_VEHICLES, &bay, kReach, cars, kMost), kMost);
        for (int i = 0; i < count; i++) {
            Entity car = cars[i];
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(car, TRUE);
            if (!saltgrass::blocks(pad_->bay, {at.x, at.y}) || car == last || car == truck || car == trailer || ENTITY::IS_ENTITY_A_MISSION_ENTITY(car)) continue;
            const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1);
            if (driver == player || (driver.valid() && !trafficToo)) continue;
            if (!trafficToo && saltgrass::distance({at.x, at.y}, {eye.x, eye.y}) < kInPlainSight && ENTITY::IS_ENTITY_ON_SCREEN(car)) continue;
            if (Entity one = driver; one.valid()) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(one, TRUE, TRUE), ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(car, TRUE, TRUE), ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&car));
        }
    }

    const saltgrass::Pad* pad_ = nullptr;
    double next_ = 0;
};
