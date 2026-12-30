// What lies on a trailer. The game has whole loads ready, with straps, for the bodies its semi-trailer comes with.
#pragma once
#include <cstdint>
#include <iterator>
#include <optional>

#include "contract.h"

namespace saltgrass {

// Rays from above along the trailer: how many there were, how many met it, and how many of those higher than any deck is.
struct Scan {
    int rays = 0, met = 0, high = 0;

    void miss() { rays++; }
    void meet(float aboveGround) {
        constexpr float kHighestDeck = 2.2f;
        rays++, met++, high += aboveGround > kHighestDeck;
    }
};

enum class Built { Frame, Deck, Box };

// A frame is made of beams with nothing between them, and a box is high all along. A deck can have a high board at its front.
constexpr Built builtAs(const Scan& scan) {
    constexpr float kSolid = 0.85f;
    if (scan.high * 2 > scan.rays) return Built::Box;
    return static_cast<float>(scan.met) >= kSolid * static_cast<float>(scan.rays) ? Built::Deck : Built::Frame;
}

constexpr bool carries(Built built, Body body) { return (built == Built::Deck) == (body == Body::Flatbed); }

// The game's sets of props to put on, and how far from the middle of the trailer forward they are left whole.
struct Filling {
    uint32_t front = 0, behind = 0;  // the second one only behind the middle
    float cut = -100;                // metres
    bool frontLast = false;          // only what is put on last keeps its straps
    bool operator==(const Filling&) const = default;
};

// The rows of every load that can be cut are about two metres apart.
constexpr float cutFor(int quarters) { return quarters >= 4 ? -100.0f : quarters == 3 ? -2.8f : 0.0f; }

// A box is shut, so nothing needs to lie in it.
constexpr std::optional<Filling> loadOf(const Contract& contract, Built built) {
    constexpr uint32_t kContainers[] = {0x24C9D66D, 0x3D628E57, 0xB7DE7B59, 0x1302B19C};
    const Cargo& cargo = kCargo[contract.cargo];
    if (built == Built::Box || !carries(built, cargo.body)) return std::nullopt;
    if (!cargo.load) return Filling{kContainers[static_cast<size_t>(contract.payCents) % std::size(kContainers)]};
    if (contract.behind >= 0) return Filling{cargo.load, kCargo[contract.behind].load, 0, cargo.rolls && !kCargo[contract.behind].rolls};
    return Filling{cargo.load, 0, cutFor(contract.quarters)};
}

}  // namespace saltgrass
