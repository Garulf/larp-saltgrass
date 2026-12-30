// The sound of a phone that buzzes in a pocket, as a WAV file.
#pragma once
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>

namespace saltgrass {

// A small motor shakes the case, twice, and needs a moment to start and to stop.
inline std::string buzz() {
    constexpr int kRate = 22050;
    constexpr double kPulse = 0.28, kPause = 0.16, kEdge = 0.03, kMotor = 165, kLoudness = 0.5;
    std::string sound;
    const auto put = [&](uint32_t value, int bytes) {
        for (int i = 0; i < bytes; i++) sound.push_back(static_cast<char>(value >> (8 * i) & 0xff));
    };
    const auto samples = static_cast<uint32_t>((2 * kPulse + kPause) * kRate);
    sound += "RIFF", put(36 + samples * 2, 4), sound += "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(kRate, 4), put(kRate * 2, 4), put(2, 2), put(16, 2);
    sound += "data", put(samples * 2, 4);
    for (uint32_t i = 0; i < samples; i++) {
        const double time = static_cast<double>(i) / kRate, inPulse = time < kPulse ? time : time - kPulse - kPause;
        const double edge = inPulse < 0 || inPulse > kPulse ? 0 : std::fmin(1, std::fmin(inPulse, kPulse - inPulse) / kEdge);
        double shake = 0;
        for (const int overtone : {1, 2, 3, 5}) shake += std::sin(2 * std::numbers::pi * kMotor * overtone * time) / (overtone * 1.9);
        put(static_cast<uint16_t>(static_cast<int16_t>(std::lround(shake * edge * kLoudness * 32767))), 2);
    }
    return sound;
}

}  // namespace saltgrass
