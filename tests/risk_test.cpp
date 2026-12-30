#include "rules/heat.h"
#include "rules/robbery.h"

#include "check.h"

using namespace saltgrass;

namespace {

double secondsUntilBlown(Heat::Sight sight) {
    Heat heat;
    double seconds = 0;
    for (; !heat.isBlown() && seconds < 600; seconds += 0.1) heat.watch(0.1, sight);
    return seconds;
}

// How many of a thousand drives of 10 km are held up.
int holdUps(Road road) {
    int count = 0;
    for (uint64_t seed = 0; seed < 1000; seed++) {
        Random random(seed);
        bool struck = false;
        for (road.metres = 0; road.metres < 10000 && !struck; road.metres += 2) struck = strikes(road, 2, random);
        count += struck;
    }
    return count;
}

Road road(bool night, bool lonely, bool illegal = false) { return {0, 20000, night, lonely, illegal}; }

}  // namespace

TEST("a passing police car notices nothing, a long look does") {
    const double calm = secondsUntilBlown({true, 15, 0});
    CHECK(calm > 15 && calm < 60);
    CHECK(secondsUntilBlown({false, 40, 1}) >= 600);
}

TEST("speeding and a battered trailer draw attention") {
    const double calm = secondsUntilBlown({true, 15, 0});
    CHECK(secondsUntilBlown({true, 35, 0}) < calm);
    CHECK(secondsUntilBlown({true, 15, 0.3f}) < calm);
}

TEST("out of sight, the police forget") {
    Heat heat;
    for (int i = 0; i < 100; i++) heat.watch(0.1, {true, 15, 0});
    const int before = heat.percent();
    CHECK(before > 0);
    for (int i = 0; i < 2000; i++) heat.watch(0.1, {});
    CHECK(heat.percent() == 0);
}

TEST("an empty road at night is where hold-ups happen") {
    const int day = holdUps(road(false, false)), lonely = holdUps(road(false, true)), night = holdUps(road(true, false)), both = holdUps(road(true, true));
    CHECK(day == 0);
    CHECK(lonely > day && night > day);
    CHECK(both > 3 * lonely && both > 3 * night);
    CHECK(both > 400 && both < 800);
    CHECK(holdUps(road(true, true, true)) > both);
}

TEST("nobody strikes near the yards") {
    Random random(1);
    for (int i = 0; i < 100000; i++) {
        CHECK(!strikes({500, 20000, true, true, true}, 2, random));
        CHECK(!strikes({9000, 1000, true, true, true}, 2, random));
    }
}

TEST("night is from nine to five") {
    CHECK(isNight(21) && isNight(0) && isNight(4) && !isNight(5) && !isNight(12) && !isNight(20));
}

TEST("robbers who are left behind for a while give up") {
    HoldUp holdUp;
    double now = 0;
    CHECK(holdUp.judge(now, 2, 400, false) == Outcome::Undecided);
    CHECK(holdUp.judge(now += 8, 2, 400, false) == Outcome::Undecided);
    CHECK(holdUp.judge(now += 1, 2, 100, false) == Outcome::Undecided);
    CHECK(holdUp.judge(now += 8, 2, 400, false) == Outcome::Undecided);
    CHECK(holdUp.judge(now += 11, 2, 400, false) == Outcome::HeldOff);
}

TEST("robbers who are near never tire, and dead ones are no danger") {
    HoldUp holdUp;
    for (double now = 0; now < 600; now += 1) CHECK(holdUp.judge(now, 1, 5, now > 300) == Outcome::Undecided);
    CHECK(holdUp.judge(600, 0, 1e6f, false) == Outcome::HeldOff);
}

TEST("a truck is stolen once it has been far away for a while, and a chase keeps it open") {
    HoldUp holdUp;
    CHECK(holdUp.judge(0, 1, 290, true) == Outcome::Undecided);
    CHECK(holdUp.judge(1, 1, 310, true) == Outcome::Undecided);
    CHECK(holdUp.judge(5, 1, 250, true) == Outcome::Undecided);
    CHECK(holdUp.judge(6, 1, 310, true) == Outcome::Undecided);
    CHECK(holdUp.judge(17, 1, 400, true) == Outcome::Stolen);
}

namespace {
constexpr Robber kPassenger{.inCar = true, .away = 20}, kChauffeur{.inCar = true, .atWheel = true, .away = 20}, kOnFoot{.away = 20};
constexpr Prey kRolling{.rolls = true}, kStanding{}, kLeft{.isManned = false}, kFoughtFor{.isManned = false, .resists = true};
constexpr Prey kTaken{.isManned = false, .isTaken = true};

Robber thief(Robber one) { return one.isThief = true, one; }
}  // namespace

TEST("they shoot at the driver they see, and else the passenger at the tyres of the rolling trailer") {
    Robber seeing = kPassenger;
    seeing.seesDriver = true;
    CHECK(attackOf(seeing, kRolling, true, true) == Attack::Driver);
    CHECK(attackOf(kPassenger, kRolling, true, true) == Attack::Tyres);
    CHECK(attackOf(kPassenger, {.rolls = true, .hasTrailer = false}, true, true) == Attack::Driver);
    CHECK(attackOf(kPassenger, kStanding, true, true) == Attack::Driver);
    CHECK(attackOf(kChauffeur, kRolling, true, true) == Attack::Driver);
    CHECK(attackOf(kOnFoot, kRolling, true, false) == Attack::Driver);
}

TEST("a robber left behind takes the car again, while it drives") {
    const Robber behind{.away = 60};
    CHECK(attackOf(behind, kRolling, true, false) == Attack::FromTheCar);
    CHECK(attackOf(behind, kRolling, false, false) == Attack::Driver);
    CHECK(attackOf(kPassenger, kRolling, true, false) == Attack::FromTheCar);
    CHECK(attackOf(kChauffeur, kRolling, true, true) == Attack::Driver);
}

TEST("a standing truck can be taken: from anywhere when it is empty, from close by when somebody has to be dragged out") {
    CHECK(canBeTaken(kStanding, 10) && !canBeTaken(kStanding, 60));
    CHECK(canBeTaken(kLeft, 10) && canBeTaken(kLeft, 200));
    CHECK(!canBeTaken(kRolling, 10) && !canBeTaken({.rolls = true, .isManned = false}, 10));
    CHECK(!canBeTaken({.drives = false, .isManned = false}, 10));
    CHECK(!canBeTaken(kTaken, 10));
}

TEST("the thief goes for the cab, from the car or on foot, whether the driver fights or not") {
    for (const Robber& one : {kPassenger, kChauffeur, kOnFoot})
        for (const Prey& truck : {kStanding, kLeft, kFoughtFor}) CHECK(attackOf(thief(one), truck, true, true) == Attack::TakeTruck);
}

TEST("nobody waits beside a truck that no longer drives") {
    CHECK(attackOf(kOnFoot, {.drives = false, .isManned = false}, true, true) == Attack::Driver);
}

TEST("whoever has the truck drives off with it, whatever else happens") {
    Robber driver = thief(kOnFoot);
    driver.hasTruck = true;
    for (Prey truck : {kTaken, kRolling, kFoughtFor}) CHECK(attackOf(driver, truck, true, true) == Attack::DriveOff);
}

TEST("the other one leaves a driver alone who gives the truck up, and goes along once they have it") {
    CHECK(attackOf(kOnFoot, kLeft, true, false) == Attack::FromTheCar);
    CHECK(attackOf(kChauffeur, kLeft, true, true) == Attack::Wait);
    CHECK(attackOf(kChauffeur, kTaken, true, true) == Attack::DriveOff);
    CHECK(attackOf(kPassenger, kTaken, true, true) == Attack::Wait);
    CHECK(attackOf(kOnFoot, kLeft, false, false) == Attack::Wait);
}

TEST("the other one goes for a driver who fights for the truck") {
    CHECK(attackOf(kOnFoot, kFoughtFor, true, false) == Attack::Driver);
    CHECK(attackOf(kChauffeur, {.isManned = false, .isTaken = true, .resists = true}, true, true) == Attack::Driver);
}

TEST("a shot bursts a tyre more often from close by, and never from far off") {
    CHECK(burstChance(3) == burstChance(10));
    CHECK(burstChance(10) > burstChance(25) && burstChance(25) > 0);
    CHECK(burstChance(60) == 0);
}

TEST("the trailer has two tyres to burst on each side") {
    CHECK(wheelsInSight(-3).across < 0 && wheelsInSight(3).across > 0);
    CHECK(nextTyre(wheelsInSight(-3), [](int) { return false; }) == 2);
    CHECK(nextTyre(wheelsInSight(3), [](int) { return false; }) == 3);
    CHECK(nextTyre(wheelsInSight(3), [](int tyre) { return tyre == 3; }) == 5);
    CHECK(!nextTyre(wheelsInSight(3), [](int tyre) { return tyre == 3 || tyre == 5; }));
}

TEST("whoever is held up is a victim until a while after it, unless they fight back or haul something illegal") {
    Victim victim;
    CHECK(!victim.isOne(0));
    victim.heldUp(10, false, false);
    CHECK(victim.isOne(10) && victim.isOne(35) && !victim.isOne(45));
    victim.heldUp(50, true, false);
    CHECK(!victim.isOne(50) && victim.hasFought());
    victim.heldUp(51, false, false);
    CHECK(!victim.isOne(51));
    Victim smuggler;
    smuggler.heldUp(10, false, true);
    CHECK(!smuggler.isOne(10));
}

TEST("a black screen that ends the wanted level is an arrest, told once") {
    Capture capture;
    capture.screenIsBlack(0);
    CHECK(!capture.isTaken(0));
    capture.screenIsBlack(2), capture.screenIsBlack(0);
    CHECK(capture.isTaken(0));
    CHECK(!capture.isTaken(0));
    capture.screenIsBlack(2);
    CHECK(!capture.isTaken(2));
}
