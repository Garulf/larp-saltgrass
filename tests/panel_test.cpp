#include "panel.h"

#include "dispatch.h"

#include <algorithm>

#include "check.h"
#include "rules/record.h"

using namespace saltgrass;

static const std::vector<Yard> kYards{{"Mangrove Dock", {0, 0}}, {"Heron Road Depot", {4000, 0}}};
static const Contract kJob{4, 0, 1, 4000, 81234, 600};

static bool says(const Panel& panel, const std::string& words) {
    return std::any_of(panel.lines.begin(), panel.lines.end(), [&](const Line& line) { return (line.text + " " + line.value + " " + line.note).find(words) != std::string::npos; });
}

TEST("money and miles read as people write them") {
    CHECK(dollars(81234) == "$812.34");
    CHECK(dollars(5) == "$0.05");
    CHECK(dollars(-1250) == "-$12.50");
    CHECK(dollars(123456789) == "$1,234,567.89");
    CHECK(miles(1609.344f) == "1.0 mi");
}

TEST("the clock shows a late haul as late") {
    CHECK(clock(125) == "2:05");
    CHECK(clock(-65) == "1:05 late");
}

TEST("the board names cargo, both yards, way and pay of every contract") {
    const Panel panel{"", boardLines({kJob}, kYards)};
    CHECK(says(panel, "Citrus crates") && says(panel, "Mangrove Dock") && says(panel, "Heron Road Depot"));
    CHECK(says(panel, "2.5 mi") && says(panel, "$812.34"));
}

TEST("each stage has its next step") {
    Haul haul;
    World world;
    haul.accept(kJob, {{4000, 0}, 270}, world);
    CHECK(nextStep(haul, kYards) == "Hook up at Mangrove Dock.");
    world.hooked = true, world.seconds = 60, haul.tick(world);
    CHECK(nextStep(haul, kYards) == "Drive to Heron Road Depot." && clock(haul.secondsLeft(world)) == "9:00");
    world.hooked = false, haul.tick(world);
    CHECK(nextStep(haul, kYards).find("trailer came off") != std::string::npos);
}

TEST("a record comes back as it was saved") {
    const Record record{340, 12, 98765432, 45678.5f};
    CHECK(Record::parse(record.text()) == record);
}

TEST("a broken or foreign record is refused, not guessed") {
    for (const char* text : {"", "saltgrass 1\n", "saltgrass 2\n1 2 3 4\nend\n", "saltgrass 1\n1 2 x 4\nend\n", "saltgrass 1\n1 2 3 4\n", "saltgrass 1\n1 -2 3 4\nend\n"})
        CHECK(!Record::parse(text));
}

TEST("a haul adds to the record, and reputation never drops below nothing") {
    Record record;
    PaySlip bad;
    bad.reputation = -50;
    record.add(bad, 1000);
    CHECK(record.reputation == 0 && record.hauls == 1 && record.metres == 1000);
    PaySlip good;
    good.base = 5000, good.reputation = 20;
    record.add(good, 500);
    CHECK(record.reputation == 20 && record.earnedCents == 5000 && record.hauls == 2);
}

TEST("the pay slip lists what was taken off and what was added, and leaves out the rest") {
    Haul haul;
    World world;
    haul.accept(kJob, {{0, 0}, 0}, world);
    world.hooked = true, world.seconds = 1, haul.tick(world);
    CHECK(haul.stage() == Stage::AtBay);
    world.trailerDamage = 0.2f, world.seconds = 1.5, haul.tick(world);
    haul.skipParking(world);
    const Panel panel = slipPanel(haul);
    CHECK(says(panel, "Citrus crates") && says(panel, "Damaged cargo -$") && says(panel, "Total $") && says(panel, "Reputation"));
    CHECK(!says(panel, "Late") && !says(panel, "Parking") && !says(panel, "tired"));
}

TEST("the dispatcher names the load, where it waits and where it goes") {
    CHECK(assignment(kJob, kYards) == "A load of citrus crates is waiting at Mangrove Dock, going to Heron Road Depot.");
}

TEST("the dispatcher has a message for everything that happens, short enough for the phone") {
    constexpr size_t kTwoLines = 72;
    Haul haul;
    haul.accept(kJob, {{4000, 0}, 270}, {});
    for (const Event e : {Event::TrailerHooked, Event::TrailerLoose, Event::TrailerLost, Event::TruckLost, Event::ReachedBay, Event::GettingTired, Event::WornOut, Event::Delivered, Event::GaveUp, Event::TruckStopped, Event::RunningLate, Event::Noticed, Event::Rumbled,
                          Event::PoliceLost, Event::Seized, Event::Ambushed, Event::RobbersGone, Event::Robbed, Event::Stolen}) {
        const size_t size = dispatch(e, haul, kYards).size();
        CHECK(size > 10 && size <= kTwoLines);
    }
}

TEST("the dispatcher says how much of a load waits, and names both of a mix") {
    const Contract tiles{1, 0, 1, 4000, 50000, 600};
    CHECK(assignment(withAmount(tiles, 2), kYards).find("Half a load of roof tiles") != std::string::npos);
    CHECK(assignment(withBehind(tiles, 3), kYards).find("A load of tiles and reels") != std::string::npos);
}
