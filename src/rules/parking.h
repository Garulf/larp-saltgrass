#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include "contract.h"

namespace saltgrass {

struct Bay {
    Point at;
    float heading = 0;  // degrees, the way a parked trailer points: 0 is +y, counted anticlockwise
};

inline float turnBetween(float a, float b) { return std::fabs(std::remainder(a - b, 360.0f)); }

// 0 to 100, or nothing while the trailer isn't standing in the bay.
inline std::optional<int> judge(const Bay& bay, Point trailer, float heading, float speed) {
    constexpr float kStanding = 0.3f, kAcross = 1.5f, kAlong = 3, kTurn = 15;
    const float angle = bay.heading * std::numbers::pi_v<float> / 180;
    const float dx = trailer.x - bay.at.x, dy = trailer.y - bay.at.y;
    const float along = std::fabs(-std::sin(angle) * dx + std::cos(angle) * dy) / kAlong;
    const float across = std::fabs(std::cos(angle) * dx + std::sin(angle) * dy) / kAcross;
    const float turn = turnBetween(heading, bay.heading) / kTurn;
    if (std::fabs(speed) > kStanding || along > 1 || across > 1 || turn > 1) return std::nullopt;
    return static_cast<int>(std::lround(100 - 40 * across - 20 * along - 40 * turn));
}

}  // namespace saltgrass
