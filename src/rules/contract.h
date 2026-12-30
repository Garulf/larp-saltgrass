#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "cargo.h"
#include "random.h"

namespace saltgrass {

struct Point {
    float x = 0, y = 0;
};
inline float distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

struct Yard {
    std::string name;
    Point at;
};

struct Contract {
    int cargo = 0, from = 0, to = 0;  // indices of kCargo and of the yards
    float metres = 0;  // by road, more or less
    int payCents = 0;
    double seconds = 0;
    bool operator==(const Contract&) const = default;
};

inline constexpr float kRoadsPerLine = 1.4f;  // roads are longer than the straight line
inline constexpr float kShortestHaul = 2100;
inline constexpr size_t kBoardSize = 6;
inline constexpr size_t kNearYards = 3;  // hauls start at one of the yards closest to the driver,
inline constexpr float kInYard = 60;     // or here, when the driver is in a yard

inline const Cargo& cargoOf(const Contract& contract) { return kCargo[contract.cargo]; }

inline int basePay(float metres, int fragility) {
    constexpr float kCallOutCents = 15000, kCentsPerMetre = 6.5f, kPerFragility = 0.2f;
    return static_cast<int>(std::lround((kCallOutCents + metres * kCentsPerMetre) * (1 + kPerFragility * static_cast<float>(fragility))));
}

// Hooking up takes a while.
inline double allowedSeconds(float metres) {
    constexpr double kMetresPerSecond = 11, kHookUp = 180;  // with the traffic lights of a city
    return kHookUp + metres / kMetresPerSecond;
}

// The nearest pickup comes first. LONGEST is in metres.
inline std::vector<Contract> offers(const std::vector<Yard>& yards, Point driver, int reputation, Random& random, float longest = INFINITY) {
    std::vector<int> nearest(yards.size());
    for (size_t i = 0; i < nearest.size(); i++) nearest[i] = static_cast<int>(i);
    const auto yard = [&](int i) -> const Yard& { return yards[static_cast<size_t>(i)]; };
    std::stable_sort(nearest.begin(), nearest.end(), [&](int a, int b) { return distance(yard(a).at, driver) < distance(yard(b).at, driver); });
    const bool isInYard = !nearest.empty() && distance(yard(nearest.front()).at, driver) < kInYard;
    nearest.resize(std::min(nearest.size(), isInYard ? 1 : kNearYards));

    std::vector<Contract> possible;
    for (const int from : nearest)
        for (int to = 0; to < static_cast<int>(yards.size()); to++) {
            const float metres = distance(yard(from).at, yard(to).at) * kRoadsPerLine;
            if (metres < kShortestHaul || metres > longest) continue;
            for (int cargo = 0; cargo < static_cast<int>(std::size(kCargo)); cargo++)
                if (kCargo[cargo].rank <= rankOf(reputation))
                    possible.push_back({cargo, from, to, metres, basePay(metres, kCargo[cargo].fragility), allowedSeconds(metres)});
        }

    std::vector<Contract> board;
    while (board.size() < kBoardSize && !possible.empty()) {
        const size_t pick = random.below(possible.size());
        board.push_back(possible[pick]);
        possible.erase(possible.begin() + static_cast<std::ptrdiff_t>(pick));
    }
    std::stable_sort(board.begin(), board.end(), [&](const Contract& a, const Contract& b) { return distance(yard(a.from).at, driver) < distance(yard(b.from).at, driver); });
    return board;
}

}  // namespace saltgrass
