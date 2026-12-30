// Hold-ups on the road: when they happen, and how they end.
#pragma once
#include <algorithm>
#include <optional>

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

enum class Attack { Driver, Tyres, FromTheCar, TakeTruck, DriveOff, Wait };

struct Robber {
    bool inCar = false, atWheel = false, seesDriver = false;
    bool isThief = false, hasTruck = false;  // goes for the cab, or sits in it already
    float away = 0;  // from the driver
};

struct Prey {
    bool rolls = false, drives = true, hasTrailer = true;
    bool isManned = true, isTaken = false;  // the driver sits in it, or a robber does
    bool resists = false;  // the driver has fought back
};

// Whether one of them goes for the cab, the nearest being NEAREST metres from the truck. They drag the driver out of a standing one.
constexpr bool canBeTaken(const Prey& truck, float nearest) {
    constexpr float kAtHand = 35;
    return truck.drives && !truck.isTaken && !truck.rolls && (!truck.isManned || nearest <= kAtHand);
}

// What a robber does next. They want the truck, and the driver out of it, dead or alive. Whoever leaves it to them is left alone.
constexpr Attack attackOf(const Robber& robber, const Prey& truck, bool carDrives, bool wheelIsManned) {
    constexpr float kLeftBehind = 35;
    if (robber.hasTruck) return Attack::DriveOff;
    if (robber.isThief) return Attack::TakeTruck;
    if (robber.inCar && !robber.atWheel && !wheelIsManned && carDrives) return Attack::FromTheCar;
    if (!truck.isManned && !truck.resists && truck.drives) {
        if (!robber.inCar && carDrives) return Attack::FromTheCar;
        return truck.isTaken && robber.atWheel ? Attack::DriveOff : Attack::Wait;
    }
    if (!carDrives) return Attack::Driver;
    if (robber.inCar && !robber.atWheel && truck.rolls && truck.hasTrailer && !robber.seesDriver) return Attack::Tyres;
    return !robber.inCar && robber.away > kLeftBehind ? Attack::FromTheCar : Attack::Driver;
}

struct Wheels {
    float across = 0, along = 0;  // from the middle of the trailer
};

// The trailer's rear wheels on the side of somebody who is ACROSS metres to the right of its middle. Those of the truck are spared: it has to drive.
constexpr Wheels wheelsInSight(float across) {
    constexpr float kHalfWidth = 1.1f, kAxle = -4.8f;
    return {across < 0 ? -kHalfWidth : kHalfWidth, kAxle};
}

// The chance that a shot at a tyre AWAY metres off bursts it.
constexpr float burstChance(float away) {
    constexpr float kClose = 10, kTooFar = 50, kBest = 0.2f;
    return kBest * std::clamp((kTooFar - away) / (kTooFar - kClose), 0.0f, 1.0f);
}

// The game's number of the trailer's tyre at WHEELS that bursts next.
template <typename IsBurst>
std::optional<int> nextTyre(const Wheels& wheels, IsBurst isBurst) {
    for (const int left : {2, 4})  // the one on the right comes after it
        if (const int tyre = left + (wheels.across < 0 ? 0 : 1); !isBurst(tyre)) return tyre;
    return std::nullopt;
}

enum class Outcome { Undecided, HeldOff, Stolen };

// Robbers stop when they can't any more, or when they have been far from the driver for a while: with the truck or without it.
class HoldUp {
public:
    // AWAY is how far the truck is once they have it, and else the nearest of them.
    Outcome judge(double now, int robbers, float away, bool haveTruck) {
        constexpr float kLost = 300;
        constexpr double kGiveUpAfter = 10;
        if (away <= kLost) farSince_.reset();
        else if (!farSince_) farSince_ = now;
        if (robbers == 0) return Outcome::HeldOff;
        if (!farSince_ || now - *farSince_ < kGiveUpAfter) return Outcome::Undecided;
        return haveTruck ? Outcome::Stolen : Outcome::HeldOff;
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
    bool hasFought() const { return fought_; }

private:
    bool fought_ = false;
    double until_ = 0;
};

}  // namespace saltgrass
