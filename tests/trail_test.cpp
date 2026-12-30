#include "rules/trail.h"

#include "check.h"

using namespace saltgrass;

TEST("the trail knows where the truck was, and which way it went") {
    Trail trail;
    for (float x = 0; x <= 500; x += 0.4f) trail.pass({x, 0, x / 100});
    const std::optional<Trail::Step> step = trail.back(110);
    CHECK(step && step->at.x < 391 && step->at.x > 370 && step->at.y == 0);
    CHECK(step && step->at.z > 3.6f && step->at.z < 4);
    CHECK(step && std::fabs(step->heading - 270) < 0.1f);
}

TEST("a road that bends is measured along its way") {
    Trail trail;
    for (float x = 0; x <= 60; x += 1) trail.pass({x, 0, 0});
    for (float y = 1; y <= 60; y += 1) trail.pass({60, y, 0});
    const std::optional<Trail::Step> step = trail.back(80);
    CHECK(step && step->at.y == 0 && step->at.x < 41 && step->at.x > 20);
}

TEST("a short way has nothing far enough behind") {
    Trail trail;
    CHECK(!trail.back(10));
    for (float x = 0; x <= 50; x += 1) trail.pass({x, 0, 0});
    CHECK(!trail.back(110));
}

TEST("a teleport begins a new trail") {
    Trail trail;
    for (float x = 0; x <= 300; x += 1) trail.pass({x, 0, 0});
    trail.pass({5000, 0, 0});
    CHECK(!trail.back(20));
}

TEST("standing still wears no path") {
    Trail trail;
    for (float x = 0; x <= 200; x += 1) trail.pass({x, 0, 0});
    for (int i = 0; i < 10000; i++) trail.pass({200, 0, 0});
    CHECK(trail.back(110).has_value());
}
