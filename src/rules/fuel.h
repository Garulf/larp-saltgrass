#pragma once
#include <algorithm>

namespace saltgrass {

// On top of what the game itself burns for an empty truck.
inline float litresBurned(float metres, float tonnes, float speed) {
    constexpr float kPerTonne = 0.0004f, kEasySpeed = 22, kPerFasterMetre = 0.04f;
    const float wind = 1 + std::max(0.0f, speed - kEasySpeed) * kPerFasterMetre;
    return std::max(0.0f, metres) * tonnes * kPerTonne * wind;
}

}  // namespace saltgrass
