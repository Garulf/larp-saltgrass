// Hooks the trailer when the truck has backed up to it and stands. After the driver unhooks it, the truck has to pull away first.
#pragma once
#include <cmath>

namespace saltgrass {

class Coupler {
public:
    struct Rig {
        double seconds = 0;
        bool hooked = false;
        float gap = 0;    // metres between the middles of truck and trailer
        float bend = 0;   // degrees between them
        float speed = 0;  // m/s
    };

    // TRUE in the moment the trailer should be hooked.
    bool shouldHook(const Rig& rig) {
        constexpr float kHookedGap = 7.3f, kPulledAway = 9, kMostBend = 35, kStanding = 0.8f;
        constexpr double kStandFor = 0.7;
        if (rig.hooked) armed_ = false;
        else if (rig.gap > kPulledAway) armed_ = true;
        const bool ready = armed_ && !rig.hooked && rig.gap < kHookedGap && std::fabs(rig.bend) < kMostBend && std::fabs(rig.speed) < kStanding;
        if (!ready) return since_ = kNever, false;
        if (since_ == kNever) since_ = rig.seconds;
        if (rig.seconds - since_ < kStandFor) return false;
        since_ = kNever;
        return true;
    }

private:
    static constexpr double kNever = -1;
    bool armed_ = true;
    double since_ = kNever;
};

}  // namespace saltgrass
