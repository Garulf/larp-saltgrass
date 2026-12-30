// The thing that stands at a gate's place on the map. Map things aren't on any list, but a ray that meets one tells which it is.
#pragma once
#include "game/model.h"
#include "gates.h"
#include "name64.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

namespace gate_finder {

// A gate turns about its place, so its leaf crosses a square around it whether it is open or shut. Nothing while it isn't loaded.
inline Entity find(const saltgrass::GateSpot& spot) {
    constexpr float kHalf = 1;
    constexpr struct { float x, y; } kCorners[] = {{-kHalf, -kHalf}, {kHalf, -kHalf}, {kHalf, kHalf}, {-kHalf, kHalf}, {-kHalf, -kHalf}};
    const uint64_t key = names::name64(saltgrass::kGateNames[spot.name]);
    for (const float above : {0.5f, 1.0f, 1.5f})
        for (int i = 0; i < 4; i++) {
            const Vector3 from = {spot.x + kCorners[i].x, spot.y + kCorners[i].y, spot.z + above}, to = {spot.x + kCorners[i + 1].x, spot.y + kCorners[i + 1].y, spot.z + above};
            VhRayHit hit = {};
            if (raycast(&from, &to, VH_RAY_ALL, Entity{}, 0, &hit) > 0 && hit.entity.valid() && model::of(hit.entity) == key) return hit.entity;
        }
    return {};
}

}  // namespace gate_finder
