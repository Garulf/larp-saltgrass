#include "phone.h"

#include "../build/pages.h"
#include "check.h"

using namespace saltgrass;

static const std::vector<Yard> kYards{{"Mangrove Dock", {0, 0}}, {"Heron Road Depot", {4000, 0}}};
static const Contract kJob{4, 0, 1, 4000, 81234, 600};
static const std::vector<Contract> kBoard{kJob, kJob, kJob, kJob, kJob, kJob};

static bool fits(const PhoneView& view) { return view.rows.size() <= pages::kRows && view.facts.size() <= std::min(pages::kFacts, pages::kFactsAbove[view.rows.size()]); }

TEST("the board has a row for each load, as many as there is room for") {
    Phone phone;
    const PhoneView view = phone.view({}, {}, kBoard, kYards, {});
    CHECK(fits(view) && view.rows.size() == Phone::kRows && view.rows[0].text == "Citrus crates" && view.rows[0].value == "$812.34");
    CHECK(phone.press(2, {}, kBoard, 0) == (Order{Order::Kind::Accept, kJob}));
    CHECK(!phone.press(3, {}, {kJob, kJob}, 0));
}

TEST("an empty board has no rows and says so") {
    const PhoneView view = Phone().view({}, {}, {}, kYards, {});
    CHECK(view.rows.empty() && view.hint.find("No loads") == 0 && fits(view));
}

TEST("the page says which load is illegal, and an honest board says nothing of it") {
    Contract shady = kJob;
    while (!cargoOf(shady).illegal) shady.cargo++;
    CHECK(Phone().view({}, {}, {kJob, shady}, kYards, {}).hint.find(cargoOf(shady).name) != std::string::npos);
    CHECK(Phone().view({}, {}, kBoard, kYards, {}).hint.find("police") == std::string::npos);
}

TEST("a haul is dropped only after a second question") {
    Phone phone;
    Haul haul;
    haul.accept(kJob, {{4000, 0}, 270}, {});
    CHECK(fits(phone.view(haul, {}, {}, kYards, {})));
    CHECK(!phone.press(0, haul, {}, 0));
    const PhoneView question = phone.view(haul, {}, {}, kYards, {});
    CHECK(question.rows.size() == 2 && fits(question));
    CHECK(!phone.press(0, haul, {}, 0) && phone.view(haul, {}, {}, kYards, {}).rows.size() == 1);
    phone.press(0, haul, {}, 0);
    CHECK(phone.press(1, haul, {}, 0) == (Order{Order::Kind::Drop, {}}));
}

TEST("the question is gone when the phone is opened again") {
    Phone phone;
    Haul haul;
    haul.accept(kJob, {{4000, 0}, 270}, {});
    phone.press(0, haul, {}, 0), phone.opened();
    CHECK(phone.view(haul, {}, {}, kYards, {}).rows.size() == 1);
}

TEST("the slip stays until it is put away, and each haul brings a new one") {
    Phone phone;
    for (int i = 0; i < 2; i++) {
        Haul haul;
        World world;
        haul.accept(kJob, {{0, 0}, 0}, world);
        phone.follow(haul);
        world.hooked = true, world.seconds = 1, haul.tick(world);
        haul.skipParking(world), phone.follow(haul);
        const PhoneView slip = phone.view(haul, world, kBoard, kYards, {});
        CHECK(slip.title == "Pay slip" && slip.hint == "Delivered to Heron Road Depot." && fits(slip));
        CHECK(!phone.press(0, haul, kBoard, 0));
        CHECK(phone.view(haul, world, kBoard, kYards, {}).title == "Saltgrass Freight");
    }
}

TEST("a flatbed load asks how much and what goes behind, each on a page of its own") {
    Phone phone;
    const Contract tiles{1, 0, 1, 4000, 50000, 600};
    const Record veteran{300, 0, 0, 0};
    const auto see = [&] { return phone.view({}, {}, {tiles}, kYards, veteran); };
    const std::string board = see().title;
    CHECK(!phone.press(0, {}, {tiles}, 300));
    const PhoneView amounts = see();
    CHECK(fits(amounts) && amounts.rows.size() == 4 && amounts.title == "Roof tiles" && amounts.rows[2].text == "Half a load" && amounts.rows[2].note == "11 tons");
    CHECK(!phone.press(3, {}, {tiles}, 300));
    const PhoneView mixes = see();
    CHECK(fits(mixes) && mixes.rows.size() == 4 && mixes.title == "Behind the roof tiles" && mixes.rows[0].text == "Cable reels");
    CHECK(phone.press(0, {}, {tiles}, 300) == (Order{Order::Kind::Accept, withBehind(tiles, 3)}));
    phone.press(0, {}, {tiles}, 300), phone.opened();
    CHECK(see().title == board);
}

TEST("at the bay the crew can be asked to park, and the haul can still be dropped") {
    Phone phone;
    Haul haul;
    World world;
    haul.accept(kJob, {{0, 0}, 0}, world);
    world.hooked = true, world.seconds = 1, haul.tick(world);
    const PhoneView view = phone.view(haul, world, {}, kYards, {});
    CHECK(haul.stage() == Stage::AtBay && fits(view) && view.rows.size() == 2 && view.rows[0].text == "Let the yard crew park it");
    CHECK(phone.press(0, haul, {}, 0) == (Order{Order::Kind::LeaveItToTheCrew, {}}));
    CHECK(!phone.press(1, haul, {}, 0) && phone.view(haul, world, {}, kYards, {}).title == "Drop this haul?");
}

TEST("a message stays until the page has been open and is left") {
    Phone phone;
    Haul haul;
    haul.accept(kJob, {{4000, 0}, 270}, {});
    phone.receive("A police car's watching you."), phone.opened();
    CHECK(phone.view(haul, {}, {}, kYards, {}).hint == "A police car's watching you.");
    phone.closed();
    CHECK(phone.view(haul, {}, {}, kYards, {}).hint == "Hook up at Mangrove Dock.");
}
