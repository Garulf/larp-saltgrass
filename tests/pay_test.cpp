#include "rules/parking.h"
#include "rules/pay.h"

#include "check.h"

using namespace saltgrass;

static const Bay kBay{{100, 200}, 90};
static const Contract kHaul{0, 0, 1, 5000, 60000, 600};

TEST("a trailer in the middle of the bay is perfect") {
    CHECK(judge(kBay, {100, 200}, 90, 0) == 100);
}

TEST("being off to the side, along the bay or at an angle each cost points") {
    CHECK(judge(kBay, {100, 201}, 90, 0) < 100);
    CHECK(judge(kBay, {101, 200}, 90, 0) < 100);
    CHECK(judge(kBay, {100, 200}, 98, 0) < 100);
    CHECK(judge(kBay, {100, 200}, 82, 0) == judge(kBay, {100, 200}, 98, 0));
}

TEST("back to front, outside or still rolling is not parked") {
    CHECK(!judge(kBay, {100, 200}, 270, 0));
    CHECK(!judge(kBay, {100, 210}, 90, 0));
    CHECK(!judge(kBay, {100, 200}, 90, 1));
}

TEST("headings either side of north are close to each other") {
    CHECK(judge({{0, 0}, 359}, {0, 0}, 1, 0).value_or(0) > 80);
}

TEST("a perfect haul pays the base and a parking bonus") {
    const PaySlip slip = settle(kHaul, {100, 500, Rest::State::Fresh, 100});
    CHECK(slip.base == 60000);
    CHECK(slip.parking > 0);
    CHECK(slip.condition == 0 && slip.lateness == 0 && slip.tiredness == 0);
    CHECK(slip.total() == slip.base + slip.parking);
    CHECK(slip.reputation > 0);
}

TEST("skipping the parking pays the base, no more and no less") {
    CHECK(settle(kHaul, {100, 500, Rest::State::Fresh, std::nullopt}).total() == 60000);
}

TEST("damage, being late and tiredness each cost money") {
    const int whole = settle(kHaul, {100, 500, Rest::State::Fresh, std::nullopt}).total();
    CHECK(settle(kHaul, {70, 500, Rest::State::Fresh, std::nullopt}).total() < whole);
    CHECK(settle(kHaul, {100, 700, Rest::State::Fresh, std::nullopt}).total() < whole);
    const int tired = settle(kHaul, {100, 500, Rest::State::Tired, std::nullopt}).total();
    CHECK(tired < whole);
    CHECK(settle(kHaul, {100, 500, Rest::State::WornOut, std::nullopt}).total() < tired);
}

TEST("the worst haul pays nothing, never less, and costs reputation") {
    const PaySlip slip = settle(kHaul, {0, 90000, Rest::State::WornOut, std::nullopt});
    CHECK(slip.total() == 0);
    CHECK(slip.reputation < 0);
}
