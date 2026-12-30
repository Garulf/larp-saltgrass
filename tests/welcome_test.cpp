#include "rules/welcome.h"

#include "check.h"

using namespace saltgrass;

static const Contract kJob{4, 0, 2, 4000, 81234, 600};

TEST("only the two yards of the haul let the driver in") {
    Welcome welcome;
    CHECK(!welcome.at(0, 10));
    welcome.follow(10, &kJob, false);
    CHECK(welcome.at(0, 10) && welcome.at(2, 10) && !welcome.at(1, 10));
}

TEST("after the haul there is time to leave") {
    Welcome welcome;
    welcome.follow(10, &kJob, false), welcome.follow(11, nullptr, false);
    CHECK(welcome.at(2, 100) && !welcome.at(2, 400));
}

TEST("violence ends it until the next haul") {
    Welcome welcome;
    welcome.follow(10, &kJob, false), welcome.follow(11, &kJob, true), welcome.follow(12, &kJob, false);
    CHECK(!welcome.at(0, 12));
    welcome.follow(13, nullptr, false);
    CHECK(!welcome.at(0, 13));
    welcome.follow(14, &kJob, false);
    CHECK(welcome.at(0, 14));
}
