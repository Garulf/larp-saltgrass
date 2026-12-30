#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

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

// The game shows an arrest as a black screen with the wanted level gone after it, and tells of it in no other way.
class Capture {
public:
    void screenIsBlack(int wanted) { isDark_ = isDark_ || wanted > 0; }
    // Call once the screen is back. Tells it one time.
    bool isTaken(int wanted) { return std::exchange(isDark_, false) && wanted == 0; }

private:
    bool isDark_ = false;
};

}  // namespace saltgrass
