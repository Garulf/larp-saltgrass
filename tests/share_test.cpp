#include "rules/share.h"

#include "check.h"
#include "rules/load.h"

using namespace saltgrass;

static const Contract kTiles{1, 0, 1, 4000, 50000, 600}, kCitrus{4, 0, 1, 4000, 81234, 600};
static const std::vector<Contract> kBoard{kCitrus, kTiles};
static constexpr int kNewcomer = 0, kVeteran = 300;

TEST("less of a load weighs less and pays less, but more than its share") {
    const Contract half = withAmount(kTiles, 2), most = withAmount(kTiles, 3);
    CHECK(withAmount(kTiles, 4) == kTiles);
    CHECK(tonnesOf(half) == tonnesOf(kTiles) / 2 && tonnesOf(half) < tonnesOf(most) && tonnesOf(most) < tonnesOf(kTiles));
    CHECK(half.payCents > kTiles.payCents / 2 && half.payCents < most.payCents && most.payCents < kTiles.payCents);
}

TEST("a mix is half of each, as delicate as the worse one, and pays better than either half") {
    const std::vector<Contract> mixes = mixesOf(kTiles, kVeteran);
    CHECK(mixes.size() == 4);
    for (const Contract& mix : mixes) {
        CHECK(mix.cargo == kTiles.cargo && mix.behind != mix.cargo && !behindOf(mix)->illegal);
        CHECK(tonnesOf(mix) == (cargoOf(mix).tonnes + behindOf(mix)->tonnes) / 2);
        CHECK(fragilityOf(mix) >= cargoOf(mix).fragility && fragilityOf(mix) >= behindOf(mix)->fragility);
        CHECK(mix.payCents > withAmount(kTiles, 2).payCents);
    }
    CHECK(freightOf(mixes[0]) == "Tiles and reels");
}

TEST("nobody is offered a mix with a cargo above their rank") {
    for (const Contract& mix : mixesOf(kTiles, kNewcomer)) CHECK(behindOf(mix)->rank == 0);
    CHECK(mixesOf(kTiles, kNewcomer).size() < mixesOf(kTiles, kVeteran).size());
}

TEST("a container is taken at once, a deck asks how much") {
    Counter counter;
    CHECK(counter.press(0, kBoard, kNewcomer) == kCitrus);
    CHECK(!counter.press(1, kBoard, kNewcomer) && counter.step() == Counter::Step::Amount);
    CHECK(counter.press(2, kBoard, kNewcomer) == withAmount(kTiles, 2));
    CHECK(counter.step() == Counter::Step::Board);
}

TEST("the row after the amounts asks what goes behind") {
    Counter counter;
    counter.press(1, kBoard, kVeteran);
    CHECK(counter.rows(kBoard, kVeteran) == 4 && !counter.press(3, kBoard, kVeteran));
    CHECK(counter.step() == Counter::Step::Behind && counter.rows(kBoard, kVeteran) == 4);
    CHECK(counter.press(1, kBoard, kVeteran) == mixesOf(kTiles, kVeteran)[1]);
}

TEST("a press beside the rows changes nothing") {
    Counter counter;
    CHECK(!counter.press(2, kBoard, kNewcomer) && !counter.press(-1, kBoard, kNewcomer) && counter.step() == Counter::Step::Board);
    counter.press(1, kBoard, kNewcomer);
    CHECK(!counter.press(4, kBoard, kNewcomer) && counter.step() == Counter::Step::Amount);
}

TEST("a load is cut from behind, and a mix is cut in the middle") {
    const Filling full = *loadOf(kTiles, Built::Deck), most = *loadOf(withAmount(kTiles, 3), Built::Deck), half = *loadOf(withAmount(kTiles, 2), Built::Deck);
    CHECK(full.cut < most.cut && most.cut < half.cut && half.cut == 0 && !half.behind && half.front == full.front);
    const Contract mix = withBehind(kTiles, 3);
    CHECK(*loadOf(mix, Built::Deck) == (Filling{kCargo[1].load, kCargo[3].load, 0}));
}
