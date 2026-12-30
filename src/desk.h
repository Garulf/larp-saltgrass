// The panel's menus: which one is open, what is chosen and what a press means.
#pragma once
#include <optional>
#include <utility>
#include <vector>

#include "rules/share.h"

namespace saltgrass {

enum class Press { Up, Down, Choose, Back };

struct Order {
    enum class Kind { Accept, Drop } kind = Kind::Accept;
    Contract contract;
    bool operator==(const Order&) const = default;
};

class Desk {
public:
    enum class Menu { None, Board, Haul };

    void openBoard() { menu_ = Menu::Board, chosen_ = 0, counter_.reset(); }
    void openHaul() { menu_ = Menu::Haul, chosen_ = 0; }
    void close() { menu_ = Menu::None; }

    Menu menu() const { return menu_; }
    int chosen() const { return chosen_; }
    const Counter& counter() const { return counter_; }

    std::optional<Order> press(Press press, const std::vector<Contract>& board, int reputation) {
        if (menu_ == Menu::None) return std::nullopt;
        if (press == Press::Back) return close(), std::nullopt;
        const int rows = menu_ == Menu::Haul ? kHaulRows : counter_.rows(board, reputation);
        if (rows == 0) return std::nullopt;
        if (press == Press::Up) chosen_ = (chosen_ + rows - 1) % rows;
        if (press == Press::Down) chosen_ = (chosen_ + 1) % rows;
        if (press != Press::Choose) return std::nullopt;
        const int row = std::exchange(chosen_, 0);
        if (menu_ == Menu::Haul) return close(), row == kDrop ? std::optional(Order{Order::Kind::Drop, {}}) : std::nullopt;
        const std::optional<Contract> contract = counter_.press(row, board, reputation);
        if (!contract) return std::nullopt;
        close();
        return Order{Order::Kind::Accept, *contract};
    }

private:
    static constexpr int kHaulRows = 2, kDrop = 1;  // keep hauling comes first, so a slip of the thumb drops nothing

    Menu menu_ = Menu::None;
    int chosen_ = 0;
    Counter counter_;
};

}  // namespace saltgrass
