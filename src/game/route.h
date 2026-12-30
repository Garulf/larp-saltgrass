// The guiding line a mission draws on the map. It has a slot of its own, so the player's waypoint stays theirs.
#pragma once
#include "image.h"
#include "sdk/inc/natives.h"

class Route {
public:
    static constexpr int kSlot = 3;

    void begin(Vector3 to) {
        if (!known()) return;
        const float* cost = reinterpret_cast<const float*>(planner() + 0x50);
        alignas(16) Point point;
        point.at = to;
        Request request;
        request.slot = static_cast<uint8_t>(slot);
        request.cost[0] = cost[1], request.cost[1] = cost[0], request.cost[2] = cost[2];
        request.target = &point.type;
        Request* reference = &request;
        GRAPHICS::VI_SET_GPS_ROUTE_ENABLED(slot, TRUE);
        _UNNAMED::VI_START_GPS_ROUTE(reinterpret_cast<Any>(&reference));
        drawn_ = true;
    }

    void end() {
        if (!drawn_ || !known()) return;
        drawn_ = false;
        image::call<void (*)(void*, int)>(kEnd, planner(), slot);
    }

    int slot = kSlot;

private:
    // A script object starts with its type, whose id is at 0x10. This one is a place or a thing; without a thing, the place counts.
    struct Type {
        uint64_t unused[2], id;
    };
    struct Point {
        uint64_t fill = 0;
        const Type* type = &kType;
        Vector3 at{};
        uint64_t thing[2] = {};
    };
    struct Request {
        uint64_t type = 0;
        uint8_t slot = 0, fill[3] = {}, flags[2] = {1, 1}, more[2] = {};
        float cost[3] = {};
        uint32_t style = 0x2799c363;
        uint32_t mode = 0xffffffff, last = 0;
        const void* options = nullptr;
        const void* target = nullptr;
    };
    static_assert(offsetof(Point, at) == 16 && offsetof(Point, thing) == 32);
    static_assert(offsetof(Request, flags) == 0xc && offsetof(Request, cost) == 0x10 && offsetof(Request, style) == 0x1c);
    static_assert(offsetof(Request, options) == 0x28 && offsetof(Request, target) == 0x30);

    static constexpr Type kType{{0, 0}, 0x97ead593b2ef6f44};
    static constexpr image::Place kPlanner{0x9370d0, {0x48, 0x8B, 0x05, 0xB1, 0x0D, 0x29, 0x07, 0xC3}};
    static constexpr image::Place kStart{0x3c17180, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79}};
    static constexpr image::Place kEnd{0x2a78f50, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC}};

    static uint8_t* planner() { return image::call<uint8_t* (*)()>(kPlanner); }
    static bool known() {
        static const bool all = image::holds(kPlanner) && image::holds(kStart) && image::holds(kEnd);
        return all && planner();
    }

    bool drawn_ = false;
};
