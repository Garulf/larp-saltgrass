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

// The roads load some time after the player. Where there are none, a street corner of the city will do.
bool findRoad(Vector3& road, float& heading) {
    if (waitForRoad(road, heading, 30)) return true;
    for (const Vector3 corner : {Vector3{1645.0f, 182.3f, 2.0f}, Vector3{-1276.0f, -970.5f, 2.3f}}) {
        say("no road here, going to %.0f %.0f", corner.x, corner.y);
        ENTITY::FREEZE_ENTITY_POSITION(me(), TRUE);
        ENTITY::SET_ENTITY_COORDS(me(), corner, FALSE, FALSE, FALSE, TRUE, 0);
        const bool found = waitForRoad(road, heading, 30);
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
        for (int i = 0; i < seconds; i++) tell(what), WAIT(1000);
    }
};

bool makeRig(Rig& rig) {
    Vector3 road;
    float heading = 0;
    if (!findRoad(road, heading)) return false;
    if (!spawnVehicle(kHauler, road, heading, &rig.truck)) return say("the truck did not come"), false;
    if (!spawnVehicle(kSemiTrailer, behind(road, heading, 14), heading, &rig.trailer)) return say("the trailer did not come"), false;
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(rig.truck, FALSE, 0, FALSE);
    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(rig.trailer, FALSE, 0, FALSE);
    PED::SET_PED_INTO_VEHICLE(me(), rig.truck, -1);
    WAIT(1500);
    rig.tell("before hooking");
    VEHICLE::ATTACH_VEHICLE_TO_TRAILER(rig.truck, rig.trailer, 1.0f);
    WAIT(2000);
    rig.tell("after hooking");
    return true;
}

// The film shows which body each one has.
void showBodies(const Rig& rig) {
    const Vector3 at = placeOf(rig.truck);
    const float heading = ENTITY::GET_ENTITY_HEADING(rig.truck);
    for (int i = 0; i < 6; i++) {
        Vehicle one;
        if (!spawnVehicle(kSemiTrailer, behind(at, heading, -25), heading, &one)) { say("trailer %d did not come", i); continue; }
        say("trailer %d stands ahead of the truck", i);
        WAIT(2500);
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&one));
        WAIT(500);
    }
}

// Each test gives the reason it ended.
const char* tow() {
    Rig rig;
    if (!makeRig(rig)) return "no rig could be made";
    showBodies(rig);

    tellFuel("at the start", rig.truck);
    _UNNAMED::VI_SET_VEHICLE_FUEL_FRACTION(rig.truck, 0.5f);
    WAIT(500);
    tellFuel("after asking for half", rig.truck);

    const float heading = ENTITY::GET_ENTITY_HEADING(rig.truck);
    Vector3 goal;
    float unused = 0;
    if (!roadNear(behind(placeOf(rig.truck), heading, -1500), goal, unused)) goal = behind(placeOf(rig.truck), heading, -1500);
    say("driving to %.1f %.1f %.1f", goal.x, goal.y, goal.z);
    VEHICLE::SET_VEHICLE_ENGINE_ON(rig.truck, TRUE, TRUE, FALSE);
    TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), rig.truck, goal, 25.0f, 0, static_cast<Hash>(ENTITY::GET_ENTITY_MODEL(rig.truck)), 786603, 10.0f, 30.0f);
    rig.watch("driving", 75);
    tellFuel("after the drive", rig.truck);

    constexpr int kBrake = 1, kReverse = 3;
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, kBrake, 4000);
    rig.watch("braking", 4);
    TASK::TASK_VEHICLE_TEMP_ACTION(me(), rig.truck, kReverse, 10000);
    rig.watch("reversing", 10);

    _UNNAMED::DETACH_VEHICLE_FROM_TRAILER(rig.truck);
    WAIT(1000);
    rig.tell("let go");
    return "every step was done";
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
