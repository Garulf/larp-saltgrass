// The way the truck came. Whoever follows it starts there, for that is a road for certain.
#pragma once
#include <cmath>
#include <deque>
#include <numbers>
#include <optional>

namespace saltgrass {

class Trail {
public:
    struct Spot {
        float x = 0, y = 0, z = 0;
    };
    struct Step {
        Spot at;
        float heading = 0;  // degrees, towards the truck
    };

    // Call in each frame with the truck's place.
    void pass(const Spot& now) {
        constexpr float kApart = 10, kTeleport = 60;
        constexpr size_t kMost = 30;
        if (!spots_.empty()) {
            const float step = apart(spots_.back(), now);
            if (step > kTeleport) spots_.clear();
            else if (step < kApart) return;
        }
        spots_.push_back(now);
        if (spots_.size() > kMost) spots_.pop_front();
    }

    // The first spot at least so many METRES back along the way.
    std::optional<Step> back(float metres) const {
        float way = 0;
        for (size_t i = spots_.size(); i-- > 1;) {
            way += apart(spots_[i - 1], spots_[i]);
            if (way >= metres) return Step{spots_[i - 1], headingFrom(spots_[i - 1], spots_[i])};
        }
        return std::nullopt;
    }

private:
    static float apart(const Spot& a, const Spot& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    static float headingFrom(const Spot& a, const Spot& b) {
        const float degrees = std::atan2(a.x - b.x, b.y - a.y) * 180 / std::numbers::pi_v<float>;
        return degrees < 0 ? degrees + 360 : degrees;
    }

    std::deque<Spot> spots_;
};

}  // namespace saltgrass
