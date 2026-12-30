#pragma once
#include <cstdint>

namespace saltgrass {

enum class Body { Container, Flatbed };

struct Cargo {
    const char* name;
    Body body;
    int fragility;  // 0 shrugs off a knock, 3 minds every one
    float tonnes;
    int rank;  // the driver's rank that opens it
    uint32_t load = 0;  // the game's own set of props for a flatbed; 0 comes in a container
    bool illegal = false;
    const char* brief = nullptr;  // its name in a mix; without one the load comes whole or not at all
    bool rolls = false;  // so nobody would drive it without straps
};

inline constexpr Cargo kCargo[] = {
    {"Bagged ice", Body::Container, 0, 12, 0},
    {"Roof tiles", Body::Flatbed, 1, 20, 0, 0x37124911, false, "tiles"},
    {"Patio furniture", Body::Container, 1, 8, 0},
    {"Cable reels", Body::Flatbed, 0, 16, 0, 0x62729C75, false, "reels", true},
    {"Citrus crates", Body::Container, 2, 16, 1},
    {"Tiles and cement", Body::Flatbed, 1, 22, 0, 0x2B8FB20C},
    {"Pool pumps", Body::Container, 1, 14, 1},
    {"Pipes and lime", Body::Flatbed, 0, 24, 1, 0x6DF97B61, false, "pipes", true},
    {"Storm shutters", Body::Flatbed, 2, 15, 1, 0x7D42D569, false, "shutters"},
    {"Aquarium glass", Body::Container, 3, 11, 2},
    {"Stage lighting", Body::Container, 3, 9, 2},
    {"Boat engines", Body::Flatbed, 2, 18, 3, 0xEDCD3328, false, "engines"},
    {"Hospital scanners", Body::Container, 3, 7, 3},
    {"Untaxed cigarettes", Body::Container, 0, 10, 0, 0, true},
    {"Moonshine", Body::Container, 2, 14, 0, 0, true},
    {"Stolen tires", Body::Flatbed, 0, 12, 1, 0xC7576875, true},
    {"Unmarked crates", Body::Flatbed, 1, 16, 2, 0xEFBB3A5C, true},
};

inline constexpr int kReputationPerRank = 100;
inline constexpr int kHighestRank = 3;

constexpr int rankOf(int reputation) {
    const int rank = reputation / kReputationPerRank;
    return rank < 0 ? 0 : rank > kHighestRank ? kHighestRank : rank;
}

}  // namespace saltgrass
