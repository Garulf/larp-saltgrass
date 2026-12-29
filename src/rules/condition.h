#pragma once
#include <algorithm>
#include <cmath>

namespace saltgrass {

inline constexpr float kHardBraking = 4;  // m/s2

class Condition {
public:
    explicit Condition(int fragility) : harm_(1 + 0.75 * fragility) {}

    void brake(float slowing, double seconds) { lose(std::max(0.0f, slowing - kHardBraking) * seconds); }

    // The share of the trailer that is broken now, 0 to 1.
    void trailerDamage(float share) {
        if (share <= worst_) return;
        lose((share - worst_) * 40);
        worst_ = share;
    }

    int percent() const { return static_cast<int>(std::lround(left_)); }

private:
    void lose(double points) { left_ = std::max(0.0, left_ - points * harm_); }

    double harm_, left_ = 100;
    float worst_ = 0;
};

}  // namespace saltgrass
