#include "desk.h"

#include "check.h"

using namespace saltgrass;

static const std::vector<Contract> kBoard{{0, 0, 1, 4000, 50000, 600}, {2, 0, 1, 4000, 60000, 600}, {1, 0, 1, 4000, 70000, 600}};

static std::optional<Order> press(Desk& desk, Press one, const std::vector<Contract>& board = kBoard) { return desk.press(one, board, 0); }

TEST("a contract is picked from the board, and the board closes") {
    Desk desk;
    desk.openBoard();
    CHECK(!press(desk, Press::Down));
    CHECK(press(desk, Press::Choose) == (Order{Order::Kind::Accept, kBoard[1]}));
    CHECK(desk.menu() == Desk::Menu::None);
}

TEST("the choice goes round at both ends") {
    Desk desk;
    desk.openBoard();
    press(desk, Press::Up);
    CHECK(desk.chosen() == 2);
    press(desk, Press::Down);
    CHECK(desk.chosen() == 0);
}

TEST("an empty board gives no contract and can be left") {
    Desk desk;
    desk.openBoard();
    CHECK(!press(desk, Press::Down, {}) && !press(desk, Press::Choose, {}));
    CHECK(desk.menu() == Desk::Menu::Board);
    CHECK(!press(desk, Press::Back, {}));
    CHECK(desk.menu() == Desk::Menu::None);
}

TEST("choosing at once keeps the haul, dropping it takes a step more") {
    Desk desk;
    desk.openHaul();
    CHECK(!press(desk, Press::Choose));
    desk.openHaul();
    press(desk, Press::Down);
    CHECK(press(desk, Press::Choose) == (Order{Order::Kind::Drop, {}}));
}

TEST("a closed panel hears nothing") {
    Desk desk;
    CHECK(!press(desk, Press::Choose));
}

TEST("a flatbed load asks for its amount first, from the top row") {
    Desk desk;
    desk.openBoard();
    press(desk, Press::Up);
    CHECK(!press(desk, Press::Choose) && desk.menu() == Desk::Menu::Board && desk.chosen() == 0);
    CHECK(press(desk, Press::Choose) == (Order{Order::Kind::Accept, kBoard[2]}));
    CHECK(desk.menu() == Desk::Menu::None);
}

TEST("a board that is opened again starts with the loads") {
    Desk desk;
    desk.openBoard();
    press(desk, Press::Up), press(desk, Press::Choose), press(desk, Press::Back);
    desk.openBoard();
    CHECK(desk.counter().step() == Counter::Step::Board);
}
