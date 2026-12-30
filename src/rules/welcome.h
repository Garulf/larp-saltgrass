// Whether a yard lets the driver in: with a job there, until some time after it, and never once they turned violent.
#pragma once
#include "contract.h"

namespace saltgrass {

inline constexpr float kYardReach = 110;

class Welcome {
public:
    // Call in each frame. CONTRACT is null without a haul.
    void follow(double now, const Contract* contract, bool isViolent) {
        constexpr double kTimeToLeave = 180;
        if (contract) {
            if (!onJob_) isBarred_ = false;
            from_ = contract->from, to_ = contract->to, until_ = now + kTimeToLeave;
        }
        onJob_ = contract != nullptr;
        if (isViolent) isBarred_ = true;
    }

    bool at(int yard, double now) const { return !isBarred_ && now < until_ && (yard == from_ || yard == to_); }

private:
    int from_ = -1, to_ = -1;
    double until_ = -1;
    bool onJob_ = false, isBarred_ = false;
};

}  // namespace saltgrass
