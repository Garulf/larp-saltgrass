// Hold-ups on the road: when they happen, and how they end.
#pragma once
#include <optional>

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

// Robbers are after the driver's life and the truck. They stop when they can't any more, or when they have lost sight of the driver for a while.
class HoldUp {
public:
    bool isOver(double now, int robbers, float away) {
        constexpr float kLost = 300;
        constexpr double kGiveUpAfter = 10;
        if (away <= kLost) farSince_.reset();
        else if (!farSince_) farSince_ = now;
        return robbers == 0 || (farSince_ && now - *farSince_ >= kGiveUpAfter);
    }

private:
    std::optional<double> farSince_;
};

}  // namespace saltgrass
