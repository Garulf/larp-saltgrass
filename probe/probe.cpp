// For tests only. Probe.txt beside it says which test: "tow" hooks a semi-trailer to a truck, drives and reverses it, and
// "phone" says which tile of the phone has the focus. Both log what the game says.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

namespace {

HMODULE g_module = nullptr;
constexpr uint64_t kHauler = 0xA2D98D0BFF75BABBull, kSemiTrailer = 0xFE29572E616C25ADull;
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

const char* makeRig(Rig& rig) {
    Vector3 road;
    float heading = 0;
    if (!findRoad(road, heading)) return "no road was found";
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

const char* watchPhone() {
    uint32_t apps[32];
    const int count = phoneHomeApps(apps, 32);
    say("the game's own tiles: %d", count);
    uint32_t before = 0;
    for (int i = 0; i < 4 * 60 * 10; i++) {
        const uint32_t now = phoneFocusedApp();
        if (now != before) say("focus on tile %08X", now);
        before = now;
        WAIT(100);
    }
    return "the time for the phone is up";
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
        reason = test == "phone" ? watchPhone() : test == "tow" ? tow() : "Probe.txt names no test";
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
