#include "desk.h"

#include "check.h"

using namespace saltgrass;

TEST("a contract is picked from the board, and the board closes") {
    Desk desk;
    desk.openBoard(3);
    CHECK(!desk.press(Press::Down));
    CHECK(desk.press(Press::Choose) == Order{Order::Kind::Accept, 1});
    CHECK(desk.menu() == Desk::Menu::None);
}

TEST("the choice goes round at both ends") {
    Desk desk;
    desk.openBoard(3);
    desk.press(Press::Up);
    CHECK(desk.chosen() == 2);
    desk.press(Press::Down);
    CHECK(desk.chosen() == 0);
}

TEST("an empty board gives no contract and can be left") {
    Desk desk;
    desk.openBoard(0);
    CHECK(!desk.press(Press::Down) && !desk.press(Press::Choose));
    CHECK(desk.menu() == Desk::Menu::Board);
    CHECK(!desk.press(Press::Back));
    CHECK(desk.menu() == Desk::Menu::None);
}

TEST("choosing at once keeps the haul, dropping it takes a step more") {
    Desk desk;
    desk.openHaul();
    CHECK(!desk.press(Press::Choose));
    desk.openHaul();
    desk.press(Press::Down);
    CHECK(desk.press(Press::Choose) == Order{Order::Kind::Drop, 0});
}

TEST("a closed panel hears nothing") {
    Desk desk;
    CHECK(!desk.press(Press::Choose));
}
