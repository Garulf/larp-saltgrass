#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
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
    int quarters = 4;  // of a full load
    int behind = -1;   // a second cargo on the back half of the deck
    bool operator==(const Contract&) const = default;
};

inline constexpr float kRoadsPerLine = 1.4f;  // roads are longer than the straight line
inline constexpr float kShortestHaul = 2100, kLongHaul = 9000;
inline constexpr size_t kBoardSize = 4;  // as many as the phone has rows
inline constexpr size_t kNearYards = 3;  // hauls start at one of the yards closest to the driver,
inline constexpr float kInYard = 60;     // or here, when the driver is in a yard

inline const Cargo& cargoOf(const Contract& contract) { return kCargo[contract.cargo]; }

inline const Cargo* behindOf(const Contract& contract) { return contract.behind < 0 ? nullptr : &kCargo[contract.behind]; }

inline float tonnesOf(const Contract& contract) {
    const Cargo* behind = behindOf(contract);
    return behind ? (cargoOf(contract).tonnes + behind->tonnes) / 2 : cargoOf(contract).tonnes * static_cast<float>(contract.quarters) / 4;
}

// The more delicate of the two decides.
inline int fragilityOf(const Contract& contract) {
    const Cargo* behind = behindOf(contract);
    return std::max(cargoOf(contract).fragility, behind ? behind->fragility : 0);
}

inline std::string freightOf(const Contract& contract) {
    const Cargo* behind = behindOf(contract);
    if (!behind) return cargoOf(contract).name;
    std::string both = std::string(cargoOf(contract).brief) + " and " + behind->brief;
    both[0] = static_cast<char>(both[0] & ~0x20);
    return both;
}

inline bool isLong(const Contract& contract) { return contract.metres >= kLongHaul; }

inline int basePay(float metres, const Cargo& cargo) {
    constexpr float kCallOutCents = 15000, kCentsPerMetre = 6.5f, kPerFragility = 0.2f, kForLong = 1.25f, kForIllegal = 1.9f;
    const float way = (kCallOutCents + metres * kCentsPerMetre) * (metres >= kLongHaul ? kForLong : 1);
    return static_cast<int>(std::lround(way * (1 + kPerFragility * static_cast<float>(cargo.fragility)) * (cargo.illegal ? kForIllegal : 1)));
}

// Hooking up takes a while.
inline double allowedSeconds(float metres) {
    constexpr double kMetresPerSecond = 11, kHookUp = 180;  // with the traffic lights of a city
    return kHookUp + metres / kMetresPerSecond;
}

// Takes one of the contracts that are WANTED out of POSSIBLE and puts it on the board.
template <typename Wanted>
void post(std::vector<Contract>& board, std::vector<Contract>& possible, Random& random, Wanted wanted) {
    const auto rest = std::stable_partition(possible.begin(), possible.end(), wanted);
    const auto count = static_cast<size_t>(rest - possible.begin());
    if (count == 0) return;
    const auto pick = possible.begin() + static_cast<std::ptrdiff_t>(random.below(count));
    board.push_back(*pick);
    possible.erase(pick);
}

struct Wishes {
    float longest = INFINITY;  // metres
    bool illegal = true, night = false;
};

// The nearest pickup comes first.
inline std::vector<Contract> offers(const std::vector<Yard>& yards, Point driver, int reputation, Random& random, const Wishes& wishes = {}) {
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
            if (metres < kShortestHaul || metres > wishes.longest) continue;
            for (int cargo = 0; cargo < static_cast<int>(std::size(kCargo)); cargo++)
                if (kCargo[cargo].rank <= rankOf(reputation))
                    possible.push_back({cargo, from, to, metres, basePay(metres, kCargo[cargo]), allowedSeconds(metres)});
        }

    std::vector<Contract> board;
    constexpr double kIllegalByDay = 1.0 / 3;
    const auto isHonest = [](const Contract& c) { return !cargoOf(c).illegal; };
    if (wishes.illegal && (wishes.night || random.chance(kIllegalByDay))) post(board, possible, random, std::not_fn(isHonest));
    possible.erase(std::remove_if(possible.begin(), possible.end(), std::not_fn(isHonest)), possible.end());
    post(board, possible, random, isLong);
    while (board.size() < kBoardSize && !possible.empty()) post(board, possible, random, isHonest);
    std::stable_sort(board.begin(), board.end(), [&](const Contract& a, const Contract& b) { return distance(yard(a.from).at, driver) < distance(yard(b.from).at, driver); });
    return board;
}

}  // namespace saltgrass
