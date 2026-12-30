#pragma once
#include <algorithm>
#include <cmath>

namespace saltgrass {

// How sure the police are that a load is illegal.
class Heat {
public:
    struct Sight {
        bool police = false;  // someone in a police car can see the rig
        float speed = 0, trailerDamage = 0;
    };

    void watch(double seconds, const Sight& sight) {
        constexpr double kSureAfter = 30, kForgetAfter = 90;
        constexpr float kFast = 27, kBattered = 0.1f;  // m/s, about 60 mph
        const double interest = (sight.speed > kFast ? 2.5 : 1) * (sight.trailerDamage > kBattered ? 1.5 : 1);
        level_ = std::clamp(level_ + (sight.police ? seconds * interest / kSureAfter : -seconds / kForgetAfter), 0.0, 1.0);
        isBlown_ = isBlown_ || level_ >= 1;
    }

    bool isBlown() const { return isBlown_; }
    int percent() const { return static_cast<int>(std::lround(level_ * 100)); }

private:
    double level_ = 0;
    bool isBlown_ = false;
};

}  // namespace saltgrass
