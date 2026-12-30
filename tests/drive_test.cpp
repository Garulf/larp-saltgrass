#include "rules/condition.h"
#include "rules/fuel.h"
#include "rules/rest.h"

#include "check.h"

using namespace saltgrass;

// Slows down from FAST at so many m/s2, in frames of 60 a second.
static void slow(Condition& c, double fast, double rate) {
    constexpr double kFrame = 1.0 / 60;
    for (double speed = fast; speed > 0; speed -= rate * kFrame) c.ride(static_cast<float>(speed), kFrame);
}

TEST("gentle braking costs the cargo nothing") {
    Condition c(3);
    slow(c, 30, kHardBraking - 0.1);
    CHECK(c.percent() == 100);
}

TEST("a speed that jitters from frame to frame costs nothing") {
    Condition c(3);
    for (int i = 0; i < 6000; i++) c.ride(15.0f + (i % 2 ? 0.2f : 0.0f), 1.0 / 60);
    CHECK(c.percent() == 100);
}

TEST("hard braking costs more the more fragile the cargo is, but one stop is no disaster") {
    Condition tough(0), fragile(3);
    slow(tough, 20, 9), slow(fragile, 20, 9);
    CHECK(tough.percent() < 100 && tough.percent() >= 95);
    CHECK(fragile.percent() < tough.percent() && fragile.percent() >= 75);
}

TEST("damage to the trailer counts once, and a repair gives nothing back") {
    Condition c(1);
    c.trailerDamage(0.2f);
    const int after = c.percent();
    c.trailerDamage(0.2f), c.trailerDamage(0.0f), c.trailerDamage(0.2f);
    CHECK(after < 100);
    CHECK(c.percent() == after);
}

TEST("condition never goes below nothing") {
    Condition c(3);
    c.trailerDamage(1), c.trailerDamage(1);
    for (int i = 0; i < 20; i++) slow(c, 40, 30);
    CHECK(c.percent() == 0);
}

TEST("a heavier load and a higher speed burn more fuel") {
    CHECK(litresBurned(1000, 20, 20) > litresBurned(1000, 0, 20));
    CHECK(litresBurned(1000, 20, 35) > litresBurned(1000, 20, 20));
    CHECK(litresBurned(0, 20, 20) == 0);
    CHECK(litresBurned(-5, 20, 20) == 0);
}

TEST("the driver tires with the game's clock") {
    Rest rest;
    const auto drive = [&](int hours) { for (int i = 0; i < hours * 60; i++) rest.advance(1); };
    drive(8);
    CHECK(rest.state() == Rest::State::Fresh);
    drive(1);
    CHECK(rest.state() == Rest::State::Tired);
    drive(2);
    CHECK(rest.state() == Rest::State::WornOut);
}

TEST("a jump of the clock is sleep, and a clock that goes back changes nothing") {
    Rest rest;
    for (int i = 0; i < 600; i++) rest.advance(1);
    rest.advance(-300);
    CHECK(rest.state() == Rest::State::Tired);
    rest.advance(480);
    CHECK(rest.state() == Rest::State::Fresh);
}
