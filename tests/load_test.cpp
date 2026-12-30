#include "rules/load.h"

#include <set>
#include <string>

#include "check.h"

using namespace saltgrass;

TEST("a trailer is told by the holes in it and by its height") {
    CHECK(builtAs({45, 45, 0}) == Built::Deck);
    CHECK(builtAs({45, 20, 0}) == Built::Frame);
    CHECK(builtAs({45, 45, 45}) == Built::Box);
}

TEST("a flatbed with a high board at its front is still a flatbed") {
    Scan scan;
    for (int i = 0; i < 30; i++) scan.meet(1.3f);
    for (int i = 0; i < 3; i++) scan.meet(3.4f);
    CHECK(builtAs(scan) == Built::Deck);
}

TEST("containers go on a frame or are the box itself, the rest needs a deck") {
    CHECK(carries(Built::Frame, Body::Container) && carries(Built::Box, Body::Container) && !carries(Built::Deck, Body::Container));
    CHECK(carries(Built::Deck, Body::Flatbed) && !carries(Built::Frame, Body::Flatbed) && !carries(Built::Box, Body::Flatbed));
}

TEST("every cargo has a load on the trailer that carries it, and none on another") {
    std::set<uint32_t> decks;
    for (int cargo = 0; cargo < static_cast<int>(std::size(kCargo)); cargo++) {
        const Contract contract{cargo, 0, 1, 4000, 81234, 600};
        const bool isFlat = kCargo[cargo].body == Body::Flatbed;
        CHECK(loadOf(contract, isFlat ? Built::Deck : Built::Frame).has_value());
        CHECK(!loadOf(contract, isFlat ? Built::Frame : Built::Deck) && !loadOf(contract, Built::Box));
        if (isFlat) decks.insert(loadOf(contract, Built::Deck)->front);
    }
    CHECK(decks.size() == 8);
}

TEST("the same contract always brings the same container") {
    const Contract contract{0, 0, 1, 4000, 81235, 600};
    CHECK(loadOf(contract, Built::Frame) == loadOf(contract, Built::Frame));
}

TEST("in a mix, what rolls is put on last and keeps its straps") {
    const auto cargo = [](const std::string& brief) {
        for (int i = 0; i < static_cast<int>(std::size(kCargo)); i++)
            if (kCargo[i].brief && kCargo[i].brief == brief) return i;
        return -1;
    };
    const auto mix = [&](const char* front, const char* behind) {
        Contract contract{cargo(front), 0, 1, 4000, 81234, 600};
        contract.behind = cargo(behind);
        return *loadOf(contract, Built::Deck);
    };
    CHECK(mix("reels", "tiles").frontLast);
    CHECK(!mix("tiles", "reels").frontLast);
    CHECK(!mix("tiles", "engines").frontLast);
    CHECK(mix("reels", "tiles").front == kCargo[cargo("reels")].load);
}
