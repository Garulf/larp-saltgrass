// The panel's menus: which one is open, what is chosen and what a press means.
#pragma once
#include <optional>

namespace saltgrass {

enum class Press { Up, Down, Choose, Back };

struct Order {
    enum class Kind { Accept, Drop } kind = Kind::Accept;
    int contract = 0;
    bool operator==(const Order&) const = default;
};

class Desk {
public:
    enum class Menu { None, Board, Haul };

    void openBoard(int contracts) { menu_ = Menu::Board, rows_ = contracts, chosen_ = 0; }
    void openHaul() { menu_ = Menu::Haul, rows_ = kHaulRows, chosen_ = 0; }
    void close() { menu_ = Menu::None; }

    Menu menu() const { return menu_; }
    int chosen() const { return chosen_; }

    std::optional<Order> press(Press press) {
        if (menu_ == Menu::None) return std::nullopt;
        if (press == Press::Back) return close(), std::nullopt;
        if (rows_ == 0) return std::nullopt;
        if (press == Press::Up) chosen_ = (chosen_ + rows_ - 1) % rows_;
        if (press == Press::Down) chosen_ = (chosen_ + 1) % rows_;
        if (press != Press::Choose) return std::nullopt;
        const Menu from = menu_;
        close();
        if (from == Menu::Board) return Order{Order::Kind::Accept, chosen_};
        return chosen_ == kDrop ? std::optional(Order{Order::Kind::Drop, 0}) : std::nullopt;
    }

private:
    static constexpr int kHaulRows = 2, kDrop = 1;  // keep hauling comes first, so a slip of the thumb drops nothing

    Menu menu_ = Menu::None;
    int rows_ = 0, chosen_ = 0;
};

}  // namespace saltgrass
