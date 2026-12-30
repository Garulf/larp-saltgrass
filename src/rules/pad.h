// Finds where a semi-trailer can stand in a yard, from the heights of the ground and of what is on it as seen from above.
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

#include "contract.h"
#include "parking.h"

namespace saltgrass {

// Heights on a square grid. Its middle is at MIDDLE; a height that isn't known is NaN.
class Ground {
public:
    static constexpr float kStep = 1.5f;
    static constexpr int kSide = 101;

    explicit Ground(Point middle) : middle_(middle), heights_(kSide * kSide, std::numeric_limits<float>::quiet_NaN()) {}

    Point at(int column, int row) const {
        constexpr float kHalf = static_cast<float>(kSide / 2);
        return {middle_.x + (static_cast<float>(column) - kHalf) * kStep, middle_.y + (static_cast<float>(row) - kHalf) * kStep};
    }
    void set(int column, int row, float height) { heights_[index(column, row)] = height; }
    // For what is too thin to be seen from above, such as a fence.
    void block(int column, int row) { set(column, row, std::numeric_limits<float>::quiet_NaN()); }

    // NaN beyond the grid.
    float height(int column, int row) const { return inside(column, row) ? heights_[index(column, row)] : std::numeric_limits<float>::quiet_NaN(); }

    static bool inside(int column, int row) { return column >= 0 && row >= 0 && column < kSide && row < kSide; }
    static size_t index(int column, int row) { return static_cast<size_t>(row * kSide + column); }

private:
    Point middle_;
    std::vector<float> heights_;
};

struct RoadPoint {
    Point at;
    float height = 0;
};

struct Pad {
    Bay bay;
    float height = 0;
    bool againstWall = false;  // something stands behind the trailer, as at a loading dock
    float fromMiddle = 0;
};

struct Offset {
    float ahead = 0, beside = 0;
};
inline Offset offsetFrom(const Bay& bay, Point spot) {
    const float angle = bay.heading * std::numbers::pi_v<float> / 180, dx = spot.x - bay.at.x, dy = spot.y - bay.at.y;
    return {-std::sin(angle) * dx + std::cos(angle) * dy, std::cos(angle) * dx + std::sin(angle) * dy};
}

// Whether something as big as a truck, standing at SPOT, is in the way of a rig that backs into the bay.
inline bool blocks(const Bay& bay, Point spot) {
    constexpr float kBehind = 13, kAhead = 34, kBeside = 7;
    const auto [ahead, beside] = offsetFrom(bay, spot);
    return ahead > -kBehind && ahead < kAhead && std::fabs(beside) < kBeside;
}

// Whether a truck or a trailer that is LENGTH long can be set down at PLACE without landing on a vehicle or a person at SPOT.
inline bool isClearOf(const Bay& place, float length, Point spot) {
    constexpr float kHalfOfOther = 3.5f, kBeside = 3.8f;
    const auto [ahead, beside] = offsetFrom(place, spot);
    return std::fabs(ahead) > length / 2 + kHalfOfOther || std::fabs(beside) > kBeside;
}

struct Moving {
    Point at;
    float heading = 0, speed = 0;  // degrees as in a bay, m/s
};

// The same for something that drives on as it does now, for as long as it takes until others see the truck and brake.
inline bool staysClearOf(const Bay& place, float length, const Moving& other) {
    constexpr float kFor = 3, kStep = 0.25f;
    const float angle = other.heading * std::numbers::pi_v<float> / 180;
    for (float after = 0; after <= kFor; after += kStep) {
        const float way = other.speed * after;
        if (!isClearOf(place, length, {other.at.x - std::sin(angle) * way, other.at.y + std::cos(angle) * way})) return false;
    }
    return true;
}

namespace pads {

inline constexpr float kHalfWidth = 2.5f, kHalfTrailer = 7, kApron = 18;  // the apron is the room to swing in before the bay

inline Point along(Point from, float heading, float ahead, float left) {
    const float angle = heading * std::numbers::pi_v<float> / 180;
    return {from.x - std::sin(angle) * ahead - std::cos(angle) * left, from.y + std::cos(angle) * ahead - std::sin(angle) * left};
}

// Where a truck can drive that reaches one of the ROADS: no step, wall or thing beside the way.
inline std::vector<bool> reachable(const Ground& ground, const std::vector<RoadPoint>& roads) {
    constexpr float kHighestKerb = 0.25f, kNearRoad = 5, kLevelWithRoad = 1;
    constexpr int kSide = Ground::kSide;
    std::vector<bool> level(kSide * kSide), reached(kSide * kSide);
    const auto all = [](int column, int row, int reach, auto&& test) {
        for (int y = row - reach; y <= row + reach; y++)
            for (int x = column - reach; x <= column + reach; x++)
                if (!Ground::inside(x, y) || !test(x, y)) return false;
        return true;
    };
    for (int row = 0; row < kSide; row++)
        for (int column = 0; column < kSide; column++) {
            const float here = ground.height(column, row);
            level[Ground::index(column, row)] = all(column, row, 1, [&](int x, int y) { return std::fabs(ground.height(x, y) - here) <= kHighestKerb; });
        }
    std::vector<std::pair<int, int>> front;
    for (int row = 0; row < kSide; row++)
        for (int column = 0; column < kSide; column++) {
            const size_t i = Ground::index(column, row);
            if (!level[i]) continue;
            const Point here = ground.at(column, row);
            if (std::any_of(roads.begin(), roads.end(), [&](const RoadPoint& road) {
                    return distance(here, road.at) < kNearRoad && std::fabs(ground.height(column, row) - road.height) < kLevelWithRoad;
                })) reached[i] = true, front.push_back({column, row});
        }
    while (!front.empty()) {
        const auto [column, row] = front.back();
        front.pop_back();
        for (const auto& [x, y] : {std::pair{column + 1, row}, {column - 1, row}, {column, row + 1}, {column, row - 1}}) {
            if (!Ground::inside(x, y) || reached[Ground::index(x, y)] || !level[Ground::index(x, y)]) continue;
            reached[Ground::index(x, y)] = true, front.push_back({x, y});
        }
    }
    return reached;
}

struct Cell {
    int column, row;
    bool operator==(const Cell&) const = default;
};

inline Cell cellAt(Point fromMiddle) {
    return {static_cast<int>(std::lround(fromMiddle.x / Ground::kStep)), static_cast<int>(std::lround(fromMiddle.y / Ground::kStep))};
}

// The cells of a bay and its apron, seen from the middle of the trailer.
inline std::vector<Cell> shape(float heading) {
    std::vector<Cell> cells;
    for (float ahead = -kHalfTrailer; ahead <= kHalfTrailer + kApron; ahead += Ground::kStep / 2)
        for (float left = -kHalfWidth; left <= kHalfWidth; left += 1.25f) {
            const Cell cell = cellAt(along({}, heading, ahead, left));
            if (std::find(cells.begin(), cells.end(), cell) == cells.end()) cells.push_back(cell);
        }
    return cells;
}

}  // namespace pads

// The best places first, none on top of another.
inline std::vector<Pad> findPads(const Ground& ground, Point middle, const std::vector<RoadPoint>& roads, size_t most) {
    constexpr float kMostSlope = 0.7f;  // metres, over the whole bay and its apron
    const std::vector<bool> reached = pads::reachable(ground, roads);
    const auto isReached = [&](int column, int row) { return Ground::inside(column, row) && reached[Ground::index(column, row)]; };
    std::vector<Pad> all;
    for (int turn = 0; turn < 24; turn++) {
        const float heading = static_cast<float>(turn) * 15;
        const std::vector<pads::Cell> shape = pads::shape(heading);
        const pads::Cell behind = pads::cellAt(pads::along({}, heading, -pads::kHalfTrailer - 3, 0));
        for (int row = 0; row < Ground::kSide; row += 2)
            for (int column = 0; column < Ground::kSide; column += 2) {
                float lowest = INFINITY, highest = -INFINITY;
                const bool fits = std::all_of(shape.begin(), shape.end(), [&](pads::Cell cell) {
                    if (!isReached(column + cell.column, row + cell.row)) return false;
                    const float height = ground.height(column + cell.column, row + cell.row);
                    lowest = std::min(lowest, height), highest = std::max(highest, height);
                    return highest - lowest <= kMostSlope;
                });
                const Point at = ground.at(column, row);
                if (fits) all.push_back({{at, heading}, ground.height(column, row), !isReached(column + behind.column, row + behind.row), distance(at, middle)});
            }
    }
    std::stable_sort(all.begin(), all.end(), [](const Pad& a, const Pad& b) { return a.againstWall != b.againstWall ? a.againstWall : a.fromMiddle < b.fromMiddle; });
    std::vector<Pad> best;
    for (const Pad& pad : all) {
        constexpr float kApart = 12;
        if (best.size() == most) break;
        if (std::none_of(best.begin(), best.end(), [&](const Pad& other) { return distance(other.bay.at, pad.bay.at) < kApart; })) best.push_back(pad);
    }
    return best;
}

}  // namespace saltgrass
