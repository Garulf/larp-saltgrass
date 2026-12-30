#include "rules/contract.h"

#include "check.h"

using namespace saltgrass;

static const std::vector<Yard> kYards{{"North", {0, 0}}, {"Near North", {300, 0}}, {"South", {0, 4000}}, {"East", {6000, 500}}, {"Far", {9000, 9000}}};

static std::vector<Contract> board(uint64_t seed, int reputation) {
    Random random(seed);
    return offers(kYards, {10, 10}, reputation, random);
}

TEST("the same seed gives the same board") {
    const auto a = board(7, 500), b = board(7, 500);
    CHECK(!a.empty());
    CHECK(a == b);
}

TEST("every haul goes somewhere else, and far enough") {
    for (uint64_t seed = 0; seed < 200; seed++)
        for (const Contract& c : board(seed, 500)) {
            CHECK(c.from != c.to);
            CHECK(c.metres >= kShortestHaul);
            CHECK(c.payCents > 0);
            CHECK(c.seconds > 0);
        }
}

TEST("a new driver is only offered loads of the first rank") {
    for (uint64_t seed = 0; seed < 200; seed++)
        for (const Contract& c : board(seed, 0)) CHECK(cargoOf(c).rank == 0);
}

TEST("reputation opens every load in the end") {
    std::vector<bool> seen(std::size(kCargo));
    for (uint64_t seed = 0; seed < 500; seed++)
        for (const Contract& c : board(seed, 10000)) seen[static_cast<size_t>(c.cargo)] = true;
    for (const bool one : seen) CHECK(one);
}

TEST("longer and more fragile pays more") {
    CHECK(basePay(8000, 0) > basePay(4000, 0));
    CHECK(basePay(4000, 3) > basePay(4000, 0));
}

TEST("no yards, one yard, or only close ones give an empty board") {
    Random random(1);
    CHECK(offers({}, {0, 0}, 0, random).empty());
    CHECK(offers({kYards[0]}, {0, 0}, 0, random).empty());
    CHECK(offers({kYards[0], kYards[1]}, {0, 0}, 0, random).empty());
}

TEST("the board has no two hauls that are the same") {
    for (uint64_t seed = 0; seed < 100; seed++) {
        const auto all = board(seed, 500);
        for (size_t i = 0; i < all.size(); i++)
            for (size_t k = i + 1; k < all.size(); k++) CHECK(!(all[i] == all[k]));
    }
}

TEST("a driver in a yard sees that yard's loads, one on the road sees the nearest first") {
    const std::vector<Yard> yards{{"A", {0, 0}}, {"B", {3000, 0}}, {"C", {6000, 0}}, {"D", {9000, 0}}};
    for (uint64_t seed = 0; seed < 20; seed++) {
        Random inYard(seed), onRoad(seed);
        for (const Contract& c : offers(yards, {3020, 10}, 0, inYard)) CHECK(c.from == 1);
        const Point driver{3400, 0};
        float last = 0;
        for (const Contract& c : offers(yards, driver, 0, onRoad)) {
            const float away = distance(yards[static_cast<size_t>(c.from)].at, driver);
            CHECK(away >= last);
            last = away;
        }
    }
}

TEST("no haul is longer than the driver wants") {
    const std::vector<Yard> yards{{"A", {0, 0}}, {"B", {2000, 0}}, {"C", {9000, 0}}};
    Random random(1);
    const auto board = offers(yards, {500, 0}, 0, random, 3000);
    CHECK(!board.empty());
    for (const Contract& c : board) CHECK(c.metres <= 3000);
}
