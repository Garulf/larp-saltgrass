// The thing that stands at a gate's place on the map. Map things aren't on any list, but a ray that meets one tells which it is.
#pragma once
#include "game/model.h"
#include "gates.h"
#include "name64.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

namespace gate_finder {

// A gate turns about its place, so its leaf crosses a square around it whether it is open or shut. A barrier's post stands in the middle,
// and its arm is so thin that the rays lie close together at that height. Nothing while it isn't loaded.
inline Entity find(const saltgrass::GateSpot& spot) {
    constexpr struct { float x1, y1, x2, y2; } kLines[] = {{-1, -1, 1, -1}, {1, -1, 1, 1}, {1, 1, -1, 1}, {-1, 1, -1, -1}, {-1, -1, 1, 1}, {-1, 1, 1, -1}};
    const uint64_t key = names::name64(saltgrass::kGateNames[spot.name]);
    for (const float above : {0.5f, 1.0f, 1.5f, 0.2f, 0.7f, 0.76f, 0.82f, 0.88f, 0.94f, 1.06f, 1.12f, 1.18f, 1.24f})
        for (const auto& line : kLines) {
            const Vector3 from = {spot.x + line.x1, spot.y + line.y1, spot.z + above}, to = {spot.x + line.x2, spot.y + line.y2, spot.z + above};
            VhRayHit hit = {};
            if (raycast(&from, &to, VH_RAY_ALL, Entity{}, 0, &hit) > 0 && hit.entity.valid() && model::of(hit.entity) == key) return hit.entity;
        }
    return {};
}

}  // namespace gate_finder
