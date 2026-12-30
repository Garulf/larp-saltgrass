// For tests only. Probe.txt beside it says which test: "tow" hooks a semi-trailer to a truck, drives and reverses it,
// "survey" looks for loading bays at places where the map has freight, "haul" plays one haul, and "phone" or "stock" says which tile of the phone has the
// focus. All log what the game says.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"
#include "game/model.h"
#include "game/onlookers.h"
#include "game/robbers.h"
#include "candidates.h"
#include "places.h"
#include "gates.h"
#include "name64.h"
#include "rules/pad.h"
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
    const Vector3 back = {0, -12.0f, 0};
    if (!setDown("the trailer", kSemiTrailer, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(rig.truck, back), ENTITY::GET_ENTITY_HEADING(rig.truck), rig.trailer))
        return "the trailer did not stand on its wheels";
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    quietly(1500);
    rig.tell("before hooking");
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 1.0f);
    quietly(3000);
    rig.tell("after hooking");
    if (!rig.hooked()) return "the trailer did not hook";
    const bool both = stands("the hooked truck", rig.truck) & stands("the hooked trailer", rig.trailer);
    return both ? nullptr : "the rig fell over when it was hooked";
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
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 1.0f);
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

// The last line of the job's own log that has WORDS in it.
std::string heard(const char* words) {
    std::ifstream in(beside("Saltgrass.log"));
    std::string line, last;
    while (std::getline(in, line))
        if (line.find(words) != std::string::npos) last = line;
    return last;
}

bool waitToHear(const char* words, int seconds) {
    for (int i = 0; i < seconds * 2; i++) {
        if (!heard(words).empty()) return say("heard: %s", heard(words).c_str()), true;
        quietly(500);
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

// The game's own driver takes the rig to GOAL. Ends when the trailer is CLOSE to it, or when the time is up.
void driveFor(const Rig& rig, const Vector3& goal, float speed, int seconds, float close) {
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), rig.truck, goal, speed, 0, static_cast<Hash>(ENTITY::GET_ENTITY_MODEL(rig.truck)), 786603, 10.0f, 30.0f);
    for (int i = 0; i < seconds && apart(placeOf(rig.trailer), goal) > close; i++) {
        if (i % 5 == 0) rig.tell("driving");
        quietly(1000);
    }
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, 1, 3000);
    quietly(3500);
}

// The way between the yards is long and the game's driver crashes on it, so the rig is set down on the last stretch of road.
bool carryNear(const Rig& rig, const saltgrass::Pad& pad) {
    constexpr float kBefore = 110, kGap = 12;
    const saltgrass::Point ahead = saltgrass::pads::along(pad.bay.at, pad.bay.heading, kBefore, 0);
    _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
    ENTITY::FREEZE_ENTITY_POSITION(rig.trailer, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    if (!arrive({ahead.x, ahead.y, pad.height})) return say("the road did not load"), false;
    Vector3 road;
    float heading = 0;
    if (!roadNear({ahead.x, ahead.y, pad.height}, road, heading)) return say("there is no road"), false;
    say("the road is %.0f m from the bay, %.1f %.1f %.1f", apart(road, {pad.bay.at.x, pad.bay.at.y, pad.height}), road.x, road.y, road.z);
    const auto put = [&](Vehicle one, Vector3 at) {
        at.z += 1;
        ENTITY::SET_ENTITY_COORDS(one, at, FALSE, FALSE, FALSE, TRUE, 0);
        ENTITY::SET_ENTITY_HEADING(one, heading);
        ENTITY::FREEZE_ENTITY_POSITION(one, FALSE);
        quietly(2000);
    };
    put(rig.trailer, behind(road, heading, kGap)), put(rig.truck, road);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 1.0f);
    quietly(3000);
    rig.tell("set down near the yard");
    return rig.hooked() && stands("the truck", rig.truck) && stands("the trailer", rig.trailer);
}

// One haul as a player has it. haul.sh presses the keys when the lines that start with "step" ask for it.
const char* haul() {
    const saltgrass::Site& home = saltgrass::kSites[0];
    const saltgrass::Point beside = saltgrass::pads::along(home.pad.bay.at, home.pad.bay.heading, 14, 6);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    const bool loaded = arrive({beside.x, beside.y, home.pad.height});
    ENTITY::SET_ENTITY_COORDS(me(), {beside.x, beside.y, home.pad.height + 0.5f}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    if (!loaded) return "the yard did not load";
    say("step ask");
    if (!waitToHear("is waiting at", 40)) return "no load was taken";
    quietly(6000);
    Rig rig{nearest(kHauler, 60), nearest(kSemiTrailer, 60)};
    if (!rig.truck.valid() || !rig.trailer.valid()) return say("truck %d, trailer %d", rig.truck.valid(), rig.trailer.valid()), "the company brought no truck or no trailer";
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    VEHICLE::SET_VEHICLE_ENGINE_ON(rig.truck, TRUE, TRUE, FALSE);
    quietly(2000);
    rig.tell("in the cab");
    say("step back up");
    for (int i = 0; i < 80 && !rig.hooked(); i++) quietly(500), i % 4 ? void() : rig.tell("backing up");
    if (!rig.hooked()) return "backing up did not hook the trailer";
    rig.tell("hooked by the player");
    quietly(2000);
    const Vector3 before = placeOf(rig.truck);
    say("step reverse");
    rig.watch("the player reverses", 7);
    say("reversed %.1f m with the trailer", apart(before, placeOf(rig.truck)));

    const std::string job = heard("is waiting at");
    const saltgrass::Site* to = nullptr;
    for (const saltgrass::Site& site : saltgrass::kSites)
        if (job.find(std::string("going to ") + site.name) != std::string::npos) to = &site;
    if (!to) return "the log names no yard to go to";
    const Vector3 goal = {to->pad.bay.at.x, to->pad.bay.at.y, to->pad.height};
    constexpr float kTown = 11, kYard = 6;
    driveFor(rig, goal, kTown, 45, 45);
    if (!carryNear(rig, to->pad)) return "the rig did not stand on the road near the other yard";
    tellPeople(to->name, 0);
    driveFor(rig, goal, kYard, 60, 30);
    tellPeople(to->name, 60);
    say("%.0f m from the bay", apart(placeOf(rig.trailer), goal));
    if (!waitToHear("They see you at", 5)) return "the job did not see the rig arrive";
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, 1, 3000);
    quietly(4000);
    // The game's driver can't back into a bay, so the trailer is put there.
    _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
    quietly(500);
    ENTITY::SET_ENTITY_COORDS(rig.trailer, {goal.x, goal.y, goal.z + 0.3f}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(rig.trailer, to->pad.bay.heading / kDegrees);
    const bool paid = waitToHear("signed for it", 15);
    nameFonts();
    quietly(9000);
    return paid ? "one haul was played and paid" : "the trailer stood in the bay, but nobody paid";
}

// The heights of a trailer's upper side above its origin, along its middle and its sides: 0 where a ray meets the ground.
int tellDeck(Vehicle trailer, float ground) {
    const float base = placeOf(trailer).z;
    int met = 0;
    for (const float across : {0.0f, 0.5f, 1.0f}) {
        std::string row;
        for (float along = -7; along <= 7; along++) {
            Vector3 top = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(trailer, {across, along, 0}), below = top;
            top.z = ground + 8, below.z = ground - 1;
            VhRayHit hit = {};
            const bool isDeck = raycast(&top, &below, VH_RAY_ALL, me(), 0, &hit) > 0 && hit.pos.z > ground + 0.3f;
            met += isDeck;
            char cell[16];
            std::snprintf(cell, sizeof(cell), " %.2f", isDeck ? hit.pos.z - base : 0.0f);
            row += cell;
        }
        say("deck %.1f across, from -7 to 7:%s", across, row.c_str());
    }
    return met;
}

// Loads as the game itself puts them on its trailers: sets of props with their straps.
struct GameLoad {
    Hash set;
    const char* what;
};
constexpr GameLoad kDeckLoads[] = {
    {0x37124911, "roof tiles"}, {0xEDCD3328, "wooden crates"}, {0x7D42D569, "pallets of boxes"}, {0x8E6F77C2, "plywood"}, {0x6DF97B61, "concrete pipes"},
    {0x62729C75, "cable spools"}, {0xEFBB3A5C, "boxes"}, {0x2B8FB20C, "roof tiles and cement"}, {0x7D62A37F, "pipes and boxes"}, {0xC7576875, "tyres"},
};
constexpr GameLoad kFrameLoads[] = {
    {0x24C9D66D, "container"}, {0x3D628E57, "container Bilgeco"}, {0xB7DE7B59, "container Jetsam"}, {0x1302B19C, "container Navitrak"}, {0x84E5209F, "container 01d"},
};

int setsOn(Vehicle one) { return static_cast<int>(POPULATION::VI_GET_NUM_VEHICLE_PROP_SETS(one)); }

void clearSets(Vehicle one) {
    for (int i = setsOn(one) - 1; i >= 0; i--) {
        const Entity set = PROPSET::_GET_VEHICLE_PROP_SET(one, i);
        if (set.valid()) PROPSET::_DELETE_PROP_SET(set, TRUE, TRUE);
    }
}

void showLoad(Vehicle trailer, const GameLoad& load) {
    clearSets(trailer);
    int waited = 0;
    for (PROPSET::_REQUEST_PROP_SET_2(load.set); waited < 50 && !PROPSET::_HAS_PROP_SET_LOADED_2(load.set); waited++) quietly(100);
    const bool isThere = PROPSET::_HAS_PROP_SET_LOADED_2(load.set) != FALSE;
    PROPSET::_ADD_PROP_SET_FOR_VEHICLE(trailer, load.set);
    lookFromCab(0, 2500);
    say("%s: loaded %d after %d ms, sets on the trailer %d, all there %d", load.what, isThere, waited * 100, setsOn(trailer), _UNNAMED::VI_ARE_VEHICLE_PROP_SETS_LOADED(trailer));
}

bool putSet(Vehicle trailer, Hash set) {
    PROPSET::_REQUEST_PROP_SET_2(set);
    for (int i = 0; i < 50 && !PROPSET::_HAS_PROP_SET_LOADED_2(set); i++) quietly(100);
    PROPSET::_ADD_PROP_SET_FOR_VEHICLE(trailer, set);
    lookFromCab(0, 1500);
    return PROPSET::_HAS_PROP_SET_LOADED_2(set) != FALSE;
}

std::vector<Entity> liveSets(Vehicle trailer) {
    std::vector<Entity> sets;
    for (int i = 0; i < setsOn(trailer); i++)
        if (const Entity set = PROPSET::_GET_VEHICLE_PROP_SET(trailer, i); set.valid()) sets.push_back(set);
    return sets;
}

struct Piece {
    Entity thing;
    Vector3 at;  // on the trailer
};

// The set gives numbers, and another function the things behind them.
std::vector<Piece> piecesOf(Vehicle trailer, Entity set) {
    const int items = ITEMSET::CREATE_ITEMSET(TRUE);
    const int told = PROPSET::_GET_ENTITIES_FROM_PROP_SET(set, items, 0, FALSE, FALSE), size = ITEMSET::GET_ITEMSET_SIZE(items);
    std::vector<Piece> pieces;
    int numbers = 0, swapped = 0;
    for (int i = 0; i < size; i++) {
        int item = ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i, items);
        if (!item) item = ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(items, i), swapped += item != 0;
        numbers += item != 0;
        Entity thing = item ? MISC::_GET_OBJECT_FROM_INDEXED_ITEM(item) : Entity{};
        if (!thing.valid() || !ENTITY::DOES_ENTITY_EXIST(thing)) continue;
        pieces.push_back({thing, ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer, placeOf(thing))});
    }
    ITEMSET::DESTROY_ITEMSET(items);
    say("told %d, in the set %d, numbers %d (%d the other way round), things %d", told, size, numbers, swapped, static_cast<int>(pieces.size()));
    std::string where;
    for (const Piece& piece : pieces) {
        char one[32];
        std::snprintf(one, sizeof(one), " %08X:%.1f", static_cast<unsigned>(model::of(piece.thing) >> 32), piece.at.y);
        where += one;
    }
    for (size_t i = 0; i < where.size(); i += 200) say("pieces%s", where.substr(i, 200).c_str());
    return pieces;
}

int stillThere(const std::vector<Piece>& pieces) {
    return static_cast<int>(std::count_if(pieces.begin(), pieces.end(), [](const Piece& piece) { return ENTITY::DOES_ENTITY_EXIST(piece.thing) != FALSE; }));
}

// Takes away the pieces behind the line, or those before it, and gives the rest.
std::vector<Piece> keepHalf(const char* what, Vehicle trailer, bool front) {
    const std::vector<Entity> sets = liveSets(trailer);
    if (sets.empty()) return say("%s: no set", what), std::vector<Piece>{};
    std::vector<Piece> kept, gone;
    for (const Piece& piece : piecesOf(trailer, sets.back())) ((piece.at.y >= 0) == front ? kept : gone).push_back(piece);
    for (Piece& piece : gone) {
        Entity one = piece.thing;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(one, TRUE, TRUE), ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
    }
    quietly(300);
    say("%s: kept %d, there %d; taken away %d, still there %d", what, static_cast<int>(kept.size()), stillThere(kept), static_cast<int>(gone.size()), stillThere(gone));
    return kept;
}

// Can a load be cut to half, and can what is left stay when a second one comes?
void tryMixing(Vehicle trailer, float ground) {
    constexpr Hash kTiles = 0x37124911, kCrates = 0xEDCD3328, kSpools = 0x62729C75;
    clearSets(trailer), putSet(trailer, kTiles);
    keepHalf("half the tiles", trailer, true);
    lookFromCab(0, 4000), tellDeck(trailer, ground);

    clearSets(trailer), putSet(trailer, kCrates);
    const std::vector<Piece> crates = keepHalf("crates in front", trailer, true);
    const float ahead = ENTITY::GET_ENTITY_HEADING(trailer);
    for (const Piece& piece : crates) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(piece.thing, TRUE, TRUE);
        const float turn = std::remainder(ENTITY::GET_ENTITY_HEADING(piece.thing) - ahead, 6.2831853f);
        ENTITY::DETACH_ENTITY(piece.thing, FALSE, FALSE);
        ENTITY::ATTACH_ENTITY_TO_ENTITY(piece.thing, trailer, 0, piece.at, {0, 0, turn}, FALSE, FALSE, TRUE, FALSE, 2);
    }
    lookFromCab(0, 3000);
    say("crates held by the trailer: %d", stillThere(crates));
    putSet(trailer, kSpools);
    keepHalf("spools behind", trailer, false);
    say("crates with the spools: %d", stillThere(crates));
    lookFromCab(0, 5000), tellDeck(trailer, ground);
    for (const Piece& piece : crates) {
        Entity one = piece.thing;
        if (ENTITY::DOES_ENTITY_EXIST(one)) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
    }
}

// The player hangs beside the bay, looking at its middle: AHEAD of it, to its SIDE and ABOVE the ground.
void watchFrom(const saltgrass::Pad& pad, float ahead, float side, float above) {
    const saltgrass::Point at = saltgrass::pads::along(pad.bay.at, pad.bay.heading, ahead, side);
    ENTITY::SET_ENTITY_COORDS(me(), {at.x, at.y, pad.height + above}, FALSE, FALSE, FALSE, TRUE, 0);
    ENTITY::SET_ENTITY_HEADING(me(), std::atan2(at.x - pad.bay.at.x, pad.bay.at.y - at.y));
}

const char* goods() {
    constexpr Vector3 kFar = {0, 0, 0};
    const saltgrass::Pad& pad = saltgrass::kSites[0].pad;
    const float heading = pad.bay.heading / kDegrees;
    const Vector3 at = {pad.bay.at.x, pad.bay.at.y, pad.height + 1};
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    if (!arrive({at.x, at.y, pad.height})) return "the yard did not load";
    watchFrom(pad, 7, 8, 4);
    Vehicle frame, deck;
    for (int i = 0; i < 12 && !(frame.valid() && deck.valid()); i++) {
        Vehicle one;
        if (!spawnVehicle(kSemiTrailer, at, heading, &one)) return "no trailer came";
        lookFromCab(0, 1500);
        constexpr int kDeck = 30;
        const int beams = tellDeck(one, pad.height);
        say("trailer %d: %d of 45 rays met a deck, sets of its own %d", i, beams, setsOn(one));
        Vehicle& kept = beams > kDeck ? deck : frame;
        if (kept.valid()) { remove(one); continue; }
        kept = one;
        for (const GameLoad& load : beams > kDeck ? std::vector<GameLoad>(std::begin(kDeckLoads), std::end(kDeckLoads)) : std::vector<GameLoad>(std::begin(kFrameLoads), std::end(kFrameLoads))) showLoad(one, load);
        if (beams > kDeck) tryMixing(one, pad.height);
        ENTITY::SET_ENTITY_COORDS(one, kFar, FALSE, FALSE, FALSE, TRUE, 0);
        remove(one);
    }
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    return frame.valid() && deck.valid() ? "both kinds of trailer were loaded" : "only one kind of trailer came";
}

// Who and what is at a yard: people on guard, whether the player is wanted there, and the gates that are shut.
struct Found {
    const char* how;
    Entity thing;
};

Entity byKind(uint64_t key, Vector3 at) { return vh::invoke<Entity>(0xB6C9BC961EBC05DDull, at, 150.0f, key, FALSE, FALSE, FALSE); }

Entity byPin(uint64_t key, Vector3 at) {
    const int pin = vh::invoke<int>(0x75B661AD90CF97DAull, key, at, 0);
    for (int i = 0; i < 10; i++) {
        const Entity one = ENTITY::_GET_PINNED_MAP_ENTITY(pin);
        if (one.valid()) return one;
        quietly(50);
    }
    return {};
}

void tellThing(const char* yard, const char* name, const Found& found, Vector3 bay) {
    if (!found.thing.valid()) return;
    const Vector3 at = placeOf(found.thing);
    const Any id = _UNNAMED::VI_GET_DOOR_ID_FROM_ENTITY(found.thing);
    const bool isDoor = id && CAM::VI_IS_DOOR_ID_VALID(id);
    say("%s: %s %s, model %016llX, %.1f %.1f %.1f, %.0f m, door %d, locked %d, open %.2f", yard, found.how, name, static_cast<unsigned long long>(model::of(found.thing)), at.x, at.y, at.z,
        apart(at, bay), isDoor, isDoor && _UNNAMED::VI_IS_DOOR_LOCKED(id), isDoor ? _UNNAMED::VI_GET_DOOR_OPEN_RATIO(id) : -1.0f);
    if (!isDoor) return;
    CAM::VI_SET_DOOR_SLOT_FLAGS(id, FALSE, 1 | 1 << 24, 0, 0), _UNNAMED::VI_SET_DOOR_OPEN_RATIO(id, 1.0f, FALSE, 2);
    quietly(2500);
    say("%s: %s asked to open: locked %d, open %.2f, wants %.2f", yard, name, _UNNAMED::VI_IS_DOOR_LOCKED(id), _UNNAMED::VI_GET_DOOR_OPEN_RATIO(id), _UNNAMED::VI_GET_DOOR_TARGET_OPEN_RATIO(id));
}

// Map things have no script handle until somebody asks for them. Three ways to ask, and what each gives.
void findGates(const char* yard, Vector3 bay) {
    for (const char* name : saltgrass::kGateNames) {
        const uint64_t key = names::name64(name);
        tellThing(yard, name, {"by kind", byKind(key, bay)}, bay);
        tellThing(yard, name, {"by pin", byPin(key, bay)}, bay);
    }
    constexpr int kRays = 90;
    std::vector<uint64_t> seen;
    for (int i = 0; i < kRays; i++) {
        const float turn = 6.2831853f * static_cast<float>(i) / kRays;
        const Vector3 from = {bay.x, bay.y, bay.z + 1.2f}, to = {bay.x + std::cos(turn) * 100, bay.y + std::sin(turn) * 100, bay.z + 1.2f};
        VhRayHit hit = {};
        if (raycast(&from, &to, VH_RAY_ALL, me(), 0, &hit) <= 0 || !hit.entity.valid()) continue;
        const uint64_t key = model::of(hit.entity);
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
        seen.push_back(key);
        tellThing(yard, "met by a ray", {"by ray", hit.entity}, bay);
    }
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
        tellPeople(site.name, 5), tellStates(site.name), findGates(site.name, bay);
    }
    return "every yard was visited";
}

// The test's scripts find a tile by the number that is logged here.
void followFocus(int seconds) {
    uint32_t before = 0;
    for (int i = 0; i < seconds * 10; i++) {
        const uint32_t now = phoneFocusedApp();
        if (now != before) say("focus on tile %08X", now);
        before = now;
        WAIT(100);
    }
}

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
    followFocus(150);
    return "the time for the phone is up";
}

const char* watchPhone() {
    uint32_t apps[32];
    say("the game's own tiles: %d", phoneHomeApps(apps, 32));
    followFocus(4 * 60);
    return "the time for the phone is up";
}

void tellRobbers(const char* when, const Robbers& robbers, const Rig& rig) {
    const auto scene = robbers.look(rig.truck, rig.trailer);
    Vector3 at = placeOf(me());
    Entity peds[64];
    int fighting = 0, onFoot = 0;
    const int count = std::min(worldGetNear(VH_WORLD_PEDS, &at, 150, peds, 64), 64);
    for (int i = 0; i < count; i++) {
        if (peds[i] == me() || !PED::IS_PED_IN_COMBAT(peds[i], me())) continue;
        fighting++, onFoot += PED::IS_PED_ON_FOOT(peds[i]) != FALSE;
    }
    say("%s: robbers %d, %.0f m from the truck, %.0f m from the trailer, truck %.1f m/s, fighting %d, of them on foot %d, truck body %.2f", when, scene.robbers, scene.toTruck,
        scene.toTrailer, scene.speed, fighting, onFoot, VEHICLE::GET_VEHICLE_BODY_HEALTH(rig.truck));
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

// Robbers on an empty road at night, then the police.
const char* risk() {
    Rig rig;
    const saltgrass::Pad& pad = saltgrass::kSites[2].pad;
    const saltgrass::Point ahead = saltgrass::pads::along(pad.bay.at, pad.bay.heading, 14, 0);
    ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
    if (!arrive({ahead.x + 8, ahead.y + 8, pad.height})) return "the yard did not load";
    ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE);
    tellRoads("by day");
    if (const char* problem = makeRigAt({ahead.x, ahead.y, pad.height}, pad.bay.heading / kDegrees, rig)) return problem;
    CLOCK::SET_CLOCK_TIME(23, 30, 0, FALSE);
    quietly(3000), tellRoads("by night");
    ENTITY::SET_ENTITY_INVINCIBLE(me(), TRUE);
    Onlookers onlookers;
    onlookers.look(me(), 0);
    say("%02d:%02d, on foot nearby: %d, lonely %d, police see %d", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), onlookers.onFoot(), onlookers.isLonely(), onlookers.policeSee());

    TASK::TASK_VEHICLE_DRIVE_WANDER(me(), rig.truck, 12.0f, 786603, FALSE);
    saltgrass::Trail trail;
    Robbers robbers;
    for (int i = 0; i < 45 && !trail.back(110); i++) driveOn(rig, trail, 1000), i % 5 ? void() : rig.tell("on the way");
    const bool came = robbers.come(trail, rig.truck, me());
    tellRoads("on the way"), say("robbers came: %d", came);
    for (int i = 0; came && i < 30; i++) tellRobbers("driving", robbers, rig), quietly(1000);
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, 1, 40000);
    for (int i = 0; came && i < 35; i++) tellRobbers("standing", robbers, rig), quietly(1000);
    robbers.leave();
    for (int i = 0; i < 8; i++) quietly(1000);
    onlookers.look(me(), 1);
    say("they were sent off, on foot nearby: %d", onlookers.onFoot());

    PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2);
    for (int i = 0; i < 50; i++) {
        onlookers.look(me(), 10 + i);
        say("wanted for %d s: level %d, police see %d, in arrest %d", i, PLAYER::GET_PLAYER_WANTED_LEVEL(me()), onlookers.policeSee(), PLAYER::VI_IS_PLAYER_IN_ANY_ARREST_STATE());
        WAIT(1000);
    }
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
    ENTITY::SET_ENTITY_INVINCIBLE(me(), FALSE);
    return "robbers and police were tried";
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
        say("ready: %s", test.c_str());
        WAIT(5000);  // the film starts
        reason = test == "phone" || test == "stock" ? watchPhone() : test == "tow" ? tow() : test == "survey" ? survey() : test == "yards" ? yards() : test == "work" ? standAtYard() : test == "goods" ? goods() : test == "access" ? access() : test == "risk" ? risk() : test == "haul" ? haul() : "Probe.txt names no test";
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
