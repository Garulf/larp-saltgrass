// Hold-ups on the road: when they happen, and how they end.
#pragma once
#include <optional>

#include "pay.h"
#include "random.h"

namespace saltgrass {

struct Road {
    float metres = 0, left = 0;  // hauled so far, and still to go as the crow flies
    bool night = false, lonely = false, illegal = false;
};

constexpr bool isNight(int hour) { return hour >= 21 || hour < 5; }

// Whether robbers strike within the last STEP metres.
inline bool strikes(const Road& road, float step, Random& random) {
    constexpr float kQuietStart = 800, kQuietEnd = 1500;
    if (road.metres < kQuietStart || road.left < kQuietEnd) return false;
    const double metresPerHoldUp = road.night && road.lonely ? 10000 : road.night || road.lonely ? 80000 : 0;
    if (metresPerHoldUp == 0) return false;
    return random.chance(step / metresPerHoldUp * (road.illegal ? 1.5 : 1));
}

class HoldUp {
public:
    struct Scene {
        int robbers = 0;  // still able to rob
        float toTruck = 0, toTrailer = 0;  // metres, from the nearest of them
        float speed = 0;
    };

    // How it ended, once it has.
    std::optional<Ambush> follow(double now, const Scene& scene) {
        constexpr float kLost = 300, kAtTrailer = 15, kStanding = 1.5f;
        constexpr double kGiveUpAfter = 10, kUnloadFor = 12;
        if (scene.robbers == 0) return Ambush::HeldOff;
        if (lasted(farSince_, scene.toTruck > kLost, now) >= kGiveUpAfter) return Ambush::HeldOff;
        if (lasted(robbedSince_, scene.toTrailer < kAtTrailer && scene.speed < kStanding, now) >= kUnloadFor) return Ambush::Robbed;
        return std::nullopt;
    }

private:
    static double lasted(std::optional<double>& since, bool holds, double now) {
        if (!holds) return since.reset(), 0;
        if (!since) since = now;
        return now - *since;
    }

    std::optional<double> farSince_, robbedSince_;
};

}  // namespace saltgrass
