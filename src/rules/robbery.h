// Hold-ups on the road: when they happen, and how they end.
#pragma once
#include <algorithm>
#include <optional>
#include <span>

#include "random.h"

namespace saltgrass {

struct Road {
    float metres = 0, left = 0;  // hauled so far, and still to go as the crow flies
    bool night = false, lonely = false, illegal = false;
};

constexpr bool isNight(int hour) { return hour >= 21 || hour < 5; }

// Whether robbers strike within the last STEP metres.
inline bool strikes(const Road& road, float step, Random& random) {
    constexpr float kQuietStart = 800, kQuietEnd = 1500;
    if (road.metres < kQuietStart || road.left < kQuietEnd) return false;
    const double metresPerHoldUp = road.night && road.lonely ? 10000 : road.night || road.lonely ? 80000 : 0;
    if (metresPerHoldUp == 0) return false;
    return random.chance(step / metresPerHoldUp * (road.illegal ? 1.5 : 1));
}

enum class Attack { Driver, Truck, FromTheCar };

struct Robber {
    bool inCar = false, atWheel = false;
    float away = 0;  // from the driver
};

// What a robber does next: from the car the passenger shoots the rolling truck, on foot everybody goes for the driver.
// Whoever is left behind takes the car again, and its wheel when nobody alive is there.
constexpr Attack attackOf(const Robber& robber, bool truckRolls, bool carDrives, bool wheelIsManned) {
    constexpr float kLeftBehind = 35;
    if (!carDrives) return Attack::Driver;
    if (robber.inCar && !robber.atWheel) return !wheelIsManned ? Attack::FromTheCar : truckRolls ? Attack::Truck : Attack::Driver;
    return !robber.inCar && robber.away > kLeftBehind ? Attack::FromTheCar : Attack::Driver;
}

struct Wheels {
    bool ofTrailer = false;
    float across = 0, along = 0;  // from the middle of the truck or the trailer
};

// The rear wheels that a robber can see, ACROSS and ALONG the truck from its middle. From behind, the trailer covers those of the truck.
constexpr Wheels wheelsInSight(float across, float along, bool hasTrailer) {
    constexpr float kBeside = -6, kHalfWidth = 1.1f, kTruckAxle = -2.4f, kTrailerAxle = -4.8f;
    const bool ofTrailer = hasTrailer && along < kBeside;
    return {ofTrailer, across < 0 ? -kHalfWidth : kHalfWidth, ofTrailer ? kTrailerAxle : kTruckAxle};
}

// The chance that a shot at a tyre AWAY metres off bursts it.
constexpr float burstChance(float away) {
    constexpr float kClose = 10, kTooFar = 50, kBest = 0.2f;
    return kBest * std::clamp((kTooFar - away) / (kTooFar - kClose), 0.0f, 1.0f);
}

// The game's number of the tyre at WHEELS that bursts next, from the rear to the front.
template <typename IsBurst>
std::optional<int> nextTyre(const Wheels& wheels, IsBurst isBurst) {
    constexpr int kOfTruck[] = {4, 2, 0}, kOfTrailer[] = {2, 4};  // on the left; the one on the right comes after it
    for (const int left : wheels.ofTrailer ? std::span<const int>(kOfTrailer) : std::span<const int>(kOfTruck))
        if (const int tyre = left + (wheels.across < 0 ? 0 : 1); !isBurst(tyre)) return tyre;
    return std::nullopt;
}

// Robbers are after the driver's life and the truck. They stop when they can't any more, or when they have lost sight of the driver for a while.
class HoldUp {
public:
    bool isOver(double now, int robbers, float away) {
        constexpr float kLost = 300;
        constexpr double kGiveUpAfter = 10;
        if (away <= kLost) farSince_.reset();
        else if (!farSince_) farSince_ = now;
        return robbers == 0 || (farSince_ && now - *farSince_ >= kGiveUpAfter);
    }

private:
    std::optional<double> farSince_;
};

// Witnesses blame the driver for the shots of the robbers, and report them a while later. This tells who deserves protection from that.
class Victim {
public:
    void heldUp(double now, bool fights, bool isIllegal) {
        constexpr double kReportsTake = 30;
        fought_ = fought_ || fights;
        until_ = fought_ || isIllegal ? 0 : now + kReportsTake;
    }
    bool isOne(double now) const { return now < until_; }

private:
    bool fought_ = false;
    double until_ = 0;
};

}  // namespace saltgrass
