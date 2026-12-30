// For tests only. Probe.txt beside it says which test: "tow" hooks a semi-trailer to a truck, drives and reverses it,
// "survey" looks for loading bays at places where the map has freight, "haul" plays one haul, "night" an illegal one, "patrols" watches the traffic for police, and "phone" or "stock" says which tile of the phone has the
// focus. All log what the game says.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"
#include "game/freight.h"
#include "game/gate_finder.h"
#include "game/model.h"
#include "game/onlookers.h"
#include "game/robbers.h"
#include "game/shield.h"
#include "candidates.h"
#include "places.h"
#include "name64.h"
#include "rules/pad.h"
#include "rules/share.h"
#include "yards.h"

namespace {

HMODULE g_module = nullptr;
using model::kHauler, model::kSemiTrailer;
constexpr float kDegrees = 57.29578f;

template <typename... Args>
void say(const char* format, Args... args) {
    char line[320];
    std::snprintf(line, sizeof(line), format, args...);
    if (!modLog(line)) logLine(line);
}

Ped me() { return PLAYER::PLAYER_PED_ID(); }
Vector3 placeOf(Entity e) { return ENTITY::GET_ENTITY_COORDS(e, TRUE); }
float apart(Vector3 a, Vector3 b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Waits with no new traffic: the game asks for this anew in each frame.
void quietly(int milliseconds) {
    for (const auto until = GetTickCount64() + static_cast<uint64_t>(milliseconds); GetTickCount64() < until; WAIT(0)) {
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0);
        VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0);
        VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0);
    }
}

Vector3 behind(Vector3 at, float heading, float metres) {
    at.x += std::sin(heading) * metres, at.y -= std::cos(heading) * metres;
    return at;
}

bool roadNear(Vector3 at, Vector3& road, float& heading) {
    return PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(&road), reinterpret_cast<Any>(&heading), 1, 3.0f, FALSE) != 0;
}

bool playable() { return me().valid() && ENTITY::DOES_ENTITY_EXIST(me()) && !CAM::IS_SCREEN_FADED_OUT() && !DLC::GET_IS_LOADING_SCREEN_ACTIVE(); }

// The player exists on the title screen already, so it has to last.
bool waitUntilPlayable() {
    int held = 0;
    for (int second = 0; second < 600 && held < 8; second++) {
        held = playable() ? held + 1 : 0;
        if (second % 15 == 0) say("waiting to play: %d s, playable for %d s", second, held);
        WAIT(1000);
    }
    return held >= 8;
}

bool waitForRoad(Vector3& road, float& heading, int seconds) {
    for (int i = 0; i < seconds; i++) {
        const Vector3 at = placeOf(me());
        const bool found = roadNear(at, road, heading);
        const float away = apart(at, road);
        if (found && away < 300) return say("road %.1f %.1f %.1f, %.0f m from the player", road.x, road.y, road.z, away), true;
        if (i % 5 == 0) say("player at %.1f %.1f %.1f, road found %d, %.0f m away", at.x, at.y, at.z, found, away);
        WAIT(1000);
    }
    return false;
}

// A street in the city is too full for a truck with a trailer, so the test goes to the roads around the freight terminal.
bool findRoad(Vector3& road, float& heading) {
    for (const Vector3 place : {Vector3{-1420.4f, 589.7f, 3.0f}, Vector3{1645.0f, 182.3f, 3.0f}}) {
        say("going to %.0f %.0f", place.x, place.y);
        ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
        ENTITY::SET_ENTITY_COORDS(me(), place, FALSE, FALSE, FALSE, TRUE, 0);
        quietly(6000);
        const bool found = waitForRoad(road, heading, 30);
        if (found) {
            Vector3 above = road;
            above.z += 1.5f;
            ENTITY::SET_ENTITY_COORDS(me(), above, FALSE, FALSE, FALSE, TRUE, 0);
            for (int i = 0; i < 20 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()); i++) quietly(500);
            say("ground loaded: %d", ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()));
        }
        ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
        if (found) return true;
    }
    return false;
}

void tellFuel(const char* when, Vehicle truck) {
    float capacity = -1, level = -1;
    VEHICLE::VI_GET_VEHICLE_FUEL_CAPACITY_AND_LEVEL(truck, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
    say("fuel %s: capacity %.2f level %.2f", when, capacity, level);
}

struct Rig {
    Vehicle truck, trailer;

    bool hooked() const { return VEHICLE::IS_VEHICLE_ATTACHED_TO_TRAILER(truck) != FALSE; }
    void tell(const char* what) const {
        const Vector3 a = placeOf(truck), b = placeOf(trailer);
        const float bend = std::remainder(ENTITY::GET_ENTITY_HEADING(truck) - ENTITY::GET_ENTITY_HEADING(trailer), 6.2831853f);
        say("%s: hooked %d, %.1f m/s, truck %.1f %.1f %.1f, trailer %.1f %.1f %.1f, bend %.1f deg, gap %.1f, body %.0f / %.0f", what, hooked(),
            ENTITY::GET_ENTITY_SPEED(truck), a.x, a.y, a.z, b.x, b.y, b.z, bend * kDegrees, apart(a, b), VEHICLE::GET_VEHICLE_BODY_HEALTH(truck),
            VEHICLE::GET_VEHICLE_BODY_HEALTH(trailer));
    }
    void watch(const char* what, int seconds) const {
        for (int i = 0; i < seconds; i++) tell(what), quietly(1000);
    }
};

bool stands(const char* what, Vehicle one) {
    const float upright = ENTITY::GET_ENTITY_UPRIGHT_VALUE(one);
    const bool wheels = VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(one) != FALSE;
    say("%s: upright %.2f, on all wheels %d, height %.1f", what, upright, wheels, placeOf(one).z);
    return upright > 0.95f;
}

void remove(Vehicle& one) {
    if (one.valid() && ENTITY::DOES_ENTITY_EXIST(one)) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
}

// Set down from a little above the road: a vehicle made at the road's own height begins inside it and is thrown over.
bool setDown(const char* what, uint64_t model, Vector3 at, float heading, Vehicle& out) {
    at.z += 1.0f;
    if (!spawnVehicle(model, at, heading, &out)) return say("%s did not come", what), false;
    quietly(3000);
    return stands(what, out);
}

constexpr float kHookedFrom = 7;

const char* makeRigAt(const Vector3& road, float heading, Rig& rig) {
    // The player steps aside, out of the way of what is set down.
    Vector3 aside = road;
    aside.x += std::cos(heading) * 9, aside.y += std::sin(heading) * 9, aside.z += 1;
    ENTITY::SET_ENTITY_COORDS(me(), aside, FALSE, FALSE, FALSE, TRUE, 0);
    bool standing = false;
    for (int i = 0; i < 4 && !standing; i++) {
        remove(rig.truck);
        standing = setDown("the truck", kHauler, behind(road, heading, -6.0f * static_cast<float>(i)), heading, rig.truck);
    }
    if (!standing) return "the truck never stood on its wheels";
    const Vector3 back = {0, -kHookedFrom, 0};
    if (!setDown("the trailer", kSemiTrailer, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(rig.truck, back), ENTITY::GET_ENTITY_HEADING(rig.truck), rig.trailer))
        return "the trailer did not stand on its wheels";
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    quietly(1500);
    rig.tell("before hooking");
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 0);
    quietly(3000);
    rig.tell("after hooking");
    if (!rig.hooked()) return "the trailer did not hook";
    const bool truckStands = stands("the hooked truck", rig.truck), trailerStands = stands("the hooked trailer", rig.trailer);
    return truckStands && trailerStands ? nullptr : "the rig fell over when it was hooked";
}

const char* makeRig(Rig& rig) {
    Vector3 road;
    float heading = 0;
    return findRoad(road, heading) ? makeRigAt(road, heading, rig) : "no road was found";
}

// The film shows which body each one has.
void showBodies(const Rig& rig) {
    const Vector3 at = placeOf(rig.truck);
    const float heading = ENTITY::GET_ENTITY_HEADING(rig.truck);
    for (int i = 0; i < 6; i++) {
        Vehicle one;
        if (!spawnVehicle(kSemiTrailer, behind({at.x, at.y, at.z + 1}, heading, -25), heading, &one)) { say("trailer %d did not come", i); continue; }
        say("trailer %d stands ahead of the truck", i);
        quietly(2500);
        remove(one);
        quietly(500);
    }
}

// Each test gives the reason it ended.
const char* tow() {
    Rig rig;
    if (const char* problem = makeRig(rig)) return problem;
    showBodies(rig);

    tellFuel("at the start", rig.truck);
    _UNNAMED::VI_SET_VEHICLE_FUEL_FRACTION(rig.truck, 0.5f);
    quietly(500);
    tellFuel("after asking for half", rig.truck);

    const float heading = ENTITY::GET_ENTITY_HEADING(rig.truck);
    Vector3 goal;
    float unused = 0;
    if (!roadNear(behind(placeOf(rig.truck), heading, -1500), goal, unused)) goal = behind(placeOf(rig.truck), heading, -1500);
    say("driving to %.1f %.1f %.1f", goal.x, goal.y, goal.z);
    VEHICLE::SET_VEHICLE_ENGINE_ON(rig.truck, TRUE, TRUE, FALSE);
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), rig.truck, goal, 25.0f, 0, static_cast<Hash>(ENTITY::GET_ENTITY_MODEL(rig.truck)), 786603, 10.0f, 30.0f);
    const Vector3 start = placeOf(rig.truck);
    rig.watch("driving", 75);
    const float driven = apart(start, placeOf(rig.truck));
    const bool kept = rig.hooked();
    say("driven %.0f m in a straight line, still hooked %d", driven, kept);
    tellFuel("after the drive", rig.truck);

    constexpr int kBrake = 1, kReverse = 3;
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, kBrake, 4000);
    rig.watch("braking", 4);
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, kReverse, 10000);
    const Vector3 halt = placeOf(rig.truck);
    rig.watch("reversing", 10);
    const float backed = apart(halt, placeOf(rig.truck));
    say("reversed %.1f m", backed);

    _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
    quietly(1000);
    rig.tell("let go");
    if (driven < 200) return "the truck did not drive";
    if (!kept) return "the trailer was lost on the way";
    return backed < 3 ? "it drove with the trailer, but did not reverse" : "it drove and reversed with the trailer";
}

// Heights as seen from above, so a roof or a crate is higher than the paving and a truck can't stand there.
saltgrass::Ground measureGround(const Place& place, int& unknown) {
    using saltgrass::Ground;
    constexpr int kRaysPerFrame = 700;
    Ground ground({place.x, place.y});
    unknown = 0;
    int rays = 0;
    for (int row = 0; row < Ground::kSide; row++)
        for (int column = 0; column < Ground::kSide; column++) {
            const saltgrass::Point p = ground.at(column, row);
            const Vector3 top = {p.x, p.y, place.z + 45}, below = {p.x, p.y, place.z - 12};
            VhRayHit hit = {};
            if (raycast(&top, &below, VH_RAY_ALL, me(), 0, &hit) > 0) ground.set(column, row, hit.pos.z);
            else unknown++;
            if (++rays % kRaysPerFrame == 0) quietly(1);
        }
    return ground;
}

// Fences and poles are too thin for the rays from above, so each step to the next cell is tried at the height of a bumper.
int blockFences(saltgrass::Ground& ground) {
    using saltgrass::Ground;
    constexpr int kRaysPerFrame = 900;
    constexpr float kBumper = 0.9f;
    std::vector<std::pair<int, int>> thin;
    int rays = 0;
    const auto tryStep = [&](int column, int row, int nextColumn, int nextRow) {
        const float here = ground.height(column, row), there = ground.height(nextColumn, nextRow);
        if (!(std::fabs(here - there) < 0.5f)) return;
        const saltgrass::Point a = ground.at(column, row), b = ground.at(nextColumn, nextRow);
        const Vector3 from = {a.x, a.y, here + kBumper}, to = {b.x, b.y, there + kBumper};
        if (raycast(&from, &to, VH_RAY_ALL, me(), 0, nullptr) > 0) thin.push_back({column, row}), thin.push_back({nextColumn, nextRow});
        if (++rays % kRaysPerFrame == 0) quietly(1);
    };
    for (int row = 0; row < Ground::kSide; row++)
        for (int column = 0; column < Ground::kSide; column++) tryStep(column, row, column + 1, row), tryStep(column, row, column, row + 1);
    for (const auto& [column, row] : thin) ground.block(column, row);
    return static_cast<int>(thin.size() / 2);
}

std::vector<saltgrass::RoadPoint> roadsAround(const Place& place) {
    std::vector<saltgrass::RoadPoint> roads;
    for (float dx = -70; dx <= 70; dx += 20)
        for (float dy = -70; dy <= 70; dy += 20) {
            Vector3 road;
            float heading = 0;
            if (!roadNear({place.x + dx, place.y + dy, place.z}, road, heading)) continue;
            const saltgrass::Point at{road.x, road.y};
            if (distance(at, {place.x, place.y}) > 100) continue;
            if (std::none_of(roads.begin(), roads.end(), [&](const saltgrass::RoadPoint& r) { return distance(r.at, at) < 1; })) roads.push_back({at, road.z});
        }
    return roads;
}

// Far places take a while to load, and the ground comes last.
bool arrive(const Place& place) {
    const Vector3 at = {place.x, place.y, place.z + 3}, below = {place.x, place.y, place.z - 12};
    ENTITY::SET_ENTITY_COORDS(me(), at, FALSE, FALSE, FALSE, TRUE, 0);
    bool ground = false, road = false;
    for (int i = 0; i < 40 && !(ground && road); i++) {
        quietly(500);
        Vector3 node;
        float heading = 0;
        ground = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()) && raycast(&at, &below, VH_RAY_ALL, me(), 0, nullptr) > 0;
        road = roadNear(at, node, heading) && apart(node, at) < 200;
        if (ground && i >= 16) break;  // eight seconds are enough for a road, if there is one
    }
    say("ground %d, road %d", ground, road);
    if (ground) quietly(1000);
    return ground;
}

// Puts a trailer into the bay and looks at it from above and before it. The camera has to be told in each frame.
void showBay(const saltgrass::Pad& pad) {
    constexpr float kUp = 7, kBefore = 19, kDown = -0.35f;
    const float heading = pad.bay.heading / kDegrees;
    const Vector3 at = {pad.bay.at.x, pad.bay.at.y, pad.height + 1};
    const saltgrass::Point front = saltgrass::pads::along(pad.bay.at, pad.bay.heading, kBefore, 0);
    ENTITY::SET_ENTITY_COORDS(me(), {front.x, front.y, pad.height + kUp}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(me(), heading + 3.1415927f);
    Vehicle trailer;
    const bool made = spawnVehicle(kSemiTrailer, at, heading, &trailer) != FALSE;
    for (const auto until = GetTickCount64() + 1800; GetTickCount64() < until;) CAM::VI_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(0, kDown), quietly(1);
    if (!made) return say("no trailer came");
    say("look: upright %.2f, on all wheels %d, %.1f m from the bay", ENTITY::GET_ENTITY_UPRIGHT_VALUE(trailer), VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(trailer), apart(placeOf(trailer), at));
    remove(trailer);
}

const char* survey() {
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    int good = 0, number = 0;
    for (const Place& place : kPlaces) {
        say("place %d at %.0f %.0f %.1f", number++, place.x, place.y, place.z);
        if (!arrive(place)) { say("it did not load"); continue; }
        int unknown = 0;
        saltgrass::Ground ground = measureGround(place, unknown);
        const int fences = blockFences(ground);
        const std::vector<saltgrass::RoadPoint> roads = roadsAround(place);
        const std::vector<saltgrass::Pad> pads = findPads(ground, {place.x, place.y}, roads, 12);
        say("roads %d, heights unknown %d, fenced steps %d, bays %d", static_cast<int>(roads.size()), unknown, fences, static_cast<int>(pads.size()));
        int shown = 0;
        for (const saltgrass::Pad& pad : pads) {
            const Vector3 at = {pad.bay.at.x, pad.bay.at.y, pad.height};
            if (shown == 3 || PATHFIND::IS_POINT_ON_ROAD(at, Entity{})) continue;
            say("bay %d of place %d: %.1f %.1f %.2f heading %.0f wall %d away %.0f", shown++, number - 1, at.x, at.y, at.z, pad.bay.heading, pad.againstWall, pad.fromMiddle);
            showBay(pad);
        }
        good += shown > 0;
    }
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    say("bays at %d of %d places", good, static_cast<int>(std::size(kPlaces)));
    return "every place was looked at";
}

void lookFromCab(float heading, int milliseconds) {
    for (const auto until = GetTickCount64() + static_cast<uint64_t>(milliseconds); GetTickCount64() < until;) CAM::VI_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(heading, -0.2f), quietly(1);
}

// How far a driver of the game gets out of the bay with the trailer in half a minute.
void tryYard(const Candidate& one) {
    constexpr float kAhead = 12, kHalfTurn = 3.1415927f;
    constexpr int kDriveFor = 28;
    const saltgrass::Pad& pad = one.pad;
    const float heading = pad.bay.heading / kDegrees;
    const Vector3 bay = {pad.bay.at.x, pad.bay.at.y, pad.height + 1};
    const saltgrass::Point front = saltgrass::pads::along(pad.bay.at, pad.bay.heading, kAhead, 0);
    Rig rig;
    if (!spawnVehicle(kSemiTrailer, bay, heading, &rig.trailer) || !spawnVehicle(kHauler, {front.x, front.y, pad.height + 1}, heading, &rig.truck)) return say("%s: the game made no rig", one.name), remove(rig.trailer);
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    quietly(1500);
    stands("the truck", rig.truck), stands("the trailer", rig.trailer);
    lookFromCab(kHalfTurn, 3500);
    lookFromCab(0, 2500);
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 0);
    VEHICLE::SET_VEHICLE_ENGINE_ON(rig.truck, TRUE, TRUE, FALSE);
    quietly(1500);
    const saltgrass::Site& home = saltgrass::kSites[distance(pad.bay.at, saltgrass::kSites[0].pad.bay.at) < 1000 ? 1 : 0];
    const Vector3 start = placeOf(rig.truck), goal = {home.pad.bay.at.x, home.pad.bay.at.y, home.pad.height};
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), rig.truck, goal, 15.0f, 0, static_cast<Hash>(ENTITY::GET_ENTITY_MODEL(rig.truck)), 786603, 10.0f, 30.0f);
    quietly(kDriveFor * 1000);
    rig.tell("driving out");
    say("%s: %.0f m away after %d s, hooked %d", one.name, apart(start, placeOf(rig.truck)), kDriveFor, rig.hooked());
    ENTITY::SET_ENTITY_COORDS(me(), start, FALSE, FALSE, FALSE, TRUE, 0);
    remove(rig.trailer), remove(rig.truck);
}

const char* yards() {
    for (const Candidate& one : kCandidates) {
        say("%s", one.name);
        ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
        const bool loaded = arrive({one.pad.bay.at.x, one.pad.bay.at.y, one.pad.height});
        ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
        if (loaded) tryYard(one);
        else say("%s: it did not load", one.name);
    }
    return "every candidate was tried";
}

std::filesystem::path beside(const char* name) {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(g_module, path, MAX_PATH);
    return std::filesystem::path(path).replace_filename(name);
}

// The scripts that press the keys find their way on the phone by these lines.
void followFocus(int seconds) {
    static uint32_t before = 0;
    for (int i = 0; i < seconds * 10; i++) {
        const uint32_t now = phoneFocusedApp();
        if (now != before) say("focus on tile %08X", now);
        before = now;
        quietly(100);
    }
}

// The last line of the job's own log that has WORDS in it.
std::string heard(const char* words) {
    std::ifstream in(beside("Saltgrass.log"));
    std::string line, last;
    while (std::getline(in, line))
        if (line.find(words) != std::string::npos) last = line;
    return last;
}

bool waitToHear(const char* words, int seconds) {
    for (int i = 0; i < seconds; i++) {
        if (!heard(words).empty()) return say("heard: %s", heard(words).c_str()), true;
        followFocus(1);
    }
    return say("not heard in %d s: %s", seconds, words), false;
}

Vehicle nearest(uint64_t key, float radius) {
    Entity all[64];
    const Vector3 at = placeOf(me());
    const int count = worldGetNear(VH_WORLD_VEHICLES, &at, radius, all, 64);
    for (int i = 0; i < count; i++)
        if (model::of(all[i]) == key) return all[i];
    return {};
}

void nameFonts() {
    char name[64];
    float ascent = 0, descent = 0;
    for (int i = 0; gameAtlasFont(i, name, sizeof(name), &ascent, &descent); i++) say("font %s", name);
}

void tellPeople(const char* yard, int second) {
    Entity peds[64];
    Vector3 at = placeOf(me());
    const int count = worldGetNear(VH_WORLD_PEDS, &at, 70, peds, 64);
    int guards = 0, aware = 0, fighting = 0;
    for (int i = 0; i < std::min(count, 64); i++) {
        if (peds[i] == me() || ENTITY::IS_ENTITY_DEAD(peds[i])) continue;
        const int state = PED::VI_GET_GUARD_PED_STATE(peds[i]);
        const bool sees = _UNNAMED::VI_IS_PED_AWARE_OF_ENTITY(peds[i], me()) != FALSE, fights = PED::IS_PED_IN_COMBAT(peds[i], me()) != FALSE;
        guards += state != 0, aware += sees, fighting += fights;
        if (state != 0 && second == 0) say("%s: on guard, state %d, faction %d, %.0f m away", yard, state, ENTITY::VI_GET_ENTITY_FACTION(peds[i]), apart(placeOf(peds[i]), at));
    }
    say("%s, %d s: people %d, on guard %d, see the player %d, fight %d, wanted %d", yard, second, count - 1, guards, aware, fighting,
        _UNNAMED::VI_IS_PED_WANTED_BY_LAW_TYPE(me(), 0, FALSE));
}

// The way between the yards is long and the game's driver crashes on it, so the rig is set down before the other bay, with its back to it.
bool carryNear(const Rig& rig, const saltgrass::Pad& pad) {
    constexpr float kBefore = 13;
    const auto spot = [&](float metres) {
        const saltgrass::Point at = saltgrass::pads::along(pad.bay.at, pad.bay.heading, metres, 0);
        return Vector3{at.x, at.y, pad.height + 1};
    };
    _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
    ENTITY::FREEZE_ENTITY_POSITION(rig.trailer, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    if (!arrive({pad.bay.at.x, pad.bay.at.y, pad.height})) return say("the yard did not load"), false;
    const auto put = [&](Vehicle one, const Vector3& at) {
        ENTITY::SET_ENTITY_COORDS(one, at, FALSE, FALSE, FALSE, TRUE, 0);
        ENTITY::SET_ENTITY_HEADING(one, pad.bay.heading / kDegrees);
        ENTITY::FREEZE_ENTITY_POSITION(one, FALSE);
        quietly(2000);
    };
    const Vector3 lane = spot(kBefore);
    for (int i = 0; i < 6; i++) quietly(1000);  // the job clears the way
    Entity cars[16];
    const int others = std::min(worldGetNear(VH_WORLD_VEHICLES, &lane, 14, cars, 16), 16);
    for (int i = 0; i < others; i++) say("in the way: %08X, %.1f m off", static_cast<unsigned>(model::of(cars[i]) >> 32), apart(placeOf(cars[i]), lane));
    put(rig.truck, spot(kBefore + kHookedFrom)), put(rig.trailer, lane);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 0);
    quietly(3000);
    rig.tell("set down near the yard");
    return rig.hooked() && stands("the truck", rig.truck) && stands("the trailer", rig.trailer);
}

// haul.sh reverses in short pushes until this says that the trailer is there.
bool backIn(const Rig& rig, const saltgrass::Pad& pad) {
    const Vector3 goal = {pad.bay.at.x, pad.bay.at.y, pad.height};
    say("step park");
    for (int i = 0; i < 160; i++) {
        const float away = apart(placeOf(rig.trailer), goal);
        if (away < 1.5f) return say("the trailer is in the bay, %.1f m off", away), true;
        if (i % 6 == 0) rig.tell("parking");
        quietly(500);
    }
    return say("the trailer never came into the bay"), false;
}

// A load is taken on the phone and its trailer hooked by reversing. haul.sh and night.sh press the keys when the lines that start with "step" ask for it.
const char* takeAndHook(Rig& rig) {
    const saltgrass::Site& home = saltgrass::kSites[0];
    const saltgrass::Point beside = saltgrass::pads::along(home.pad.bay.at, home.pad.bay.heading, 14, 6);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    const bool loaded = arrive({beside.x, beside.y, home.pad.height});
    ENTITY::SET_ENTITY_COORDS(me(), {beside.x, beside.y, home.pad.height + 0.5f}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    if (!loaded) return "the yard did not load";
    say("step ask");
    if (!waitToHear("is waiting at", 120)) return "no load was taken";
    quietly(6000);
    rig = {nearest(kHauler, 60), nearest(kSemiTrailer, 60)};
    if (!rig.truck.valid() || !rig.trailer.valid()) return say("truck %d, trailer %d", rig.truck.valid(), rig.trailer.valid()), "the company brought no truck or no trailer";
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    VEHICLE::SET_VEHICLE_ENGINE_ON(rig.truck, TRUE, TRUE, FALSE);
    quietly(2000);
    rig.tell("in the cab");
    say("step back up");
    for (int i = 0; i < 80 && !rig.hooked(); i++) quietly(500), i % 4 ? void() : rig.tell("backing up");
    if (!rig.hooked()) return "backing up did not hook the trailer";
    rig.tell("hooked by the player");
    return nullptr;
}

const saltgrass::Site* goalOfHaul() {
    const std::string job = heard("is waiting at");
    for (const saltgrass::Site& site : saltgrass::kSites)
        if (job.find(std::string("going to ") + site.name) != std::string::npos) return &site;
    return nullptr;
}

// One haul as a player has it.
const char* haul() {
    Rig rig;
    if (const char* problem = takeAndHook(rig)) return problem;
    quietly(2000);
    const Vector3 before = placeOf(rig.truck);
    say("step reverse");
    rig.watch("the player reverses", 7);
    say("reversed %.1f m with the trailer", apart(before, placeOf(rig.truck)));

    const saltgrass::Site* to = goalOfHaul();
    if (!to) return "the log names no yard to go to";
    const Vector3 goal = {to->pad.bay.at.x, to->pad.bay.at.y, to->pad.height};
    if (!carryNear(rig, to->pad)) return "the rig did not stand before the other bay";
    tellPeople(to->name, 0);
    if (!waitToHear("They see you at", 5)) return "the job did not see the rig arrive";
    if (!backIn(rig, to->pad)) {
        _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
        quietly(500);
        ENTITY::SET_ENTITY_COORDS(rig.trailer, {goal.x, goal.y, goal.z + 0.3f}, FALSE, FALSE, FALSE, TRUE, 0);
        ENTITY::SET_ENTITY_HEADING(rig.trailer, to->pad.bay.heading / kDegrees);
        say("the test put the trailer into the bay");
    }
    const bool paid = waitToHear("signed for it", 15);
    nameFonts();
    followFocus(paid ? 40 : 5);  // haul.sh looks at the pay slip
    return paid ? "one haul was played and paid" : "the trailer stood in the bay, but nobody paid";
}

struct Patrol {
    Vehicle car;
    Ped driver;
};

// The game is asked for police. Only cars that it sends itself count as theirs, not those that a script makes.
Patrol callPolice() {
    PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2);
    for (int i = 0; i < 200; i++) {
        Entity cars[96];
        const Vector3 at = placeOf(me());
        const int count = std::clamp(worldGetNear(VH_WORLD_VEHICLES, &at, 200, cars, 96), 0, 96);
        for (int k = 0; k < count; k++) {
            if (!_UNNAMED::VI_IS_LAW_VEHICLE(cars[k])) continue;
            const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(cars[k], -1);
            if (!driver.valid()) continue;
            say("police: car %016llX, driver %016llX of faction %d, %.0f m off", static_cast<unsigned long long>(model::of(cars[k])), static_cast<unsigned long long>(model::of(driver)), ENTITY::VI_GET_ENTITY_FACTION(driver), apart(placeOf(cars[k]), at));
            return {Vehicle(cars[k]), driver};
        }
        WAIT(500);
    }
    say("no police came");
    return {};
}

// Those who came for the wanted level would go on with it.
void sendAwayPolice(const Patrol& except) {
    Entity all[256];
    const Vector3 at = placeOf(me());
    const int cars = std::clamp(worldGetNear(VH_WORLD_VEHICLES, &at, 300, all, 256), 0, 256);
    std::vector<Entity> police;
    for (int i = 0; i < cars; i++) {
        if (!_UNNAMED::VI_IS_LAW_VEHICLE(all[i])) continue;
        for (int seat = -1; seat < 3; seat++)
            if (const Ped one = VEHICLE::GET_PED_IN_VEHICLE_SEAT(all[i], seat); one.valid() && one != except.driver) police.push_back(one);
        if (all[i] != except.car) police.push_back(all[i]);
    }
    for (Entity one : police) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(one, TRUE, TRUE), ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
    say("sent away: %d", static_cast<int>(police.size()));
}

// A police car stands before the truck until the job says that the load is found out. Then the police lose the driver.
void tryPolice(const Rig& rig) {
    const Patrol patrol = callPolice();
    if (!patrol.car.valid()) return PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(patrol.car, TRUE, TRUE), ENTITY::SET_ENTITY_AS_MISSION_ENTITY(patrol.driver, TRUE, TRUE);
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(patrol.driver, TRUE);
    ENTITY::SET_ENTITY_COORDS(patrol.car, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(rig.truck, {0, 17, 0.5f}), FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(patrol.car, ENTITY::GET_ENTITY_HEADING(rig.truck) + 3.14f);
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    sendAwayPolice(patrol);
    quietly(1000);
    ENTITY::FREEZE_ENTITY_POSITION(patrol.car, TRUE);
    say("a police car stands before the truck");
    say("law vehicle %d, driver there %d, sees the player %d, %.0f m off", _UNNAMED::VI_IS_LAW_VEHICLE(patrol.car), VEHICLE::GET_PED_IN_VEHICLE_SEAT(patrol.car, -1) == patrol.driver,
        ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(patrol.driver, me(), TRUE, FALSE), apart(placeOf(patrol.car), placeOf(me())));
    waitToHear("A police car's watching you", 30);
    const bool found = waitToHear("They ran your plates", 40);
    for (int i = 0; i < 4; i++) quietly(1000), say("found out %d, wanted level %d", found, PLAYER::GET_PLAYER_WANTED_LEVEL(me()));
    sendAwayPolice({});
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    waitToHear("You're clear", 15);
}

// Counts the patrols that pass a crossing without having been called.
void watchTraffic(const Place& crossing, int seconds) {
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    arrive(crossing);
    std::vector<Entity> told;
    size_t most = 0;
    int patrols = 0;
    for (int i = 0; i < seconds * 2; i++) {
        Entity cars[192];
        const Vector3 at = placeOf(me());
        const int count = std::clamp(worldGetNear(VH_WORLD_VEHICLES, &at, 200, cars, 192), 0, 192);
        size_t driven = 0;
        for (int k = 0; k < count; k++) {
            const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(cars[k], -1);
            if (!driver.valid() || driver == me()) continue;
            driven++;
            if (!_UNNAMED::VI_IS_LAW_VEHICLE(cars[k]) || std::find(told.begin(), told.end(), cars[k]) != told.end()) continue;
            told.push_back(cars[k]);
            patrols++;
            say("patrol: car %016llX, driver %016llX of faction %d, %.0f m off", static_cast<unsigned long long>(model::of(cars[k])),
                static_cast<unsigned long long>(model::of(driver)), ENTITY::VI_GET_ENTITY_FACTION(driver), apart(placeOf(cars[k]), at));
        }
        most = std::max(most, driven);
        WAIT(500);
    }
    say("crossing %.0f %.0f: %d patrols in %d s, at most %d driven vehicles, wanted level %d", crossing.x, crossing.y, patrols, seconds, static_cast<int>(most), PLAYER::GET_PLAYER_WANTED_LEVEL(me()));
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
}

// Busy crossings of the city, by day and at the hour of the illegal loads.
const char* patrols() {
    constexpr Place kCrossings[] = {{-1036, -226, 3}, {1685, -146, 3}, {-708, 1002, 2}};
    ENTITY::SET_ENTITY_INVINCIBLE(me(), TRUE);
    for (int hour : {12, 23}) {
        CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
        say("it is %d o'clock", hour);
        for (const Place& one : kCrossings) watchTraffic(one, 60);
    }
    return "the traffic was watched";
}

// An illegal load by night: the police find out, lose the driver, and the crew parks the trailer.
const char* night() {
    CLOCK::SET_CLOCK_TIME(23, 0, 0, FALSE);
    Rig rig;
    if (const char* problem = takeAndHook(rig)) return problem;
    ENTITY::SET_ENTITY_INVINCIBLE(me(), TRUE);
    tryPolice(rig);
    const saltgrass::Site* to = goalOfHaul();
    if (!to) return "the log names no yard to go to";
    if (!carryNear(rig, to->pad)) return "the rig did not stand before the other bay";
    if (!waitToHear("They see you at", 5)) return "the job did not see the rig arrive";
    say("step crew");
    const bool paid = waitToHear("signed for it", 60);
    followFocus(paid ? 15 : 5);
    return paid ? "the crew parked it and paid" : "nobody paid";
}

// The police come for a driver with an illegal load, who waits for them.
const char* arrest() {
    CLOCK::SET_CLOCK_TIME(23, 0, 0, FALSE);
    Rig rig;
    if (const char* problem = takeAndHook(rig)) return problem;
    ENTITY::SET_ENTITY_INVINCIBLE(me(), TRUE);
    callPolice();
    const bool seized = waitToHear("The police have the load", 120);
    ENTITY::SET_ENTITY_INVINCIBLE(me(), FALSE);
    return seized ? "the driver was arrested and the load is gone" : "the job saw no arrest";
}

// A new flatbed for each load, as in a haul: the game gives the trailer a random body.
Vehicle freshDeck(const Vector3& at, float heading, float ground) {
    using namespace saltgrass;
    for (int i = 0; i < 16; i++) {
        Vehicle one;
        if (!spawnVehicle(kSemiTrailer, at, heading, &one)) continue;
        lookFromCab(0, 600);
        Vector3 top = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(one, {0.5f, 0, 0}), below = top;
        int met = 0;
        for (float along = -5; along <= 5; along++) {
            top = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(one, {0.5f, along, 0}), below = top;
            top.z = ground + 8, below.z = ground - 1;
            VhRayHit hit = {};
            met += raycast(&top, &below, VH_RAY_ALL, me(), 0, &hit) > 0 && hit.pos.z > ground + 0.3f && hit.pos.z < ground + 2.2f;
        }
        if (met >= 10) return one;
        remove(one);
    }
    return {};
}

// What is on and around the trailer: each thing's model, how far along the deck it is, and how high.
void tellThings(Vehicle trailer) {
    Entity things[64];
    const Vector3 middle = placeOf(trailer);
    const int count = std::min(worldGetNear(VH_WORLD_OBJECTS, &middle, 9, things, 64), 64);
    std::string row;
    for (int i = 0; i < count; i++) {
        const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer, placeOf(things[i]));
        char one[64];
        std::snprintf(one, sizeof(one), " %016llX:%.1f,%.1f,%.1f", static_cast<unsigned long long>(model::of(things[i])), at.x, at.y, at.z);
        if (row.size() + 40 > 200) say("  things%s", row.c_str()), row.clear();
        row += one;
    }
    say("  things%s", row.c_str());
}

// Half of each load, then mixes, each put on a new trailer by the job's own code.
void tryAmounts(const Vector3& at, float heading, float ground) {
    using namespace saltgrass;
    const auto put = [&](const Contract& contract) {
        Vehicle trailer = freshDeck(at, heading, ground);
        if (!trailer.valid()) return say("no flatbed for %s", freightOf(contract).c_str());
        Freight freight;
        freight.order(trailer, *loadOf(contract, Built::Deck));
        const int began = MISC::GET_GAME_TIMER();
        int took = 0;
        while (!freight.isDone() && took < 25000) lookFromCab(0, 100), freight.tend(MISC::GET_GAME_TIMER() / 1000.0), took = MISC::GET_GAME_TIMER() - began;
        lookFromCab(0, contract.behind >= 0 ? 9000 : 3500);
        say("%s, %d quarters: done %d after %d ms, pieces %s", freightOf(contract).c_str(), contract.quarters, freight.isDone(), took, freight.told().c_str());
        tellThings(trailer);
        freight.clear(), remove(trailer);
        lookFromCab(0, 300);
    };
    for (int cargo = 0; cargo < static_cast<int>(std::size(kCargo)); cargo++) {
        const Contract full{cargo, 0, 1, 4000, 50000, 600};
        if (!canShare(full)) continue;
        put(withAmount(full, 2));
        const std::vector<Contract> mixes = mixesOf(full, kReputationPerRank * kHighestRank);
        put(mixes[static_cast<size_t>(cargo) % mixes.size()]);
    }
}

// The player hangs beside the bay, looking at its middle: AHEAD of it, to its SIDE and ABOVE the ground.
void watchFrom(const saltgrass::Pad& pad, float ahead, float side, float above) {
    const saltgrass::Point at = saltgrass::pads::along(pad.bay.at, pad.bay.heading, ahead, side);
    ENTITY::SET_ENTITY_COORDS(me(), {at.x, at.y, pad.height + above}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(me(), std::atan2(at.x - pad.bay.at.x, pad.bay.at.y - at.y));
}

const char* goods() {
    const saltgrass::Pad& pad = saltgrass::kSites[0].pad;
    const float heading = pad.bay.heading / kDegrees;
    const Vector3 at = {pad.bay.at.x, pad.bay.at.y, pad.height + 1};
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE), ENTITY::SET_ENTITY_VISIBLE(me(), FALSE);  // or they stand before the load
    if (!arrive({at.x, at.y, pad.height})) return "the yard did not load";
    watchFrom(pad, 7, 8, 4);
    tryAmounts(at, heading, pad.height);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    return "halves and mixes were loaded";
}

// Who and what is at a yard: people on guard, whether the player is wanted there, and the gates that are shut.
// Stands the player before a gate, asks it to open, and tells whether it moved.
bool tryGate(const char* yard, const saltgrass::GateSpot& spot) {
    ENTITY::SET_ENTITY_COORDS(me(), {spot.x + 6, spot.y + 4, spot.z + 1}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(me(), std::atan2(6.0f, -4.0f));
    lookFromCab(0, 1500);
    const Entity gate = gate_finder::find(spot);
    const char* name = saltgrass::kGateNames[spot.name];
    if (!gate.valid()) return say("%s: nothing at %.1f %.1f, %s", yard, spot.x, spot.y, name), false;
    const Any id = _UNNAMED::VI_GET_DOOR_ID_FROM_ENTITY(gate);
    const auto tell = [&](const char* when) {
        const Vector3 at = placeOf(gate);
        say("%s: %s %s, at %.2f %.2f %.2f, turned %.1f deg, locked %d, open %.2f", yard, name, when, at.x, at.y, at.z, ENTITY::GET_ENTITY_HEADING(gate) * kDegrees, _UNNAMED::VI_IS_DOOR_LOCKED(id), _UNNAMED::VI_GET_DOOR_OPEN_RATIO(id));
    };
    tell("before");
    CAM::VI_SET_DOOR_SLOT_FLAGS(id, FALSE, 1 | 1 << 24, 0, 0), _UNNAMED::VI_SET_DOOR_OPEN_RATIO(id, 1.0f, FALSE, 2);
    lookFromCab(0, 3000);
    tell("after");
    return true;
}

void tryGates(const char* yard, Vector3 bay) {
    constexpr int kEach = 5;
    std::vector<saltgrass::GateSpot> close;
    for (const saltgrass::GateSpot& spot : saltgrass::kGates)
        if (std::hypot(spot.x - bay.x, spot.y - bay.y) < 70) close.push_back(spot);
    std::sort(close.begin(), close.end(), [&](const auto& a, const auto& b) { return std::hypot(a.x - bay.x, a.y - bay.y) < std::hypot(b.x - bay.x, b.y - bay.y); });
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    for (size_t i = 0; i < close.size() && i < kEach; i++) tryGate(yard, close[i]);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
}

void tellStates(const char* yard) {
    Entity peds[64];
    const Vector3 at = placeOf(me());
    const int count = std::min(worldGetNear(VH_WORLD_PEDS, &at, 70, peds, 64), 64);
    std::map<int, std::string> kinds;
    for (int i = 0; i < count; i++) {
        if (peds[i] == me()) continue;
        char one[48];
        std::snprintf(one, sizeof(one), " %08X/%d", static_cast<unsigned>(model::of(peds[i]) >> 32), ENTITY::VI_GET_ENTITY_FACTION(peds[i]));
        kinds[PED::VI_GET_GUARD_PED_STATE(peds[i])] += one;
    }
    for (const auto& [state, who] : kinds) say("%s: state %d:%s", yard, state, who.substr(0, 170).c_str());
}

const char* access() {
    for (const saltgrass::Site& site : saltgrass::kSites) {
        const Vector3 bay = {site.pad.bay.at.x, site.pad.bay.at.y, site.pad.height};
        ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
        const bool loaded = arrive({bay.x, bay.y, bay.z});
        ENTITY::SET_ENTITY_COORDS(me(), {bay.x, bay.y, bay.z + 0.5f}, FALSE, FALSE, FALSE, TRUE, 0);
        ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
        if (!loaded) { say("%s did not load", site.name); continue; }
        quietly(5000);
        tellPeople(site.name, 5), tellStates(site.name), tryGates(site.name, bay);
    }
    return "every yard was visited";
}

// The test's scripts find a tile by the number that is logged here.
// work.sh does the rest, and says when it is done.
const char* standAtYard() {
    const saltgrass::Site& home = saltgrass::kSites[0];
    const saltgrass::Point beside = saltgrass::pads::along(home.pad.bay.at, home.pad.bay.heading, 14, 6);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    const bool loaded = arrive({beside.x, beside.y, home.pad.height});
    ENTITY::SET_ENTITY_COORDS(me(), {beside.x, beside.y, home.pad.height + 0.5f}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    if (!loaded) return "the yard did not load";
    quietly(3000);
    say("step phone");
    followFocus(240);
    return "the time for the phone is up";
}

const char* watchPhone() {
    uint32_t apps[32];
    say("the game's own tiles: %d", phoneHomeApps(apps, 32));
    followFocus(4 * 60);
    return "the time for the phone is up";
}

void tellRobbers(const char* when, const Robbers& robbers, const Rig& rig) {
    const auto scene = robbers.look(me());
    const auto burstOf = [](Vehicle one) {
        int burst = 0;
        for (int wheel = 0; wheel < 10; wheel++) burst += VEHICLE::IS_VEHICLE_TYRE_BURST(one, wheel, FALSE) != FALSE;
        return burst;
    };
    say("  the trailer: body %.2f, tyres burst %d, can burst %d, the truck's %d", VEHICLE::GET_VEHICLE_BODY_HEALTH(rig.trailer), burstOf(rig.trailer), VEHICLE::GET_VEHICLE_TYRES_CAN_BURST(rig.trailer), VEHICLE::GET_VEHICLE_TYRES_CAN_BURST(rig.truck));
    say("  wanted level %d, blocked %d", PLAYER::GET_PLAYER_WANTED_LEVEL(me()), _UNNAMED::VI_IS_WANTED_LEVEL_BLOCKED(me()));
    say("%s: robbers %d, %.0f m off, truck %.1f m/s, body %.2f, engine %.2f, tyres burst %d, drives %d, driver's health %d", when, scene.robbers, scene.away, ENTITY::GET_ENTITY_SPEED(rig.truck),
        VEHICLE::GET_VEHICLE_BODY_HEALTH(rig.truck), VEHICLE::GET_VEHICLE_ENGINE_HEALTH(rig.truck), burstOf(rig.truck), VEHICLE::IS_VEHICLE_DRIVEABLE(rig.truck, FALSE, FALSE), ENTITY::GET_ENTITY_HEALTH(me()));
}

// Keeps the film on the truck once the driver is out of it. Call in each frame.
void lookAt(Vehicle truck) {
    if (PED::IS_PED_IN_ANY_VEHICLE(me(), FALSE, FALSE, FALSE)) return;
    const Vector3 from = placeOf(me()), to = placeOf(truck);
    CAM::VI_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(std::remainder(std::atan2(from.x - to.x, to.y - from.y) - ENTITY::GET_ENTITY_HEADING(me()), 6.2831853f), -0.1f);
}

// Lets them attack for a second and tells what each robber did in it.
void watchRobbers(Robbers& robbers, const Rig& rig, bool isHealed = true) {
    static saltgrass::Random random(GetTickCount64());
    std::vector<int> shots(robbers.people().size());
    int harm = 0;
    const int full = ENTITY::GET_ENTITY_HEALTH(me());
    for (const auto until = GetTickCount64() + 1000; GetTickCount64() < until; quietly(1)) {
        lookAt(rig.truck);
        robbers.attack(rig.trailer, me(), false, random, MISC::GET_GAME_TIMER() / 1000.0);
        for (size_t i = 0; i < shots.size(); i++) shots[i] += PED::IS_PED_SHOOTING(robbers.people()[i]) != FALSE;
        if (const int health = ENTITY::GET_ENTITY_HEALTH(me()); isHealed && health < full) harm += full - health, ENTITY::SET_ENTITY_HEALTH(me(), full, Entity{}, FALSE, FALSE);
    }
    if (harm) say("  the driver lost %d of %d health in this second", harm, full);
    for (size_t i = 0; i < shots.size(); i++) {
        const Ped one = robbers.people()[i];
        const bool dead = ENTITY::IS_ENTITY_DEAD(one);
        say("  robber %d: %s, %.0f m off, fighting %d, frames with a shot %d, sees the driver %d, health %d, killed by %08X", static_cast<int>(i), dead ? "dead" : robbers.hasTruck(one) ? "AT THE WHEEL OF THE TRUCK" : robbers.isAtWheel(one) ? "at the wheel" : robbers.isInCar(one) ? "in the car" : "on foot",
            apart(placeOf(one), placeOf(me())), PED::IS_PED_IN_COMBAT(one, me()), shots[i], ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(one, me(), TRUE, TRUE), ENTITY::GET_ENTITY_HEALTH(one), dead ? static_cast<unsigned>(PED::GET_PED_CAUSE_OF_DEATH(one)) : 0u);
    }
}

void tellRoads(const char* when) {
    std::string row;
    for (const int flags : {0, 1, 8, 9, 12}) {
        Vector3 road{};
        float heading = 0;
        const bool found = PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(placeOf(me()), reinterpret_cast<Any>(&road), reinterpret_cast<Any>(&heading), flags, 3.0f, FALSE) != 0;
        char one[32];
        std::snprintf(one, sizeof(one), " %d:%d/%.0f m", flags, found, found ? apart(road, placeOf(me())) : 0.0f);
        row += one;
    }
    say("%s, road by flags:%s", when, row.c_str());
}

void driveOn(const Rig& rig, saltgrass::Trail& trail, int milliseconds) {
    for (const auto until = GetTickCount64() + static_cast<uint64_t>(milliseconds); GetTickCount64() < until;) {
        const Vector3 at = placeOf(rig.truck);
        trail.pass({at.x, at.y, at.z}), quietly(50);
    }
}

void tellCompany(const char* when, Onlookers& onlookers, double now) {
    onlookers.look(me(), now);
    say("%s, %02d:%02d: on foot nearby %d, lonely %d, police see %d", when, CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), onlookers.onFoot(), onlookers.isLonely(), onlookers.policeSee());
}

// A place on a road some way from the yard, where a truck can go straight on.
bool roadAway(const saltgrass::Pad& pad, Vector3& road, float& heading) {
    constexpr float kLeast = 150;
    for (const float reach : {300.0f, 450.0f, 220.0f})
        for (float turn = 0; turn < 6.28f; turn += 0.785f) {
            const Vector3 around = {pad.bay.at.x + reach * std::cos(turn), pad.bay.at.y + reach * std::sin(turn), pad.height};
            const Vector3 yard = {pad.bay.at.x, pad.bay.at.y, pad.height};
            if (roadNear(around, road, heading) && apart(road, yard) > kLeast) return true;
        }
    return false;
}

// The driver is out of the truck, dead or alive, and they take it.
const char* watchTheft(Robbers& robbers, const Rig& rig, bool isAlive) {
    constexpr float kGone = 150;
    for (int i = 0; i < 60; i++) {
        tellRobbers(isAlive ? "left to them" : "dead", robbers, rig), watchRobbers(robbers, rig, isAlive);
        if (robbers.haveTruck() && apart(placeOf(rig.truck), placeOf(me())) > kGone) return "the robbers drove off with the truck";
    }
    return "the robbers did not get away with the truck";
}

// Somebody 9 m away is told to take the wheel of the truck. Tells whether they walk there and climb in, or are simply put into the seat.
void tryGettingIn(const Rig& rig, int flags, int patience, bool isManned) {
    constexpr int kWheel = -1;
    if (isManned) PED::SET_PED_INTO_VEHICLE(me(), rig.truck, kWheel);
    else ENTITY::SET_ENTITY_COORDS(me(), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(rig.truck, {-5, 5, 0}), FALSE, FALSE, FALSE, TRUE, 0);
    Ped one;
    const Vector3 from = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(rig.truck, {-9, -2, 0});
    if (!spawnPed(names::name64("a_m_x_aa_criminalrural_casual_mixed_mid_00"), from, 0, &one)) return say("nobody came to get in");
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(one, TRUE);
    quietly(700);
    TASK::TASK_ENTER_VEHICLE(one, rig.truck, patience, kWheel, 2, flags);
    const auto began = GetTickCount64();
    const auto since = [&] { return static_cast<int>(GetTickCount64() - began); };
    Vector3 last = placeOf(one), lastMine = placeOf(me());
    float jump = 0, myJump = 0, closest = 99;
    int seated = -1, out = -1, status = -1;
    while (since() < 11000 && (seated < 0 || since() < seated + 1500)) {
        CAM::VI_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(isManned ? 1.2f : 0.0f, -0.1f);
        const Vector3 now = placeOf(one), mine = placeOf(me());
        jump = std::max(jump, apart(last, now)), myJump = std::max(myJump, apart(lastMine, mine)), last = now, lastMine = mine;
        if (seated < 0) closest = std::min(closest, apart(now, placeOf(rig.truck))), status = TASK::GET_SCRIPT_TASK_STATUS(one, joaat("SCRIPT_TASK_ENTER_VEHICLE"), TRUE);
        if (seated < 0 && VEHICLE::GET_PED_IN_VEHICLE_SEAT(rig.truck, kWheel) == one) seated = since();
        if (isManned && out < 0 && !PED::IS_PED_IN_ANY_VEHICLE(me(), FALSE, FALSE, FALSE)) out = since();
        quietly(1);
    }
    say("flags %d, patience %d, %s: at the wheel after %d ms, driver out after %d ms, longest step %.1f m, the driver's %.1f m, came to %.1f m, task status %d", flags, patience, isManned ? "manned" : "empty", seated, out, jump, myJump, closest, status);
    TASK::TASK_VEHICLE_DRIVE_WANDER(one, rig.truck, 5, 786603, FALSE), quietly(100);
    say("  wandering: status %d", TASK::GET_SCRIPT_TASK_STATUS(one, joaat("SCRIPT_TASK_VEHICLE_DRIVE_WANDER"), TRUE));
    remove(one);
    TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE);
    quietly(500);
}

const char* gettingIn(const Rig& rig) {
    for (const bool isManned : {false, true})
        for (const auto [flags, patience] : {std::pair{8, 20000}, {1, 20000}, {9, 20000}, {0, 20000}, {1, -1}, {8, -1}}) tryGettingIn(rig, flags, patience, isManned);
    return "the ways to get in were tried";
}

// Robbers on an empty road at night. The driver stops for them, and gets out or is KILLED.
const char* risk(bool isKilled, bool isAboutGettingIn = false) {
    Rig rig;
    const saltgrass::Pad& pad = saltgrass::kSites[2].pad;
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    if (!arrive({pad.bay.at.x, pad.bay.at.y, pad.height})) return "the yard did not load";
    CLOCK::SET_CLOCK_TIME(23, 30, 0, FALSE);
    Vector3 road{};
    float heading = 0;
    bool found = false;
    for (int i = 0; i < 20 && !found; i++) quietly(1000), found = roadAway(pad, road, heading);
    tellRoads("at the yard");
    if (!found) return "no road away from the yard";
    say("road at %.1f %.1f %.1f, heading %.2f", road.x, road.y, road.z, heading);
    if (!arrive({road.x, road.y, road.z})) return "the road did not load";
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    if (const char* problem = makeRigAt(road, heading, rig)) return problem;
    ENTITY::SET_ENTITY_INVINCIBLE(me(), TRUE);
    if (isAboutGettingIn) return CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE), gettingIn(rig);
    Onlookers onlookers;
    tellCompany("on the road", onlookers, 0);

    TASK::TASK_VEHICLE_DRIVE_WANDER(me(), rig.truck, 12.0f, 786603, FALSE);
    saltgrass::Trail trail;
    Robbers robbers;
    for (int i = 0; i < 60 && !trail.back(110); i++) driveOn(rig, trail, 1000), i % 5 ? void() : (rig.tell("on the way"), tellCompany("on the way", onlookers, i + 1));
    const bool came = robbers.come(trail, rig.truck);
    Shield shield;
    shield.hold(true, me());
    tellRoads("on the way"), say("robbers came: %d", came);
    if (robbers.people().size() == 2) {
        const Ped a = robbers.people()[0], b = robbers.people()[1];
        say("groups %08X %08X, driver's %08X; to each other %u, to the driver %u", static_cast<unsigned>(PED::GET_PED_RELATIONSHIP_GROUP_HASH(a)), static_cast<unsigned>(PED::GET_PED_RELATIONSHIP_GROUP_HASH(b)),
            static_cast<unsigned>(PED::GET_PED_RELATIONSHIP_GROUP_HASH(me())), static_cast<unsigned>(PED::GET_RELATIONSHIP_BETWEEN_PEDS(a, b)), static_cast<unsigned>(PED::GET_RELATIONSHIP_BETWEEN_PEDS(a, me())));
    }
    ENTITY::SET_ENTITY_INVINCIBLE(me(), FALSE);  // what they do to the driver is counted, and healed in the same frame
    for (int i = 0; came && i < 40; i++) tellRobbers("driving", robbers, rig), watchRobbers(robbers, rig);
    if (!came) return "no robbers came";
    const auto isInTruck = [&] { return PED::IS_PED_IN_VEHICLE(me(), rig.truck, FALSE, FALSE, FALSE) != FALSE; };
    for (int i = 0; i < (isKilled ? 6 : 25) && isInTruck(); i++) TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, 1, 1500), tellRobbers("standing", robbers, rig), watchRobbers(robbers, rig);
    say("the driver is still in the truck: %d", isInTruck());
    if (isKilled) ENTITY::SET_ENTITY_HEALTH(me(), 0, Entity{}, FALSE, FALSE);
    else if (isInTruck()) TASK::TASK_LEAVE_ANY_VEHICLE(me(), 0, 0);
    const char* result = watchTheft(robbers, rig, !isKilled);
    robbers.leave(), shield.hold(false, me());
    return result;
}

std::string wanted() {
    char path[MAX_PATH];
    const DWORD length = GetModuleFileNameA(g_module, path, MAX_PATH);
    std::string file(path, length), word;
    file.replace(file.rfind('.'), std::string::npos, ".txt");
    std::ifstream(file) >> word;
    return word;
}

void scriptMain() {
    const std::string test = wanted();
    const char* reason = "the game was not playable within 10 minutes";
    if (waitUntilPlayable()) {
        _UNNAMED::VI_SET_IDLE_CAMERA_DISABLED(TRUE);  // it would look away from what the film is to show
        say("ready: %s", test.c_str());
        WAIT(5000);  // the film starts
        reason = test == "phone" || test == "stock" ? watchPhone() : test == "tow" ? tow() : test == "survey" ? survey() : test == "yards" ? yards() : test == "work" ? standAtYard() : test == "goods" ? goods() : test == "access" ? access() : test == "getin" ? risk(false, true) : test == "risk" || test == "killed" ? risk(test == "killed") : test == "haul" ? haul() : test == "night" ? night() : test == "arrest" ? arrest() : test == "patrols" ? patrols() : "Probe.txt names no test";
    }
    say("the probe is over: %s", reason);
    for (;;) WAIT(60000);
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_module = module, scriptRegister(module, scriptMain);
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
