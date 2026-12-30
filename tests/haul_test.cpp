#include "rules/haul.h"

#include <algorithm>

#include "check.h"

using namespace saltgrass;

namespace {

int shadyCargo() {
    return static_cast<int>(std::find_if(std::begin(kCargo), std::end(kCargo), [](const Cargo& cargo) { return cargo.illegal; }) - std::begin(kCargo));
}
const Contract kJob{0, 0, 1, 4000, 60000, 600};
const Contract kShady{shadyCargo(), 0, 1, 4000, 90000, 600};
const Bay kBay{{4000, 0}, 270};  // a trailer that came along +x stands straight in it

struct Drive {
    Haul haul;
    World world;
    std::vector<Event> events;

    Drive() { world.trailerHeading = 270; }
    void tick(double seconds = 0.1) {
        world.seconds += seconds;
        haul.tick(world);
        for (const Event e : haul.takeEvents()) events.push_back(e);
    }
    void hookUp(const Contract& contract = kJob) {
        haul.accept(contract, kBay, world);
        world.hooked = true;
        tick();
    }
    void driveTo(float x, float speed = 20) {
        world.speed = speed;
        while (world.trailer.x < x) world.trailer.x = std::min(x, world.trailer.x + speed * 0.1f), tick();
    }
    void stand(double seconds) {
        while (world.speed > 0) world.speed = std::max(0.0f, world.speed - 0.3f), tick();
        for (double t = 0; t < seconds; t += 0.1) tick();
    }
    bool heard(Event e) const { return std::find(events.begin(), events.end(), e) != events.end(); }
};

}  // namespace

TEST("a whole haul, from the board to the pay slip") {
    Drive d;
    CHECK(d.haul.stage() == Stage::Board);
    d.hookUp();
    CHECK(d.haul.stage() == Stage::Hooked);
    d.driveTo(4000);
    CHECK(d.haul.stage() == Stage::AtBay);
    d.stand(3);
    CHECK(d.haul.stage() == Stage::Paid);
    CHECK(d.haul.slip().base == 60000);
    CHECK(d.haul.slip().parking > 0);
    CHECK(d.haul.metresHauled() > 3900 && d.haul.metresHauled() < 4100);
    CHECK(d.haul.takeLitres() > 0);
    CHECK(std::count(d.events.begin(), d.events.end(), Event::Delivered) == 1);
}

TEST("a trailer that comes off waits to be hooked again, and its way alone doesn't count") {
    Drive d;
    d.hookUp(), d.driveTo(1000);
    d.world.hooked = false, d.tick();
    CHECK(d.haul.stage() == Stage::Loose);
    CHECK(d.heard(Event::TrailerLoose));
    const float before = d.haul.metresHauled();
    d.driveTo(1050);
    CHECK(d.haul.metresHauled() == before);
    d.world.hooked = true, d.tick();
    CHECK(d.haul.stage() == Stage::Hooked);
}

TEST("a wreck ends the haul without pay") {
    for (const bool truck : {true, false}) {
        Drive d;
        d.hookUp(), d.driveTo(500);
        (truck ? d.world.truckWorks : d.world.trailerExists) = false;
        d.tick();
        CHECK(d.haul.stage() == Stage::Failed);
        CHECK(d.heard(truck ? Event::TruckLost : Event::TrailerLost));
        CHECK(d.haul.slip().total() == 0);
    }
}

TEST("a teleport is not a way hauled") {
    Drive d;
    d.hookUp(), d.driveTo(500);
    const float before = d.haul.metresHauled();
    d.world.trailer.x = 3000, d.tick();
    CHECK(d.haul.metresHauled() == before);
}

TEST("a pause of the game is no braking") {
    Drive d;
    d.hookUp(), d.driveTo(500);
    d.world.speed = 0, d.tick(30);
    CHECK(d.haul.condition() == 100);
    d.world.speed = 20, d.tick(), d.tick();
    d.world.speed = 0, d.tick(), d.tick(), d.tick(), d.tick();
    CHECK(d.haul.condition() < 100);
}

TEST("skipping the parking works only at the bay") {
    Drive d;
    d.hookUp();
    d.haul.skipParking(d.world);
    CHECK(d.haul.stage() == Stage::Hooked);
    d.driveTo(3970);
    CHECK(d.haul.stage() == Stage::AtBay);
    d.haul.skipParking(d.world);
    CHECK(d.haul.stage() == Stage::Paid);
    CHECK(d.haul.slip().parking == 0);
}

TEST("rolling through the bay is not parking") {
    Drive d;
    d.hookUp(), d.driveTo(4040);
    CHECK(d.haul.stage() == Stage::AtBay);
    d.driveTo(4200);
    CHECK(d.haul.stage() == Stage::Hooked);
}

TEST("the trailer may be let go once it stands in the bay") {
    Drive d;
    d.hookUp(), d.driveTo(4000);
    d.world.speed = 0, d.world.hooked = false;
    d.stand(3);
    CHECK(d.haul.stage() == Stage::Paid);
}

TEST("a second contract can't replace the one that runs, and a finished one makes room") {
    Drive d;
    d.hookUp();
    CHECK(!d.haul.accept(kJob, kBay, d.world));
    d.haul.giveUp();
    CHECK(d.haul.stage() == Stage::Failed);
    CHECK(d.haul.accept(kJob, kBay, d.world));
    CHECK(d.haul.stage() == Stage::ToYard);
    CHECK(d.haul.metresHauled() == 0);
}

TEST("sleeping on the way makes a tired driver fresh") {
    Drive d;
    d.hookUp();
    for (int i = 0; i < 600; i++) d.world.gameMinutes++, d.tick();
    CHECK(d.haul.rest() == Rest::State::Tired);
    CHECK(d.heard(Event::GettingTired));
    d.world.gameMinutes += 480, d.tick();
    CHECK(d.haul.rest() == Rest::State::Fresh);
}

TEST("police who watch an illegal load get wise to it, and nobody signs until they are lost") {
    Drive d;
    d.hookUp(kShady);
    d.world.policeSee = true, d.driveTo(2000);
    CHECK(std::count(d.events.begin(), d.events.end(), Event::Rumbled) == 1);
    d.world.wanted = 2, d.world.policeSee = false, d.driveTo(4000), d.stand(5);
    CHECK(d.haul.stage() == Stage::AtBay && d.haul.isHunted());
    d.haul.skipParking(d.world);
    CHECK(d.haul.stage() == Stage::AtBay);
    d.world.wanted = 0, d.tick();
    CHECK(d.heard(Event::PoliceLost) && !d.haul.isHunted());
    d.stand(3);
    CHECK(d.haul.stage() == Stage::Paid);
}

TEST("an arrest ends an illegal haul, and leaves an honest one alone") {
    for (const Contract& contract : {kShady, kJob}) {
        Drive d;
        d.hookUp(contract), d.driveTo(500);
        d.world.wanted = 2, d.world.arrested = true, d.tick();
        CHECK((d.haul.stage() == Stage::Failed && d.heard(Event::Seized)) == (contract == kShady));
    }
}

TEST("police don't mind an honest load") {
    Drive d;
    d.hookUp(), d.world.policeSee = true, d.driveTo(3900);
    CHECK(!d.heard(Event::Rumbled) && d.haul.suspicion() == 0);
}

TEST("holding robbers off pays extra") {
    int paid[2];
    for (const bool isAttacked : {false, true}) {
        Drive d;
        d.hookUp(), d.driveTo(2000);
        if (isAttacked) d.haul.ambush(), d.tick(), d.haul.ambushEnded();
        d.driveTo(3970), d.haul.skipParking(d.world), d.tick();
        CHECK(d.heard(Event::RobbersGone) == isAttacked);
        paid[isAttacked] = d.haul.slip().total();
    }
    CHECK(paid[true] > paid[false]);
}

TEST("robbers who kill the driver have the load, any other death leaves an honest haul running") {
    for (const bool isAttacked : {false, true}) {
        Drive d;
        d.hookUp(), d.driveTo(500);
        if (isAttacked) d.haul.ambush();
        d.world.died = true, d.tick();
        CHECK((d.haul.stage() == Stage::Failed && d.heard(Event::Robbed)) == isAttacked);
    }
}

TEST("a stolen truck ends the haul, once") {
    Drive d;
    d.hookUp(), d.driveTo(500), d.haul.ambush(), d.haul.truckStolen(), d.haul.truckStolen(), d.tick();
    CHECK(d.haul.stage() == Stage::Failed && d.heard(Event::Stolen));
    CHECK(!d.heard(Event::RobbersGone));
}

TEST("a truck that no longer drives can be replaced") {
    Drive d;
    d.hookUp(), d.driveTo(500);
    d.world.truckDrives = false, d.tick(), d.tick();
    CHECK(std::count(d.events.begin(), d.events.end(), Event::TruckStopped) == 1 && d.haul.running());
    d.world.truckDrives = true, d.world.hooked = false, d.tick();
    d.world.hooked = true, d.tick();
    CHECK(d.haul.stage() == Stage::Hooked);
}

TEST("the driver is warned once before the police are sure, and once when late") {
    Drive d;
    d.hookUp(kShady);
    d.world.policeSee = true, d.driveTo(350);
    CHECK(std::count(d.events.begin(), d.events.end(), Event::Noticed) == 1 && !d.heard(Event::Rumbled));
    d.world.policeSee = false, d.world.speed = 0;
    for (int i = 0; i < 7000; i++) d.tick();
    CHECK(std::count(d.events.begin(), d.events.end(), Event::RunningLate) == 1);
}
