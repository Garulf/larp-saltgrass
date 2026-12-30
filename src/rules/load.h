// What lies on a trailer. The game has whole loads ready, with straps, for the bodies its semi-trailer comes with.
#pragma once
#include <cstdint>
#include <iterator>
#include <optional>

#include "contract.h"

namespace saltgrass {

// Rays from above along the trailer: how many there were, how many met it, and how high the highest hit was above the ground.
struct Scan {
    int rays = 0, met = 0;
    float highest = 0;
};

enum class Built { Frame, Deck, Box };

// A frame is made of beams with nothing between them, and a box is as high as a truck.
constexpr Built builtAs(const Scan& scan) {
    constexpr float kHighestDeck = 2.2f, kSolid = 0.85f;
    if (scan.highest > kHighestDeck) return Built::Box;
    return static_cast<float>(scan.met) >= kSolid * static_cast<float>(scan.rays) ? Built::Deck : Built::Frame;
}

constexpr bool carries(Built built, Body body) { return (built == Built::Deck) == (body == Body::Flatbed); }

// A box is shut, so nothing needs to lie in it.
constexpr std::optional<uint32_t> loadOf(const Contract& contract, Built built) {
    constexpr uint32_t kContainers[] = {0x24C9D66D, 0x3D628E57, 0xB7DE7B59, 0x1302B19C};
    const Cargo& cargo = kCargo[contract.cargo];
    if (built == Built::Box || !carries(built, cargo.body)) return std::nullopt;
    if (cargo.load) return cargo.load;
    return kContainers[static_cast<size_t>(contract.payCents) % std::size(kContainers)];
}

}  // namespace saltgrass
