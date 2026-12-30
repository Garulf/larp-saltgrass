#include "rules/pad.h"

#include "check.h"

using namespace saltgrass;

namespace {

constexpr Point kMiddle{1000, -500};
const std::vector<RoadPoint> kRoad{{{1070, -500}, 3}};  // at the yard's east side

Ground paved(auto&& height) {
    Ground ground(kMiddle);
    for (int row = 0; row < Ground::kSide; row++)
        for (int column = 0; column < Ground::kSide; column++) {
            const Point p = ground.at(column, row);
            ground.set(column, row, height(p.x - kMiddle.x, p.y - kMiddle.y));
        }
    return ground;
}

}  // namespace

TEST("open paving beside a road has room") {
    const auto pads = findPads(paved([](float, float) { return 3.0f; }), kMiddle, kRoad, 4);
    CHECK(pads.size() == 4);
    CHECK(pads.front().height == 3.0f);
    for (size_t i = 1; i < pads.size(); i++) CHECK(distance(pads[0].bay.at, pads[i].bay.at) >= 12);
}

TEST("a yard behind a wall can't be reached") {
    const auto pads = findPads(paved([](float x, float) { return x > 20 && x < 24 ? 5.0f : 3.0f; }), kMiddle, {{{1074, -500}, 3}}, 4);
    for (const Pad& pad : pads) CHECK(pad.bay.at.x > kMiddle.x + 20);
}

TEST("a yard without a road has no bay") {
    CHECK(findPads(paved([](float, float) { return 3.0f; }), kMiddle, {}, 4).empty());
}

TEST("an alley as wide as a car is too narrow") {
    CHECK(findPads(paved([](float, float y) { return std::fabs(y) < 2 ? 3.0f : 9.0f; }), kMiddle, kRoad, 4).empty());
}

TEST("ground that isn't loaded is no place to stand") {
    CHECK(findPads(Ground(kMiddle), kMiddle, kRoad, 4).empty());
}

TEST("a steep ramp is no bay, a low kerb is no wall") {
    CHECK(findPads(paved([](float x, float y) { return 0.12f * (x + y); }), kMiddle, kRoad, 4).empty());
    CHECK(!findPads(paved([](float x, float) { return x > 20 ? 3.15f : 3.0f; }), kMiddle, kRoad, 4).empty());
}

TEST("the bay at a warehouse has the wall behind it and the way out before it") {
    // The warehouse is north of y = 30.
    const auto pads = findPads(paved([](float, float y) { return y > 30 ? 11.0f : 3.0f; }), kMiddle, kRoad, 1);
    CHECK(pads.size() == 1 && pads.front().againstWall);
    if (pads.empty()) return;
    const Bay bay = pads.front().bay;
    CHECK(pads::along(bay.at, bay.heading, -10, 0).y > kMiddle.y + 27);
    CHECK(pads::along(bay.at, bay.heading, 25, 0).y < bay.at.y);
}

TEST("a fence that can't be seen from above keeps a truck out") {
    Ground ground = paved([](float, float) { return 3.0f; });
    const int fence = Ground::kSide / 2 + 14;  // 21 m east of the middle
    for (int row = 0; row < Ground::kSide; row++) ground.block(fence, row);
    for (const Pad& pad : findPads(ground, kMiddle, kRoad, 8)) CHECK(pad.bay.at.x > kMiddle.x + 21);
}

TEST("what stands in the bay or before it is in the way, what stands beside it is not") {
    const Bay bay{{951, 2184}, 225};
    for (const float ahead : {-6.0f, 0.0f, 13.0f, 30.0f}) CHECK(blocks(bay, pads::along(bay.at, bay.heading, ahead, 0)));
    CHECK(blocks(bay, pads::along(bay.at, bay.heading, 13, 4)) && blocks(bay, pads::along(bay.at, bay.heading, 13, -4)));
    CHECK(!blocks(bay, pads::along(bay.at, bay.heading, 0, 9)) && !blocks(bay, pads::along(bay.at, bay.heading, 0, -9)));
    CHECK(!blocks(bay, pads::along(bay.at, bay.heading, 40, 0)) && !blocks(bay, pads::along(bay.at, bay.heading, -20, 0)));
}

TEST("a truck isn't set down on what stands there, but may stand beside it") {
    const Bay place{{100, 50}, 0};
    CHECK(!isClearOf(place, 7, {100, 50}) && !isClearOf(place, 7, {102, 55}));
    CHECK(isClearOf(place, 7, {100, 58}) && isClearOf(place, 7, {105, 50}));
    const Bay turned{{100, 50}, 90};
    CHECK(isClearOf(turned, 7, {100, 55}) && !isClearOf(turned, 7, {95, 50}));
}

TEST("a truck isn't set down before a car that comes") {
    const Bay place{{100, 50}, 0};
    CHECK(!staysClearOf(place, 7, {{100, 25}, 0, 10}));
    CHECK(staysClearOf(place, 7, {{100, 25}, 180, 10}));
    CHECK(staysClearOf(place, 7, {{100, 25}, 0, 0}));
    CHECK(!staysClearOf(place, 7, {{125, 50}, 90, 20}));
}
