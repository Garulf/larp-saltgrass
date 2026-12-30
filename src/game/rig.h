// The truck the player drives and the trailer of the haul.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "coupler.h"
#include "game/freight.h"
#include "game/model.h"
#include "rules/haul.h"
#include "rules/load.h"
#include "rules/pad.h"
#include "rules/trail.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Rig {
public:
    static constexpr float kDegrees = 57.2957795f;

    // Call once in each frame, before anything else is asked.
    void look(Ped player) {
        const Vehicle now = PED::IS_PED_IN_ANY_VEHICLE(player, FALSE, FALSE, FALSE) ? Vehicle(PED::GET_VEHICLE_PED_IS_USING(player, FALSE)) : Vehicle{};
        drives_ = exists(now) && model::isTractor(model::of(now));
        inVehicle_ = now.valid();
        if (drives_) truck_ = now, isBoarded_ = true;
        else if (!exists(truck_)) truck_ = {};  // left behind and tidied away by the game, which is no wreck
    }

    bool drives() const { return drives_; }
    bool inVehicle() const { return inVehicle_; }
    bool hasTruckNear(saltgrass::Point yard) const {
        constexpr float kNear = 200;
        if (!exists(truck_)) return false;
        const Vector3 at = place(truck_);
        return distance({at.x, at.y}, yard) < kNear;
    }
    saltgrass::Trail::Spot spot() const {
        const Vector3 at = place(truck_);
        return {at.x, at.y, at.z};
    }
    Vehicle truck() const { return truck_; }
    Vehicle trailer() const { return trailer_; }
    bool hasTrailer() const { return exists(trailer_); }
    float speed() const { return exists(truck_) ? ENTITY::GET_ENTITY_SPEED(truck_) : 0; }

    // The trailer waits in the bay of the yard, nose out. FALSE when the game made none.
    bool bringTrailer(const saltgrass::Pad& pad, const saltgrass::Contract& contract) {
        constexpr int kTries = 12;
        const Vector3 at = {pad.bay.at.x, pad.bay.at.y, pad.height + 1};
        for (int i = 0; i < kTries; i++) {
            Vehicle made;
            if (!spawnVehicle(model::kSemiTrailer, at, pad.bay.heading / kDegrees, &made)) continue;
            scriptWait(400);
            const bool isUpright = ENTITY::GET_ENTITY_UPRIGHT_VALUE(made) > 0.95f;
            const saltgrass::Built built = saltgrass::builtAs(scan(made, pad.height));
            if (!isUpright || (i < kTries - 1 && !saltgrass::carries(built, cargoOf(contract).body))) { remove(made); continue; }
            if (const auto filling = saltgrass::loadOf(contract, built)) freight_.order(made, *filling);
            return trailer_ = made, coupler_ = {}, true;
        }
        return false;
    }

    // Call in each frame. A load can take seconds to come from the disk, so it is put on once it is there.
    void fill(double now) {
        if (hasTrailer()) freight_.tend(now);
    }

    // Where the company's truck can stand before the bay with its back to it. None while everything there is taken.
    std::optional<saltgrass::Point> truckSpot(const saltgrass::Pad& pad, Ped player) const {
        constexpr float kTruck = 7;
        for (const float ahead : {12.0f, 15.0f, 18.0f}) {
            const saltgrass::Point at = saltgrass::pads::along(pad.bay.at, pad.bay.heading, ahead, 0);
            if (isFree({at, pad.bay.heading}, pad.height, kTruck, player)) return at;
        }
        return std::nullopt;
    }
    bool isBayFree(const saltgrass::Pad& pad, Ped player) const {
        constexpr float kTrailer = 14;
        return isFree(pad.bay, pad.height, kTrailer, player);
    }

    // The game takes a while to make a truck, and traffic doesn't wait for it. So it is made out of sight, and set down once there is room. FALSE when the game made none.
    bool readyTruck(const saltgrass::Pad& pad) {
        constexpr float kOutOfSight = 60;
        if (exists(spare_)) return true;
        if (!spawnVehicle(model::kHauler, {pad.bay.at.x, pad.bay.at.y, pad.height + kOutOfSight}, pad.bay.heading / kDegrees, &spare_)) return false;
        ENTITY::FREEZE_ENTITY_POSITION(spare_, TRUE), ENTITY::SET_ENTITY_VISIBLE(spare_, FALSE);
        return true;
    }
    void lendTruck(const saltgrass::Pad& pad, saltgrass::Point at) {
        truck_ = std::exchange(spare_, {}), isBoarded_ = false;
        ENTITY::SET_ENTITY_COORDS(truck_, {at.x, at.y, pad.height + 0.5f}, FALSE, FALSE, FALSE, TRUE, 0);
        ENTITY::SET_ENTITY_HEADING(truck_, pad.bay.heading / kDegrees);
        ENTITY::SET_ENTITY_VISIBLE(truck_, TRUE), ENTITY::FREEZE_ENTITY_POSITION(truck_, FALSE);
    }
    // One that came to harm before the driver sat in it is the company's own business.
    void takeBackWreck() {
        if (exists(truck_) && !isBoarded_ && (!isSound(truck_) || ENTITY::GET_ENTITY_UPRIGHT_VALUE(truck_) < 0.5f)) remove(truck_), truck_ = {};
    }

    void couple(double now) {
        if (!drives_ || !hasTrailer()) return;
        const Vector3 a = place(truck_), b = place(trailer_);
        const float trailerTurned = std::remainder(ENTITY::GET_ENTITY_HEADING(trailer_) - ENTITY::GET_ENTITY_HEADING(truck_), 6.2831853f);
        // The game sets the trailer to the angle it is given, so it gets the one that is there.
        if (coupler_.shouldHook({now, isHooked(), std::hypot(a.x - b.x, a.y - b.y), trailerTurned * kDegrees, speed()})) VEHICLE::ATTACH_VEHICLE_TO_TRAILER(truck_, trailer_, trailerTurned);
    }

    void read(saltgrass::World& world) const {
        world.truckWorks = !exists(truck_) || !isBoarded_ || !ENTITY::IS_ENTITY_DEAD(truck_);
        world.truckDrives = !exists(truck_) || !isBoarded_ || isSound(truck_);
        world.trailerExists = !trailer_.valid() || (exists(trailer_) && !ENTITY::IS_ENTITY_DEAD(trailer_));
        world.speed = speed();
        world.hooked = isHooked();
        if (!hasTrailer()) return;
        const Vector3 at = place(trailer_);
        world.trailer = {at.x, at.y};
        world.trailerHeading = ENTITY::GET_ENTITY_HEADING(trailer_) * kDegrees;
        world.trailerDamage = std::clamp(1 - VEHICLE::GET_VEHICLE_BODY_HEALTH(trailer_), 0.0f, 1.0f);
    }

    void burn(float litres) const {
        float capacity = 0, level = 0;
        if (!exists(truck_) || litres <= 0) return;
        VEHICLE::VI_GET_VEHICLE_FUEL_CAPACITY_AND_LEVEL(truck_, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
        if (capacity > 0) _UNNAMED::VI_SET_VEHICLE_FUEL_FRACTION(truck_, std::clamp((level - litres) / capacity, 0.0f, 1.0f));
    }

    // The haul is over: the game may take both away once nobody is near.
    void release() {
        if (exists(trailer_)) letGo(trailer_);
        if (exists(truck_) && !drives_) letGo(truck_);
        if (exists(spare_)) remove(spare_);
        spare_ = {};
        trailer_ = {}, freight_.release();
    }

private:
    static bool isSound(Vehicle one) { return VEHICLE::IS_VEHICLE_DRIVEABLE(one, FALSE, FALSE) != FALSE; }
    static bool exists(Entity one) { return one.valid() && ENTITY::DOES_ENTITY_EXIST(one); }
    static Vector3 place(Entity one) { return ENTITY::GET_ENTITY_COORDS(one, TRUE); }
    static void letGo(Vehicle one) { ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&one)); }
    static void remove(Vehicle one) { ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one)); }

    bool isFree(const saltgrass::Bay& place, float height, float length, Ped player) const {
        constexpr int kMost = 96;
        constexpr float kReach = 50;  // as far as a fast car comes in the time that is looked ahead
        const auto isClear = [&](Entity one) {
            const Vector3 at = Rig::place(one);
            return one == trailer_ || one == spare_ || saltgrass::staysClearOf(place, length, {{at.x, at.y}, ENTITY::GET_ENTITY_HEADING(one) * kDegrees, ENTITY::GET_ENTITY_SPEED(one)});
        };
        Entity cars[kMost];
        const Vector3 middle = {place.at.x, place.at.y, height};
        const int count = std::clamp(worldGetNear(VH_WORLD_VEHICLES, &middle, kReach, cars, kMost), 0, kMost);
        return isClear(player) && std::all_of(cars, cars + count, isClear);
    }

    // The model comes with a random body.
    static saltgrass::Scan scan(Vehicle trailer, float ground) {
        saltgrass::Scan found;
        for (const float across : {0.0f, 0.5f, 1.0f})
            for (float along = -5; along <= 5; along++) {
                Vector3 top = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(trailer, {across, along, 0}), below = top;
                top.z = ground + 8, below.z = ground - 1;
                VhRayHit hit = {};
                const bool isMet = raycast(&top, &below, VH_RAY_ALL, Entity{}, 0, &hit) > 0 && hit.pos.z > ground + 0.3f;
                found.rays++, found.met += isMet;
                if (isMet) found.highest = std::max(found.highest, hit.pos.z - ground);
            }
        return found;
    }

    bool isHooked() const {
        if (!exists(truck_) || !exists(trailer_) || !VEHICLE::IS_VEHICLE_ATTACHED_TO_TRAILER(truck_)) return false;
        Entity towed;
        VEHICLE::GET_VEHICLE_TRAILER_VEHICLE(truck_, reinterpret_cast<Any>(&towed));
        return !towed.valid() || towed == trailer_;
    }

    Vehicle truck_, trailer_;
    Vehicle spare_;            // made, but not set down yet
    bool isBoarded_ = false;  // the driver sat in the truck once
    Freight freight_;
    bool drives_ = false, inVehicle_ = false;
    saltgrass::Coupler coupler_;
};
