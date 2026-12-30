#pragma once
#include <algorithm>
#include <cmath>

namespace saltgrass {

inline constexpr float kHardBraking = 5;  // m/s2

class Condition {
public:
    explicit Condition(int fragility) : harm_(0.4 + 0.6 * fragility) {}

    // The speed after SECONDS more. It is judged over a third of a second: from one frame to the next it only jitters.
    void ride(float speed, double seconds) {
        constexpr double kWindow = 1.0 / 3;
        if (watched_ == 0) before_ = speed;
        watched_ += seconds;
        if (watched_ < kWindow) return;
        const double slowing = (before_ - speed) / watched_;
        lose(std::max(0.0, slowing - kHardBraking) * watched_);
        before_ = speed, watched_ = kNothing;
    }
    void stopWatching() { watched_ = 0; }

    // The share of the trailer that is broken now, 0 to 1.
    void trailerDamage(float share) {
        if (share <= worst_) return;
        lose((share - worst_) * 40);
        worst_ = share;
    }

    int percent() const { return static_cast<int>(std::lround(left_)); }

private:
    void lose(double points) { left_ = std::max(0.0, left_ - points * harm_); }

    static constexpr double kNothing = 1e-9;  // watched so far, with a speed to compare to

    double harm_, left_ = 100, watched_ = 0;
    float before_ = 0;
    float worst_ = 0;
};

}  // namespace saltgrass
