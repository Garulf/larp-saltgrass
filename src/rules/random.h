#pragma once
#include <cstdint>

namespace saltgrass {

// SplitMix64. The same seed gives the same board on every machine, which std:: distributions do not promise.
class Random {
public:
    explicit Random(uint64_t seed) : state_(seed) {}

    uint64_t next() {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    bool chance(double part) { return static_cast<double>(next() >> 11) * 0x1p-53 < part; }
    size_t below(size_t count) { return count ? static_cast<size_t>(next() % count) : 0; }

private:
    uint64_t state_;
};

}  // namespace saltgrass
