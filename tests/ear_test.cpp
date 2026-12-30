#include "phone_ear.h"

#include "check.h"

using namespace saltgrass;

static constexpr PhoneWords kWords{1, 2, 100, 101, 102, {10, 11, 12, 13}};
static constexpr PhoneMessage focus(uint32_t item) { return {1, item}; }
static constexpr PhoneMessage press(uint32_t item) { return {2, item}; }

TEST("our tile has the focus until another tile or the card above gets it") {
    PhoneEar ear(kWords);
    ear.hear(focus(55), 0);
    CHECK(!ear.tileFocused());
    ear.hear(focus(100), 1);
    CHECK(ear.tileFocused() && !ear.isOpen());
    ear.hear(focus(0), 2);
    CHECK(!ear.tileFocused());
}

TEST("opening is told once, and Back closes") {
    PhoneEar ear(kWords);
    ear.hear(focus(100), 0), ear.hear(press(101), 1);
    CHECK(ear.isOpen() && !ear.tileFocused() && ear.takeOpened() && !ear.takeOpened());
    ear.hear(focus(10), 1.1);
    CHECK(ear.isOpen() && !ear.takeRow());
    ear.hear(press(102), 2);
    CHECK(!ear.isOpen());
}

TEST("a row is taken once, and a double message is one press") {
    PhoneEar ear(kWords);
    ear.hear(press(12), 1), ear.hear(press(12), 1.05);
    CHECK(ear.takeRow() == 2 && !ear.takeRow());
    ear.hear(press(12), 1.1);
    CHECK(!ear.takeRow());
    ear.hear(press(12), 2);
    CHECK(ear.takeRow() == 2);
}

TEST("a phone that was put away inside the app starts closed") {
    PhoneEar ear(kWords);
    ear.hear(press(101), 0), ear.hear(focus(77), 9);
    CHECK(!ear.isOpen());
}

TEST("other events say nothing") {
    PhoneEar ear(kWords);
    ear.hear({9, 100}, 0), ear.hear({9, 10}, 0);
    CHECK(!ear.tileFocused() && !ear.isOpen() && !ear.takeRow());
}
