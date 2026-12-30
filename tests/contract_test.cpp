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
    const Cargo plain{"Plain", Body::Container, 0, 10, 0}, glass{"Glass", Body::Container, 3, 10, 0};
    CHECK(basePay(8000, plain) > basePay(4000, plain));
    CHECK(basePay(4000, glass) > basePay(4000, plain));
}

TEST("a long haul and an illegal one pay more than their way alone") {
    const Cargo plain{"Plain", Body::Container, 0, 10, 0}, shady{"Shady", Body::Container, 0, 10, 0, 0, true};
    const auto perMetre = [&](float metres) { return static_cast<double>(basePay(metres + 1000, plain) - basePay(metres, plain)); };
    CHECK(perMetre(kLongHaul + 1) > 1.2 * perMetre(kLongHaul / 2));
    CHECK(basePay(5000, shady) > 1.5 * basePay(5000, plain));
}

TEST("a long haul is on the board whenever one starts nearby") {
    for (uint64_t seed = 0; seed < 200; seed++) {
        const auto all = board(seed, 0);
        CHECK(std::any_of(all.begin(), all.end(), [](const Contract& c) { return isLong(c); }));
    }
}

TEST("one illegal haul at most, now and then by day and always at night") {
    int byDay = 0;
    for (uint64_t seed = 0; seed < 300; seed++) {
        Random day(seed), night(seed);
        const auto shady = [](const std::vector<Contract>& all) { return std::count_if(all.begin(), all.end(), [](const Contract& c) { return cargoOf(c).illegal; }); };
        const auto sunny = shady(offers(kYards, {10, 10}, 0, day)), dark = shady(offers(kYards, {10, 10}, 0, night, {INFINITY, true, true}));
        CHECK(sunny <= 1 && dark == 1);
        byDay += static_cast<int>(sunny);
    }
    CHECK(byDay > 60 && byDay < 150);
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

TEST("a driver who wants none sees no illegal hauls") {
    for (uint64_t seed = 0; seed < 50; seed++) {
        Random random(seed);
        for (const Contract& c : offers(kYards, {10, 10}, 500, random, {INFINITY, false, true})) CHECK(!cargoOf(c).illegal);
    }
}

TEST("no haul is longer than the driver wants") {
    const std::vector<Yard> yards{{"A", {0, 0}}, {"B", {2000, 0}}, {"C", {9000, 0}}};
    Random random(1);
    const auto board = offers(yards, {500, 0}, 0, random, {3000});
    CHECK(!board.empty());
    for (const Contract& c : board) CHECK(c.metres <= 3000);
}
