#pragma once
#include <algorithm>

namespace saltgrass {

inline float litresBurned(float metres, float tonnes, float speed) {
    constexpr float kEmptyPerMetre = 0.0025f, kPerTonne = 0.00008f, kEasySpeed = 22, kPerFasterMetre = 0.04f;
    const float wind = 1 + std::max(0.0f, speed - kEasySpeed) * kPerFasterMetre;
    return std::max(0.0f, metres) * (kEmptyPerMetre + tonnes * kPerTonne) * wind;
}

}  // namespace saltgrass
