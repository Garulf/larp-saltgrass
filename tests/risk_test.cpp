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
    CHECK(!holdUp.isOver(now, 2, 400));
    CHECK(!holdUp.isOver(now += 8, 2, 400));
    CHECK(!holdUp.isOver(now += 1, 2, 100));
    CHECK(!holdUp.isOver(now += 8, 2, 400));
    CHECK(holdUp.isOver(now += 11, 2, 400));
}

TEST("robbers who are near never tire, and dead ones are no danger") {
    HoldUp holdUp;
    for (double now = 0; now < 600; now += 1) CHECK(!holdUp.isOver(now, 1, 5));
    CHECK(holdUp.isOver(600, 0, 1e6f));
}

TEST("the passenger shoots at the truck while it rolls, everybody else at the driver") {
    CHECK(attackOf({true, false, 20}, true, true, true) == Attack::Truck);
    CHECK(attackOf({true, false, 20}, false, true, true) == Attack::Driver);
    CHECK(attackOf({true, true, 20}, true, true, true) == Attack::Driver);
    CHECK(attackOf({false, false, 20}, true, true, false) == Attack::Driver);
}

TEST("a robber left behind takes the car again, while it drives") {
    CHECK(attackOf({false, false, 60}, true, true, false) == Attack::FromTheCar);
    CHECK(attackOf({false, false, 60}, true, false, false) == Attack::Driver);
    CHECK(attackOf({true, false, 60}, true, true, false) == Attack::FromTheCar);
    CHECK(attackOf({true, true, 200}, true, true, true) == Attack::Driver);
}

TEST("from behind the trailer's wheels are shot at, from beside the truck's") {
    CHECK(wheelsInSight(3, -20, true).ofTrailer);
    CHECK(!wheelsInSight(3, -20, false).ofTrailer);
    CHECK(!wheelsInSight(-3, -2, true).ofTrailer);
    CHECK(wheelsInSight(-3, -2, true).across < 0 && wheelsInSight(3, -2, true).across > 0);
}

TEST("a shot bursts a tyre more often from close by, and never from far off") {
    CHECK(burstChance(3) == burstChance(10));
    CHECK(burstChance(10) > burstChance(25) && burstChance(25) > 0);
    CHECK(burstChance(60) == 0);
}

TEST("tyres burst on the side that is shot at, from the rear to the front") {
    CHECK((tyresOn(wheelsInSight(-3, -2, true)) == std::array{4, 2, 0}));
    CHECK((tyresOn(wheelsInSight(3, -2, true)) == std::array{5, 3, 1}));
}
