#include "coupler.h"

#include "check.h"

using saltgrass::Coupler;

namespace {

// How often the trailer is hooked while the truck stays like that for SECONDS.
int hooks(Coupler& coupler, Coupler::Rig rig, double seconds, double& now) {
    int count = 0;
    for (double t = 0; t < seconds; t += 0.05) rig.seconds = now += 0.05, count += coupler.shouldHook(rig);
    return count;
}

}  // namespace

TEST("a truck that backed up to the trailer and stands gets it") {
    Coupler coupler;
    double now = 0;
    CHECK(hooks(coupler, {0, false, 11, 0, 0}, 2, now) == 0);
    CHECK(hooks(coupler, {0, false, 6.4f, 5, 0}, 0.8, now) == 1);
}

TEST("a truck that rolls by, or stands across, gets nothing") {
    Coupler coupler;
    double now = 0;
    CHECK(hooks(coupler, {0, false, 6.4f, 5, 3}, 3, now) == 0);
    CHECK(hooks(coupler, {0, false, 6.4f, 80, 0}, 3, now) == 0);
}

TEST("a trailer the driver let go stays let go until the truck pulls away") {
    Coupler coupler;
    double now = 0;
    hooks(coupler, {0, true, 6.4f, 0, 10}, 1, now);
    CHECK(hooks(coupler, {0, false, 6.4f, 0, 0}, 5, now) == 0);
    hooks(coupler, {0, false, 12, 0, 2}, 1, now);
    CHECK(hooks(coupler, {0, false, 6.4f, 0, 0}, 0.8, now) == 1);
}
